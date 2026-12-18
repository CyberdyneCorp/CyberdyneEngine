// SPDX-License-Identifier: MIT
// The sample's coastal helpers, shared with water.slang: `unit.world_coastal_swash`.
#include <cy/test/test.h>

#include "../coastal_swash.h"
#include "../shaders/swash_coverage.h"
#include "../wet_sand.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <span>

using cy::sample::world::coastal_swash;
using cy::sample::world::varied_coastal_swash;

CY_TEST_CASE("coastal: breaker variation") {
    const auto strong = varied_coastal_swash(0.02F, 0.2F, 0.4F, 1.5F, 0.0F);
    const auto weak = varied_coastal_swash(0.02F, 0.2F, 0.4F, -1.5F, 0.0F);
    CY_CHECK((strong.height > weak.height && strong.normal_scale > weak.normal_scale));
    CY_CHECK(strong.foam > weak.foam + 0.3F);
    for (float depth : {-0.5F, 0.02F, 2.4F, 8.0F, std::numeric_limits<float>::quiet_NaN()}) {
        const float wave = depth == 0.02F ? -0.2F : 0.2F;
        const auto old = coastal_swash(depth, wave, 0.4F);
        const auto next = varied_coastal_swash(depth, wave, 0.4F, 1.5F, 0.0F);
        CY_CHECK((old.height == next.height && old.normal_scale == next.normal_scale));
        CY_CHECK(old.foam == next.foam);
    }
}

CY_TEST_CASE("coastal: foam continuity") {
    for (int i = -100; i < 100; ++i) {
        const float z = static_cast<float>(i) * 0.15F;
        const auto a = varied_coastal_swash(0.02F, 0.2F, 0.4F, 0.0F, z);
        const auto b = varied_coastal_swash(0.02F, 0.2F, 0.4F, 0.0F, z + 0.001F);
        CY_CHECK((a.foam >= 0.0F && a.foam <= 1.0F));
        CY_CHECK((std::abs(a.height - b.height) < 0.001F && std::abs(a.foam - b.foam) < 0.01F));
    }
}

CY_TEST_CASE("coastal: wet sand") {
    using cy::sample::world::WetSand;
    static_assert(sizeof(WetSand::Field) == 30720);
    static_assert(sizeof(WetSand) <= std::size_t{62} * 1024);
    WetSand sand;
    int samples = 0;
    auto bed = [&](float x, float) {
        ++samples;
        return x < 0 ? std::numeric_limits<float>::quiet_NaN() : -0.05F;
    };
    constexpr int centre = (WetSand::rows / 2 * WetSand::width) + (WetSand::width / 2);
    CY_CHECK(sand.begin(0, 0.1F, bed));
    auto wave = [&](float h, float foam) {
        sand.triangle(WetSand::point(-1, -1, h, foam), WetSand::point(0, 1, h, foam),
                      WetSand::point(1, -1, h, foam));
    };
    wave(0.04F, 1);
    CY_CHECK(sand.coverage[centre] == 0);
    wave(0.14F, 0);
    CY_CHECK(sand.coverage[centre] == 0.8F);
    wave(0.14F, 1);
    CY_CHECK((sand.coverage[centre] == 1 && sand.coverage[centre - 1] == 0));
    CY_CHECK(sand.coverage[centre + 3] == 0);
    CY_CHECK(!sand.begin(0, 0.1F, bed));
    CY_CHECK(sand.coverage[centre] == 1);
    for (int i = 1; i <= 25; ++i) {
        const auto previous = sand.coverage[centre];
        CY_CHECK(sand.begin(i, 0.1F, bed));
        wave(-0.1F, 1);
        CY_CHECK(sand.coverage[centre] <= previous);
        if (i == 12) {
            CY_CHECK(std::abs(sand.coverage[centre] - 0.5F) < 0.001F);
        }
    }
    CY_CHECK((sand.coverage[centre] == 0 && samples == WetSand::width * WetSand::rows));
    wave(0.14F, 1);
    CY_CHECK((sand.begin(0, 0.1F, bed) && sand.coverage[centre] == 0));
}

