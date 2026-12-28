// SPDX-License-Identifier: MIT
// The runtime host's navigation seam over a `.cyworld` map, through the composite binding the
// runtime installs. Issue #28, tasks 3.1, 3.2 and 3.4 to 3.6, and acceptance criteria 1 and 5 of
// `implement-issue-28-navigation-authoring`.
//
// `tests/data/nav_test_map.cyworld` is a 16 m square of ground (four 8 m tiles), a crate, one
// navigation world with an including surface, a mud area, a pillar obstacle and a link. The suite
// drives it the way the runtime does: the editor's requests go to one CompositeEditorService
// (MaterialService and NavigationService), the document changes the editor syncs are replayed by
// re-reading the world text, and `drain_service_events` runs the runtime's own requests. No
// device is needed: the frame's view is recorded directly.

#include <cy/core/assets/cooked.h>
#include <cy/core/assets/file.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/editor/composite_service.h>
#include <cy/editor/material_service.h>
#include <cy/editor/navigation_service.h>
#include <cy/import/gltf.h>
#include <cy/navigation/bake.h>
#include <cy/navigation/debug.h>
#include <cy/navigation/recast.h>
#include <cy/navigation/tile_identity.h>
#include <cy/scene/serialization/authoring_schema.h>
#include <cy/scene/serialization/worldfile.h>
#include <cy/servers/render/picking.h>
#include <cy/test/test.h>
#include <cy_reflect_generated_scene.h>

#include <unistd.h>

#include <algorithm>
#include <array>
#include <cinttypes>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "authored_components.h"
#include "nav_runtime.h"
#include "nav_sources.h"
#include "nav_test_support.h"
#include "navigation_seam.h"

using namespace cy;
using namespace cy::editor;
using namespace cy::editor::testing;
using namespace cy::sample::editor_window;
using cy::sample::editor_window::testing::overhead_view;
namespace nav = cy::navigation;
namespace ser = cy::scene::serialization;

