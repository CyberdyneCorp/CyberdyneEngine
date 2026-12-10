// The sparse distance field: clipmaps that scroll, bricks that are not stored, sphere tracing and
// sky visibility. Task 9.1.

#include <cy/test/test.h>

#include <cy/core/jobs/job_system.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/rendering/gi/distance_field.h>

#include "support.h"

#include <cmath>
#include <cstdio>

namespace {

using cy::f32;
using cy::u32;
using cy::Vec3;
using cy::rendering::gi::ClipmapSettings;
using cy::rendering::gi::DistanceField;
using cy::rendering::gi::ScrollReport;
using cy::rendering::gi::SphereTraceHit;
using gi_support::BoxField;

/// Two levels at a quarter-metre finest voxel. Small enough for an integration budget and large
/// enough that a small object occupies a small fraction of the window — which is what makes
/// "only the newly exposed region was re-solved" a measurement rather than a rounding.
ClipmapSettings small_settings() noexcept {
    ClipmapSettings settings;
    settings.levels = 2;
    settings.resolution = 32;
    settings.base_extent_metres = 8.0F;
    return settings;
}

}  // namespace

CY_TEST_CASE("a box composites into the world field and the field agrees with the box") {
    const BoxField box(Vec3{1.0F, 1.0F, 1.0F});
    DistanceField field;
    CY_REQUIRE(field.configure(small_settings()).has_value());
    CY_REQUIRE(field.place(1, box.asset(), cy::Mat4::identity()).has_value());
    (void)field.scroll_to(Vec3{0.0F, 0.0F, 0.0F});

    // Inside is negative, on the face is about zero, and outside grows with distance.
    CY_CHECK_LT(field.distance(Vec3{0.0F, 0.0F, 0.0F}), 0.0F);
    CY_CHECK_LT(std::abs(field.distance(Vec3{1.0F, 0.0F, 0.0F})), 0.35F);
    CY_CHECK_GT(field.distance(Vec3{2.0F, 0.0F, 0.0F}), 0.5F);
    CY_CHECK_EQ(field.placement_count(), 1U);
}

CY_TEST_CASE("a 10 cm wall at a brick face is in the field from both sides") {
    // THE REGRESSION FOR A FIELD THAT LOST A WALL. A brick stored the near corner of each of its
    // four voxels, so a point in its last voxel had no sample beyond it and read the brick's last
    // sample flat across the voxel: a 10 cm wall centred on a brick face (z = 0 here, a brick
    // boundary at every level) read 0.20 m away from every point of the quarter-metre voxel in
    // front of it, and a sphere trace stepping in from that side stepped through it. The bricks
    // store both faces' corners now, and the field is continuous across them.
    const BoxField wall(Vec3{2.0F, 2.0F, 0.05F}, 0.5F, 43);
    DistanceField field;
    CY_REQUIRE(field.configure(small_settings()).has_value());
    CY_REQUIRE(field.place(1, wall.asset(), cy::Mat4::identity()).has_value());
    (void)field.scroll_to(Vec3{0.0F, 0.0F, 0.0F});
    const f32 voxel = field.voxel_size();

    // Walking toward the wall from either side, the field never reads further than the true
    // distance plus half a voxel — the trilinear error of a 25 cm lattice over a 10 cm slab.
    for (const f32 side : {-1.0F, 1.0F}) {
        for (u32 step = 0; step <= 10; ++step) {
            const f32 z = side * (0.05F + (0.3F * static_cast<f32>(step) / 10.0F));
            const f32 truth = std::abs(z) - 0.05F;
            CY_CHECK_LE(field.distance(Vec3{0.3F, 0.4F, z}), truth + (voxel * 0.5F));
        }
        // And a trace aimed at it from a voxel away hits it rather than stepping through.
        cy::Ray ray;
        ray.origin = Vec3{0.3F, 0.4F, side * 0.3F};
        ray.direction = Vec3{0.0F, 0.0F, -side};
        const SphereTraceHit hit = field.sphere_trace(ray, 2.0F);
        CY_CHECK(hit.hit);
        CY_CHECK_LT(hit.t, 0.3F);
    }
}

