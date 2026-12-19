// The ocean: a spectrum driven by wind and fetch, and a surface generated around the camera rather
// than stored for the world. M10 task 2.3, and `water`'s "Ocean simulation" requirement.
//
// HOW THIS SUITE WAS SHOWN TO BE ABLE TO FAIL — reported in `verified_failing`: `OceanSurface::
// build()`'s origin snap was replaced by the camera position itself, so the lattice moved with the
// camera by fractions of a cell. "the patch is generated around the camera and snapped, not
// swimming under it" went red. The snap was then restored.

#include <cy/test/test.h>

#include <cy/scene/serialization/worldfile.h>
#include <cy/water/ocean.h>
#include <cy/water/ocean_authoring.h>

#include <string>

#include <algorithm>
#include <cmath>
#include <limits>

#include "fixtures.h"

namespace test = cy::water::test;
using cy::water::BandAuthority;
using cy::water::BandSelection;
using cy::water::OceanParams;
using cy::water::OceanReport;
using cy::water::OceanSurface;
using cy::water::OceanSurfaceParams;

CY_TEST_CASE(
    "the spectrum is cascaded: several bands over a wavelength range, not one simulation") {
    OceanReport report;
    const auto model = cy::water::build_ocean_model(test::rough_sea(), 99, report);
    CY_REQUIRE(model.has_value());

    CY_CHECK_EQ(model->band_count, 4u);
    CY_CHECK_EQ(report.cascades, 4u);
    // The cascades tile the declared range, each covering a wavelength range, coarsest last.
    CY_CHECK_NEAR(model->bands[0].wavelength_min, test::rough_sea().shortest_wavelength, 1e-3F);
    CY_CHECK_NEAR(model->bands[3].wavelength_max, test::rough_sea().longest_wavelength, 1e-3F);
    for (cy::u32 index = 1; index < model->band_count; ++index) {
        CY_CHECK_NEAR(model->bands[index].wavelength_min, model->bands[index - 1].wavelength_max,
                      1e-3F);
    }

    // A ten metre per second wind over three hundred kilometres is a rough sea: significant wave
    // height between one and four metres is what a forecast would say, and what this reports.
    CY_CHECK_GT(report.significant_height_metres, 1.0F);
    CY_CHECK_LT(report.significant_height_metres, 4.0F);
    // And the peak of the spectrum is a swell wavelength, tens of metres rather than centimetres.
    CY_CHECK_GT(report.peak_wavelength_metres, 20.0F);
}

/// Four times the standard deviation of the surface's height. The surface is the sum of the
/// model's independent trains, so its variance is the sum of theirs, a^2 / 2 each: the exact value
/// a long sampled average converges to, without the unit suite's budget spent sampling it.
[[nodiscard]] cy::f32 measured_significant_height(const cy::water::DisplacementModel& model,
                                                  BandSelection selection) noexcept {
    cy::water::WaveTrain trains[64];
    const cy::u32 count = cy::water::resolve_trains(model, selection, {trains, 64});
    cy::f32 variance = 0.0F;
    for (cy::u32 index = 0; index < count; ++index) {
        variance += 0.5F * trains[index].amplitude * trains[index].amplitude;
    }
    return 4.0F * std::sqrt(variance);
}

CY_TEST_CASE("the surface carries the significant height the spectrum reports") {
    // The report's height is four standard deviations OF THE SURFACE. Each cascade's variance was
    // once split as a peak among its trains, so four independent trains carried a quarter of it
    // and the sea stood at half the height it reported: the calm open sea of the first captures.
    for (const cy::f32 wind : {6.0F, 10.0F, 16.0F}) {
        OceanParams params = test::rough_sea();
        params.wind_speed_mps = wind;
        OceanReport report;
        const auto model = cy::water::build_ocean_model(params, 5, report);
        CY_REQUIRE(model.has_value());
        const cy::f32 measured = measured_significant_height(*model, BandSelection::All);
        CY_CHECK_NEAR(measured / report.significant_height_metres, 1.0F, 0.2F);
    }
}