CY_TEST_CASE("coastal: render warmup") {
    using cy::sample::world::drawable_ocean_indices;
    using cy::sample::world::WetSand;
    // configure() supplies indices before build() produces the first vertex stream.
    const unsigned topology[] = {0, 1, 2};
    const std::span<const unsigned> indices(topology);
    WetSand sand;
    auto draw = [&](std::span<const WetSand::Point> stream) {
        const auto draw_indices = drawable_ocean_indices(stream.size(), indices);
        if (draw_indices.empty()) {
            return;
        }
        const auto bed = [](float, float) { return 0.0F; };
        const bool advanced = sand.begin(0, 1.0F / 30.0F, bed);
        CY_CHECK(advanced);
        sand.triangle(stream[draw_indices[0]], stream[draw_indices[1]], stream[draw_indices[2]]);
    };
    draw({});
    CY_CHECK(sand.last_seconds < 0.0);
    const WetSand::Point vertices[] = {WetSand::point(-1, -1, 0.1F, 1),
                                       WetSand::point(0, 1, 0.1F, 1),
                                       WetSand::point(1, -1, 0.1F, 1)};
    draw(vertices);
    CY_CHECK(sand.coverage[(WetSand::rows / 2 * WetSand::width) + (WetSand::width / 2)] == 1);
}

CY_TEST_CASE("coastal: swash stitch") {
    using namespace cy::sample::world;
    struct Point {
        struct {
            float y;
        } position;
    };
    constexpr auto side = kOceanRingQuads + 1;
    constexpr auto ring = side * side;
    std::array<Point, std::size_t{2} * ring> points{};
    stitch_swash<Point>(nullptr, 0);
    const float crest = coastal_swash(0.02F, 0.2F, 0.4F).height;
    const float dry = coastal_swash(-0.6F, 0.2F, 0.4F).height;
    points[0].position.y = crest;
    points[ring - 1].position.y = crest;
    points[side + 1].position.y = crest;
    points[ring + 1].position.y = crest;
    stitch_swash(points.data(), points.size());
    for (auto i : {1U, side, ring - 2, ring - side - 1}) {
        CY_CHECK(points[i].position.y == (crest + dry) * 0.5F);
    }
    CY_CHECK(points[0].position.y == crest);
    CY_CHECK(points[side + 1].position.y == crest);
    CY_CHECK(points[ring + 1].position.y == crest);
}

CY_TEST_CASE("coastal: swash coverage") {
    using cy::sample::world::swashCoverage;
    CY_CHECK(swashCoverage(-0.0001F, 1.0F) == 0.0F);
    CY_CHECK(swashCoverage(0.0F, 1.0F) == 0.0F);
    CY_CHECK(swashCoverage(0.0001F, 1.0F) < 0.006F);
    CY_CHECK(swashCoverage(0.1F, 0.0F) == 0.5F);
    CY_CHECK(swashCoverage(0.04F, 0.8F) > swashCoverage(0.04F, 0.0F));
    CY_CHECK(swashCoverage(0.2F, 0.0F) == 1.0F);
}

CY_TEST_CASE("coastal: shore front") {
    using cy::sample::world::shoreFoam;
    // A crest crossing a gap between tagged samples must still carry a front.
    const float breaking = shoreFoam(0.09F, 1.0F, 0.8F, 1.0F);
    CY_CHECK(breaking > 0.65F);
    CY_CHECK(shoreFoam(0.09F, 0.0F, 0.8F, 1.0F) == 0.0F);
    CY_CHECK(shoreFoam(0.09F, 1.0F, 0.1F, 1.0F) < breaking * 0.2F);
    CY_CHECK(shoreFoam(0.09F, 0.0F, 0.8F, 1.7F) > 0.5F);
    // An untagged solid intersection (editor) responds to the same depth field.
    CY_CHECK(shoreFoam(0.1F, 0.5F, 0.7F, 0.0F) > shoreFoam(0.4F, 0.5F, 0.7F, 0.0F));
}