namespace {

/// These cases bake as the tools do.
[[maybe_unused]] const bool kBakesWithRecast = (cy::navigation::use_recast(), true);

constexpr u32 kMapWorld = 1;
constexpr const char* kMapPath = "nav_test_map.cyworld";

[[nodiscard]] std::string read_text(const std::string& path) {
    Array<u8> bytes(allocator());
    CY_REQUIRE(assets::fs::read_whole(path.c_str(), bytes).has_value());
    return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

/// `text` with the one line `from` replaced by `to`.
[[nodiscard]] std::string edited(std::string text, const std::string& from, const std::string& to) {
    const usize at = text.find(from);
    CY_REQUIRE_NE(at, std::string::npos);
    if (at != std::string::npos) {
        text.replace(at, from.size(), to);
    }
    return text;
}

/// The recorded bake identity and fingerprint, spelled as the document's int fields.
[[nodiscard]] std::string recorded(std::string text, u64 identity, u64 fingerprint) {
    const auto spelled = [](u64 value) {
        i64 bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        return std::to_string(bits);
    };
    text = edited(std::move(text), "    field 20 0\n", "    field 20 " + spelled(identity) + "\n");
    return edited(std::move(text), "    field 21 0\n",
                  "    field 21 " + spelled(fingerprint) + "\n");
}

struct BakeTile {
    nav::TileCoord coord;
    u32 polys = 0;
    u64 digest = 0;
};

struct Baked {
    u64 fingerprint = 0;
    u64 identity = 0;
    std::string sidecar;
    u32 tiles_built = 0;
    std::vector<BakeTile> tiles;
    bool decoded = false;
};

[[nodiscard]] Baked read_baked(const Event& event) {
    Decoder decoder(event.payload);
    Baked out;
    CY_CHECK_EQ(decoder.u32_(), kMapWorld);
    out.fingerprint = decoder.u64_();
    out.identity = decoder.u64_();
    out.sidecar = decoder.text();
    for (u32 counter = 0; counter < 6; ++counter) {
        (void)decoder.u32_();
    }
    (void)decoder.u64_();
    (void)decoder.u8_();
    out.tiles_built = decoder.u32_();
    (void)decoder.u32_();
    (void)decoder.u32_();
    const u32 count = decoder.u32_();
    for (u32 index = 0; index < count && !decoder.overrun; ++index) {
        BakeTile tile;
        tile.coord.x = decoder.i32_();
        tile.coord.z = decoder.i32_();
        tile.coord.layer = decoder.i32_();
        tile.polys = decoder.u32_();
        (void)decoder.u8_();
        tile.digest = decoder.u64_();
        out.tiles.push_back(tile);
    }
    out.decoded = decoder.done();
    return out;
}

using Digests = std::map<std::pair<i32, i32>, u64>;

[[nodiscard]] Digests digests_of(const nav::NavMesh* mesh) {
    Digests out;
    if (mesh == nullptr) {
        return out;
    }
    for (u32 slot = 0; slot < mesh->tile_capacity(); ++slot) {
        const nav::TileCoord coord = mesh->tile_coord(slot);
        if (mesh->tile_slot(coord) == slot) {
            out[{coord.x, coord.z}] = nav::mesh_tile_digest(*mesh, slot);
        }
    }
    return out;
}

/// The runtime's navigation half over the test map: world, seam, composite binding and driver.
struct Runtime {
    reflect::TypeRegistry registry;
    ser::AuthoringSchema schema{allocator()};
    ser::World world{allocator()};
    std::string text = read_text(std::string(CY_NAV_TEST_DATA) + "/" + kMapPath);
    std::string sidecars;
    AuthoredNavigationSource source{allocator(), CY_NAV_TEST_DATA};
    MaterialService material{allocator()};
    NavigationService navigation{allocator(), &source};
    CompositeEditorService composite{allocator()};
    CyServiceSession session = nullptr;
    std::unique_ptr<NavigationDriver> driver;
    u64 next_id = 1;

    Runtime() {
        static u32 counter = 0;
        sidecars =
            (std::filesystem::temp_directory_path() /
             ("cy-nav-runtime-" + std::to_string(::getpid()) + "-" + std::to_string(counter++)))
                .string();
        source.set_sidecar_root(sidecars);
        CY_REQUIRE(reflect::register_scene_types(registry).has_value());
        CY_REQUIRE(ser::build_authoring_schema(registry, schema).has_value());
        reload(text);
        source.bind(&world);
        for (const std::string_view prefix : kMaterialServicePrefixes) {
            CY_REQUIRE(composite.route(prefix, material).has_value());
        }
        CY_REQUIRE(composite.route("navigation.", navigation).has_value());
        CY_REQUIRE_EQ(composite.open(&session), CY_RESULT_OK);
        source.bind_terrain(composite.child_session(session, material));
        driver = std::make_unique<NavigationDriver>(composite, session);
    }
    ~Runtime() {
        driver.reset();
        composite.close(session);
        std::error_code ignored;
        std::filesystem::remove_all(sidecars, ignored);
    }
    Runtime(const Runtime&) = delete;
    Runtime& operator=(const Runtime&) = delete;
    Runtime(Runtime&&) = delete;
    Runtime& operator=(Runtime&&) = delete;

    /// Replaces the world with `next`, as `WorldView::sync` does for an editor snapshot.
    void reload(const std::string& next) {
        ser::World replacement(allocator());
        CY_REQUIRE(ser::read_world(next, kMapPath, replacement).has_value());
        CY_REQUIRE(ser::resolve_against(replacement, schema).has_value());
        world = std::move(replacement);
    }

    /// Syncs `next` and lets the runtime's own requests finish.
    void sync(const std::string& next) {
        reload(next);
        CY_REQUIRE(driver->document_changed(source).has_value());
        settle();
    }

    void settle() {
        for (u32 frame = 0; frame < 4096 && !driver->idle(); ++frame) {
            (void)drain_service_events(composite, session, *driver, 64, nullptr, nullptr);
        }
        CY_CHECK(driver->idle());
    }

    [[nodiscard]] nav::NavBakeSettings settings() const {
        Array<NavWorldRecord> records(allocator());
        CY_REQUIRE(read_navigation_worlds(world, records).has_value());
        CY_REQUIRE_EQ(records.size(), usize{1});
        return records.empty() ? nav::NavBakeSettings{} : records[0].settings;
    }

    [[nodiscard]] Event request(const char* operation, const Payload& payload) {
        CY_REQUIRE(driver->idle());
        return call(composite, session, next_id++, operation, payload);
    }

    [[nodiscard]] Baked bake() {
        Payload payload;
        payload.u32_(kMapWorld).settings(settings());
        const Event done = request("navigation.bake", payload);
        CY_REQUIRE(done.is(CY_SERVICE_EVENT_COMPLETED));
        return read_baked(done);
    }

    /// `navigation.status` against a saved bake: whether it is stale.
    [[nodiscard]] bool stale(const Baked& saved) {
        Payload payload;
        payload.u32_(kMapWorld).settings(settings()).u64_(saved.identity).u64_(saved.fingerprint);
        const Event done = request("navigation.status", payload);
        CY_REQUIRE(done.is(CY_SERVICE_EVENT_COMPLETED));
        Decoder decoder(done.payload);
        (void)decoder.u32_();
        CY_CHECK_EQ(decoder.u8_(), 1U);  // baked
        return decoder.u8_() != 0;
    }

    [[nodiscard]] const nav::NavMesh* mesh() const {
        return NavigationService::mesh(composite.child_session(session, navigation), kMapWorld);
    }
};

}  // namespace

CY_TEST_CASE("editor runtime: baking the test map equals build_tile tile by tile") {
    Runtime runtime;
    Array<u32> worlds(allocator());
    CY_REQUIRE(runtime.source.worlds(worlds).has_value());
    CY_REQUIRE_EQ(worlds.size(), usize{1});
    if (worlds.size() != 1) {
        return;
    }
    CY_CHECK_EQ(worlds[0], kMapWorld);

    // The material half of the composite binding still answers.
    const Event catalogue = runtime.request("material.catalogue.get", Payload{});
    CY_CHECK(catalogue.is(CY_SERVICE_EVENT_COMPLETED));

    const Baked baked = runtime.bake();
    CY_REQUIRE(baked.decoded);
    CY_CHECK_EQ(baked.tiles_built, 4U);
    CY_CHECK_EQ(runtime.source.mesh_failures(), 0U);

    // The same sources through the engine directly: the seam's triangles, the map's settings, the
    // bake's own tile bounds.
    const nav::NavBakeSettings settings = runtime.settings();
    NavSourceBuffers sources(allocator());
    CY_REQUIRE(runtime.source.gather(kMapWorld, sources).has_value());
    // 17 x 17 ground vertices plus a box, from both MeshRenderer nodes.
    CY_CHECK_GT(sources.vertices.size(), usize{289});
    // In world space: the ground spans 0..16 in x and z, and the crate's top is at 1 m.
    Aabb extent;
    for (const Vec3 vertex : sources.vertices) {
        extent = merge(extent, Aabb::from_point(vertex));
    }
    CY_CHECK_NEAR(extent.min.x, 0.0F, 1e-4F);
    CY_CHECK_NEAR(extent.max.x, 16.0F, 1e-4F);
    CY_CHECK_NEAR(extent.max.z, 16.0F, 1e-4F);
    CY_CHECK_NEAR(extent.max.y, 1.0F, 1e-4F);
    const nav::NavBakeSource source = sources.source();
    Array<nav::AreaType> areas(allocator());
    CY_REQUIRE(nav::assign_triangle_areas(source, areas).has_value());
    nav::NavSourceGeometry geometry = source.geometry;
    geometry.area = areas.span();
    Array<nav::TileCoord> coords(allocator());
    CY_REQUIRE(
        nav::tiles_overlapping(settings.tile_size, nav::surface_region(source.surfaces), coords)
            .has_value());
    CY_REQUIRE_EQ(coords.size(), baked.tiles.size());
    const nav::NavMesh* mesh = runtime.mesh();
    CY_REQUIRE(mesh != nullptr);
    std::vector<u64> expected;
    for (usize index = 0; index < coords.size() && index < baked.tiles.size(); ++index) {
        nav::NavBuildReport report;
        auto direct =
            nav::build_tile(allocator(), nav::build_params(settings), geometry, coords[index],
                            nav::bake_tile_bounds(settings, geometry, coords[index]), report);
        CY_REQUIRE(direct.has_value());
        if (!direct.has_value()) {
            continue;
        }
        const u64 digest = nav::tile_digest(*direct);
        CY_CHECK(baked.tiles[index].coord == coords[index]);
        CY_CHECK_EQ(baked.tiles[index].digest, digest);
        CY_CHECK_GT(baked.tiles[index].polys, 0U);
        if (mesh != nullptr) {
            const u32 slot = mesh->tile_slot(coords[index]);
            CY_REQUIRE_NE(slot, 0xFFFFFFFFU);
            CY_CHECK_EQ(nav::mesh_tile_digest(*mesh, slot), digest);
        }
        expected.push_back(digest);
    }
    const u64 fingerprint = nav::source_fingerprint(settings, source, kNavigationBakeVersion);
    CY_CHECK_EQ(baked.fingerprint, fingerprint);
    CY_CHECK_EQ(baked.identity,
                nav::bake_identity(fingerprint, Span<const u64>(expected.data(), expected.size())));

    // The content-addressed sidecar is on disk under that identity, and reads back.
    char name[64] = {};
    (void)std::snprintf(name, sizeof(name), "navigation/%016" PRIx64 ".cynavmesh", baked.identity);
    CY_CHECK_EQ(baked.sidecar, std::string(name));
    Array<u8> sidecar(allocator());
    CY_CHECK(runtime.source.load_bake(baked.identity, sidecar).has_value());
    CY_CHECK_GT(sidecar.size(), usize{0});
}

CY_TEST_CASE(
    "editor runtime: moving a mesh marks the navigation bake stale; moving it back "
    "clears the flag") {
    Runtime runtime;
    runtime.sync(runtime.text);
    const Baked baked = runtime.bake();
    CY_REQUIRE(baked.decoded);
    CY_CHECK_FALSE(runtime.stale(baked));

    // The crate moves a metre inside the surface: the runtime rebuilds the tile under it in
    // process, and the saved bake no longer matches the sources.
    const std::string moved =
        edited(runtime.text, "    field 2 12 0.5 4\n", "    field 2 12 0.5 5\n");
    const u32 before = runtime.driver->updates_completed();
    runtime.sync(moved);
    CY_CHECK_EQ(runtime.driver->updates_completed(), before + 1);
    CY_CHECK_EQ(runtime.driver->last_update().world, kMapWorld);
    CY_CHECK_FALSE(runtime.driver->last_update().rebuilt.empty());
    CY_CHECK(runtime.stale(baked));

    runtime.sync(runtime.text);
    CY_CHECK_FALSE(runtime.stale(baked));
    CY_CHECK_EQ(digests_of(runtime.mesh()).size(), baked.tiles.size());
    for (const BakeTile& tile : baked.tiles) {
        CY_CHECK_EQ(digests_of(runtime.mesh())[{tile.coord.x, tile.coord.z}], tile.digest);
    }
}

CY_TEST_CASE(
    "editor runtime: an area edit on the test map rebuilds only the affected tiles; "
    "reverting restores their digests") {
    Runtime runtime;
    runtime.sync(runtime.text);
    const Baked baked = runtime.bake();
    CY_REQUIRE(baked.decoded);
    const Digests original = digests_of(runtime.mesh());
    CY_REQUIRE_EQ(original.size(), usize{4});

    // The mud moves from (1..3, 1..3) to (1..3, 5..7): both boxes lie in tile (0, 0).
    const std::string moved = edited(runtime.text, "    field 2 2 0 2\n", "    field 2 2 0 6\n");
    runtime.sync(moved);
    const NavUpdateResult& update = runtime.driver->last_update();
    CY_REQUIRE_EQ(update.rebuilt.size(), usize{1});
    if (!update.rebuilt.empty()) {
        CY_CHECK(update.rebuilt[0] == (nav::TileCoord{0, 0, 0}));
    }
    const Digests edited_digests = digests_of(runtime.mesh());
    for (const auto& [coord, digest] : original) {
        const auto now = edited_digests.find(coord);
        CY_CHECK(now != edited_digests.end());
        if (now == edited_digests.end()) {
            continue;  // `at` would abort in this exception-free build
        }
        if (coord == std::pair<i32, i32>{0, 0}) {
            CY_CHECK_NE(now->second, digest);
        } else {
            CY_CHECK_EQ(now->second, digest);
        }
    }

    runtime.sync(runtime.text);
    CY_CHECK(digests_of(runtime.mesh()) == original);
}

CY_TEST_CASE("editor runtime: navigation.point.pick hits the navmesh and misses beyond it") {
    Runtime runtime;
    const Baked baked = runtime.bake();
    CY_REQUIRE(baked.decoded);
    constexpr u32 kSide = 64;
    const NavOverlayView view = overhead_view(Vec3{8.0F, 20.0F, 8.0F}, kSide, kSide);
    runtime.source.record_frame(42, view.view, view.eye);

    const auto pick = [&](u64 frame, f32 x, f32 y) {
        Payload payload;
        payload.u32_(kMapWorld).u32_(1).u64_(frame).f32_(x).f32_(y);
        return runtime.request("navigation.point.pick", payload);
    };
    // The centre of the frame looks at (8, 0, 8), on the ground and away from every obstacle.
    const Event centre = pick(42, 32.0F, 32.0F);
    CY_REQUIRE(centre.is(CY_SERVICE_EVENT_COMPLETED));
    Decoder hit(centre.payload);
    CY_CHECK_EQ(hit.u8_(), 1U);
    const Vec3 point = hit.vec3();
    CY_CHECK_NEAR(point.x, 8.0F, 0.2F);
    CY_CHECK_NEAR(point.z, 8.0F, 0.2F);
    CY_CHECK_NEAR(point.y, 0.0F, 0.5F);
    CY_CHECK_NE(hit.u64_(), 0U);

    // The frame's corner looks past the map's edge: nothing is there to hit.
    const Event corner = pick(42, 0.5F, 0.5F);
    CY_REQUIRE(corner.is(CY_SERVICE_EVENT_COMPLETED));
    Decoder miss(corner.payload);
    CY_CHECK_EQ(miss.u8_(), 0U);

    // A frame the runtime no longer holds is refused by name rather than answered with another.
    const Event unknown = pick(99, 32.0F, 32.0F);
    CY_CHECK(unknown.is(CY_SERVICE_EVENT_FAILED));
    CY_CHECK_EQ(unknown.code(), "navigation.point.pick.ray-failed");
}

CY_TEST_CASE(
    "editor runtime: an undone bake reloads its sidecar and the overlay follows the "
    "recorded identity") {
    Runtime runtime;
    runtime.sync(runtime.text);
    const Baked first = runtime.bake();
    CY_REQUIRE(first.decoded);
    const Digests first_digests = digests_of(runtime.mesh());
    // The editor records the bake and switches the overlay on.
    const std::string shown = edited(runtime.text, "    field 19 0\n", "    field 19 1\n");
    const std::string first_recorded = recorded(shown, first.identity, first.fingerprint);
    runtime.sync(first_recorded);
    std::vector<NavOverlayWorld> overlays;
    runtime.driver->overlay_worlds(
        runtime.composite.child_session(runtime.session, runtime.navigation), overlays);
    CY_REQUIRE_EQ(overlays.size(), usize{1});
    if (!overlays.empty()) {
        CY_CHECK(overlays[0].mesh == runtime.mesh());
        CY_CHECK_EQ(overlays[0].flags, 1U);
    }

    // A second bake after the crate moved, recorded in its turn.
    const std::string moved =
        edited(first_recorded, "    field 2 12 0.5 4\n", "    field 2 12 0.5 5\n");
    runtime.sync(moved);
    const Baked second = runtime.bake();
    CY_REQUIRE(second.decoded);
    CY_REQUIRE_NE(second.identity, first.identity);
    runtime.sync(recorded(edited(shown, "    field 2 12 0.5 4\n", "    field 2 12 0.5 5\n"),
                          second.identity, second.fingerprint));
    CY_CHECK(digests_of(runtime.mesh()) != first_digests);

    // Undo: the document names the first bake again, and the runtime reloads its sidecar.
    const u32 restores = runtime.driver->restores_completed();
    runtime.sync(first_recorded);
    CY_CHECK_EQ(runtime.driver->restores_completed(), restores + 1);
    CY_CHECK(digests_of(runtime.mesh()) == first_digests);
    CY_CHECK_FALSE(runtime.stale(first));

    // A document that records no bake draws no overlay for the world.
    runtime.sync(runtime.text);
    runtime.driver->overlay_worlds(
        runtime.composite.child_session(runtime.session, runtime.navigation), overlays);
    CY_CHECK(overlays.empty());
}

CY_TEST_CASE("editor runtime: the per-frame drain forwards every bake PROGRESS and one COMPLETED") {
    Runtime runtime;
    struct Forwarded {
        std::vector<u32> kinds;
        static void sink(void* user, const CyServiceEvent& event) {
            static_cast<Forwarded*>(user)->kinds.push_back(event.kind);
        }
    } forwarded;
    Payload payload;
    payload.u32_(kMapWorld).settings(runtime.settings());
    const CyServiceRequest request{
        sizeof(CyServiceRequest), 1, 77, "navigation.bake", payload.bytes.data(),
        payload.bytes.size()};
    runtime.driver->editor_request(77, "navigation.bake",
                                   {payload.bytes.data(), payload.bytes.size()});
    CY_REQUIRE_EQ(runtime.composite.submit(runtime.session, request), CY_RESULT_OK);
    // One event per frame: the bake is spread over frames and every event still arrives.
    u32 frames = 0;
    while (frames < 64 &&
           (forwarded.kinds.empty() || forwarded.kinds.back() == CY_SERVICE_EVENT_PROGRESS)) {
        (void)drain_service_events(runtime.composite, runtime.session, *runtime.driver, 1,
                                   &Forwarded::sink, &forwarded);
        ++frames;
    }
    CY_REQUIRE_EQ(forwarded.kinds.size(), usize{5});
    for (usize index = 0; index + 1 < forwarded.kinds.size(); ++index) {
        CY_CHECK_EQ(forwarded.kinds[index], static_cast<u32>(CY_SERVICE_EVENT_PROGRESS));
    }
    if (!forwarded.kinds.empty()) {
        CY_CHECK_EQ(forwarded.kinds.back(), static_cast<u32>(CY_SERVICE_EVENT_COMPLETED));
    }
    CY_CHECK_GE(frames, 5U);
}

namespace {

/// A path query on the test map through the composite binding.
struct MapPath {
    std::string code;  // empty when answered
    bool found = false;
    bool partial = false;
    f32 cost = 0.0F;
};

[[nodiscard]] MapPath map_path(Runtime& runtime, Vec3 start, Vec3 end) {
    Payload payload;
    payload.u32_(kMapWorld).vec3(start).vec3(end).vec3(Vec3{0.5F, 1.0F, 0.5F});
    const Event done = runtime.request("navigation.path.query", payload);
    MapPath out;
    if (!done.is(CY_SERVICE_EVENT_COMPLETED)) {
        out.code = done.code();
        return out;
    }
    Decoder decoder(done.payload);
    out.found = decoder.u8_() != 0;
    out.partial = decoder.u8_() != 0;
    (void)decoder.u8_();
    out.cost = decoder.f32_();
    return out;
}

/// A NavObstacle node over (12, 0, 12), appended the way the editor's `navigation.obstacle.add`
/// writes one into the document.
constexpr const char* kBlocker =
    "node 7 - \"nav\" \"Blocker\"\n"
    "  component 1\n"
    "    field 1 0 0 0 1\n"
    "    field 2 12 0 12\n"
    "    field 3 1 1 1\n"
    "  component 6\n"
    "    field 50 1\n"
    "    field 51 0 0 0\n"
    "    field 52 1.5\n"
    "    field 53 2\n"
    "    field 54 63\n";

}  // namespace

CY_TEST_CASE(
    "editor runtime: undoing the first bake drops the engine's mesh and refuses path queries") {
    Runtime runtime;
    runtime.sync(runtime.text);
    const Baked first = runtime.bake();
    CY_REQUIRE(first.decoded);
    const std::string first_recorded = recorded(runtime.text, first.identity, first.fingerprint);
    runtime.sync(first_recorded);
    const Vec3 start{6.0F, 0.0F, 6.0F};
    const Vec3 end{10.0F, 0.0F, 10.0F};
    const MapPath baked = map_path(runtime, start, end);
    CY_CHECK(baked.code.empty());
    CY_CHECK(baked.found);

    // Undo: the document records no bake again. The engine must follow it back to unbaked.
    const u32 clears = runtime.driver->clears_completed();
    runtime.sync(runtime.text);
    CY_CHECK_EQ(runtime.driver->clears_completed(), clears + 1);
    CY_CHECK(runtime.mesh() == nullptr);
    CY_CHECK_EQ(map_path(runtime, start, end).code, "navigation.world.unbaked");

    // Redo: the recorded identity comes back and its sidecar is reloaded.
    runtime.sync(first_recorded);
    CY_CHECK(runtime.mesh() != nullptr);
    CY_CHECK(map_path(runtime, start, end).found);
}

CY_TEST_CASE(
    "editor runtime: a NavObstacle added to the document blocks the path; removing it "
    "restores the path") {
    Runtime runtime;
    runtime.sync(runtime.text);
    const Baked baked = runtime.bake();
    CY_REQUIRE(baked.decoded);
    const Vec3 start{6.0F, 0.0F, 6.0F};
    const Vec3 end{12.0F, 0.0F, 12.0F};
    const MapPath open = map_path(runtime, start, end);
    CY_REQUIRE(open.code.empty());
    CY_REQUIRE(open.found);
    CY_CHECK_FALSE(open.partial);

    // The editor adds the obstacle: the runtime reads it from the synced document and marks the
    // tile under it, rebuilding nothing.
    const u32 before = runtime.driver->updates_completed();
    runtime.sync(runtime.text + kBlocker);
    CY_CHECK_EQ(runtime.driver->updates_completed(), before + 1);
    CY_CHECK(runtime.driver->last_update().rebuilt.empty());
    CY_CHECK_FALSE(runtime.driver->last_update().marked.empty());
    const MapPath blocked = map_path(runtime, start, end);
    CY_CHECK(blocked.code.empty());
    CY_CHECK((!blocked.found || blocked.partial));

    // Removing it (an undo) restores the path and its cost.
    runtime.sync(runtime.text);
    const MapPath restored = map_path(runtime, start, end);
    CY_CHECK(restored.found);
    CY_CHECK_FALSE(restored.partial);
    CY_CHECK_EQ(restored.cost, open.cost);
}

CY_TEST_CASE(
    "editor runtime: shrinking the surface leaves the mesh equal to a fresh bake of the "
    "shrunk map") {
    Runtime runtime;
    runtime.sync(runtime.text);
    const Baked baked = runtime.bake();
    CY_REQUIRE(baked.decoded);
    CY_REQUIRE_EQ(digests_of(runtime.mesh()).size(), usize{4});

    // The surface shrinks to the z < 8 half: tiles (0, 1) and (1, 1) leave the surface region.
    // The crate stays inside it, so the geometry's height range holds and the runtime takes the
    // incremental path rather than a whole-surface rebuild.
    const std::string shrunk =
        edited(runtime.text, "    field 32 16 3 16\n", "    field 32 16 3 7\n");
    runtime.sync(shrunk);
    const Digests incremental = digests_of(runtime.mesh());

    Runtime fresh;
    fresh.sync(shrunk);
    const Baked rebaked = fresh.bake();
    CY_REQUIRE(rebaked.decoded);
    const Digests full = digests_of(fresh.mesh());
    CY_CHECK_EQ(full.size(), usize{2});
    CY_CHECK(incremental == full);
}

namespace {

/// Every walkable polygon of a mesh with its effective area, as the overlay is told about it.
class PolygonList final : public nav::NavDebugSink {
public:
    struct Entry {
        std::vector<Vec3> corners;
        nav::AreaType area = 0;
    };
    void polygon(nav::PolyRef, Span<const Vec3> corners, nav::AreaType area) noexcept override {
        entries.push_back(Entry{std::vector<Vec3>(corners.begin(), corners.end()), area});
    }
    std::vector<Entry> entries;
};

/// Whether `point` is inside the convex projected polygon of either winding.
[[nodiscard]] bool inside_convex(const std::vector<Vec2>& polygon, Vec2 point) {
    bool positive = false;
    bool negative = false;
    for (usize index = 0; index < polygon.size(); ++index) {
        const Vec2 a = polygon[index];
        const Vec2 b = polygon[(index + 1) % polygon.size()];
        const f32 side = ((b.x - a.x) * (point.y - a.y)) - ((b.y - a.y) * (point.x - a.x));
        positive = positive || side > 1e-3F;
        negative = negative || side < -1e-3F;
    }
    return !(positive && negative);
}

/// A projected polygon with its pixel bounds, so the per-pixel scan tests only the polygons whose
/// bounds hold the pixel centre (a debug build scans 16384 centres against every polygon).
struct ProjectedPolygon {
    std::vector<Vec2> corners;
    Vec2 low{};
    Vec2 high{};
};

[[nodiscard]] ProjectedPolygon bounded(std::vector<Vec2> corners) {
    ProjectedPolygon out{std::move(corners), {}, {}};
    if (out.corners.empty()) {
        return out;
    }
    out.low = out.corners.front();
    out.high = out.corners.front();
    for (const Vec2 corner : out.corners) {
        out.low = Vec2{std::min(out.low.x, corner.x), std::min(out.low.y, corner.y)};
        out.high = Vec2{std::max(out.high.x, corner.x), std::max(out.high.y, corner.y)};
    }
    return out;
}

/// Whether `point` is inside the polygon: its bounds first, then the convex test.
[[nodiscard]] bool inside_projected(const ProjectedPolygon& polygon, Vec2 point) {
    constexpr f32 kSlack = 1e-3F;
    if (point.x < polygon.low.x - kSlack || point.x > polygon.high.x + kSlack ||
        point.y < polygon.low.y - kSlack || point.y > polygon.high.y + kSlack) {
        return false;
    }
    return inside_convex(polygon.corners, point);
}

/// The pixel an overlay polygon of `area` leaves on a cleared canvas.
[[nodiscard]] std::array<u8, 3> area_pixel(nav::AreaType area) {
    const u32 colour = nav_area_colour(area);
    std::array<u8, 3> out{};
    for (u32 channel = 0; channel < 3; ++channel) {
        const f32 source = static_cast<f32>((colour >> (16U - (channel * 8U))) & 0xFFU);
        out[channel] = static_cast<u8>(std::lround(source * 0.45F));
    }
    return out;
}

}  // namespace

CY_TEST_CASE(
    "editor runtime: the frame overlay over the baked test map covers its polygons in their "
    "area colours") {
    Runtime runtime;
    runtime.sync(runtime.text);
    const Baked baked = runtime.bake();
    CY_REQUIRE(baked.decoded);
    // The editor records the bake with the polygon overlay on, as the Navigation panel does.
    const std::string shown = edited(runtime.text, "    field 19 0\n", "    field 19 1\n");
    runtime.sync(recorded(shown, baked.identity, baked.fingerprint));
    CyServiceSession navigation =
        runtime.composite.child_session(runtime.session, runtime.navigation);

    // The frame the runtime publishes, looking down on the map, through the call main.cpp makes.
    constexpr u32 kSide = 128;
    const NavOverlayView view = overhead_view(Vec3{8.0F, 20.0F, 8.0F}, kSide, kSide);
    std::vector<u8> pixels(static_cast<usize>(kSide) * kSide * 4, u8{0});
    const Canvas canvas{pixels.data(), kSide, kSide};
    std::vector<NavOverlayWorld> scratch;
    draw_editor_navigation(*runtime.driver, navigation, view, canvas, scratch);
    CY_REQUIRE_EQ(scratch.size(), usize{1});

    const nav::NavMesh* mesh = runtime.mesh();
    CY_REQUIRE(mesh != nullptr);
    if (mesh == nullptr) {
        return;
    }
    PolygonList listed;
    nav::draw_navigation_mesh(*mesh, nav::NavDebugFlags::Polygons, listed);
    std::vector<ProjectedPolygon> projected;
    for (const PolygonList::Entry& entry : listed.entries) {
        std::vector<Vec2> corners;
        for (const Vec3 corner : entry.corners) {
            Vec2 pixel;
            CY_REQUIRE(render::project_to_pixel(view.view, corner - view.eye, pixel));
            corners.push_back(pixel);
        }
        projected.push_back(bounded(std::move(corners)));
    }

    // Every pixel centre inside exactly one projected polygon carries that polygon's area colour;
    // every pixel centre outside all of them is untouched. Pixels on a shared edge may go either
    // way and are not counted.
    u32 inside = 0;
    u32 wrong_colour = 0;
    u32 outside_drawn = 0;
    for (u32 y = 0; y < kSide; ++y) {
        for (u32 x = 0; x < kSide; ++x) {
            const Vec2 centre{static_cast<f32>(x) + 0.5F, static_cast<f32>(y) + 0.5F};
            usize containing = 0;
            usize which = 0;
            for (usize index = 0; index < projected.size(); ++index) {
                if (inside_projected(projected[index], centre)) {
                    ++containing;
                    which = index;
                }
            }
            const u8* pixel = &pixels[((static_cast<usize>(y) * kSide) + x) * 4];
            const bool drawn = pixel[0] != 0 || pixel[1] != 0 || pixel[2] != 0;
            if (containing == 0) {
                outside_drawn += drawn ? 1U : 0U;
                continue;
            }
            if (containing != 1) {
                continue;
            }
            ++inside;
            const std::array<u8, 3> want = area_pixel(listed.entries[which].area);
            const bool same = pixel[0] == want[0] && pixel[1] == want[1] && pixel[2] == want[2];
            wrong_colour += same ? 0U : 1U;
        }
    }
    CY_CHECK_GT(inside, (kSide * kSide) / 8U);
    CY_CHECK_LE(wrong_colour, inside / 100U);
    CY_CHECK_LE(outside_drawn, inside / 100U);

    // The map's own areas, by where they are: open ground at the centre, mud (area 3) around
    // (2, 0, 2), and the pillar's carved footprint around (4, 0, 12).
    const auto colour_at = [&](Vec3 world) {
        Vec2 pixel;
        std::array<u8, 3> out{};
        if (render::project_to_pixel(view.view, world - view.eye, pixel) && pixel.x >= 0.0F &&
            pixel.y >= 0.0F && pixel.x < static_cast<f32>(kSide) &&
            pixel.y < static_cast<f32>(kSide)) {
            const usize at =
                ((static_cast<usize>(pixel.y) * kSide) + static_cast<usize>(pixel.x)) * 4;
            out = {pixels[at], pixels[at + 1], pixels[at + 2]};
        }
        return out;
    };
    // The colours are spelled out rather than taken from `nav_area_colour`, so a palette change
    // shows here: ground cyan (0x28B4E6), area 3 violet (0xB464F0), and the obstacle's carved-out
    // area 63
    // (`kAreaNull`) red (0xE03C3C).
    const auto at_alpha = [](u32 colour) {
        std::array<u8, 3> out{};
        for (u32 channel = 0; channel < 3; ++channel) {
            const f32 source = static_cast<f32>((colour >> (16U - (channel * 8U))) & 0xFFU);
            out[channel] = static_cast<u8>(std::lround(source * 0.45F));
        }
        return out;
    };
    CY_CHECK(colour_at(Vec3{8.0F, 0.0F, 8.0F}) == at_alpha(0x28B4E6U));
    CY_CHECK(colour_at(Vec3{2.0F, 0.0F, 2.0F}) == at_alpha(0xB464F0U));
    CY_CHECK(colour_at(Vec3{4.0F, 0.0F, 12.0F}) == at_alpha(0xE03C3CU));

    // With the overlay flag cleared in the document, the same call draws nothing.
    runtime.sync(recorded(runtime.text, baked.identity, baked.fingerprint));
    std::ranges::fill(pixels, u8{0});
    draw_editor_navigation(*runtime.driver, navigation, view, canvas, scratch);
    CY_CHECK(std::ranges::all_of(pixels, [](u8 value) { return value == 0; }));
}

CY_TEST_CASE(
    "editor runtime: a runtime request the service refuses at submit is kept and retried") {
    Runtime runtime;
    runtime.sync(runtime.text);
    const Baked baked = runtime.bake();
    CY_REQUIRE(baked.decoded);

    // The editor has a bake in flight and a second request already refused as busy, so the
    // service holds its one busy refusal and refuses the next submit outright.
    Payload bake;
    bake.u32_(kMapWorld).settings(runtime.settings());
    const CyServiceRequest pending{
        sizeof(CyServiceRequest), 1, 900, "navigation.bake", bake.bytes.data(), bake.bytes.size()};
    CY_REQUIRE_EQ(runtime.composite.submit(runtime.session, pending), CY_RESULT_OK);
    const CyServiceRequest refused{
        sizeof(CyServiceRequest), 1, 901, "navigation.bake", bake.bytes.data(), bake.bytes.size()};
    CY_REQUIRE_EQ(runtime.composite.submit(runtime.session, refused), CY_RESULT_OK);

    // The crate moves: the runtime queues an update, and its first submit is refused.
    const u32 before = runtime.driver->updates_completed();
    runtime.reload(edited(runtime.text, "    field 2 12 0.5 4\n", "    field 2 12 0.5 5\n"));
    CY_REQUIRE(runtime.driver->document_changed(runtime.source).has_value());
    runtime.driver->pump();
    CY_CHECK_FALSE(runtime.driver->idle());

    // Once the editor's requests end, the kept update runs. (The editor's bake ran on the moved
    // crate, so the update finds nothing left to rebuild; what matters is that it ran.)
    runtime.settle();
    CY_CHECK_EQ(runtime.driver->updates_completed(), before + 1);
    CY_CHECK_EQ(runtime.driver->last_update().world, kMapWorld);
}

namespace {

/// The test map standing on a terrain: a type of its own and a node half a metre down.
[[nodiscard]] std::string with_terrain(std::string text) {
    const usize nodes = text.find("node 0 ");
    CY_REQUIRE_NE(nodes, std::string::npos);
    text.insert(nodes, "type 8 runtime \"TerrainAuthoring\"\n  field 70 text \"source\" \"\"\n");
    return text +
           "node 7 - \"nav\" \"Land\"\n  component 1\n    field 1 0 0 0 1\n"
           "    field 2 -8 -0.5 -8\n    field 3 1 1 1\n  component 8\n    field 70 \"\"\n";
}

/// `terrain.evaluate` as the editor's terrain tools send it: 128 m, and one stroke of `raise` at
/// (`at`, `at`) of its width, or none.
[[nodiscard]] Payload terrain_stack(f32 raise, f32 at = 0.1F) {
    Payload out;
    out.u32_(1).u64_(0x29).u64_(0).u32_(2).f32_(128.0F).f32_(0.0F).u32_(raise > 0.0F ? 1U : 0U);
    if (raise > 0.0F) {
        out.u64_(7).u64_(0).u8_(0).u8_(1).u8_(0).f32_(8.0F).f32_(raise).f32_(0.5F).u32_(1);
        out.f32_(at).f32_(at).f32_(1.0F);
    }
    return out;
}

}  // namespace

CY_TEST_CASE("editor runtime: a bake stands on the terrain, and a stroke makes it stale") {
    Runtime runtime;
    const usize flat = [&] {
        NavSourceBuffers sources(allocator());
        CY_REQUIRE(runtime.source.gather(kMapWorld, sources).has_value());
        return sources.indices.size();
    }();
    runtime.reload(with_terrain(runtime.text));

    // Without the terrain a bake would have no floor under it, so there is none.
    Payload bake;
    bake.u32_(kMapWorld).settings(runtime.settings());
    CY_CHECK(runtime.request("navigation.bake", bake).is(CY_SERVICE_EVENT_FAILED));

    CY_REQUIRE(
        runtime.request("terrain.evaluate", terrain_stack(0.0F)).is(CY_SERVICE_EVENT_COMPLETED));
    NavSourceBuffers sources(allocator());
    CY_REQUIRE(runtime.source.gather(kMapWorld, sources).has_value());
    CY_CHECK_GT(sources.indices.size(), flat);
    const Baked baked = runtime.bake();
    CY_CHECK_FALSE(runtime.stale(baked));

    CY_REQUIRE(
        runtime.request("terrain.evaluate", terrain_stack(0.8F)).is(CY_SERVICE_EVENT_COMPLETED));
    CY_CHECK(runtime.stale(baked));
    const Baked rebaked = runtime.bake();
    CY_CHECK_FALSE(runtime.stale(rebaked));
    CY_CHECK_NE(rebaked.identity, baked.identity);
    // The stroke undone is the ground the first bake was made on, whatever else was drawn since.
    CY_REQUIRE(
        runtime.request("terrain.evaluate", terrain_stack(0.0F)).is(CY_SERVICE_EVENT_COMPLETED));
    CY_CHECK_FALSE(runtime.stale(baked));
}

CY_TEST_CASE("editor runtime: a terrain below another object is baked where it stands") {
    const auto ground = [](const std::string& text) {
        Runtime runtime;
        runtime.reload(text);
        CY_REQUIRE(runtime.request("terrain.evaluate", terrain_stack(0.8F))
                       .is(CY_SERVICE_EVENT_COMPLETED));
        NavSourceBuffers sources(allocator());
        CY_REQUIRE(runtime.source.gather(kMapWorld, sources).has_value());
        return std::vector<Vec3>(sources.vertices.begin(), sources.vertices.end());
    };
    const std::string direct = with_terrain(Runtime().text);
    const std::string below =
        edited(direct, "node 7 - \"nav\" \"Land\"\n",
               "node 7 - \"nav\" \"Island\"\n  component 1\n    field 1 0 0 0 1\n"
               "    field 2 -10 -1.5 -4\n    field 3 1 1 1\nnode 8 7 \"nav\" \"Land\"\n");
    const std::string placed = edited(below, "    field 2 -8 -0.5 -8\n", "    field 2 2 1 -4\n");
    CY_CHECK(ground(placed) == ground(direct));
}

CY_TEST_CASE("editor runtime: a bake waits for the terrain when a world is opened") {
    Runtime first;
    first.reload(with_terrain(first.text));
    CY_REQUIRE(
        first.request("terrain.evaluate", terrain_stack(0.8F)).is(CY_SERVICE_EVENT_COMPLETED));
    const Baked baked = first.bake();

    Runtime reopened;
    reopened.source.set_sidecar_root(first.sidecars);
    reopened.reload(recorded(with_terrain(reopened.text), baked.identity, baked.fingerprint));
    CY_REQUIRE(reopened.driver->document_changed(reopened.source).has_value());
    for (u32 frame = 0; frame < 4; ++frame) {
        (void)drain_service_events(reopened.composite, reopened.session, *reopened.driver, 64,
                                   nullptr, nullptr);
    }
    CY_CHECK_EQ(reopened.driver->restores_completed(), 0U);
    const Payload stack = terrain_stack(0.8F);
    (void)call(reopened.composite, reopened.session, 500, "terrain.evaluate", stack);
    reopened.settle();
    CY_CHECK_EQ(reopened.driver->restores_completed(), 1U);
    CY_CHECK(digests_of(reopened.mesh()) == digests_of(first.mesh()));
    CY_CHECK_FALSE(reopened.stale(baked));
}

CY_TEST_CASE("editor runtime: an edit after a stroke leaves no tile of the old ground") {
    Runtime runtime;
    runtime.sync(with_terrain(runtime.text));
    CY_REQUIRE(
        runtime.request("terrain.evaluate", terrain_stack(0.8F)).is(CY_SERVICE_EVENT_COMPLETED));
    const Baked baked = runtime.bake();
    CY_REQUIRE(baked.decoded);
    // The same height elsewhere: the geometry's range is held, and only the revision tells.
    CY_REQUIRE(runtime.request("terrain.evaluate", terrain_stack(0.8F, 0.15F))
                   .is(CY_SERVICE_EVENT_COMPLETED));
    runtime.sync(
        edited(with_terrain(runtime.text), "    field 2 12 0.5 4\n", "    field 2 12 0.5 5\n"));
    const Digests updated = digests_of(runtime.mesh());
    (void)runtime.bake();
    CY_CHECK(updated == digests_of(runtime.mesh()));
}

namespace {

/// Where the test's strokes land, as a share of the terrain's width: under the map's surface, and
/// on the far side of the terrain from it.
constexpr f32 kUnder = 0.125F;
constexpr f32 kElsewhere = 0.8F;

struct Trees {
    f32 at = kUnder;
    bool erase = false;
};

/// `foliage.evaluate` as the editor's foliage brush sends it: fir trees, by dabs four metres wide.
[[nodiscard]] Payload plants(const std::vector<Trees>& strokes) {
    Payload out;
    out.u32_(1).u64_(0x29).u64_(0).u64_(42).u32_(1);
    out.u32_(3).u8_('f').u8_('i').u8_('r');
    out.u8_(0).f32_(2.0F).f32_(1.0F).f32_(1.2F).f32_(3.0F);
    out.u32_(static_cast<u32>(strokes.size()));
    for (const Trees& stroke : strokes) {
        out.u32_(0).u8_(stroke.erase ? 1 : 0).u8_(1).f32_(4.0F).f32_(0.0F).f32_(1.0F);
        out.f32_(0.0F).f32_(90.0F).f32_(-1000.0F).f32_(1000.0F);
        out.u32_(1).f32_(stroke.at).f32_(stroke.at).f32_(1.0F);
    }
    return out;
}

void grow(Runtime& runtime, const std::vector<Trees>& strokes) {
    CY_REQUIRE(runtime.request("foliage.evaluate", plants(strokes)).is(CY_SERVICE_EVENT_COMPLETED));
}

/// The test map on its terrain, with a stroke that paints trees.
[[nodiscard]] std::string with_trees(std::string text) {
    text = with_terrain(std::move(text));
    text.insert(text.find("node 0 "),
                "type 9 authoring \"FoliageStroke\"\n  field 80 text \"tool\" \"\"\n"
                "  field 81 bool \"enabled\" \"\"\n");
    return text +
           "node 8 - \"nav\" \"Trees\"\n  component 9\n    field 80 \"paint\"\n"
           "    field 81 true\n";
}

[[nodiscard]] usize pillars(Runtime& runtime) {
    NavSourceBuffers sources(allocator());
    CY_REQUIRE(runtime.source.gather(kMapWorld, sources).has_value());
    return sources.pillars.size();
}

}  // namespace

CY_TEST_CASE("editor runtime: trees under a surface make its bake stale, and others do not") {
    Runtime runtime;
    runtime.reload(with_terrain(runtime.text));
    CY_REQUIRE(
        runtime.request("terrain.evaluate", terrain_stack(0.0F)).is(CY_SERVICE_EVENT_COMPLETED));
    const Baked bare = runtime.bake();

    grow(runtime, {{kElsewhere}});
    CY_CHECK_EQ(pillars(runtime), 0U);
    CY_CHECK_FALSE(runtime.stale(bare));

    grow(runtime, {{kElsewhere}, {kUnder}});
    CY_CHECK_GT(pillars(runtime), 0U);
    CY_CHECK(runtime.stale(bare));
    const Baked wooded = runtime.bake();
    CY_CHECK_FALSE(runtime.stale(wooded));
    CY_CHECK_NE(wooded.identity, bare.identity);

    // An erase is a stroke of its own. Undone, the bake is current again, and so is the first one
    // when nothing is left that paints under the surface, or takes away what nothing painted.
    grow(runtime, {{kElsewhere}, {kUnder}, {kUnder, true}});
    CY_CHECK(runtime.stale(wooded));
    grow(runtime, {{kElsewhere, true}, {kUnder}});
    CY_CHECK_FALSE(runtime.stale(wooded));
    grow(runtime, {{kUnder, true}, {kElsewhere}});
    CY_CHECK_FALSE(runtime.stale(bare));
}

CY_TEST_CASE("editor runtime: a bake stands off every trunk under its surface") {
    Runtime runtime;
    runtime.reload(with_terrain(runtime.text));
    CY_REQUIRE(
        runtime.request("terrain.evaluate", terrain_stack(0.0F)).is(CY_SERVICE_EVENT_COMPLETED));
    grow(runtime, {{kUnder}});
    (void)runtime.bake();
    NavSourceBuffers sources(allocator());
    CY_REQUIRE(runtime.source.gather(kMapWorld, sources).has_value());
    const nav::NavMesh* mesh = runtime.mesh();
    CY_REQUIRE(mesh != nullptr);
    const f32 radius = runtime.settings().agent_radius;
    u32 feet = 0;
    for (const nav::NavPillar& pillar : sources.pillars) {
        // The lowest piece of a trunk, on the map's floor.
        if (pillar.foot.y > 0.5F) {
            continue;
        }
        ++feet;
        const f32 reach = (radius + pillar.radius) * 0.7F;
        Vec3 nearest;
        CY_CHECK_FALSE(mesh->find_nearest({pillar.foot.x, 0.0F, pillar.foot.z},
                                          {reach, 0.3F, reach}, nav::kAllAreas, nearest)
                           .valid());
    }
    CY_CHECK_GT(feet, 1U);
}

CY_TEST_CASE("editor runtime: an edit after a tree is painted leaves no tile without it") {
    Runtime runtime;
    runtime.sync(with_terrain(runtime.text));
    CY_REQUIRE(
        runtime.request("terrain.evaluate", terrain_stack(0.0F)).is(CY_SERVICE_EVENT_COMPLETED));
    (void)runtime.bake();
    grow(runtime, {{kUnder}});
    runtime.sync(
        edited(with_terrain(runtime.text), "    field 2 12 0.5 4\n", "    field 2 12 0.5 5\n"));
    const Digests updated = digests_of(runtime.mesh());
    (void)runtime.bake();
    CY_CHECK(updated == digests_of(runtime.mesh()));
}

CY_TEST_CASE("editor runtime: nothing is baked or opened until the painted trees have grown") {
    Runtime first;
    first.reload(with_trees(first.text));
    CY_REQUIRE(
        first.request("terrain.evaluate", terrain_stack(0.0F)).is(CY_SERVICE_EVENT_COMPLETED));
    Payload bake;
    bake.u32_(kMapWorld).settings(first.settings());
    const Event refused = first.request("navigation.bake", bake);
    CY_REQUIRE(refused.is(CY_SERVICE_EVENT_FAILED));
    CY_CHECK_EQ(refused.code(), std::string("navigation.source.failed"));
    grow(first, {{kUnder}});
    const Baked baked = first.bake();

    Runtime reopened;
    reopened.source.set_sidecar_root(first.sidecars);
    reopened.reload(recorded(with_trees(reopened.text), baked.identity, baked.fingerprint));
    CY_REQUIRE(reopened.driver->document_changed(reopened.source).has_value());
    const auto frames = [&reopened] {
        for (u32 frame = 0; frame < 4; ++frame) {
            (void)drain_service_events(reopened.composite, reopened.session, *reopened.driver, 64,
                                       nullptr, nullptr);
        }
    };
    (void)call(reopened.composite, reopened.session, 500, "terrain.evaluate", terrain_stack(0.0F));
    frames();
    CY_CHECK_EQ(reopened.driver->restores_completed(), 0U);
    (void)call(reopened.composite, reopened.session, 501, "foliage.evaluate", plants({{kUnder}}));
    reopened.settle();
    CY_CHECK_EQ(reopened.driver->restores_completed(), 1U);
    CY_CHECK(digests_of(reopened.mesh()) == digests_of(first.mesh()));
    CY_CHECK_FALSE(reopened.stale(baked));
}

namespace {

/// A node below the test map's crate, drawn as `mesh`.
[[nodiscard]] std::string on_the_crate(const std::string& mesh) {
    return "node 7 1 \"nav\" \"Pack\"\n  component 1\n    field 1 0 0 0 1\n    field 2 0 1 0\n"
           "    field 3 1 1 1\n  component 2\n    field 4 \"" +
           mesh + "\"\n    field 5 \"\"\n";
}

}  // namespace

CY_TEST_CASE("editor runtime: what the solver moves is not baked as ground") {
    Runtime runtime;
    const auto triangles = [&runtime] {
        NavSourceBuffers sources(allocator());
        CY_REQUIRE(runtime.source.gather(kMapWorld, sources).has_value());
        return sources.indices.size() / 3;
    };
    const usize with_crate = triangles();
    std::string text = edited(runtime.text, "node 0 ", "type 9 runtime \"RigidBody\"\nnode 0 ");
    text = edited(std::move(text), "    field 4 \"nav_crate.cyprim\"\n    field 5 \"\"\n",
                  "    field 4 \"nav_crate.cyprim\"\n    field 5 \"\"\n  component 9\n");
    runtime.reload(text);
    // The crate is a box.
    CY_CHECK_EQ(triangles() + 12, with_crate);
    // And so is what is on it, which goes where it goes.
    runtime.reload(text + on_the_crate("nav_crate.cyprim"));
    CY_CHECK_EQ(triangles() + 12, with_crate);
}

CY_TEST_CASE("editor runtime: what may go away is not baked as ground") {
    // REGRESSION. A house that is only a pattern for the game to copy left its hole in the mesh,
    // and so did a mine, which stayed when the mine was worked out.
    struct Case {
        const char* what;
        const char* type;
        const char* fields;
        bool baked;
    };
    for (const Case& each :
         {Case{"disabled", "type 9 runtime \"NodeFlags\"\n  field 90 bool \"enabled\" \"\"\n",
               "  component 9\n    field 90 false\n", false},
          Case{"an obstacle", "", "  component 6\n    field 54 63\n", false},
          Case{"slow ground", "", "  component 6\n    field 54 5\n", true}}) {
        CY_TEST_INFO(each.what);
        Runtime runtime;
        const auto triangles = [&runtime] {
            NavSourceBuffers sources(allocator());
            CY_REQUIRE(runtime.source.gather(kMapWorld, sources).has_value());
            return sources.indices.size() / 3;
        };
        const auto meshes = [&runtime] {
            std::vector<NavNodeState> nodes;
            CY_REQUIRE(runtime.source.describe(nodes).has_value());
            return std::ranges::count(nodes, NavRole::Mesh, &NavNodeState::role);
        };
        const usize with_crate = triangles();
        const auto known = meshes();
        const std::string mesh = "    field 4 \"nav_crate.cyprim\"\n    field 5 \"\"\n";
        std::string text = edited(runtime.text, "node 0 ", std::string(each.type) + "node 0 ");
        runtime.reload(edited(std::move(text), mesh, mesh + each.fields));
        CY_CHECK_EQ(triangles() + (each.baked ? 0U : 12U), with_crate);
        // And a bake made with it there is known to be stale.
        CY_CHECK_EQ(meshes() + (each.baked ? 0 : 1), known);
    }
}

namespace {

[[nodiscard]] u64 known_by(Runtime& runtime) {
    NavSourceBuffers sources(allocator());
    CY_REQUIRE(runtime.source.gather(kMapWorld, sources).has_value());
    return sources.authored;
}

/// The map on its terrain with a crate turned, stretched and hung from a turned node at `at`.
[[nodiscard]] std::string with_hung_crate(std::string text, const std::string& at) {
    return with_terrain(std::move(text)) +
           "node 8 - \"nav\" \"Pivot\"\n  component 1\n"
           "    field 1 0.18257418 0.36514837 0.5477226 0.73029673\n    field 2 " +
           at +
           "\n    field 3 1.1 0.9 1.3\n"
           "node 9 8 \"nav\" \"Hung\"\n  component 1\n"
           "    field 1 0.5 -0.5 0.5 0.5\n    field 2 1.7 0.4 -2.3\n    field 3 0.7 1.9 1.3\n"
           "  component 2\n    field 4 \"nav_crate.cyprim\"\n    field 5 \"\"\n";
}

}  // namespace

CY_TEST_CASE("editor runtime: a bake is known by the same number on every machine") {
    // Computed on x86-64. A processor or a compiler that rounds a computed position another way
    // reads the same records, so a bake made there is current here.
    Runtime runtime;
    runtime.reload(with_hung_crate(runtime.text, "7.3 0.2 6.1"));
    CY_REQUIRE(
        runtime.request("terrain.evaluate", terrain_stack(0.8F)).is(CY_SERVICE_EVENT_COMPLETED));
    grow(runtime, {{kUnder}, {0.13F}, {kUnder, true}});
    CY_CHECK_EQ(known_by(runtime), u64{6926245096484572531U});
}

CY_TEST_CASE("editor runtime: what is out of every surface's reach is no part of a bake") {
    Runtime runtime;
    const auto hung = [&](const char* at) {
        runtime.reload(with_hung_crate(runtime.text, at));
        CY_REQUIRE(runtime.request("terrain.evaluate", terrain_stack(0.0F))
                       .is(CY_SERVICE_EVENT_COMPLETED));
        return known_by(runtime);
    };
    const u64 under = hung("7.3 0.2 6.1");
    CY_CHECK_NE(hung("7.3 0.2 6.2"), under);
    const u64 away = hung("40 0.2 40");
    CY_CHECK_NE(away, under);
    CY_CHECK_EQ(hung("40 0.2 41"), away);
    CY_CHECK_EQ(hung("7.3 20 6.1"), away);
}

namespace {

constexpr const char* kImported = "00112233445566778899aabbccddeeff";

/// A project with one cooked mesh, and what its import recorded beside its source.
struct Imported {
    std::string root;