CY_TEST_CASE("a swell is one more authoritative band, at its period's wavelength and direction") {
    OceanParams calm = test::rough_sea();
    calm.wind_speed_mps = 5.0F;
    OceanReport wind_only;
    const auto sea = cy::water::build_ocean_model(calm, 21, wind_only);
    CY_REQUIRE(sea.has_value());
    CY_CHECK_EQ(wind_only.swell_wavelength_metres, 0.0F);

    OceanParams swell = calm;
    swell.swell_height_metres = 1.5F;
    swell.swell_period_seconds = 12.0F;
    swell.swell_direction_degrees = 250.0F;
    OceanReport report;
    const auto model = cy::water::build_ocean_model(swell, 21, report);
    CY_REQUIRE(model.has_value());
    CY_CHECK_EQ(model->band_count, sea->band_count + 1);
    CY_CHECK_EQ(report.cascades, wind_only.cascades);
    const auto& band = model->bands[model->band_count - 1];
    CY_CHECK_EQ(static_cast<int>(band.authority), static_cast<int>(BandAuthority::Authoritative));
    CY_CHECK_NEAR(band.direction_degrees, 250.0F, 1e-4F);
    // g T^2 / 2 pi at twelve seconds is 224.7 m.
    CY_CHECK_NEAR(report.swell_wavelength_metres, 224.7F, 0.5F);
    CY_CHECK_GT(report.significant_height_metres, wind_only.significant_height_metres);
    CY_CHECK_NEAR(measured_significant_height(*model, BandSelection::Authoritative) /
                      report.significant_height_metres,
                  1.0F, 0.2F);
    CY_CHECK_EQ(static_cast<int>(cy::water::validate_model(*model)),
                static_cast<int>(cy::water::DisplacementProblem::None));

    OceanParams negative = swell;
    negative.swell_height_metres = -0.5F;
    CY_CHECK(!cy::water::build_ocean_model(negative, 21).has_value());
    OceanParams endless = swell;
    endless.swell_period_seconds = 45.0F;
    CY_CHECK(!cy::water::build_ocean_model(endless, 21).has_value());
    OceanParams crowded = swell;
    crowded.cascades = cy::water::kMaxDisplacementBands;
    CY_CHECK(!cy::water::build_ocean_model(crowded, 21).has_value());
}

CY_TEST_CASE("the detail spectrum is the sea's own, spread about the wind, and never repeats") {
    using cy::water::kDetailTrains;
    using cy::water::WaveTrain;
    const OceanParams sea = test::rough_sea();
    WaveTrain trains[kDetailTrains];
    CY_REQUIRE_EQ(cy::water::build_detail_trains(sea, 9, {trains, kDetailTrains}), kDetailTrains);
    WaveTrain again[kDetailTrains];
    CY_REQUIRE_EQ(cy::water::build_detail_trains(sea, 9, {again, kDetailTrains}), kDetailTrains);
    WaveTrain reseeded[kDetailTrains];
    CY_REQUIRE_EQ(cy::water::build_detail_trains(sea, 10, {reseeded, kDetailTrains}),
                  kDetailTrains);
    OceanReport report;
    CY_REQUIRE(cy::water::build_ocean_model(sea, 9, report).has_value());

    cy::u32 phases_moved = 0;
    cy::f32 upwind = 0.0F;
    cy::f32 total = 0.0F;
    for (cy::u32 i = 0; i < kDetailTrains; ++i) {
        // Deterministic per seed; a new seed moves the phases and nothing else.
        CY_CHECK_EQ(trains[i].phase, again[i].phase);
        CY_CHECK_EQ(trains[i].wavelength, reseeded[i].wavelength);
        phases_moved += trains[i].phase != reseeded[i].phase ? 1U : 0U;
        CY_CHECK_GT(trains[i].amplitude, 0.0F);
        // Every train travels with the wind, none against it.
        CY_CHECK_GE(trains[i].dir_x, -1e-4F);
        upwind += trains[i].amplitude * trains[i].dir_x;
        total += trains[i].amplitude;
        if (i > 0) {
            // Strictly increasing wavelengths, from the capillary end to twice the peak.
            CY_CHECK_GT(trains[i].wavelength, trains[i - 1].wavelength);
        }
        for (cy::u32 j = 0; j < i; ++j) {
            // Two trains repeat together only along a shared direction with commensurate
            // wavelengths: none within two degrees of each other stands in a ratio p / q with
            // p, q up to 6.
            const cy::f32 alignment =
                (trains[i].dir_x * trains[j].dir_x) + (trains[i].dir_z * trains[j].dir_z);
            if (alignment < std::cos(2.0F * 0.0174533F)) {
                continue;
            }
            const cy::f32 ratio = trains[i].wavelength / trains[j].wavelength;
            for (cy::u32 q = 1; q <= 6; ++q) {
                const cy::f32 p = std::round(ratio * static_cast<cy::f32>(q));
                if (p >= 1.0F && p <= 6.0F) {
                    CY_CHECK_GT(std::fabs((ratio * static_cast<cy::f32>(q)) - p), 2e-3F);
                }
            }
        }
    }
    CY_CHECK_GT(phases_moved, kDetailTrains / 2);
    CY_CHECK_GT(upwind / total, 0.5F);
    CY_CHECK_LT(trains[0].wavelength, 0.12F);
    CY_CHECK_GT(trains[kDetailTrains - 1].wavelength, report.peak_wavelength_metres);

    // The wind raises the slopes the detail carries, amplitude times wavenumber.
    const auto mean_square_slope = [](const WaveTrain* set) {
        cy::f32 sum = 0.0F;
        for (cy::u32 i = 0; i < kDetailTrains; ++i) {
            const cy::f32 k = 6.2831853F / set[i].wavelength;
            sum += 0.5F * set[i].amplitude * set[i].amplitude * k * k;
        }
        return sum;
    };
    OceanParams storm = sea;
    storm.wind_speed_mps = 20.0F;
    WaveTrain stormy[kDetailTrains];
    CY_REQUIRE_EQ(cy::water::build_detail_trains(storm, 9, {stormy, kDetailTrains}), kDetailTrains);
    CY_CHECK_GT(mean_square_slope(stormy), mean_square_slope(trains));
    OceanParams dead = sea;
    dead.wind_speed_mps = 0.0F;
    CY_CHECK_EQ(cy::water::build_detail_trains(dead, 9, {stormy, kDetailTrains}), 0u);
}