CY_TEST_CASE("coastal: shore depth continuity") {
    using cy::sample::world::shoreFoam;
    for (float tag : {0.0F, 0.99999F, 1.0F, 1.8F}) {
        CY_CHECK(shoreFoam(0.0F, 1.0F, 1.0F, tag) == 0.0F);
        CY_CHECK(shoreFoam(1.0F, 1.0F, 1.0F, tag) == 0.0F);
        float previous = 0.0F;
        for (int i = 0; i <= 1000; ++i) {
            const float foam = shoreFoam(static_cast<float>(i) * 0.001F, 0.8F, 0.6F, tag);
            CY_CHECK((foam >= 0.0F && foam <= 1.0F));
            CY_CHECK(std::abs(foam - previous) < 0.061F);
            previous = foam;
        }
    }
}

CY_TEST_CASE("coastal: laced foam is a coverage") {
    using cy::sample::world::lacedFoam;
    // A full sheet between holes stays a full sheet: the water shader blends the foam colour by
    // this amount, and above one the blend overshoots into negative radiance.
    CY_CHECK(lacedFoam(1.0F, 1.0F) == 1.0F);
    CY_CHECK(lacedFoam(1.0F, 0.0F) < 0.31F);
    CY_CHECK(lacedFoam(0.0F, 1.0F) == 0.0F);
    for (int i = 0; i <= 20; ++i) {
        for (int j = 0; j <= 20; ++j) {
            const float foam =
                lacedFoam(static_cast<float>(i) * 0.05F, static_cast<float>(j) * 0.05F);
            CY_CHECK((foam >= 0.0F && foam <= 1.0F));
        }
    }
}

CY_TEST_CASE("coastal: shore film") {
    using cy::sample::world::shoreFilm;
    CY_CHECK(shoreFilm(0.03F, 0.0F) < shoreFilm(0.03F, 1.0F));
    for (float grain : {0.0F, 0.5F, 1.0F}) {
        CY_CHECK(shoreFilm(0.0F, grain) == 0.0F);
        CY_CHECK(shoreFilm(0.2F, grain) == 0.2F);
        for (int i = 1; i <= 210; ++i) {
            const float h = static_cast<float>(i) * 0.001F;
            CY_CHECK(shoreFilm(h, grain) > shoreFilm(h - 0.001F, grain));
        }
    }
}

// A shore whose bed creases where two terrain triangles meet: the bed falls 8 cm a metre offshore
// and rises 4 cm a metre either side of x = 0. A contour of constant column on that bed turns by 2
// atan(0.5), 53 degrees, in one step at the crease: the angular section the foam's edge showed. The
// bed water.slang averages over the centre and its hexagon of taps must spread that turn so that no
// 10 cm of the same contour turns by more than a third of it.
static float creased_bed(float x, float z) {
    return (-0.08F * z) - (0.04F * std::abs(x));
}

static float smoothed_bed(float x, float z) {
    using namespace cy::sample::world;
    float sum = creased_bed(x, z);
    float weight = 1.0F;
    for (int i = 0; i < kShoreTaps; ++i) {
        const float tx = x + (kShoreSmoothMetres * shoreTapX(i));
        const float tz = z + (kShoreSmoothMetres * shoreTapZ(i));
        const float height = creased_bed(tx, tz);
        if (shoreTapUsable(height, creased_bed(x, z), std::hypot(tx - x, tz - z))) {
            sum += height;
            weight += 1.0F;
        }
    }
    return sum / weight;
}

