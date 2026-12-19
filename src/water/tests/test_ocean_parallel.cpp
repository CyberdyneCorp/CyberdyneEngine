// SPDX-License-Identifier: MIT
// THE OCEAN PATCH BUILT ACROSS WORKERS. M11.c, `m11a:world-budget-on-a-device`.
//
// The world demo builds a 6 534-vertex patch every frame, and spreading its rows over the job
// system is what brought the ocean band inside the frame budget. The claim that makes that
// legitimate is that the parallel build is the serial build: every vertex is a pure function of the
// sea, its lattice position and the time, and each row writes only its own vertices. This case
// checks it bit for bit.
//
// INTEGRATION rather than unit because it starts a real `jobs::JobSystem` — worker threads and
// their scratch — which alone costs more CPU than a unit case's millisecond.

#include <cy/test/test.h>

#include <cy/core/jobs/job_system.h>
#include <cy/water/ocean.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

#include "fixtures.h"

namespace test = cy::water::test;
using cy::water::OceanSurface;
using cy::water::OceanSurfaceParams;

namespace {

/// Every output of two patches, compared bit for bit. Returns how many vertices differ.
[[nodiscard]] cy::u32 differing_vertices(const OceanSurface& a, const OceanSurface& b) noexcept {
    if (a.positions().size() != b.positions().size()) {
        return 0xFFFF'FFFFu;
    }
    cy::u32 differing = 0;
    for (cy::usize index = 0; index < a.positions().size(); ++index) {
        const cy::Vec3 pa = a.positions()[index];
        const cy::Vec3 pb = b.positions()[index];
        const cy::Vec3 na = a.normals()[index];
        const cy::Vec3 nb = b.normals()[index];
        const bool same = pa.x == pb.x && pa.y == pb.y && pa.z == pb.z && na.x == nb.x &&
                          na.y == nb.y && na.z == nb.z &&
                          a.breaking()[index] == b.breaking()[index];
        differing += same ? 0U : 1U;
    }
    return differing;
}

}  // namespace

CY_TEST_CASE("a patch built across workers is the serial patch, bit for bit") {
    // The world demo builds its 6 534-vertex patch every frame and spreads the rows over the job
    // system. Rows are independent, so the answer must not depend on the schedule: the same patch
    // built serially and in parallel, at two times, holds identical bits in every output.
    cy::jobs::JobSystem jobs;
    cy::jobs::JobSystemConfig config;
    config.worker_count = 4;
    config.task_slots_per_participant = 256;
    config.deque_capacity = 256;
    config.scratch_bytes_per_participant = cy::usize{64} * 1024;
    CY_REQUIRE(jobs.start(config).has_value());

    const auto model = cy::water::build_ocean_model(test::rough_sea(), 23);
    CY_REQUIRE(model.has_value());
    // Small enough for a unit case's CPU budget, large enough that four workers each take rows:
    // 27 rows at `kOceanRowsPerJob` a job is four partitions, the last one short.
    OceanSurfaceParams params;
    params.near_cell_metres = 3.0F;
    params.ring_quads = 8;
    params.rings = 3;
    OceanSurface serial(test::allocator());
    OceanSurface parallel(test::allocator());
    auto detailed = params;
    detailed.stitch_ring_edges = true;
    detailed.visual_horizon_metres = 48000.0F;
    detailed.visual_cross_swell = 0.65F;
    for (const auto& shape : {params, detailed}) {
        CY_REQUIRE(serial.configure(shape).has_value());
        CY_REQUIRE(parallel.configure(shape).has_value());
        const cy::world::WorldVec3d camera{905.0, 0.0, -77.25};
        for (const cy::f64 time : {0.0, 311.5}) {
            CY_REQUIRE(serial.build(*model, camera, time).has_value());
            CY_REQUIRE(parallel.build(*model, camera, time, &jobs).has_value());
            CY_CHECK_EQ(differing_vertices(serial, parallel), 0u);
        }
    }
    jobs.shutdown();
}

namespace {

OceanSurfaceParams detailed_surface() noexcept {
    OceanSurfaceParams shape;
    shape.near_cell_metres = 1.5F;
    shape.ring_quads = 32;
    shape.rings = 7;
    shape.stitch_ring_edges = true;
    shape.visual_cross_swell = 0.65F;
    shape.visual_horizon_metres = 48000.0F;
    return shape;
}

}  // namespace