CY_TEST_CASE("wind changes the sea, consistently for rendering and for authoritative queries") {
    OceanReport calm_report;
    OceanParams calm = test::rough_sea();
    calm.wind_speed_mps = 4.0F;
    const auto calm_model = cy::water::build_ocean_model(calm, 7, calm_report);
    CY_REQUIRE(calm_model.has_value());

    OceanReport storm_report;
    OceanParams storm = test::rough_sea();
    storm.wind_speed_mps = 18.0F;
    const auto storm_model = cy::water::build_ocean_model(storm, 7, storm_report);
    CY_REQUIRE(storm_model.has_value());

    // THE SCENARIO: "WHEN the wind field's strength increases THEN the spectrum SHALL change and
    // the sea state SHALL follow". Nothing was re-authored between these two models.
    CY_CHECK_GT(storm_report.significant_height_metres, calm_report.significant_height_metres);
    CY_CHECK_GT(storm_report.peak_wavelength_metres, calm_report.peak_wavelength_metres);

    // "consistently for rendering and for authoritative queries": both selections rise.
    cy::f64 calm_range = 0.0;
    cy::f64 storm_range = 0.0;
    for (cy::u32 step = 0; step < 48; ++step) {
        const cy::f64 x = static_cast<cy::f64>(step) * 3.0;
        calm_range = std::max(
            calm_range,
            std::fabs(evaluate_displacement(*calm_model, BandSelection::Authoritative, x, 0.0, 0.0)
                          .height));
        storm_range = std::max(
            storm_range,
            std::fabs(evaluate_displacement(*storm_model, BandSelection::Authoritative, x, 0.0, 0.0)
                          .height));
    }
    CY_CHECK_GT(storm_range, calm_range);
}

CY_TEST_CASE("a short fetch chops and a long fetch swells") {
    OceanReport bay_report;
    OceanParams bay = test::rough_sea();
    bay.fetch_km = 2.0F;
    CY_REQUIRE(cy::water::build_ocean_model(bay, 3, bay_report).has_value());

    OceanReport open_report;
    OceanParams open = test::rough_sea();
    open.fetch_km = 500.0F;
    CY_REQUIRE(cy::water::build_ocean_model(open, 3, open_report).has_value());

    // Same wind, different fetch: the sheltered water carries shorter, lower waves. A sea state
    // that ignored fetch would report the same height for both.
    CY_CHECK_LT(bay_report.significant_height_metres, open_report.significant_height_metres);
    CY_CHECK_LT(bay_report.peak_wavelength_metres, open_report.peak_wavelength_metres);
}

CY_TEST_CASE("capillary cascades are visual, and a cascade that would be felt is promoted") {
    OceanReport calm_report;
    OceanParams calm = test::rough_sea();
    calm.wind_speed_mps = 5.0F;
    const auto calm_model = cy::water::build_ocean_model(calm, 11, calm_report);
    CY_REQUIRE(calm_model.has_value());
    // The short cascade is declared visual, and its amplitude is below the felt threshold.
    CY_CHECK_EQ(static_cast<int>(calm_model->bands[0].authority),
                static_cast<int>(BandAuthority::Visual));
    CY_CHECK_EQ(calm_report.promoted_cascades, 0u);
    CY_CHECK_EQ(static_cast<int>(cy::water::validate_model(*calm_model)),
                static_cast<int>(cy::water::DisplacementProblem::None));

    OceanReport storm_report;
    OceanParams storm = test::rough_sea();
    storm.wind_speed_mps = 30.0F;
    storm.visual_wavelength_metres = 12.0F;  // a wide visual band, so the storm fills it
    const auto storm_model = cy::water::build_ocean_model(storm, 11, storm_report);
    CY_REQUIRE(storm_model.has_value());
    // THE PROMOTION: rather than emit a model whose visual band is large enough to be felt — which
    // the specification calls a violation — the builder makes it authoritative and says so.
    CY_CHECK_GT(storm_report.promoted_cascades, 0u);
    CY_CHECK_EQ(static_cast<int>(cy::water::validate_model(*storm_model)),
                static_cast<int>(cy::water::DisplacementProblem::None));
    CY_CHECK_LE(storm_report.split.largest_visual_band_metres, storm.felt_threshold_metres);
}

