// SPDX-License-Identifier: MIT
// The shore's waves on the water mesh (`shore_surf.h`): `unit.world_coastal_swash`.
#include <cy/test/test.h>

#include "../shore_surf.h"

#include <cy/water/surf.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

using cy::sample::world::ShoreBed;
using cy::sample::world::ShoreSurf;

namespace {

constexpr float kSlope = 0.04F;
/// The near ring's cell.
constexpr float kCell = 1.5F;
constexpr double kTurn = 2.0 * std::numbers::pi;

cy::water::OceanParams beach_sea() {
    cy::water::OceanParams sea;
    sea.wind_speed_mps = 9.0F;
    sea.swell_height_metres = 1.2F;
    sea.swell_period_seconds = 11.0F;
    return sea;
}

/// A planar beach falling `kSlope` a metre toward +x: depth at x.
ShoreBed beach_at(float depth) {
    ShoreBed bed;
    bed.depth = depth;
    bed.slope_x = kSlope;
    return bed;
}

/// The surf at `depth` at the moment a crest of the same set position stands over it.
ShoreSurf::Point crest_at(float depth) {
    const auto sea = beach_sea();
    const auto wave = cy::water::surf_wave_of(sea, kSlope);
    const double omega = kTurn / static_cast<double>(wave.period_seconds);
    // Seven waves to a set: the total phase lands on a whole number of sets.
    const double whole = 7.0 * kTurn * 40.0;
    const double seconds =
        (whole - static_cast<double>(cy::water::surf_travel_phase(wave, depth))) / omega;
    ShoreSurf surf;
    surf.prepare(sea, kSlope, seconds);
    return surf.at(beach_at(depth), 0.0F, 0.0F, 0.0F, kCell);
}

}  // namespace

CY_TEST_CASE("shore surf: offshore water is the spectral sea untouched") {
    ShoreSurf surf;
    surf.prepare(beach_sea(), kSlope, 12.5);
    CY_REQUIRE(surf.reach() > 0.0F);
    for (float depth : {surf.reach() + 0.01F, 40.0F, std::numeric_limits<float>::quiet_NaN()}) {
        const auto point = surf.at(beach_at(depth), 0.37F, 3.0F, 4.0F, kCell);
        CY_CHECK(point.height == 0.37F);
        CY_CHECK((point.weight == 0.0F && point.foam == 0.0F && point.keep == 1.0F));
        CY_CHECK((point.forward_x == 0.0F && point.slope_x == 0.0F));
    }
    cy::water::OceanParams calm;
    calm.wind_speed_mps = 0.0F;
    surf.prepare(calm, kSlope, 12.5);
    CY_CHECK(surf.reach() == 0.0F);
}

CY_TEST_CASE("shore surf: a cell too coarse to draw the breaker keeps the spectral sea") {
    // A far ring's cell spans tens of metres; one vertex on the sand made a white wedge of foam
    // across every triangle it shared with the open sea.
    ShoreSurf surf;
    surf.prepare(beach_sea(), kSlope, 3.0);
    for (float depth : {-0.2F, 0.05F, surf.breaking_depth()}) {
        const auto coarse = surf.at(beach_at(depth), 0.37F, 0.0F, 0.0F, 96.0F);
        CY_CHECK(coarse.height == 0.37F);
        CY_CHECK((coarse.foam == 0.0F && coarse.keep == 1.0F && coarse.weight == 0.0F));
        const auto fine = surf.at(beach_at(depth), 0.37F, 0.0F, 0.0F, kCell);
        CY_CHECK(fine.weight > 0.0F);
    }
    CY_CHECK(!surf.resolves(96.0F));
    CY_CHECK(surf.resolves(kCell));
    // Sand above the highest swash is left to the spectral sea, which lies under it.
    const auto inland = surf.at(beach_at(-surf.dry_height() - 0.1F), 0.37F, 0.0F, 0.0F, kCell);
    CY_CHECK((inland.height == 0.37F && inland.weight == 0.0F && inland.foam == 0.0F));
    // Sand the swash does not reach carries no whitewater, whatever the breaker above it does.
    const auto dry = surf.at(beach_at(-surf.runup() - 1.0F), 0.0F, 0.0F, 0.0F, kCell);
    CY_CHECK(dry.foam == 0.0F);
}

CY_TEST_CASE("shore surf: crests grow as the water shoals, then break at the breaker index") {
    ShoreSurf surf;
    surf.prepare(beach_sea(), kSlope, 0.0);
    const float breaks = surf.breaking_depth();
    CY_CHECK_NEAR(breaks, cy::water::breaking_depth(surf.wave()), 1e-6F);
    // Inside the surf's full reach, from one and a half breaking depths in to the break, every
    // crest stands taller than the one offshore of it.
    float offshore = 0.0F;
    for (float ratio : {1.5F, 1.35F, 1.2F, 1.08F}) {
        const auto crest = crest_at(ratio * breaks);
        CY_CHECK(crest.weight == 1.0F);
        CY_CHECK_GT(crest.height, offshore);
        // Unbroken water carries no whitewater.
        CY_CHECK(crest.foam == 0.0F);
        offshore = crest.height;
    }
    // Past the break the crest is a bore no taller than the depth allows, and white.
    for (float ratio : {0.6F, 0.4F}) {
        const auto bore = crest_at(ratio * breaks);
        CY_CHECK_LT(bore.height, 0.78F * 1.15F * ratio * breaks);
        CY_CHECK_GT(bore.foam, 0.5F);
    }
}