    Imported() {
        static u32 counter = 0;
        root = (std::filesystem::temp_directory_path() /
                ("cy-nav-imported-" + std::to_string(::getpid()) + "-" + std::to_string(counter++)))
                   .string();
        std::filesystem::create_directories(root + "/.cy/cooked");
        std::filesystem::create_directories(root + "/art/rocks");
    }
    ~Imported() {
        std::error_code ignored;
        std::filesystem::remove_all(root, ignored);
    }
    Imported(const Imported&) = delete;
    Imported& operator=(const Imported&) = delete;
    Imported(Imported&&) = delete;
    Imported& operator=(Imported&&) = delete;

    void write(const std::string& path, Span<const u8> bytes) const {
        CY_REQUIRE(assets::fs::write_atomic((root + path).c_str(), bytes.data(), bytes.size())
                       .has_value());
    }
    void record(const std::string& text) const {
        write("/art/rocks/rock.glb.import",
              {reinterpret_cast<const u8*>(text.data()), text.size()});
    }
    /// The crate as an import cooks it, its first corner `nudged` by the last bit, or as a model
    /// `posed` by a skeleton.
    void cook(bool nudged, bool posed = false) const {
        import::MeshData mesh;
        CY_REQUIRE(read_primitive_mesh(std::string(CY_NAV_TEST_DATA) + "/nav_crate.cyprim",
                                       allocator(), mesh)
                       .has_value());
        if (nudged) {
            mesh.positions[0].x = std::nextafter(mesh.positions[0].x, 100.0F);
        }
        if (posed) {
            CY_REQUIRE(mesh.skin.resize(mesh.positions.size()).has_value());
            for (import::SkinInfluence& each : mesh.skin.span()) {
                each.weights[0] = 1.0F;
            }
        }
        Array<u8> payload(allocator());
        Array<u8> cooked(allocator());
        CY_REQUIRE(import::write_cooked_mesh(mesh, payload).has_value());
        CY_REQUIRE(assets::write_cooked_asset(assets::AssetKind::Mesh, {}, payload.span(), cooked)
                       .has_value());
        write("/.cy/cooked/" + std::string(kImported) + ".cyasset", cooked.span());
    }