CY_TEST_CASE("parameters that cannot describe a sea are refused") {
    OceanParams dead = test::rough_sea();
    dead.wind_speed_mps = 0.0F;
    CY_CHECK_FALSE(cy::water::build_ocean_model(dead, 1).has_value());

    OceanParams inverted = test::rough_sea();
    inverted.longest_wavelength = 0.1F;
    CY_CHECK_FALSE(cy::water::build_ocean_model(inverted, 1).has_value());

    OceanParams crowded = test::rough_sea();
    crowded.cascades = cy::water::kMaxDisplacementBands + 1;
    CY_CHECK_FALSE(cy::water::build_ocean_model(crowded, 1).has_value());
}

CY_TEST_CASE("no world-scale ocean mesh exists: the patch costs the same wherever the camera is") {
    const auto model = cy::water::build_ocean_model(test::rough_sea(), 5);
    CY_REQUIRE(model.has_value());

    OceanSurface surface(test::allocator());
    OceanSurfaceParams params;
    params.near_cell_metres = 2.0F;
    // FOUR QUADS A RING, NOT EIGHT, AND THE THREE RINGS STAY. What this case measures is that the
    // patch costs THE SAME at the origin and a thousand kilometres out; the size of the patch is
    // not its subject, and the ring cascade — the thing a camera-relative surface has and a
    // world-scale mesh does not — is the ring COUNT rather than the tessellation of each one.
    // `build_indices` makes a ring `(ring_quads + 1)^2` vertices, so eight quads meant 3 * 81 = 243
    // vertices evaluated twice, and M10's four-profile gate measured this case at a mean of 1.24 ms
    // of CPU over ten runs (0.39 to 2.19) against a unit budget of 1.00 — it failed about half its
    // runs in `dev`, `profile` and `Shipping`, and passed in Debug only because the harness scales
    // the budget against a reference workload that `-O0` slows too. Four quads is 3 * 25 = 75
    // vertices, a third of the work, with every assertion below unchanged: the equality that is the
    // requirement does not care how many vertices there are, only that the number is the same in
    // both places. The sibling case above made the same call for the same reason.
    params.ring_quads = 4;
    params.rings = 3;
    CY_REQUIRE(surface.configure(params).has_value());

    CY_REQUIRE(surface.build(*model, cy::world::WorldVec3d{0.0, 0.0, 0.0}, 0.0).has_value());
    const cy::usize vertices_at_origin = surface.vertex_count();
    const cy::u64 bytes_at_origin = surface.bytes();
    CY_CHECK_GT(vertices_at_origin, 0u);

    // A THOUSAND KILOMETRES OUT. An ocean stored as a world-scale mesh would need a mesh a thousand
    // kilometres wide to answer this; a camera-relative one costs exactly what it cost at the
    // origin, and this equality is the requirement measured rather than asserted.
    CY_REQUIRE(surface.build(*model, cy::world::WorldVec3d{1.0e6, 0.0, -7.5e5}, 12.0).has_value());
    CY_CHECK_EQ(surface.vertex_count(), vertices_at_origin);
    CY_CHECK_EQ(surface.bytes(), bytes_at_origin);

    // And the patch reaches as far as its rings say and no further, whatever the ocean's bounds:
    // near cell 2 m, coarsest ring 2^(3-1) times that, four quads across it, half-extent.
    CY_CHECK_NEAR(surface.extent_metres(), 2.0F * 4.0F * 4.0F * 0.5F, 1e-4F);
}

CY_TEST_CASE("the patch is generated around the camera and snapped, not swimming under it") {
    const auto model = cy::water::build_ocean_model(test::rough_sea(), 5);
    CY_REQUIRE(model.has_value());
    OceanSurface surface(test::allocator());
    OceanSurfaceParams params;
    // A small patch: what this case measures is where the lattice lands, not how much of it there
    // is, and a unit test has a millisecond.
    params.near_cell_metres = 2.0F;
    params.ring_quads = 4;
    params.rings = 2;
    CY_REQUIRE(surface.configure(params).has_value());

    // The coarsest ring's cell is 2 * 2 = 4 m, so the origin snaps to multiples of four.
    CY_REQUIRE(surface.build(*model, cy::world::WorldVec3d{101.0, 0.0, 49.0}, 0.0).has_value());
    const cy::world::WorldVec3d first = surface.origin();
    CY_CHECK_NEAR(static_cast<cy::f32>(std::fmod(first.x, 4.0)), 0.0F, 1e-4F);
    CY_CHECK_NEAR(static_cast<cy::f32>(std::fmod(first.z, 4.0)), 0.0F, 1e-4F);

    // A sub-cell camera move does not move the lattice: the patch slides in whole cells or not at
    // all, which is what keeps the surface from shimmering as the camera drifts.
    CY_REQUIRE(surface.build(*model, cy::world::WorldVec3d{102.0, 0.0, 50.0}, 0.0).has_value());
    CY_CHECK_EQ(surface.origin().x, first.x);
    CY_CHECK_EQ(surface.origin().z, first.z);

    // A move of several coarse cells does.
    CY_REQUIRE(surface.build(*model, cy::world::WorldVec3d{131.0, 0.0, 49.0}, 0.0).has_value());
    CY_CHECK_NE(surface.origin().x, first.x);
}