CY_TEST_CASE("empty space costs no storage") {
    // "The representation SHALL be sparse: regions containing no surface SHALL not consume
    // storage." The control is the same field with a box in it, which does.
    DistanceField empty;
    CY_REQUIRE(empty.configure(small_settings()).has_value());
    (void)empty.scroll_to(Vec3{0.0F, 0.0F, 0.0F});
    CY_CHECK_EQ(empty.diagnostics().allocated_bricks, 0U);
    CY_CHECK_EQ(empty.diagnostics().bytes, 0U);
    CY_CHECK_GT(empty.diagnostics().empty_bricks, 0U);

    const BoxField box(Vec3{1.0F, 1.0F, 1.0F});
    DistanceField occupied;
    CY_REQUIRE(occupied.configure(small_settings()).has_value());
    CY_REQUIRE(occupied.place(1, box.asset(), cy::Mat4::identity()).has_value());
    (void)occupied.scroll_to(Vec3{0.0F, 0.0F, 0.0F});
    CY_CHECK_GT(occupied.diagnostics().allocated_bricks, 0U);
    CY_CHECK_GT(occupied.diagnostics().bytes, 0U);
    // And the surface is a small part of the world, so most bricks are still empty.
    CY_CHECK_GT(occupied.diagnostics().empty_bricks, occupied.diagnostics().allocated_bricks);
}

CY_TEST_CASE("the camera translates and only the newly exposed region is re-solved") {
    const BoxField box(Vec3{1.0F, 1.0F, 1.0F});
    DistanceField field;
    CY_REQUIRE(field.configure(small_settings()).has_value());
    CY_REQUIRE(field.place(1, box.asset(), cy::Mat4::identity()).has_value());

    const ScrollReport first = field.scroll_to(Vec3{0.0F, 0.0F, 0.0F});
    CY_CHECK_GT(first.bricks_solved, 0U);
    CY_CHECK_EQ(first.bricks_reused, 0U);

    // The same place again: everything is reused and nothing is solved.
    const ScrollReport again = field.scroll_to(Vec3{0.0F, 0.0F, 0.0F});
    CY_CHECK_EQ(again.bricks_solved, 0U);
    CY_CHECK_EQ(again.bricks_reused, first.bricks_solved);

    // One brick along: the overwhelming majority of the window is reused.
    const ScrollReport moved = field.scroll_to(Vec3{2.0F, 0.0F, 0.0F});
    CY_CHECK_GT(moved.bricks_solved, 0U);
    CY_CHECK_GT(moved.bricks_reused, moved.bricks_solved * 3U);
    CY_CHECK_GT(moved.bricks_freed, 0U);
}

CY_TEST_CASE("a door that opens invalidates what it touched and nothing else") {
    // A tight margin on the door's own field: the margin is part of what a move invalidates, and a
    // metre of it around a half-metre door would make the invalidated region mostly margin.
    const BoxField door(Vec3{0.5F, 1.0F, 0.1F}, 0.3F, 9);
    DistanceField field;
    CY_REQUIRE(field.configure(small_settings()).has_value());
    CY_REQUIRE(field.place(7, door.asset(), cy::Mat4::from_translation(Vec3{0.0F, 0.0F, 0.0F}))
                   .has_value());
    (void)field.scroll_to(Vec3{0.0F, 0.0F, 0.0F});
    const u32 window = field.diagnostics().last_scroll.bricks_solved +
                       field.diagnostics().last_scroll.bricks_reused;

    // The door swings to one side. A transform, never a regeneration.
    CY_REQUIRE(field.move(7, cy::Mat4::from_translation(Vec3{3.0F, 0.0F, 0.0F})).has_value());
    const ScrollReport after = field.scroll_to(Vec3{0.0F, 0.0F, 0.0F});
    CY_CHECK_GT(after.bricks_solved, 0U);
    // Only the bricks it left and the bricks it entered: a small fraction of the window, not the
    // world. A global rebuild would report `window`.
    CY_CHECK_LT(after.bricks_solved, window / 3U);
    CY_CHECK_GT(after.bricks_reused, after.bricks_solved);

    // And the field followed it: the old place is open and the new place is solid.
    CY_CHECK_GT(field.distance(Vec3{0.0F, 0.0F, 0.0F}), 0.3F);
    CY_CHECK_LT(field.distance(Vec3{3.0F, 0.0F, 0.0F}), 0.2F);
}