CY_TEST_CASE("shore surf: the crest leans and climbs toward the beach") {
    ShoreSurf surf;
    surf.prepare(beach_sea(), kSlope, 0.0);
    // The beach rises toward -x, so the waves travel toward -x.
    const auto crest = crest_at(1.05F * surf.breaking_depth());
    CY_CHECK_LE(crest.forward_x, 0.0F);
    CY_CHECK(crest.forward_z == 0.0F);
    CY_CHECK_LT(crest.keep, 0.25F);
}

CY_TEST_CASE("shore surf: the swash sheet runs up and drains over the beach") {
    ShoreSurf surf;
    const auto sea = beach_sea();
    const double period = static_cast<double>(cy::water::surf_wave_of(sea, kSlope).period_seconds);
    float highest = 0.0F;
    float lowest = 1.0F;
    // Eight phases of one period: each prepare() rebuilds the phase table, and thirty-two of them
    // held the case within a factor of two of its 1 ms unit budget, and over it on a slower runner.
    for (int step = 0; step < 8; ++step) {
        surf.prepare(sea, kSlope, period * static_cast<double>(step) / 8.0);
        // Ten centimetres above still water on the sand.
        const auto sand = surf.at(beach_at(-0.1F), 0.2F, 0.0F, 0.0F, kCell);
        highest = std::max(highest, sand.height);
        lowest = std::min(lowest, sand.height);
        // A dry vertex keeps nothing of the spectral sea.
        CY_CHECK(sand.keep == 0.0F);
    }
    // The sheet covers the sand and later lies under it: the point is wet, then dry.
    CY_CHECK_GT(highest, 0.1F);
    CY_CHECK_LE(highest, surf.runup() * 1.2F);
    CY_CHECK_LT(lowest, 0.1F);
}

// The phase follows the depth, so the crests follow the bed's contours: on a bed that creases where
// two terrain triangles meet, a crest read from the raw depth turns 53 degrees in one step. Read
// through the bed hexagon it must turn by no more than a third of that in any 10 cm.
namespace {

float creased_depth(double x, double z) {
    return static_cast<float>((0.08 * z) + (0.04 * std::abs(x)));
}

template <class Depth>
float steepest_crest_turn(Depth depth) {
    constexpr int kSamples = 121;
    constexpr float kStep = 0.05F;
    std::array<float, kSamples> crest{};
    for (int i = 0; i < kSamples; ++i) {
        const double x = -3.0 + (static_cast<double>(i) * static_cast<double>(kStep));
        double lo = 0.0;
        double hi = 20.0;
        for (int iteration = 0; iteration < 32; ++iteration) {
            const double mid = 0.5 * (lo + hi);
            (depth(x, mid) > 0.8F ? hi : lo) = mid;
        }
        crest[static_cast<std::size_t>(i)] = static_cast<float>(0.5 * (lo + hi));
    }
    float steepest = 0.0F;
    for (int i = 0; i + 3 < kSamples; ++i) {
        const auto at = static_cast<std::size_t>(i);
        const float a = std::atan2(crest[at + 1] - crest[at], kStep);
        const float b = std::atan2(crest[at + 3] - crest[at + 2], kStep);
        steepest = std::max(steepest, std::abs(b - a));
    }
    return steepest * 57.29578F;
}

}  // namespace

CY_TEST_CASE("shore surf: crests do not turn at every terrain triangle") {
    const float raw = steepest_crest_turn(creased_depth);
    const float smoothed = steepest_crest_turn([](double x, double z) {
        return cy::sample::world::sample_shore_bed(creased_depth, x, z, 10.0F, 10.0F).depth;
    });
    CY_CHECK_GT(raw, 50.0F);
    CY_CHECK_LT(smoothed, raw / 3.0F);
    // Off the shelf the bed is read once.
    int reads = 0;
    const auto counted = [&reads](double, double) {
        ++reads;
        return 30.0F;
    };
    CY_CHECK(cy::sample::world::sample_shore_bed(counted, 0.0, 0.0, 10.0F, 2.0F).depth == 30.0F);
    CY_CHECK(reads == 1);
    // Nor high on the land.
    const auto inland = [&reads](double, double) {
        ++reads;
        return -30.0F;
    };
    CY_CHECK(cy::sample::world::sample_shore_bed(inland, 0.0, 0.0, 10.0F, 2.0F).depth == -30.0F);
    CY_CHECK(reads == 2);
}