CY_TEST_CASE("the patch's vertices are the rendering evaluation of the same model") {
    const auto model = cy::water::build_ocean_model(test::rough_sea(), 17);
    CY_REQUIRE(model.has_value());
    OceanSurface surface(test::allocator());
    OceanSurfaceParams params;
    params.near_cell_metres = 4.0F;
    params.ring_quads = 4;
    params.rings = 1;
    CY_REQUIRE(surface.configure(params).has_value());
    CY_REQUIRE(surface.build(*model, cy::world::WorldVec3d{64.0, 0.0, 64.0}, 2.5).has_value());

    // The centre vertex of a 4x4 ring is index 12 of a 5x5 grid: (2, 2), which is exactly the
    // origin. Its height must be the model's rendering answer there — the patch is a sampling of
    // `evaluate_displacement`, not a second surface.
    const cy::Vec3 centre = surface.positions()[12];
    const cy::water::Displacement expected = evaluate_displacement(
        *model, BandSelection::All, surface.origin().x, surface.origin().z, 2.5);
    CY_CHECK_NEAR(centre.y, static_cast<cy::f32>(expected.height - surface.origin().y), 1e-4F);
    CY_CHECK_NEAR(centre.x, static_cast<cy::f32>(expected.offset.x), 1e-4F);

    // And it carries the breaking indicator the foam generator reads.
    CY_CHECK_EQ(surface.breaking().size(), surface.positions().size());
    CY_CHECK_EQ(surface.normals().size(), surface.positions().size());
    CY_CHECK_GT(surface.triangle_count(), 0u);
}

CY_TEST_CASE(
    "every patch vertex is bit-identical to the model evaluated directly, across rebuilds") {
    // THE PATCH RESOLVES ITS TRAINS ONCE PER BUILD (M11.c: it was most of the world demo's ocean
    // cost to resolve them per vertex). This is what that must not change: every vertex, normal and
    // breaking value of a multi-ring patch equals `evaluate_displacement()` at the same place
    // EXACTLY, and a second build over a DIFFERENT model answers the second model — a train table
    // kept from the first build would pass the first half and fail here.
    OceanSurface surface(test::allocator());
    OceanSurfaceParams params;
    params.near_cell_metres = 3.0F;
    params.ring_quads = 4;
    params.rings = 3;
    CY_REQUIRE(surface.configure(params).has_value());
    const cy::world::WorldVec3d camera{-311.0, 0.0, 1207.5};

    OceanParams calm = test::rough_sea();
    calm.wind_speed_mps = 4.0F;
    calm.trains_per_cascade = 3;
    const auto first = cy::water::build_ocean_model(test::rough_sea(), 17);
    const auto second = cy::water::build_ocean_model(calm, 18);
    CY_REQUIRE(first.has_value());
    CY_REQUIRE(second.has_value());

    const cy::u32 side = params.ring_quads + 1U;
    for (const cy::water::DisplacementModel* model : {&*first, &*second}) {
        const cy::f64 time = 7.25;
        CY_REQUIRE(surface.build(*model, camera, time).has_value());
        CY_REQUIRE_EQ(surface.positions().size(),
                      static_cast<cy::usize>(side * side * params.rings));
        cy::u32 disagreeing = 0;
        cy::usize index = 0;
        for (cy::u32 ring = 0; ring < params.rings; ++ring) {
            const cy::f32 cell = params.near_cell_metres * static_cast<cy::f32>(1U << ring);
            const cy::f32 half = cell * static_cast<cy::f32>(params.ring_quads) * 0.5F;
            for (cy::u32 z = 0; z < side; ++z) {
                for (cy::u32 x = 0; x < side; ++x, ++index) {
                    const cy::f32 local_x = (static_cast<cy::f32>(x) * cell) - half;
                    const cy::f32 local_z = (static_cast<cy::f32>(z) * cell) - half;
                    const cy::water::Displacement expected = evaluate_displacement(
                        *model, BandSelection::All,
                        surface.origin().x + static_cast<cy::f64>(local_x),
                        surface.origin().z + static_cast<cy::f64>(local_z), time);
                    const cy::Vec3 position = surface.positions()[index];
                    const cy::Vec3 normal = surface.normals()[index];
                    const bool same =
                        position.x == local_x + expected.offset.x &&
                        position.y == static_cast<cy::f32>(expected.height - surface.origin().y) &&
                        position.z == local_z + expected.offset.z &&
                        normal.x == expected.normal.x && normal.y == expected.normal.y &&
                        normal.z == expected.normal.z &&
                        surface.breaking()[index] == expected.breaking;
                    disagreeing += same ? 0U : 1U;
                }
            }
        }
        CY_CHECK_EQ(disagreeing, 0u);
    }
}