    /// `more` is what the map has besides.
    void gather(NavSourceBuffers& out, const std::string& more = "") const {
        Runtime runtime;
        std::string text = edited(runtime.text, "nav_crate.cyprim", kImported) + more;
        text = edited(std::move(text), "    field 4 \"nav_ground.cyprim\"\n", "    field 4 \"\"\n");
        runtime.reload(text);
        NavigationSources sources(allocator(), root);
        CY_REQUIRE(sources.gather(runtime.world, {}, kMapWorld, out).has_value());
        CY_REQUIRE_EQ(sources.mesh_failures(), 0U);
    }
    [[nodiscard]] u64 known_by() const {
        NavSourceBuffers out(allocator());
        gather(out);
        CY_CHECK_GT(out.vertices.size(), usize{0});
        return out.authored;
    }
};

}  // namespace

CY_TEST_CASE("editor runtime: an imported mesh is known by its import, not by what it cooked to") {
    const Imported project;
    const std::string record = "import_version = 1\nsource_hash = \"aa\"\nsub_asset.Rock = \"" +
                               std::string(kImported) + "\"\n";
    project.cook(false);
    const u64 shared = project.known_by();
    project.cook(true);
    CY_CHECK_NE(project.known_by(), shared);

    // Imported on each machine from the one source, which is what a project shares.
    project.record(record);
    const u64 imported = project.known_by();
    project.cook(false);
    CY_CHECK_EQ(project.known_by(), imported);
    project.record(edited(record, "\"aa\"\n", "\"aa\"\r\n"));
    CY_CHECK_EQ(project.known_by(), imported);
    project.record(edited(record, "\"aa\"", "\"ab\""));
    CY_CHECK_NE(project.known_by(), imported);
}

CY_TEST_CASE("editor runtime: a model posed by a skeleton is not baked as ground") {
    // REGRESSION. Two hundred soldiers in rows were two hundred obstacles where they stood, and
    // once each had the agent's radius round it nobody inside the rows could leave.
    const Imported project;
    const auto triangles = [&project](const std::string& more = "") {
        NavSourceBuffers sources(allocator());
        project.gather(sources, more);
        return sources.indices.size() / 3;
    };
    project.cook(false);
    const usize standing = triangles();
    project.cook(false, true);
    CY_CHECK_EQ(triangles() + 12, standing);

    // Nor is what they carry. REGRESSION: forty workers' hats were forty floors in the air, which
    // had no way down, and nobody who started under one could leave.
    std::string box = "hat.cyprim";
    Array<u8> primitive(allocator());
    CY_REQUIRE(assets::fs::read_whole((std::string(CY_NAV_TEST_DATA) + "/nav_crate.cyprim").c_str(),
                                      primitive)
                   .has_value());
    project.write("/" + box, primitive.span());
    CY_CHECK_EQ(triangles(on_the_crate(box)) + 12, standing);
    project.cook(false);
    CY_CHECK_EQ(triangles(on_the_crate(box)), standing + 12);
}
