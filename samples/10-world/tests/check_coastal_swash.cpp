// SPDX-License-Identifier: MIT
#include "../coastal_swash.h"
#include "../shaders/swash_coverage.h"
#include "../wet_sand.h"

#include <array>
#include <cassert>
#include <limits>
#include <span>

using cy::sample::world::coastal_swash;
using cy::sample::world::varied_coastal_swash;

static void check_breaker_variation() {
    const auto strong = varied_coastal_swash(0.02F, 0.2F, 0.4F, 1.5F, 0.0F);
    const auto weak = varied_coastal_swash(0.02F, 0.2F, 0.4F, -1.5F, 0.0F);
    assert(strong.height > weak.height && strong.normal_scale > weak.normal_scale);
    assert(strong.foam > weak.foam + 0.3F);
    for (float depth : {-0.5F, 0.02F, 2.4F, 8.0F, std::numeric_limits<float>::quiet_NaN()}) {
        const float wave = depth == 0.02F ? -0.2F : 0.2F;
        const auto old = coastal_swash(depth, wave, 0.4F);
        const auto next = varied_coastal_swash(depth, wave, 0.4F, 1.5F, 0.0F);
        assert(old.height == next.height && old.normal_scale == next.normal_scale);
        assert(old.foam == next.foam);
    }
}

static void check_foam_continuity() {
    for (int i = -100; i < 100; ++i) {
        const float z = static_cast<float>(i) * 0.15F;
        const auto a = varied_coastal_swash(0.02F, 0.2F, 0.4F, 0.0F, z);
        const auto b = varied_coastal_swash(0.02F, 0.2F, 0.4F, 0.0F, z + 0.001F);
        assert(a.foam >= 0.0F && a.foam <= 1.0F);
        assert(std::abs(a.height - b.height) < 0.001F && std::abs(a.foam - b.foam) < 0.01F);
    }
}

static void check_wet_sand() {
    using cy::sample::world::WetSand;
    static_assert(sizeof(WetSand::Field) == 30720);
    static_assert(sizeof(WetSand) <= 62 * 1024);
    WetSand sand;
    int samples = 0;
    auto bed = [&](float x, float) {
        ++samples;
        return x < 0 ? std::numeric_limits<float>::quiet_NaN() : -0.05F;
    };
    constexpr int centre = WetSand::rows / 2 * WetSand::width + WetSand::width / 2;
    assert(sand.begin(0, 0.1F, bed));
    auto wave = [&](float h, float foam) {
        sand.triangle(WetSand::point(-1, -1, h, foam), WetSand::point(0, 1, h, foam),
                      WetSand::point(1, -1, h, foam));
    };
    wave(0.04F, 1);
    assert(sand.coverage[centre] == 0);
    wave(0.14F, 0);
    assert(sand.coverage[centre] == 0.8F);
    wave(0.14F, 1);
    assert(sand.coverage[centre] == 1 && sand.coverage[centre - 1] == 0);
    assert(sand.coverage[centre + 3] == 0);
    assert(!sand.begin(0, 0.1F, bed));
    assert(sand.coverage[centre] == 1);
    for (int i = 1; i <= 25; ++i) {
        const auto previous = sand.coverage[centre];
        assert(sand.begin(i, 0.1F, bed));
        wave(-0.1F, 1);
        assert(sand.coverage[centre] <= previous);
        if (i == 12) {
            assert(std::abs(sand.coverage[centre] - 0.5F) < 0.001F);
        }
    }
    assert(sand.coverage[centre] == 0 && samples == WetSand::width * WetSand::rows);
    wave(0.14F, 1);
    assert(sand.begin(0, 0.1F, bed) && sand.coverage[centre] == 0);
}

static void check_render_warmup() {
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
        assert(advanced);
        sand.triangle(stream[draw_indices[0]], stream[draw_indices[1]], stream[draw_indices[2]]);
    };
    draw({});
    assert(sand.last_seconds < 0.0);
    const WetSand::Point vertices[] = {WetSand::point(-1, -1, 0.1F, 1),
                                       WetSand::point(0, 1, 0.1F, 1),
                                       WetSand::point(1, -1, 0.1F, 1)};
    draw(vertices);
    assert(sand.coverage[WetSand::rows / 2 * WetSand::width + WetSand::width / 2] == 1);
}

static void check_swash_stitch() {
    using namespace cy::sample::world;
    struct Point {
        struct {
            float y;
        } position;
    };
    constexpr auto side = kOceanRingQuads + 1;
    constexpr auto ring = side * side;
    std::array<Point, 2 * ring> points{};
    stitch_swash<Point>(nullptr, 0);
    const float crest = coastal_swash(0.02F, 0.2F, 0.4F).height;
    const float dry = coastal_swash(-0.6F, 0.2F, 0.4F).height;
    points[0].position.y = crest;
    points[ring - 1].position.y = crest;
    points[side + 1].position.y = crest;
    points[ring + 1].position.y = crest;
    stitch_swash(points.data(), points.size());
    for (auto i : {1U, side, ring - 2, ring - side - 1}) {
        assert(points[i].position.y == (crest + dry) * 0.5F);
    }
    assert(points[0].position.y == crest);
    assert(points[side + 1].position.y == crest);
    assert(points[ring + 1].position.y == crest);
}