CY_TEST_CASE("a cell size inexact in binary shares no vertex between rings and is still exact") {
    // The rings share a vertex only where the two f32 lattice coordinates are bit-equal. With a
    // 0.3 m cell they are not everywhere, and a copy made on "the same point in exact arithmetic"
    // would be a different evaluation's answer. Every vertex must still be the model's own.
    const auto model = cy::water::build_ocean_model(test::rough_sea(), 5);
    CY_REQUIRE(model.has_value());
    OceanSurface surface(test::allocator());
    OceanSurfaceParams params;
    params.near_cell_metres = 0.3F;
    params.ring_quads = 8;
    params.rings = 3;
    CY_REQUIRE(surface.configure(params).has_value());
    CY_REQUIRE(surface.build(*model, cy::world::WorldVec3d{12.1, 0.0, -3.7}, 4.0).has_value());
    const cy::u32 side = params.ring_quads + 1U;
    cy::u32 disagreeing = 0;
    cy::usize index = 0;
    for (cy::u32 ring = 0; ring < params.rings; ++ring) {
        const cy::f32 cell = params.near_cell_metres * static_cast<cy::f32>(1U << ring);
        const cy::f32 half = cell * static_cast<cy::f32>(params.ring_quads) * 0.5F;
        for (cy::u32 z = 0; z < side; ++z) {
            for (cy::u32 x = 0; x < side; ++x, ++index) {
                const cy::f32 local_x = (static_cast<cy::f32>(x) * cell) - half;
                const cy::f32 local_z = (static_cast<cy::f32>(z) * cell) - half;
                const cy::water::Displacement expected = evaluate_displacement(
                    *model, BandSelection::All, surface.origin().x + static_cast<cy::f64>(local_x),
                    surface.origin().z + static_cast<cy::f64>(local_z), 4.0);
                const cy::Vec3 position = surface.positions()[index];
                disagreeing +=
                    (position.x == local_x + expected.offset.x &&
                     position.y == static_cast<cy::f32>(expected.height - surface.origin().y) &&
                     position.z == local_z + expected.offset.z &&
                     surface.breaking()[index] == expected.breaking)
                        ? 0U
                        : 1U;
            }
        }
    }
    CY_CHECK_EQ(disagreeing, 0u);
}

CY_TEST_CASE("a patch shape that cannot be built is refused") {
    OceanSurface surface(test::allocator());
    OceanSurfaceParams odd;
    odd.ring_quads = 7;
    CY_CHECK_FALSE(surface.configure(odd).has_value());

    OceanSurfaceParams ringless;
    ringless.rings = 0;
    CY_CHECK_FALSE(surface.configure(ringless).has_value());

    // And an unconfigured patch refuses to build rather than producing an empty one.
    const auto model = cy::water::build_ocean_model(test::rough_sea(), 5);
    CY_REQUIRE(model.has_value());
    OceanSurface fresh(test::allocator());
    CY_CHECK_FALSE(fresh.build(*model, cy::world::WorldVec3d{}, 0.0).has_value());
}