CY_TEST_CASE("sphere tracing hits a surface and reports where it grazed one") {
    const BoxField box(Vec3{1.0F, 1.0F, 1.0F});
    DistanceField field;
    CY_REQUIRE(field.configure(small_settings()).has_value());
    CY_REQUIRE(field.place(1, box.asset(), cy::Mat4::identity()).has_value());
    (void)field.scroll_to(Vec3{0.0F, 0.0F, 0.0F});

    cy::Ray straight;
    straight.origin = Vec3{0.0F, 0.0F, 6.0F};
    straight.direction = Vec3{0.0F, 0.0F, -1.0F};
    const SphereTraceHit hit = field.sphere_trace(straight, 12.0F);
    CY_REQUIRE(hit.hit);
    CY_CHECK_NEAR(hit.t, 5.0F, 0.4F);
    CY_CHECK_GT(hit.normal.z, 0.7F);

    // A ray that misses cleanly, well away from the box, reports a high cone ratio; one that passes
    // close reports a low one, which is what the software tier's confidence is built on.
    cy::Ray grazing;
    grazing.origin = Vec3{1.15F, 0.0F, 6.0F};
    grazing.direction = Vec3{0.0F, 0.0F, -1.0F};
    const SphereTraceHit close = field.sphere_trace(grazing, 12.0F);
    CY_CHECK_FALSE(close.hit);

    cy::Ray clear;
    clear.origin = Vec3{6.0F, 0.0F, 6.0F};
    clear.direction = Vec3{0.0F, 0.0F, -1.0F};
    const SphereTraceHit far = field.sphere_trace(clear, 12.0F);
    CY_CHECK_FALSE(far.hit);
    // The clean miss never came near anything; the grazing one passed within a voxel or two of the
    // box. That difference is what the software tier's confidence is built on.
    CY_CHECK_GT(far.closest_approach_metres, close.closest_approach_metres);
    CY_CHECK_LT(close.closest_approach_metres, 0.5F);
}

CY_TEST_CASE("tracing the field toward the sky reports occlusion indoors") {
    // "WHEN a surface is indoors THEN tracing the field toward the sky SHALL report occlusion, and
    // the surface SHALL not receive full outdoor irradiance."
    const BoxField ceiling(Vec3{3.0F, 0.2F, 3.0F});
    DistanceField field;
    CY_REQUIRE(field.configure(small_settings()).has_value());
    CY_REQUIRE(field.place(1, ceiling.asset(), cy::Mat4::from_translation(Vec3{0.0F, 2.0F, 0.0F}))
                   .has_value());
    (void)field.scroll_to(Vec3{0.0F, 0.0F, 0.0F});

    const f32 indoors = field.sky_visibility(Vec3{0.0F, 0.0F, 0.0F}, Vec3{0.0F, 1.0F, 0.0F}, 16);
    const f32 outdoors = field.sky_visibility(Vec3{7.0F, 0.0F, 7.0F}, Vec3{0.0F, 1.0F, 0.0F}, 16);
    CY_CHECK_LT(indoors, 0.4F);
    CY_CHECK_GT(outdoors, 0.9F);
    CY_CHECK_GE(indoors, 0.0F);
}

CY_TEST_CASE("a misconfigured clipmap is refused rather than silently corrected") {
    DistanceField field;
    ClipmapSettings settings = small_settings();
    settings.levels = 0;
    CY_CHECK_FALSE(field.configure(settings).has_value());
    settings = small_settings();
    settings.resolution = 6;  // not a multiple of the brick edge
    CY_CHECK_FALSE(field.configure(settings).has_value());
    settings = small_settings();
    settings.base_extent_metres = 0.0F;
    CY_CHECK_FALSE(field.configure(settings).has_value());
}

namespace {

/// A courtyard as the third-person game's GI sees one: a ground slab and forty boxes of a unit
/// cube's field, scaled and scattered over thirty metres, in two levels of 64 voxels from 20 m.
struct Courtyard {
    BoxField cube{Vec3{0.5F, 0.5F, 0.5F}, 0.25F, 16};
    ClipmapSettings settings;

    Courtyard() noexcept {
        settings.levels = 2;
        settings.resolution = 64;
        settings.base_extent_metres = 20.0F;
    }

    void place(DistanceField& field) const {
        CY_REQUIRE(field.configure(settings).has_value());
        const cy::Mat4 ground = cy::Mat4::from_translation(Vec3{0.0F, -0.25F, 0.0F}) *
                                cy::Mat4::from_scale(Vec3{30.0F, 0.5F, 32.0F});
        CY_REQUIRE(field.place(1, cube.asset(), ground).has_value());
        for (u32 index = 0; index < 40U; ++index) {
            const u32 column = index % 8U;
            const u32 row = index / 8U;
            const f32 x = (static_cast<f32>(column) * 3.7F) - 13.0F;
            const f32 z = (static_cast<f32>(row) * 5.9F) - 12.0F;
            const Vec3 size{0.6F + (0.3F * static_cast<f32>(index % 3U)),
                            0.8F + (0.5F * static_cast<f32>(index % 4U)),
                            0.7F + (0.2F * static_cast<f32>(index % 5U))};
            const cy::Mat4 placed =
                cy::Mat4::from_translation(Vec3{x, size.y * 0.5F, z}) * cy::Mat4::from_scale(size);
            CY_REQUIRE(field.place(index + 2U, cube.asset(), placed).has_value());
        }
    }
};

}  // namespace