template <class Bed>
static float steepest_turn_degrees(Bed bed) {
    // The contour where the column is 0.3 m, every 5 cm across the crease, found along z: the bed
    // is monotone in z.
    constexpr int kSamples = 121;
    constexpr float kStep = 0.05F;
    std::array<float, kSamples> contour{};
    for (int i = 0; i < kSamples; ++i) {
        const float x = -3.0F + (static_cast<float>(i) * kStep);
        float lo = 0.0F;
        float hi = 10.0F;
        for (int iteration = 0; iteration < 32; ++iteration) {
            const float mid = 0.5F * (lo + hi);
            (-bed(x, mid) > 0.3F ? hi : lo) = mid;
        }
        contour[static_cast<std::size_t>(i)] = 0.5F * (lo + hi);
    }
    const auto heading = [&contour](int i) {
        const auto at = static_cast<std::size_t>(i);
        return std::atan2(contour[at + 1] - contour[at], kStep);
    };
    // The turn across any 10 cm of contour, so a bend that falls between two samples still counts.
    float steepest = 0.0F;
    for (int i = 0; i + 3 < kSamples; ++i) {
        steepest = std::max(steepest, std::abs(heading(i + 2) - heading(i)));
    }
    return steepest * 57.29578F;
}

CY_TEST_CASE("coastal: shore smoothing") {
    const float raw = steepest_turn_degrees(creased_bed);
    const float smoothed = steepest_turn_degrees(smoothed_bed);
    CY_CHECK(raw > 50.0F);
    CY_CHECK(smoothed < raw / 3.0F);
    // A wall standing over the water, or a bed point across a silhouette, is never averaged in.
    using cy::sample::world::shoreTapUsable;
    CY_CHECK(!shoreTapUsable(1.6F, 0.0F, 1.0F));
    CY_CHECK(!shoreTapUsable(-0.5F, 0.0F, 6.0F));
    CY_CHECK(shoreTapUsable(0.4F, 0.0F, 1.4F));
    // A pier's submerged face 30 cm under the surface, seen beside a bed 4 m down and 3 m behind
    // it, is not that bed: averaged in, it drew upright bands of foam either side of the pier.
    CY_CHECK(!shoreTapUsable(-0.3F, -4.0F, 3.0F));
    CY_CHECK(!shoreTapUsable(-4.0F, -0.3F, 3.0F));
}

CY_TEST_CASE("coastal: swash, spray and unresolved beds") {
    const auto spray = cy::sample::world::coast_droplet(0.6F, 0.12F, 0);
    CY_CHECK((spray.radius > 0.0F && spray.height > 0.1F && spray.height < 1.0F));
    CY_CHECK(cy::sample::world::coast_droplet(0.0F, 0.12F, 0).radius == 0.0F);
    CY_CHECK(cy::sample::world::coast_droplet(0.6F, 0.48F, 0).radius == 0.0F);
    const auto unresolved = coastal_swash(std::numeric_limits<float>::quiet_NaN(), 0.2F, 1.0F);
    CY_CHECK((unresolved.height == 0.2F && unresolved.foam == 0.0F));
    const auto deep = coastal_swash(8.0F, 0.2F, 1.0F);
    CY_CHECK((deep.height == 0.2F && deep.foam == 0.0F));

    const auto shelf = coastal_swash(1.3F, 0.2F, 0.4F);
    CY_CHECK((shelf.height > deep.height && shelf.height < 0.25F && shelf.foam == 0.0F));
    const auto incoming = coastal_swash(0.02F, 0.2F, 0.4F);
    const auto receding = coastal_swash(0.02F, -0.2F, 0.4F);
    CY_CHECK((incoming.height > 0.0F && incoming.foam > receding.foam));
    CY_CHECK(coastal_swash(-0.6F, 0.2F, 1.0F).foam == 0.0F);

    // Traverse a synthetic slope; a wave can touch just above mean sea level but
    // cannot paint a line on dry terrain, or jump at the offshore handoff.
    CY_CHECK(coastal_swash(-0.07F, 0.2F, 0.4F).foam > 0.0F);
    for (int i = -60; i < 450; ++i) {
        const auto a = coastal_swash(static_cast<float>(i) * 0.01F, 0.2F, 0.4F);
        const auto b = coastal_swash(static_cast<float>(i + 1) * 0.01F, 0.2F, 0.4F);
        CY_CHECK((a.foam >= 0.0F && a.foam <= 1.0F));
        CY_CHECK(std::abs(a.height - b.height) < 0.03F);
    }
}