CY_TEST_CASE("authored ocean is optional and validated before gameplay consumes it") {
    using cy::scene::serialization::read_world;
    using cy::scene::serialization::World;
    const std::string prefix = R"(cyworld 1
type 1 runtime "Ocean"
  field 1 bool "enabled" ""
  field 2 float "sea_level_metres" ""
  field 3 float "wind_speed_mps" ""
  field 4 float "visual_ripples" ""
  field 5 float "clarity" ""
  field 6 float "scattering_scale" ""
)";
    const std::string actor = R"(node 0 - "test" "Ocean"
  component 1
    field 1 true
    field 2 2.5
    field 3 14
    field 4 0.8
    field 5 0.5
    field 6 2
)";
    auto& alloc = cy::system_allocator(cy::MemoryDomain::World);
    World empty(alloc);
    CY_REQUIRE(read_world(prefix, "ocean.cyworld", empty).has_value());
    const auto missing = cy::water::read_ocean_authoring(empty);
    CY_REQUIRE(missing.has_value());
    CY_CHECK(!missing->has_value());
    World authored(alloc);
    CY_REQUIRE(read_world(prefix + actor, "ocean.cyworld", authored).has_value());
    const auto read = cy::water::read_ocean_authoring(authored);
    CY_REQUIRE(read.has_value());
    const auto& ocean = *read;
    if (!ocean) {
        CY_CHECK(ocean.has_value());
        return;
    }
    CY_CHECK_NEAR(ocean->params.sea_level, 2.5, 1e-6);
    CY_CHECK_NEAR(ocean->params.wind_speed_mps, 14.0F, 1e-6F);
    CY_CHECK_NEAR(ocean->visual_ripples, 0.8F, 1e-6F);
    const auto clear = cy::water::clear_sea_optics();
    const auto material = ocean->material.optics();
    CY_CHECK_NEAR(material.absorption.x, clear.absorption.x * 2.0F, 1e-6F);
    CY_CHECK_NEAR(material.scattering.y, clear.scattering.y * 4.0F, 1e-6F);
    CY_CHECK_NEAR(ocean->material.caustic_strength, 1.0F, 1e-6F);
    const auto default_optics = cy::water::OceanMaterial{}.optics();
    CY_CHECK_NEAR(default_optics.absorption.x, clear.absorption.x, 1e-6F);
    CY_CHECK_NEAR(default_optics.scattering.y, clear.scattering.y, 1e-6F);
    CY_CHECK(cy::water::build_ocean_model(ocean->params, 42).has_value());
    World duplicate(alloc);
    CY_REQUIRE(read_world(prefix + actor + "node 1 - \"test\" \"Ocean\"\n  component 1\n",
                          "ocean.cyworld", duplicate)
                   .has_value());
    CY_CHECK(!cy::water::read_ocean_authoring(duplicate).has_value());
    World invalid(alloc);
    std::string invalid_actor = actor;
    invalid_actor.replace(invalid_actor.find("field 5 0.5"), 11, "field 5 0");
    CY_REQUIRE(read_world(prefix + invalid_actor, "ocean.cyworld", invalid).has_value());
    CY_CHECK(!cy::water::read_ocean_authoring(invalid).has_value());
}

CY_TEST_CASE("an authored swell reaches the model, and an out-of-range one is refused") {
    using cy::scene::serialization::read_world;
    using cy::scene::serialization::World;
    const std::string prefix = R"(cyworld 1
type 1 runtime "Ocean"
  field 1 bool "enabled" ""
  field 2 float "swell_height_metres" ""
  field 3 float "swell_period_seconds" ""
  field 4 float "swell_direction_degrees" ""
node 0 - "test" "Ocean"
  component 1
    field 1 true
)";
    auto& alloc = cy::system_allocator(cy::MemoryDomain::World);
    World plain(alloc);
    CY_REQUIRE(read_world(prefix, "ocean.cyworld", plain).has_value());
    const auto calm = cy::water::read_ocean_authoring(plain);
    CY_REQUIRE(calm.has_value());
    const auto& older = *calm;
    if (!older) {
        CY_CHECK(older.has_value());
        return;
    }
    // An older actor without the swell fields keeps the wind sea alone.
    CY_CHECK_EQ(older->params.swell_height_metres, 0.0F);

    World swell(alloc);
    CY_REQUIRE(read_world(prefix + "    field 2 1.2\n    field 3 13\n    field 4 205\n",
                          "ocean.cyworld", swell)
                   .has_value());
    const auto read = cy::water::read_ocean_authoring(swell);
    CY_REQUIRE(read.has_value());
    const auto& authored = *read;
    if (!authored) {
        CY_CHECK(authored.has_value());
        return;
    }
    const auto& waves = authored->params;
    CY_CHECK_NEAR(waves.swell_height_metres, 1.2F, 1e-6F);
    CY_CHECK_NEAR(waves.swell_period_seconds, 13.0F, 1e-6F);
    CY_CHECK_NEAR(waves.swell_direction_degrees, 205.0F, 1e-6F);
    OceanReport report;
    const auto model = cy::water::build_ocean_model(waves, 42, report);
    CY_REQUIRE(model.has_value());
    CY_CHECK_GT(report.swell_wavelength_metres, 0.0F);

    World endless(alloc);
    CY_REQUIRE(read_world(prefix + "    field 3 45\n", "ocean.cyworld", endless).has_value());
    CY_CHECK(!cy::water::read_ocean_authoring(endless).has_value());
}