CY_TEST_CASE("the horizon shares every outer grid segment and stays inside the stage budget") {
    const auto model = cy::water::build_ocean_model(test::rough_sea(), 42);
    CY_REQUIRE(model.has_value());
    OceanSurface surface(test::allocator());
    CY_REQUIRE(surface.configure(detailed_surface()).has_value());
    CY_REQUIRE(surface.build(*model, {0.0, 6.0, 0.0}, 9.0).has_value());
    constexpr cy::u32 grid = 7 * 33 * 33;
    constexpr cy::u32 rim = 4 * 32;
    CY_REQUIRE(surface.vertex_count() == grid + rim);
    CY_CHECK_LE(surface.vertex_count(), 8192u);
    const auto indices = surface.indices();
    const auto pos = surface.positions();
    CY_REQUIRE(indices.size() == 6 * (1024 + (6 * 768) + rim));
    CY_CHECK_LE(indices.size(), 8192u * 6);
    const auto first = indices.size() - (std::size_t{6} * rim);
    for (cy::u32 i = 0; i < rim; ++i) {
        const auto j = first + (std::size_t{6} * i);
        const auto a = indices[j];
        const auto b = indices[j + 1];
        const auto c = grid + i;
        const auto next = (i + 1) % rim;
        CY_REQUIRE(a < grid);
        CY_REQUIRE(b < grid);
        CY_CHECK_EQ(b, indices[first + (std::size_t{6} * next)]);
        CY_CHECK_EQ(indices[j + 2], c);
        CY_CHECK_EQ(indices[j + 3], c);
        CY_CHECK_EQ(indices[j + 4], b);
        CY_CHECK_EQ(indices[j + 5], grid + next);
        CY_CHECK_EQ(std::max(std::abs(pos[a].x), std::abs(pos[a].z)), 1536.0F);
        CY_CHECK_EQ(std::abs(pos[b].x - pos[a].x) + std::abs(pos[b].z - pos[a].z), 96.0F);
        CY_CHECK_EQ(pos[c].x, pos[a].x * 31.25F);
        CY_CHECK_EQ(pos[c].z, pos[a].z * 31.25F);
        for (const auto v : {a, c}) {
            CY_CHECK_EQ(pos[v].y, 0.0F);
            CY_CHECK_EQ(surface.normals()[v].y, 1.0F);
            CY_CHECK_EQ(surface.breaking()[v], 0.0F);
        }
    }
}

CY_TEST_CASE("crossing a 96 m snap in two axes preserves world positions, normals and breakers") {
    const auto model = cy::water::build_ocean_model(test::rough_sea(), 23);
    CY_REQUIRE(model.has_value());
    OceanSurface left(test::allocator());
    OceanSurface right(test::allocator());
    CY_REQUIRE(left.configure(detailed_surface()).has_value());
    CY_REQUIRE(right.configure(detailed_surface()).has_value());
    // Fixed wave time, a 0.2 mm move across a positive and a negative storage boundary.
    CY_REQUIRE(left.build(*model, {95.9999, 6.0, -96.0001}, 7.0).has_value());
    CY_REQUIRE(right.build(*model, {96.0001, 6.0, -95.9999}, 7.0).has_value());
    CY_CHECK_EQ(right.origin().x - left.origin().x, 96.0);
    CY_CHECK_EQ(right.origin().z - left.origin().z, 96.0);
    CY_REQUIRE(left.vertex_count() == right.vertex_count());
    cy::f32 largest = 0.0F;
    for (cy::usize i = 0; i < left.vertex_count(); ++i) {
        const auto delta =
            right.positions()[i] - left.positions()[i] + cy::Vec3{96.0F, 0.0F, 96.0F};
        const auto slope = right.normals()[i] - left.normals()[i];
        largest = std::max({largest, std::abs(delta.x), std::abs(delta.y), std::abs(delta.z),
                            std::abs(slope.x), std::abs(slope.y), std::abs(slope.z),
                            std::abs(right.breaking()[i] - left.breaking()[i])});
    }
    CY_CHECK_LT(largest, 0.001F);
}

CY_TEST_CASE("a point reports the cell of the ring that holds it, around the moving centre") {
    const auto model = cy::water::build_ocean_model(test::rough_sea(), 42);
    CY_REQUIRE(model.has_value());
    OceanSurface surface(test::allocator());
    CY_CHECK_EQ(surface.cell_metres_at(0.0F, 0.0F), 0.0F);
    CY_REQUIRE(surface.configure(detailed_surface()).has_value());
    // A camera 40 m from its 96 m snap: the rings follow the camera, not the origin, so a point
    // under the camera is in the finest ring although it is 40 m from the origin.
    CY_REQUIRE(surface.build(*model, {40.0, 6.0, -40.0}, 9.0).has_value());
    const cy::world::WorldVec3d& origin = surface.origin();
    const auto local = [&origin](double x, double z) {
        return std::array<float, 2>{static_cast<float>(x - origin.x),
                                    static_cast<float>(z - origin.z)};
    };
    const auto under = local(40.0, -40.0);
    CY_CHECK_EQ(surface.cell_metres_at(under[0], under[1]), 1.5F);
    const auto second = local(40.0 + 30.0, -40.0);
    CY_CHECK_EQ(surface.cell_metres_at(second[0], second[1]), 3.0F);
    const auto beyond = local(40.0 + 9000.0, -40.0);
    CY_CHECK_EQ(surface.cell_metres_at(beyond[0], beyond[1]), 96.0F);
}