static void check_swash_coverage() {
    using cy::sample::world::swashCoverage;
    assert(swashCoverage(-0.0001F, 1.0F) == 0.0F);
    assert(swashCoverage(0.0F, 1.0F) == 0.0F);
    assert(swashCoverage(0.0001F, 1.0F) < 0.006F);
    assert(swashCoverage(0.1F, 0.0F) == 0.5F);
    assert(swashCoverage(0.04F, 0.8F) > swashCoverage(0.04F, 0.0F));
    assert(swashCoverage(0.2F, 0.0F) == 1.0F);
}

static void check_shore_front() {
    using cy::sample::world::shoreFoam;
    // A crest crossing a gap between tagged samples must still carry a front.
    const float breaking = shoreFoam(0.09F, 1.0F, 0.8F, 1.0F);
    assert(breaking > 0.65F);
    assert(shoreFoam(0.09F, 0.0F, 0.8F, 1.0F) == 0.0F);
    assert(shoreFoam(0.09F, 1.0F, 0.1F, 1.0F) < breaking * 0.2F);
    assert(shoreFoam(0.09F, 0.0F, 0.8F, 1.7F) > 0.5F);
    // An untagged solid intersection (editor) responds to the same depth field.
    assert(shoreFoam(0.1F, 0.5F, 0.7F, 0.0F) > shoreFoam(0.4F, 0.5F, 0.7F, 0.0F));
}

static void check_shore_depth_continuity() {
    using cy::sample::world::shoreFoam;
    for (float tag : {0.0F, 0.99999F, 1.0F, 1.8F}) {
        assert(shoreFoam(0.0F, 1.0F, 1.0F, tag) == 0.0F);
        assert(shoreFoam(1.0F, 1.0F, 1.0F, tag) == 0.0F);
        float previous = 0.0F;
        for (int i = 0; i <= 1000; ++i) {
            const float foam = shoreFoam(i * 0.001F, 0.8F, 0.6F, tag);
            assert(foam >= 0.0F && foam <= 1.0F);
            assert(std::abs(foam - previous) < 0.061F);
            previous = foam;
        }
    }
}

static void check_shore_film() {
    using cy::sample::world::shoreFilm;
    assert(shoreFilm(0.03F, 0.0F) < shoreFilm(0.03F, 1.0F));
    for (float grain : {0.0F, 0.5F, 1.0F}) {
        assert(shoreFilm(0.0F, grain) == 0.0F);
        assert(shoreFilm(0.2F, grain) == 0.2F);
        for (int i = 1; i <= 210; ++i) {
            const float h = i * 0.001F;
            assert(shoreFilm(h, grain) > shoreFilm(h - 0.001F, grain));
        }
    }
}

int main() {
    check_shore_front();
    check_shore_depth_continuity();
    check_shore_film();
    check_render_warmup();
    check_swash_stitch();
    check_swash_coverage();
    check_wet_sand();
    check_breaker_variation();
    check_foam_continuity();
    const auto spray = cy::sample::world::coast_droplet(0.6F, 0.12F, 0);
    assert(spray.radius > 0.0F && spray.height > 0.1F && spray.height < 1.0F);
    assert(cy::sample::world::coast_droplet(0.0F, 0.12F, 0).radius == 0.0F);
    assert(cy::sample::world::coast_droplet(0.6F, 0.48F, 0).radius == 0.0F);
    const auto unresolved = coastal_swash(std::numeric_limits<float>::quiet_NaN(), 0.2F, 1.0F);
    assert(unresolved.height == 0.2F && unresolved.foam == 0.0F);
    const auto deep = coastal_swash(8.0F, 0.2F, 1.0F);
    assert(deep.height == 0.2F && deep.foam == 0.0F);

    const auto shelf = coastal_swash(1.3F, 0.2F, 0.4F);
    assert(shelf.height > deep.height && shelf.height < 0.25F && shelf.foam == 0.0F);
    const auto incoming = coastal_swash(0.02F, 0.2F, 0.4F);
    const auto receding = coastal_swash(0.02F, -0.2F, 0.4F);
    assert(incoming.height > 0.0F && incoming.foam > receding.foam);
    assert(coastal_swash(-0.6F, 0.2F, 1.0F).foam == 0.0F);

    // Traverse a synthetic slope; a wave can touch just above mean sea level but
    // cannot paint a line on dry terrain, or jump at the offshore handoff.
    assert(coastal_swash(-0.07F, 0.2F, 0.4F).foam > 0.0F);
    for (int i = -60; i < 450; ++i) {
        const auto a = coastal_swash(static_cast<float>(i) * 0.01F, 0.2F, 0.4F);
        const auto b = coastal_swash(static_cast<float>(i + 1) * 0.01F, 0.2F, 0.4F);
        assert(a.foam >= 0.0F && a.foam <= 1.0F);
        assert(std::abs(a.height - b.height) < 0.03F);
    }
}