CY_TEST_CASE("visual cross swell is bounded, fades with mesh resolution and keeps the foam input") {
    const auto model = cy::water::build_ocean_model(test::rough_sea(), 42);
    CY_REQUIRE(model.has_value());
    OceanSurface plain(test::allocator());
    OceanSurface crossed(test::allocator());
    OceanSurfaceParams shape;
    shape.near_cell_metres = 1.5F;
    shape.ring_quads = 8;
    shape.rings = 4;
    shape.stitch_ring_edges = true;
    CY_REQUIRE(plain.configure(shape).has_value());
    shape.visual_cross_swell = 1.0F;
    shape.visual_cross_swell_heading_degrees = 20.0F;
    CY_REQUIRE(crossed.configure(shape).has_value());
    const cy::world::WorldVec3d camera{0.0, 0.0, 0.0};
    CY_REQUIRE(plain.build(*model, camera, 7.0).has_value());
    CY_REQUIRE(crossed.build(*model, camera, 7.0).has_value());
    CY_REQUIRE(plain.vertex_count() == crossed.vertex_count());
    CY_CHECK_EQ(plain.triangle_count(), crossed.triangle_count());
    const auto before = plain.positions();
    const auto after = crossed.positions();
    cy::f32 largest = 0.0F;
    for (cy::usize i = 0; i < before.size(); ++i) {
        CY_CHECK_EQ(before[i].x, after[i].x);
        CY_CHECK_EQ(before[i].z, after[i].z);
        CY_CHECK_EQ(plain.breaking()[i], crossed.breaking()[i]);
        largest = std::max(largest, std::abs(before[i].y - after[i].y));
    }
    CY_CHECK_GT(largest, 0.025F);
    CY_CHECK_LE(largest, 0.421F);
    CY_CHECK_EQ(before[before.size() - 1].y, after[after.size() - 1].y);
    CY_CHECK_EQ(plain.normals()[before.size() - 1].x, crossed.normals()[after.size() - 1].x);
    shape.visual_cross_swell = 1.01F;
    CY_CHECK(!crossed.configure(shape).has_value());
}

CY_TEST_CASE("detailed ocean ring vertices meet at the same displaced edge") {
    OceanSurface surface(test::allocator());
    OceanSurfaceParams shape;
    shape.ring_quads = 8;
    shape.rings = 3;
    shape.stitch_ring_edges = true;
    shape.visual_cross_swell = 0.65F;
    CY_REQUIRE(surface.configure(shape).has_value());
    const auto model = cy::water::build_ocean_model(test::rough_sea(), 42);
    CY_REQUIRE(model.has_value());
    CY_REQUIRE(surface.build(*model, {0.0, 0.0, 0.0}, 7.0).has_value());
    const auto mesh = surface.positions();
    const cy::usize side = 9;
    const cy::usize ring = side * side;
    // North edge of the fine ring, at x=1, lies on the first coarse segment of the hole.
    for (cy::usize layer = 0; layer < 2; ++layer) {
        const cy::usize a = ((layer + 1) * ring) + (2 * side) + 2;
        const auto expected = (mesh[a] + mesh[a + 1]) * 0.5F;
        const auto actual = mesh[(layer * ring) + 1];
        CY_CHECK_EQ(actual.x, expected.x);
        CY_CHECK_EQ(actual.y, expected.y);
        CY_CHECK_EQ(actual.z, expected.z);
    }
}

CY_TEST_CASE("the ocean horizon requires a finite extent beyond stitched grids") {
    OceanSurface surface(test::allocator());
    OceanSurfaceParams shape;
    shape.visual_horizon_metres = 2048.0F;
    CY_CHECK_FALSE(surface.configure(shape).has_value());
    shape.stitch_ring_edges = true;
    CY_REQUIRE(surface.configure(shape).has_value());
    shape.visual_horizon_metres = 128.0F;
    CY_CHECK_FALSE(surface.configure(shape).has_value());
    shape.visual_horizon_metres = std::numeric_limits<cy::f32>::infinity();
    CY_CHECK_FALSE(surface.configure(shape).has_value());
}

CY_TEST_CASE("only resolved waves contribute to the visible displacement and compression") {
    const cy::water::WaveTrain train{12.0F, 1.0F, 1.0F, 0.0F, 0.4F, 0.6F};
    const cy::Span<const cy::water::WaveTrain> trains(&train, 1);
    const auto sample = [&](cy::f32 cell, cy::f32 weight) {
        return cy::water::evaluate_filtered_trains(trains, 10.0, 0.0, 0.0, 0.0, cell, weight);
    };
    const auto full = cy::water::evaluate_trains(trains, 10.0, 0.0, 0.0, 0.0);
    CY_CHECK_EQ(sample(2.0F, 1.0F).height, full.height);
    const auto half = sample(3.0F, 1.0F);
    CY_CHECK_NEAR(half.offset.y, full.offset.y * 0.5F, 1e-6F);
    CY_CHECK_NEAR(half.offset.x, full.offset.x * 0.5F, 1e-6F);
    CY_CHECK_GT(half.breaking, 0.0F);
    CY_CHECK_LT(half.breaking, full.breaking);
    for (const auto& flat : {sample(4.0F, 1.0F), sample(1.5F, 0.0F)}) {
        CY_CHECK_EQ(flat.height, 10.0);
        CY_CHECK_EQ(flat.normal.y, 1.0F);
        CY_CHECK_EQ(flat.offset.x, 0.0F);
        CY_CHECK_EQ(flat.breaking, 0.0F);
    }
}