CY_TEST_CASE("a scroll solves the exposed slab from the placements near each brick") {
    // THE REGRESSION FOR THE THIRD-PERSON GAME'S 25-35 MS FRAMES. The hero crossing a brick made
    // the field solve the slab of the window it uncovered, and each brick of it sampled forty of
    // the forty-one placements: the cull of the far ones compared each bound against a `largest`
    // that was folded with max and so never came down from the empty brick's 1e6. A brick now
    // samples the placements whose grid it reaches and, nearest first, the far ones that can still
    // lower a sample — the same values (`render_gi_pipeline`'s culled-against-exhaustive case) from
    // one or two placements a brick.
    const Courtyard courtyard;
    DistanceField field;
    courtyard.place(field);
    (void)field.scroll_to(Vec3{0.1F, 0.5F, 0.1F});
    // One level-0 brick (1.25 m) along x, inside the same level-1 brick (2.5 m): one slab.
    const ScrollReport crossed = field.scroll_to(Vec3{1.4F, 0.5F, 0.1F});
    CY_REQUIRE_EQ(crossed.bricks_solved, 16U * 16U);
    std::printf("slab: %u bricks solved from %u placement samplings\n", crossed.bricks_solved,
                crossed.placements_sampled);
    CY_CHECK_LE(crossed.placements_sampled, crossed.bricks_solved * 3U);
}

CY_TEST_CASE("a scroll solved on a job system is the scroll solved on the calling thread") {
    // The bricks a scroll exposes are solved on the job system's workers when the field has one
    // (`set_job_system`): each from the placements alone, and stored in the window's order. So the
    // two fields must agree on every report, every brick the change journal lists — its slot
    // included — and every distance.
    cy::jobs::JobSystem jobs;
    cy::jobs::JobSystemConfig config;
    config.worker_count = 4;
    CY_REQUIRE(jobs.start(config).has_value());
    const Courtyard courtyard;
    DistanceField serial;
    DistanceField parallel;
    courtyard.place(serial);
    courtyard.place(parallel);
    parallel.set_job_system(&jobs);
    const Vec3 route[] = {Vec3{0.1F, 0.5F, 0.1F}, Vec3{1.4F, 0.5F, 0.1F}, Vec3{3.9F, 0.5F, 2.7F},
                          Vec3{-6.2F, 1.5F, 4.4F}, Vec3{-6.2F, 1.5F, 4.4F}};
    u32 differ = 0;
    for (const Vec3 camera : route) {
        const ScrollReport a = serial.scroll_to(camera);
        const ScrollReport b = parallel.scroll_to(camera);
        CY_CHECK_EQ(a.bricks_solved, b.bricks_solved);
        CY_CHECK_EQ(a.bricks_reused, b.bricks_reused);
        CY_CHECK_EQ(a.bricks_freed, b.bricks_freed);
        CY_CHECK_EQ(a.bricks_empty, b.bricks_empty);
        CY_CHECK_EQ(a.placements_sampled, b.placements_sampled);
        const auto journal_a = serial.last_changes();
        const auto journal_b = parallel.last_changes();
        CY_REQUIRE_EQ(journal_a.size(), journal_b.size());
        for (cy::usize index = 0; index < journal_a.size(); ++index) {
            const cy::rendering::gi::FieldBrickChange& x = journal_a[index];
            const cy::rendering::gi::FieldBrickChange& y = journal_b[index];
            differ += (x.level != y.level || x.slot != y.slot || x.brick[0] != y.brick[0] ||
                       x.brick[1] != y.brick[1] || x.brick[2] != y.brick[2])
                          ? 1U
                          : 0U;
        }
        for (u32 ix = 0; ix < 40U; ++ix) {
            for (u32 iz = 0; iz < 40U; ++iz) {
                const Vec3 point = camera + Vec3{-9.7F + (0.49F * static_cast<f32>(ix)), 0.3F,
                                                 -9.7F + (0.49F * static_cast<f32>(iz))};
                differ += serial.distance(point) != parallel.distance(point) ? 1U : 0U;
            }
        }
    }
    CY_CHECK_EQ(differ, 0U);
    jobs.shutdown();
}
