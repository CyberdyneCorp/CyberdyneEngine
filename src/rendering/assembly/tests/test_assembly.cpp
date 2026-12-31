// The frame, assembled out of the renderer's own parts. M8.b task 11.2.
//
// ================================================================================================
// WHAT THIS SUITE IS FOR, AND WHY IT IS NOT A SCREENSHOT
// ================================================================================================
//
// The defect is a LINK GRAPH defect: eight modules that nothing but their own tests linked. A
// screenshot would not have caught it and would not catch it coming back. What catches it is a
// suite that reads one number out of each of the eight from ONE frame — so a module that stopped
// being called stops producing its number, and the case fails naming it.
//
// The last case runs the assembled frame through the NULL backend, end to end: an ECS world with
// authored `cy::rendering::MeshRenderer` components, extracted at the commit boundary, applied to a
// spatial index, culled, sorted into draws, declared as thirteen passes and EXECUTED. That is the
// chain M8.a's artefact report said was broken — "the mesh a primitive references reaches no
// renderer" — asserted rather than photographed.

#include <cy/backends/rhi/backend.h>
#include <cy/backends/rhi/device.h>
#include <cy/backends/rhi/null/null_device.h>
#include <cy/core/determinism/commit.h>
#include <cy/core/jobs/diagnostics.h>
#include <cy/core/jobs/job_system.h>
#include <cy/core/math/matrix.h>
#include <cy/core/math/projection.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/rendering/assembly/capture_manifest.h>
#include <cy/rendering/assembly/frame_assembly.h>
#include <cy/rendering/assembly/scene_index.h>
#include <cy/rendering/scene/extract.h>
#include <cy/scene/tree.h>
#include <cy/test/test.h>

#include <cmath>
#include <cstring>
#include <limits>
#include <new>

using cy::f32;
using cy::u32;
using cy::u64;
using cy::Vec3;
using namespace cy::rendering;
using namespace cy::rendering::assembly;

namespace {

cy::Allocator& allocator() noexcept {
    return cy::system_allocator(cy::MemoryDomain::Renderer);
}

constexpr u32 kWidth = 320;
constexpr u32 kHeight = 180;

[[nodiscard]] AssemblyDescription make_description() noexcept {
    AssemblyDescription description;
    description.width = kWidth;
    description.height = kHeight;
    description.near_plane = 0.1F;
    description.far_plane = 200.0F;
    description.clusters = ClusterGridConfig{32, 16, 32};
    // Every stage that changes the frame's SHAPE is on, so the case is about the whole chain rather
    // than about the default. Temporal antialiasing is the interesting one: it is what forces the
    // prepass into `DepthNormalVelocity`, and that is the frame's structure changing because a post
    // stage asked for it — which is the join this module exists to make.
    description.post.ambient_occlusion = true;
    description.post.temporal_antialiasing = true;
    description.post.bloom = true;
    description.post.colour_grading = true;
    description.shadows.slots = 64;
    description.material_capacity = 32;
    description.gpu_culling = false;  // no device in the CPU cases
    return description;
}

/// A camera looking down -Z from the origin, and the view it produces.
[[nodiscard]] AssemblyView make_view(cy::Span<const cy::render::LightDescription> lights) noexcept {
    AssemblyView view;
    view.fov_y_radians = 1.0471975512F;
    view.projection = cy::perspective_reversed_z(
        view.fov_y_radians, static_cast<f32>(kWidth) / static_cast<f32>(kHeight), 0.1F, 200.0F);
    view.view =
        cy::look_at(Vec3{0.0F, 0.0F, 0.0F}, Vec3{0.0F, 0.0F, -1.0F}, Vec3{0.0F, 1.0F, 0.0F});
    view.cull.frustum = cy::Frustum::from_view_projection(view.projection * view.view);
    view.cull.camera_position = Vec3{0.0F, 0.0F, 0.0F};
    view.cull.camera_forward = Vec3{0.0F, 0.0F, -1.0F};
    view.cull.fov_y_radians = view.fov_y_radians;
    view.lights = lights;
    view.sun_direction = Vec3{0.0F, 1.0F, 0.0F};
    return view;
}

/// A point light in front of the camera, and a sun. Two kinds, because the assembly routes them
/// differently: a directional light is not clustered and a point light is.
[[nodiscard]] cy::render::LightDescription point_light(Vec3 at, u64 id) noexcept {
    cy::render::LightDescription light;
    light.kind = cy::render::LightKind::Point;
    light.transform = cy::Transform::from_translation(at);
    light.intensity = 1000.0F;
    light.range = 20.0F;
    light.stable_id = id;
    return light;
}

[[nodiscard]] cy::render::LightDescription sun(u64 id) noexcept {
    cy::render::LightDescription light;
    light.kind = cy::render::LightKind::Directional;
    light.transform = cy::Transform::identity();
    light.intensity = 100000.0F;
    light.stable_id = id;
    return light;
}

/// A world, a scene tree, the renderer's components and an extractor over them.
///
/// NOTHING IS MOCKED. The world is the ECS's, the transforms are the scene layer's, the snapshot is
/// the render server's and the extractor is `cy::rendering::SnapshotExtractor` — which is the whole
/// point: the chain being asserted is the chain a runtime uses.
struct WorldFixture {
    WorldFixture() noexcept
        : world(allocator()),
          tree(world),
          ok(world.initialize().has_value() && tree.initialize().has_value()),
          scene(tree.components()),
          buffer(allocator()) {
        auto registered = RenderComponents::register_all(world);
        ok = ok && registered.has_value();
        if (registered.has_value()) {
            render = *registered;
        }
        extractor = new (storage) SnapshotExtractor(allocator(), world, render, scene, buffer);
    }

    ~WorldFixture() { extractor->~SnapshotExtractor(); }

    WorldFixture(const WorldFixture&) = delete;
    WorldFixture& operator=(const WorldFixture&) = delete;

    /// An entity with a placement and a mesh, at `position`, referencing mesh slot `mesh`.
    [[nodiscard]] cy::ecs::Entity spawn(Vec3 position, u32 mesh) noexcept {
        cy::ecs::ComponentTypeId components[2] = {scene.world_transform, render.mesh_renderer};
        const auto entity = world.create(cy::Span<const cy::ecs::ComponentTypeId>(components, 2));
        if (!entity) {
            return cy::ecs::Entity{};
        }
        cy::scene::WorldTransform transform;
        transform.value = cy::Transform::from_translation(position);
        if (!world.set(*entity, scene.world_transform, transform).has_value()) {
            return cy::ecs::Entity{};
        }
        MeshRenderer renderer;
        // WHAT A NODE REFERENCES: an asset id, reflected and serialisable, and the handle it
        // resolved to in this process. Task 11.3 is what made the first of the two exist.
        renderer.mesh = AssetRef{0, 0x1000ULL + mesh};
        renderer.mesh_handle = cy::render::MeshHandle::from_slot(mesh, 1);
        renderer.material_handle = cy::render::MaterialHandle::from_slot(mesh, 1);
        renderer.local_bounds =
            cy::Aabb::from_center_extents(Vec3{0.0F, 0.0F, 0.0F}, Vec3{0.5F, 0.5F, 0.5F});
        if (!world.set(*entity, render.mesh_renderer, renderer).has_value()) {
            return cy::ecs::Entity{};
        }
        return *entity;
    }

    [[nodiscard]] bool commit(u64 version) const noexcept {
        cy::determinism::CommitRecord record;
        record.state_version = version;
        return extractor->on_commit(record).has_value();
    }

    [[nodiscard]] const cy::render::RenderSnapshot& published() const noexcept {
        return *buffer.readable();
    }

    cy::ecs::World world;
    cy::scene::SceneTree tree;
    bool ok = false;
    cy::scene::SceneComponents scene;
    RenderComponents render;
    cy::render::SnapshotBuffer buffer;
    alignas(SnapshotExtractor) unsigned char storage[sizeof(SnapshotExtractor)]{};
    SnapshotExtractor* extractor = nullptr;
};

/// A surface query that resolves a draw's mesh through the scene index — which is what "the runtime
/// draws what a node references" reduces to when the plumbing exists.
cy::Span<const DrawSurface> surfaces_from_index(const VisibleInstance& instance,
                                                void* user) noexcept {
    static thread_local DrawSurface surface;
    const auto* index = static_cast<const SceneIndex*>(user);
    const SceneIndex::Surface found = index->surface_of(instance.slot);
    surface = DrawSurface{};
    surface.mesh = found.mesh.index();
    surface.material = found.material.index();
    surface.blend = cy::render::BlendMode::Opaque;
    return {&surface, 1};
}

}  // namespace

CY_TEST_CASE("the assembly refuses a description that would render nothing") {
    FrameAssembly assembly(allocator());
    AssemblyDescription description = make_description();

    description.width = 0;
    CY_CHECK_FALSE(assembly.initialize(description).has_value());

    description = make_description();
    description.far_plane = std::numeric_limits<f32>::infinity();
    CY_CHECK_FALSE(assembly.initialize(description).has_value());

    description = make_description();
    description.material_capacity = 0;
    CY_CHECK_FALSE(assembly.initialize(description).has_value());

    // And it refuses to assemble at all before it is initialized, rather than declaring an empty
    // frame that compiles.
    SpatialIndex index(allocator());
    RenderGraph graph(allocator());
    AssemblyReport report;
    CY_CHECK_FALSE(
        assembly.assemble(index, make_view({}), FrameSinks{}, graph, report).has_value());
}

CY_TEST_CASE("one frame reads a number out of every one of the eight modules") {
    FrameAssembly assembly(allocator());
    CY_REQUIRE(assembly.initialize(make_description()).has_value());

    SpatialIndex index(allocator());
    for (u32 which = 0; which < 12; ++which) {
        SpatialEntry entry;
        const f32 z = -5.0F - static_cast<f32>(which);
        entry.bounds = cy::Aabb::from_center_extents(Vec3{0.0F, 0.0F, z}, Vec3{0.5F, 0.5F, 0.5F});
        entry.stable_id = 100U + which;
        entry.radius = 0.9F;
        CY_REQUIRE(index.insert(entry).has_value());
    }

    const cy::render::LightDescription lights[] = {sun(1), point_light(Vec3{0.0F, 0.0F, -6.0F}, 2),
                                                   point_light(Vec3{2.0F, 0.0F, -8.0F}, 3)};
    const AssemblyView view = make_view({lights, 3});

    RenderGraph graph(allocator());
    AssemblyReport report;
    CY_REQUIRE(assembly.assemble(index, view, FrameSinks{}, graph, report).has_value());

    // cy::rendering-culling — the survivors.
    CY_CHECK_EQ(report.cull.tested, 12U);
    CY_CHECK_GT(report.cull.visible, 0U);
    // cy::rendering-forward — the draw list and the cluster assignment.
    CY_CHECK_EQ(report.draws, report.cull.visible);
    CY_CHECK_EQ(report.opaque, report.draws);
    // 320/32 by 180/32 tiles, rounded up, times the sixteen depth slices the config asked for.
    CY_CHECK_EQ(report.clusters.clusters, 10U * 6U * 16U);
    CY_CHECK_GT(report.clusters.elements, 0U);
    // cy::rendering-lighting — the records. Three lights in, three records out; only the two
    // punctual ones are clustered, because a directional light reaches every cluster.
    CY_CHECK_EQ(report.lights, 3U);
    // cy::rendering-post — the chain, in order, with its refusal clear.
    CY_CHECK_EQ(report.post_refusal, PostChainRefusal::None);
    CY_CHECK_GT(report.post_stages, 0U);
    CY_CHECK_EQ(report.post_stage[0], PostStage::AmbientOcclusion);
    // cy::rendering-shadows — the pages the frame asked the cache for. Two shadow-casting lights
    // times three clip levels; none is resident on the first frame.
    CY_CHECK_EQ(report.shadow_pages_requested, 9U);
    CY_CHECK_EQ(report.shadow_pages_resident, 0U);
    // cy::rendering-sky — the table, rebuilt on the first frame.
    CY_CHECK(report.sky_rebuilt);
    CY_CHECK(assembly.sky().built());
    // REGRESSION (M10). This is the SKY's own diffuse contribution to an upward-facing surface,
    // not the sun's — a clear sky at noon delivers several thousand lux of it against the sun's
    // hundred thousand — and the BAND is the assertion rather than "greater than zero": the check
    // read zero-or-more for a whole milestone while the frame was integrating the sky from the
    // CENTRE OF THE PLANET. See `update_sky()`, where the camera's world position is now converted
    // into the planet-centred one the sky's own frame is written in.
    CY_CHECK_GT(assembly.sky_irradiance().y, 2000.0F);
    CY_CHECK_LT(assembly.sky_irradiance().y, 100000.0F);
    // cy::rendering-temporal — one frame advanced, and jitter applied in one place.
    CY_CHECK_EQ(report.temporal_frame, 1U);
    // cy::rendering-material — the table the draws index, AND the comparison between the two. The
    // gate's sentence was "the material compiler fills a GPU material table nothing draws with";
    // `material_slots` alone would only prove the table exists. `draws_without_material` is the
    // join: every draw's slot was checked against the table's length. The default surface query
    // gives each instance its own slot, and there are fewer instances than the table's 32.
    CY_CHECK_EQ(report.material_slots, 32U);
    CY_CHECK_EQ(report.draws_without_material, 0U);
    CY_CHECK_EQ(report.material_slots_live, 0U);
    // And the frame itself: a temporal stage in the chain is what puts the prepass into
    // `DepthNormalVelocity` and allocates a velocity target. That is post/ deciding forward/'s
    // structure, which is the join this module exists to make.
    CY_CHECK_EQ(report.prepass, PrepassMode::DepthNormalVelocity);
    CY_CHECK(assembly.resources().velocity != kInvalidResource);
    CY_CHECK(assembly.resources().normal_roughness != kInvalidResource);
    CY_CHECK_GT(report.passes_declared, 10U);
    CY_REQUIRE(graph.status().has_value());
}

CY_TEST_CASE("a second frame finds its shadow pages resident and its sky table reused") {
    // The half of the frame that is STATE rather than a computation, and the half a suite that only
    // ever assembled one frame would never see.
    FrameAssembly assembly(allocator());
    CY_REQUIRE(assembly.initialize(make_description()).has_value());

    SpatialIndex index(allocator());
    SpatialEntry entry;
    entry.bounds = cy::Aabb::from_center_extents(Vec3{0.0F, 0.0F, -6.0F}, Vec3{0.5F, 0.5F, 0.5F});
    entry.stable_id = 7;
    entry.radius = 0.9F;
    CY_REQUIRE(index.insert(entry).has_value());

    const cy::render::LightDescription lights[] = {point_light(Vec3{0.0F, 0.0F, -6.0F}, 2)};
    const AssemblyView view = make_view({lights, 1});

    RenderGraph first(allocator());
    AssemblyReport a;
    CY_REQUIRE(assembly.assemble(index, view, FrameSinks{}, first, a).has_value());
    CY_CHECK_EQ(a.shadow_pages_resident, 0U);
    CY_CHECK(a.sky_rebuilt);

    // The cache has to be told a page was rendered before it counts as resident — a page that was
    // requested and never rasterised is still dirty, and reporting it otherwise would be the cache
    // lying about its own budget.
    for (cy::u8 level = 0; level < 3; ++level) {
        VirtualPage page;
        page.light_slot = 0;
        page.level = level;
        assembly.shadows().record_render(page, 0.02F);
    }

    RenderGraph second(allocator());
    AssemblyReport b;
    CY_REQUIRE(assembly.assemble(index, view, FrameSinks{}, second, b).has_value());
    CY_CHECK_EQ(b.shadow_pages_requested, 3U);
    CY_CHECK_EQ(b.shadow_pages_resident, 3U);
    // The sun has not moved, so the sky table is reused rather than integrated again.
    CY_CHECK_FALSE(b.sky_rebuilt);
    CY_CHECK_EQ(assembly.sky().stats().reuses, 1U);
    CY_CHECK_EQ(b.temporal_frame, 2U);
}

CY_TEST_CASE("the sky's irradiance is reused while the atmosphere, the eye and the sun hold") {
    // REGRESSION. The irradiance — the frame's ambient term, 32 directions integrated through the
    // atmosphere — was integrated again every frame though nothing it depends on had moved: 4.6 ms
    // of the 5.5 a frame of the RTS test map spent assembling, serially. It is now reused exactly
    // while its three inputs are exactly what they were, and integrated again the moment one moves.
    FrameAssembly assembly(allocator());
    CY_REQUIRE(assembly.initialize(make_description()).has_value());
    SpatialIndex index(allocator());
    const cy::render::LightDescription lights[] = {point_light(Vec3{0.0F, 0.0F, -6.0F}, 2)};
    AssemblyView view = make_view({lights, 1});

    RenderGraph first(allocator());
    AssemblyReport a;
    CY_REQUIRE(assembly.assemble(index, view, FrameSinks{}, first, a).has_value());
    CY_CHECK_FALSE(a.sky_irradiance_reused);
    const Vec3 integrated = assembly.sky_irradiance();

    RenderGraph second(allocator());
    AssemblyReport b;
    CY_REQUIRE(assembly.assemble(index, view, FrameSinks{}, second, b).has_value());
    CY_CHECK(b.sky_irradiance_reused);
    CY_CHECK(assembly.sky_irradiance() == integrated);

    // REGRESSION. The camera follows a walker over a hill, 3 m in 6 cm steps. The eye is held from
    // the planet's centre, where a float steps by half a metre: compared exactly, six of these
    // frames integrated the irradiance and two rebuilt the table, ten milliseconds each.
    for (u32 step = 0; step < 50; ++step) {
        view.cull.camera_position.y += 0.06F;
        RenderGraph climbing(allocator());
        AssemblyReport walked;
        CY_REQUIRE(assembly.assemble(index, view, FrameSinks{}, climbing, walked).has_value());
        CY_CHECK(walked.sky_irradiance_reused);
        CY_CHECK_FALSE(walked.sky_rebuilt);
    }

    // REGRESSION. The camera zooms out by 20 m: a rebuild of all of it was ten milliseconds of the
    // frame. The table is built over frames now, and the irradiance comes in the one that takes it.
    view.cull.camera_position.y += 20.0F;
    for (u32 step = 1; step <= cy::rendering::sky::kSkyFollowFrames; ++step) {
        const bool last = step == cy::rendering::sky::kSkyFollowFrames;
        RenderGraph zooming(allocator());
        AssemblyReport zoomed;
        CY_REQUIRE(assembly.assemble(index, view, FrameSinks{}, zooming, zoomed).has_value());
        CY_CHECK_EQ(zoomed.sky_rebuilt, last);
        CY_CHECK_EQ(zoomed.sky_irradiance_reused, !last);
    }

    // The camera is cut to far above: all of it at once.
    view.cull.camera_position.y += 200.0F;
    RenderGraph third(allocator());
    AssemblyReport c;
    CY_REQUIRE(assembly.assemble(index, view, FrameSinks{}, third, c).has_value());
    CY_CHECK_FALSE(c.sky_irradiance_reused);

    // The sun moves: integrated again, and the value it gives is the one a fresh frame gives.
    view.sun_direction = cy::normalize(Vec3{0.3F, 0.5F, 0.2F});
    RenderGraph fourth(allocator());
    AssemblyReport d;
    CY_REQUIRE(assembly.assemble(index, view, FrameSinks{}, fourth, d).has_value());
    CY_CHECK_FALSE(d.sky_irradiance_reused);
    FrameAssembly fresh(allocator());
    CY_REQUIRE(fresh.initialize(make_description()).has_value());
    RenderGraph fifth(allocator());
    AssemblyReport e;
    CY_REQUIRE(fresh.assemble(index, view, FrameSinks{}, fifth, e).has_value());
    CY_CHECK(fresh.sky_irradiance() == assembly.sky_irradiance());
    CY_CHECK_FALSE(assembly.sky_irradiance() == integrated);
}

CY_TEST_CASE("a post chain that cannot be built stops the frame instead of dropping a stage") {
    // "WHEN temporal antialiasing and temporal upscaling are both enabled" — they are alternatives
    // at the same step, and a frame that quietly picked one would be a project shipping without the
    // antialiasing somebody enabled.
    FrameAssembly assembly(allocator());
    AssemblyDescription description = make_description();
    description.post.temporal_antialiasing = true;
    description.post.temporal_upscaling = true;
    CY_REQUIRE(assembly.initialize(description).has_value());

    SpatialIndex index(allocator());
    RenderGraph graph(allocator());
    AssemblyReport report;
    CY_CHECK_FALSE(
        assembly.assemble(index, make_view({}), FrameSinks{}, graph, report).has_value());
    CY_CHECK_EQ(report.post_refusal, PostChainRefusal::BothTemporalStages);
    // Nothing was declared: a refusal is not a half-built frame.
    CY_CHECK_EQ(report.passes_declared, 0U);
}

CY_TEST_CASE("an authored mesh reaches the renderer and becomes a draw naming that mesh") {
    // THE CHAIN M8.a's ARTEFACT REPORT SAID WAS BROKEN, end to end and with nothing mocked:
    //
    //   MeshRenderer component -> SnapshotExtractor -> RenderSnapshot -> SceneIndex -> cull ->
    //   draw list -> a DrawItem whose surface names the mesh the node referenced.
    WorldFixture world;
    CY_REQUIRE(world.ok);

    const cy::ecs::Entity near_entity = world.spawn(Vec3{0.0F, 0.0F, -6.0F}, 11);
    const cy::ecs::Entity far_entity = world.spawn(Vec3{1.0F, 0.0F, -9.0F}, 12);
    const cy::ecs::Entity behind = world.spawn(Vec3{0.0F, 0.0F, 40.0F}, 13);
    CY_REQUIRE(near_entity.valid());
    CY_REQUIRE(far_entity.valid());
    CY_REQUIRE(behind.valid());
    CY_REQUIRE(world.commit(1));
    CY_REQUIRE_EQ(world.published().changed.size(), 3U);

    SceneIndex scene(allocator());
    SceneIndexReport applied;
    CY_REQUIRE(scene.apply(world.published(), 1.0F, applied).has_value());
    CY_CHECK_EQ(applied.inserted, 3U);
    CY_CHECK_EQ(scene.live(), 3U);

    FrameAssembly assembly(allocator());
    CY_REQUIRE(assembly.initialize(make_description()).has_value());

    FrameSinks sinks;
    sinks.surfaces = &surfaces_from_index;
    sinks.surfaces_user = &scene;

    const cy::render::LightDescription lights[] = {sun(1)};
    RenderGraph graph(allocator());
    AssemblyReport report;
    CY_REQUIRE(
        assembly.assemble(scene.index(), make_view({lights, 1}), sinks, graph, report).has_value());

    // The one behind the camera is culled; the two in front become draws.
    CY_CHECK_EQ(report.cull.tested, 3U);
    CY_CHECK_EQ(report.cull.rejected_by_frustum, 1U);
    CY_REQUIRE_EQ(report.draws, 2U);

    // AND THE DRAWS NAME THE MESHES THE NODES REFERENCED. Not "two draws happened" — the mesh
    // index in the sort key's own inputs is the handle the `MeshRenderer` carried, which is the
    // claim "the runtime draws what a node references" reduces to.
    // Resolved through the draw's STABLE ID and not through its slot: `DrawItem::instance_slot` is
    // the GPU scene's numbering, which a `SceneIndex` does not own and leaves at zero
    // (scene_index.h says so). The stable id is the one identity every stage of the chain carries
    // unchanged, which is the whole reason snapshot.h keys everything by it.
    bool saw_near = false;
    bool saw_far = false;
    for (const cy::render::DrawItem& item : assembly.layer(cy::render::SortLayer::Opaque)) {
        const SceneIndex::Surface surface = scene.surface_of(scene.slot_of(item.stable_id));
        saw_near = saw_near || surface.mesh.index() == 11U;
        saw_far = saw_far || surface.mesh.index() == 12U;
    }
    CY_CHECK(saw_near);
    CY_CHECK(saw_far);
    CY_CHECK_EQ(assembly.layer(cy::render::SortLayer::Opaque).size(), 2U);
    CY_CHECK_EQ(assembly.layer(cy::render::SortLayer::Transparent).size(), 0U);
}

CY_TEST_CASE("a caster outside the picture is drawn for the shadow map and for nothing else") {
    FrameAssembly assembly(allocator());
    CY_REQUIRE(assembly.initialize(make_description()).has_value());
    SpatialIndex index(allocator());
    // In front of the camera, behind it, and behind it on a layer that is not asked for.
    const f32 depth[3] = {-6.0F, 12.0F, 14.0F};
    for (u32 which = 0; which < 3; ++which) {
        SpatialEntry entry;
        entry.bounds =
            cy::Aabb::from_center_extents(Vec3{0.0F, 0.0F, depth[which]}, Vec3{0.5F, 0.5F, 0.5F});
        entry.stable_id = 100U + which;
        entry.radius = 0.9F;
        entry.layer_mask = which == 2 ? 2U : 1U;
        CY_REQUIRE(index.insert(entry).has_value());
    }
    const cy::render::LightDescription lights[] = {sun(1)};
    AssemblyView view = make_view({lights, 1});
    RenderGraph graph(allocator());
    AssemblyReport report;
    CY_REQUIRE(assembly.assemble(index, view, FrameSinks{}, graph, report).has_value());
    const u32 seen = report.draws;
    CY_CHECK_EQ(assembly.unseen_casters().size(), 0U);

    cy::rendering::ShadowCullView shadow;
    shadow.shadow_frustum = cy::Frustum::from_view_projection(
        cy::orthographic_reversed_z(-40.0F, 40.0F, -40.0F, 40.0F, -40.0F, 40.0F));
    shadow.layer_mask = 1U;
    shadow.tight = false;
    view.shadow_casters = &shadow;
    graph.reset();
    CY_REQUIRE(assembly.assemble(index, view, FrameSinks{}, graph, report).has_value());
    CY_CHECK_EQ(report.casters.casters, 2U);
    CY_REQUIRE_EQ(report.unseen_caster_draws, 1U);
    CY_REQUIRE_EQ(assembly.unseen_casters().size(), 1U);
    CY_CHECK_EQ(assembly.unseen_casters()[0].stable_id, 101U);
    // No camera pass gets it, and its record is there for the shadow pass to read.
    CY_CHECK_EQ(report.draws, seen);
    for (const cy::render::DrawItem& item : assembly.layer(cy::render::SortLayer::Opaque)) {
        CY_CHECK(item.stable_id != 101U);
    }
    CY_CHECK_EQ(assembly.draws().instances.size(), assembly.draws().items.size());
}

CY_TEST_CASE("each spot's casters are its own, and the frame's other lists are as they were") {
    FrameAssembly assembly(allocator());
    CY_REQUIRE(assembly.initialize(make_description()).has_value());
    SpatialIndex index(allocator());
    // In the picture, to its left, and far to its right, where only the second spot looks.
    const f32 across[3] = {0.0F, -30.0F, 60.0F};
    for (u32 which = 0; which < 3; ++which) {
        SpatialEntry entry;
        entry.bounds =
            cy::Aabb::from_center_extents(Vec3{across[which], 0.0F, -6.0F}, Vec3{0.5F, 0.5F, 0.5F});
        entry.stable_id = 100U + which;
        entry.gpu_slot = which;
        entry.radius = 0.9F;
        entry.layer_mask = 1U;
        CY_REQUIRE(index.insert(entry).has_value());
    }
    const auto looking_at = [](f32 left, f32 right) {
        cy::rendering::ShadowCullView shadow;
        shadow.shadow_frustum = cy::Frustum::from_view_projection(
            cy::orthographic_reversed_z(left, right, -4.0F, 4.0F, 0.1F, 40.0F));
        shadow.tight = false;
        return shadow;
    };
    const cy::render::LightDescription lights[] = {sun(1)};
    AssemblyView view = make_view({lights, 1});
    const cy::rendering::ShadowCullView sun_view = looking_at(-40.0F, 4.0F);
    view.shadow_casters = &sun_view;
    RenderGraph graph(allocator());
    AssemblyReport report;
    CY_REQUIRE(assembly.assemble(index, view, FrameSinks{}, graph, report).has_value());
    const u32 seen = report.draws;
    CY_REQUIRE_EQ(assembly.unseen_casters().size(), 1U);
    CY_CHECK_EQ(assembly.spot_casters().size(), 0U);
    CY_CHECK_FALSE(assembly.spot_casts(0, 0));

    const cy::rendering::ShadowCullView spots[2] = {looking_at(-4.0F, 4.0F),
                                                    looking_at(-40.0F, 70.0F)};
    view.spot_shadow_casters = {spots, 2};
    graph.reset();
    CY_REQUIRE(assembly.assemble(index, view, FrameSinks{}, graph, report).has_value());
    CY_CHECK_EQ(report.draws, seen);
    // The sun's list holds what it held, and the one draw nobody else has is once in the spots'.
    CY_REQUIRE_EQ(assembly.unseen_casters().size(), 1U);
    CY_CHECK_EQ(assembly.unseen_casters()[0].stable_id, 101U);
    CY_REQUIRE_EQ(assembly.spot_casters().size(), 1U);
    CY_CHECK_EQ(assembly.spot_casters()[0].stable_id, 102U);
    CY_CHECK_EQ(assembly.draws().instances.size(), assembly.draws().items.size());
    CY_CHECK(assembly.spot_casts(0, 0));
    CY_CHECK_FALSE(assembly.spot_casts(1, 0));
    CY_CHECK_FALSE(assembly.spot_casts(2, 0));
    for (u32 slot = 0; slot < 3U; ++slot) {
        CY_CHECK(assembly.spot_casts(slot, 1));
    }
    CY_CHECK_FALSE(assembly.spot_casts(99, 1));
}

CY_TEST_CASE("a cascade of the sun draws what casts into it, out of the frame's own lists") {
    FrameAssembly assembly(allocator());
    CY_REQUIRE(assembly.initialize(make_description()).has_value());
    SpatialIndex index(allocator());
    // In the picture, and outside it on either side.
    const f32 across[3] = {0.0F, -30.0F, 30.0F};
    for (u32 which = 0; which < 3; ++which) {
        SpatialEntry entry;
        entry.bounds =
            cy::Aabb::from_center_extents(Vec3{across[which], 0.0F, -6.0F}, Vec3{0.5F, 0.5F, 0.5F});
        entry.stable_id = 100U + which;
        entry.gpu_slot = which;
        entry.radius = 0.9F;
        entry.layer_mask = 1U;
        CY_REQUIRE(index.insert(entry).has_value());
    }
    const auto looking_at = [](f32 left, f32 right) {
        cy::rendering::ShadowCullView shadow;
        shadow.shadow_frustum = cy::Frustum::from_view_projection(
            cy::orthographic_reversed_z(left, right, -4.0F, 4.0F, 0.1F, 40.0F));
        shadow.tight = false;
        return shadow;
    };
    const cy::render::LightDescription lights[] = {sun(1)};
    AssemblyView view = make_view({lights, 1});
    const cy::rendering::ShadowCullView sun_view = looking_at(-40.0F, 40.0F);
    view.shadow_casters = &sun_view;
    RenderGraph graph(allocator());
    AssemblyReport report;
    CY_REQUIRE(assembly.assemble(index, view, FrameSinks{}, graph, report).has_value());
    const u32 seen = report.draws;
    CY_REQUIRE_EQ(assembly.unseen_casters().size(), 2U);
    CY_CHECK_FALSE(assembly.cascade_casts(0, 0));

    const cy::rendering::ShadowCullView cascades[2] = {looking_at(-4.0F, 4.0F),
                                                       looking_at(-40.0F, 4.0F)};
    view.sun_cascade_casters = {cascades, 2};
    const cy::rendering::ShadowCullView spot = looking_at(20.0F, 40.0F);
    view.spot_shadow_casters = {&spot, 1};
    graph.reset();
    CY_REQUIRE(assembly.assemble(index, view, FrameSinks{}, graph, report).has_value());
    // No draw is added for a cascade: what casts into one casts into the world's map.
    CY_CHECK_EQ(report.draws, seen);
    CY_CHECK_EQ(assembly.unseen_casters().size(), 2U);
    const bool drawn[3][2] = {{true, true}, {false, true}, {false, false}};
    for (u32 slot = 0; slot < 3U; ++slot) {
        CY_CHECK_EQ(assembly.cascade_casts(slot, 0), drawn[slot][0]);
        CY_CHECK_EQ(assembly.cascade_casts(slot, 1), drawn[slot][1]);
        // The spots' views are not the cascades'.
        CY_CHECK_EQ(assembly.spot_casts(slot, 0), slot == 2U);
    }
}

CY_TEST_CASE("the sun's map of the world leaves out what only a cascade's reader sees") {
    FrameAssembly assembly(allocator());
    CY_REQUIRE(assembly.initialize(make_description()).has_value());
    SpatialIndex index(allocator());
    // In the picture and near, near and behind the camera, and far behind it.
    const f32 depth[3] = {-6.0F, 6.0F, 38.0F};
    for (u32 which = 0; which < 3; ++which) {
        SpatialEntry entry;
        entry.bounds =
            cy::Aabb::from_center_extents(Vec3{0.0F, 0.0F, depth[which]}, Vec3{0.5F, 0.5F, 0.5F});
        entry.stable_id = 100U + which;
        entry.gpu_slot = which;
        entry.radius = 0.9F;
        entry.layer_mask = 1U;
        CY_REQUIRE(index.insert(entry).has_value());
    }
    cy::rendering::ShadowCullView world;
    world.shadow_frustum = cy::Frustum::from_view_projection(
        cy::orthographic_reversed_z(-40.0F, 40.0F, -40.0F, 40.0F, -40.0F, 40.0F));
    world.light_direction = Vec3{0.0F, -1.0F, 0.0F};
    world.tight = false;
    const cy::rendering::ShadowCullView cascade = world;
    const cy::render::LightDescription lights[] = {sun(1)};
    AssemblyView view = make_view({lights, 1});
    view.shadow_casters = &world;
    view.sun_cascade_casters = {&cascade, 1};
    RenderGraph graph(allocator());
    AssemblyReport report;
    CY_REQUIRE(assembly.assemble(index, view, FrameSinks{}, graph, report).has_value());
    const u32 seen = report.draws;
    CY_CHECK_EQ(report.unseen_caster_draws, 2U);
    for (u32 slot = 0; slot < 3U; ++slot) {
        CY_CHECK(assembly.sun_world_casts(slot));
    }

    // Now nobody nearer than twenty metres reads the world's map.
    world.read_beyond = 20.0F;
    world.floor = -1.0F;
    graph.reset();
    CY_REQUIRE(assembly.assemble(index, view, FrameSinks{}, graph, report).has_value());
    CY_CHECK_EQ(report.draws, seen);
    // The near one behind the camera is still a draw, once, and the cascade's alone.
    CY_CHECK_EQ(report.unseen_caster_draws, 2U);
    CY_CHECK_EQ(assembly.unseen_casters().size(), 2U);
    const bool far[3] = {false, false, true};
    for (u32 slot = 0; slot < 3U; ++slot) {
        CY_CHECK_EQ(assembly.sun_world_casts(slot), far[slot]);
        CY_CHECK(assembly.cascade_casts(slot, 0));
    }
}

CY_TEST_CASE("a frame may have a hundred shadow views, and each has its own casters") {
    // One caster a view, side by side behind the camera: a lamp has six views, and a frame 32
    // lamps.
    constexpr u32 kViews = 100;
    FrameAssembly assembly(allocator());
    CY_REQUIRE(assembly.initialize(make_description()).has_value());
    SpatialIndex index(allocator());
    cy::rendering::ShadowCullView views[kViews];
    for (u32 which = 0; which < kViews; ++which) {
        const f32 across = static_cast<f32>(which) * 2.0F;
        SpatialEntry entry;
        entry.bounds =
            cy::Aabb::from_center_extents(Vec3{across, 0.0F, -6.0F}, Vec3{0.5F, 0.5F, 0.5F});
        entry.stable_id = 100U + which;
        entry.gpu_slot = which;
        entry.radius = 0.9F;
        entry.layer_mask = 1U;
        CY_REQUIRE(index.insert(entry).has_value());
        views[which].shadow_frustum = cy::Frustum::from_view_projection(
            cy::orthographic_reversed_z(across - 0.4F, across + 0.4F, -4.0F, 4.0F, 0.1F, 40.0F));
        views[which].tight = false;
    }
    AssemblyView view = make_view({});
    view.spot_shadow_casters = {views, kViews};
    RenderGraph graph(allocator());
    AssemblyReport report;
    CY_REQUIRE(assembly.assemble(index, view, FrameSinks{}, graph, report).has_value());
    u32 wrong = 0;
    for (u32 slot = 0; slot < kViews; ++slot) {
        for (u32 which = 0; which < kViews; ++which) {
            wrong += assembly.spot_casts(slot, which) == (slot == which) ? 0U : 1U;
        }
    }
    CY_CHECK_EQ(wrong, 0U);
    CY_CHECK_FALSE(assembly.spot_casts(0, kViews));
}

CY_TEST_CASE("the assembled frame compiles and executes on a device") {
    // The null backend, so this runs on a machine with no GPU. `src/rendering/assembly/tests/
    // test_assembly_device.cpp` runs the same frame on Vulkan with validation on; this one is what
    // makes "the frame executes" a claim every developer's machine checks.
    (void)cy::rhi::null::register_null_backend();
    cy::rhi::DeviceDescription device_description;
    device_description.application_name = "cy_test_integration_render_assembly";
    cy::rhi::BackendSelection selection{};
    const auto device = cy::rhi::create_device(allocator(), "null", device_description, selection);
    CY_REQUIRE(device.has_value());

    // THE ASSEMBLY IS SCOPED INSIDE THE DEVICE'S LIFETIME, for the executor's reason below: since
    // the assembly began owning two temporal history images it destroys them THROUGH THE DEVICE in
    // its destructor, and this case used to destroy the device first — a use after free that
    // crashed the suite on every run from `6514c3d` on and took the five cases after it with it.
    {
        FrameAssembly assembly(allocator());
        CY_REQUIRE(assembly.initialize(make_description()).has_value());
        CY_REQUIRE(assembly.attach_device(*device.value()).has_value());

        SpatialIndex index(allocator());
        for (u32 which = 0; which < 4; ++which) {
            SpatialEntry entry;
            entry.bounds = cy::Aabb::from_center_extents(Vec3{static_cast<f32>(which), 0.0F, -6.0F},
                                                         Vec3{0.5F, 0.5F, 0.5F});
            entry.stable_id = 200U + which;
            entry.radius = 0.9F;
            CY_REQUIRE(index.insert(entry).has_value());
        }
        const cy::render::LightDescription lights[] = {sun(1),
                                                       point_light(Vec3{0.0F, 0.0F, -6.0F}, 2)};

        RenderGraph graph(allocator());
        AssemblyReport report;
        CY_REQUIRE(assembly.assemble(index, make_view({lights, 2}), FrameSinks{}, graph, report)
                       .has_value());

        {
            // INSIDE A DEVICE FRAME. The executor acquires its command buffer from the device's
            // current frame, so the host's `begin_frame`/`end_frame` bracket is the caller's — see
            // `execute()`.
            //
            // AND INSIDE A SCOPE THAT CLOSES BEFORE THE DEVICE DOES: `~GraphExecutor` releases the
            // views it realised, through the device. An executor outliving its device is a use
            // after free, and it is a crash in a destructor, which is the shape that reads as a
            // test harness bug rather than as the ordering mistake it is.
            CY_REQUIRE(device.value()->begin_frame().has_value());
            GraphExecutor executor(allocator(), *device.value());
            CY_REQUIRE(assembly.execute(executor, graph, report).has_value());
            CY_CHECK(device.value()->end_frame().has_value());
        }
        CY_CHECK(report.executed);
        CY_CHECK_GT(report.execution.passes_recorded, 0U);
        CY_CHECK_GT(report.execution.submits, 0U);
        // A frame that allocated nothing is a frame with no targets. The graph's own aliasing
        // figure is what says the transient set was real.
        CY_CHECK_GT(report.execution.transient_bytes, 0U);

        CY_REQUIRE(device.value()->wait_idle().has_value());
    }
    cy::rhi::destroy_device(allocator(), device.value());
}

CY_TEST_CASE("a draw whose material is past the end of the table is counted, not hidden") {
    // The other side of the join, and the reason it is a counter rather than a refusal: a draw with
    // an out-of-range slot shades with slot zero on the device — the descriptor's length is what
    // decides — so it is a frame with one object wrongly shaded, not a frame that must not render.
    // A frame that never compared the two would report the same numbers either way, which is
    // exactly the state M7's gate found.
    FrameAssembly assembly(allocator());
    AssemblyDescription description = make_description();
    description.material_capacity = 4;
    CY_REQUIRE(assembly.initialize(description).has_value());

    SpatialIndex index(allocator());
    for (u32 which = 0; which < 6; ++which) {
        SpatialEntry entry;
        entry.bounds = cy::Aabb::from_center_extents(
            Vec3{0.0F, 0.0F, -5.0F - static_cast<f32>(which)}, Vec3{0.5F, 0.5F, 0.5F});
        entry.stable_id = 500U + which;
        entry.radius = 0.9F;
        CY_REQUIRE(index.insert(entry).has_value());
    }

    // The default surface query gives instance i material slot i, so the two beyond the table's
    // four are the two the count must find.
    RenderGraph graph(allocator());
    AssemblyReport report;
    CY_REQUIRE(assembly.assemble(index, make_view({}), FrameSinks{}, graph, report).has_value());
    CY_CHECK_EQ(report.draws, 6U);
    CY_CHECK_EQ(report.material_slots, 4U);
    CY_CHECK_EQ(report.draws_without_material, 2U);

    // And a table with slots allocated in it reports them, so `material_slots_live` is the render
    // server's number and not the description's.
    CY_REQUIRE(assembly.materials().allocate().has_value());
    CY_REQUIRE(assembly.materials().allocate().has_value());
    RenderGraph second(allocator());
    AssemblyReport again;
    CY_REQUIRE(assembly.assemble(index, make_view({}), FrameSinks{}, second, again).has_value());
    CY_CHECK_EQ(again.material_slots_live, 2U);
    // Two slots were written, so the frame has a material upload interval to transfer.
    CY_CHECK_GT(again.material_upload_size, 0U);
}

// ================================================================================================
// THE PICTURE'S OWN PROVENANCE. M11.c tasks 3.2 and 3.4.
// ================================================================================================
//
// The two cases below are what `m11c:frame-passes-through-post` runs, and they are written as
// COMPARISONS rather than as searches, because this project has shipped seven criteria that could
// not go red and the ones about a picture are the easiest of all to fake. Each assembles a frame,
// EXECUTES it, asks the frame for its own stage list, and then assembles the SAME frame with the
// thing under test removed and requires the two answers to differ.
//
// A note on what is deliberately NOT asserted: no image is compared. The M11.c design refuses a
// golden-image test of a tonemapped still — "a tolerance wide enough to survive a second GPU would
// not detect a changed picture either" — and what replaces it is exactly this: the provenance, the
// difference, and the caption checked against the frame.

namespace {

/// A frame assembled and executed through the null backend, so both cases below observe a frame
/// that RAN rather than one that was described.
/// Owns the device and destroys it LAST: it is declared first in `ExecutedFrame`, so it outlives
/// the assembly, whose destructor releases its temporal history images through the device.
struct OwnedDevice {
    OwnedDevice() noexcept = default;
    ~OwnedDevice() {
        if (device != nullptr) {
            cy::rhi::destroy_device(allocator(), device);
        }
    }
    OwnedDevice(const OwnedDevice&) = delete;
    OwnedDevice& operator=(const OwnedDevice&) = delete;

    cy::rhi::Device* device = nullptr;
};

struct ExecutedFrame {
    explicit ExecutedFrame(cy::Allocator& alloc) noexcept : assembly(alloc), graph(alloc) {}

    [[nodiscard]] bool run(const AssemblyDescription& description) noexcept {
        (void)cy::rhi::null::register_null_backend();
        cy::rhi::DeviceDescription device_description;
        device_description.application_name = "cy_test_integration_render_assembly";
        cy::rhi::BackendSelection selection{};
        auto opened = cy::rhi::create_device(allocator(), "null", device_description, selection);
        if (!opened) {
            return false;
        }
        owned.device = opened.value();
        device = owned.device;
        if (!assembly.initialize(description) || !assembly.attach_device(*device)) {
            return false;
        }
        SpatialIndex index(allocator());
        for (u32 which = 0; which < 3; ++which) {
            SpatialEntry entry;
            entry.bounds = cy::Aabb::from_center_extents(Vec3{static_cast<f32>(which), 0.0F, -6.0F},
                                                         Vec3{0.5F, 0.5F, 0.5F});
            entry.stable_id = 900U + which;
            entry.radius = 0.9F;
            if (!index.insert(entry)) {
                return false;
            }
        }
        const cy::render::LightDescription lights[] = {sun(1)};
        if (!assembly.assemble(index, make_view({lights, 1}), FrameSinks{}, graph, report)) {
            return false;
        }
        if (!device->begin_frame()) {
            return false;
        }
        {
            GraphExecutor executor(allocator(), *device);
            const bool executed = assembly.execute(executor, graph, report).has_value();
            const bool ended = device->end_frame().has_value();
            if (!executed || !ended) {
                return false;
            }
        }
        return device->wait_idle().has_value();
    }

    ~ExecutedFrame() = default;

    ExecutedFrame(const ExecutedFrame&) = delete;
    ExecutedFrame& operator=(const ExecutedFrame&) = delete;

    OwnedDevice owned;
    FrameAssembly assembly;
    RenderGraph graph;
    AssemblyReport report;
    cy::rhi::Device* device = nullptr;
};

/// The provenance a capture recipe fills in: pinned arbiter, a measured exposure, the medium
/// preset. Nothing here is the stage list.
[[nodiscard]] CaptureProvenance publication_provenance() noexcept {
    CaptureProvenance provenance;
    provenance.title = "integration.render_assembly";
    provenance.arbiter_pinned = true;
    provenance.purpose = CapturePurpose::Publication;
    provenance.ev100 = 12.5F;
    provenance.quality = post_quality_preset(QualityLevel::Medium);
    return provenance;
}

}  // namespace

CY_TEST_CASE("the frame passes through tone mapping, and says so itself") {
    AssemblyDescription description = make_description();
    description.post.bloom = true;
    description.post.colour_grading = true;

    ExecutedFrame frame(allocator());
    CY_REQUIRE(frame.run(description));
    CY_REQUIRE(frame.report.executed);

    // 1. THE FRAME EMITS THE LIST, and it is refused for a frame that did not run — which is what
    //    stops a stage list from being published for a picture that does not exist.
    AssemblyReport unexecuted;
    CY_CHECK_EQ(capture_refusal(unexecuted, publication_provenance()),
                CaptureRefusal::FrameNotExecuted);

    const auto manifest = capture_manifest(description, frame.report, publication_provenance());
    CY_REQUIRE(manifest.has_value());
    CY_CHECK(manifest->ran(PostStage::Tonemap));
    CY_CHECK(manifest->ran(PostStage::ExposureApply));
    CY_CHECK(manifest->ran(PostStage::OutputEncoding));

    // 2. IN THE SPECIFICATION'S ORDER AND NOT IN THE ONE A CAPTION WOULD GUESS. Exposure before
    //    tonemapping, grading after it, and the colour space flipping at exactly that boundary.
    CY_CHECK_LT(manifest->position_of(PostStage::ExposureApply),
                manifest->position_of(PostStage::Tonemap));
    CY_CHECK_LT(manifest->position_of(PostStage::Tonemap),
                manifest->position_of(PostStage::ColourGrading));
    CY_CHECK_EQ(manifest->stages[manifest->position_of(PostStage::Bloom)].space,
                ColourSpace::SceneReferred);
    CY_CHECK_EQ(manifest->stages[manifest->position_of(PostStage::ColourGrading)].space,
                ColourSpace::DisplayReferred);

    // 3. THE PICTURE COMES OUT OF THE CHAIN. `ForwardFrame` declares the Composite blit ONLY when
    //    the composite did not already write the output — "with post-processing on, tonemapping
    //    writes the swapchain image and this pass does not exist". So the presence of the post pass
    //    and the ABSENCE of the blit is the frame saying the published image passed through it.
    CY_CHECK_NE(frame.assembly.frame().pass_of(FramePassKind::PostProcess), kInvalidPass);
    CY_CHECK_EQ(frame.assembly.frame().pass_of(FramePassKind::Composite), kInvalidPass);

    // 4. AND THE COMPARISON, because a frame that always looks like this proves nothing. The same
    //    frame with post switched OFF routes its picture through the blit instead, and has no post
    //    pass at all. Two answers, and they differ.
    ForwardFrame bare(allocator());
    RenderGraph bare_graph(allocator());
    FrameDescription bare_description;
    bare_description.width = kWidth;
    bare_description.height = kHeight;
    bare_description.features.post_process = false;
    CY_REQUIRE(bare.build(bare_graph, bare_description).has_value());
    CY_CHECK_EQ(bare.pass_of(FramePassKind::PostProcess), kInvalidPass);
    CY_CHECK_NE(bare.pass_of(FramePassKind::Composite), kInvalidPass);

    // 5. THE CAPTION IS CHECKED AGAINST THE MANIFEST, IN BOTH DIRECTIONS. A caption claiming a
    //    stage the frame ran is confirmed; one claiming a stage it did not is refused NAMING the
    //    stage, rather than the difference resting on a reader's judgement.
    const CaptionCheck honest =
        check_caption(*manifest, "Tone mapping and colour grading, captured through the frame.");
    CY_CHECK(honest.ok());
    CY_CHECK_EQ(honest.claimed, 2U);
    CY_CHECK_EQ(honest.confirmed, 2U);

    const CaptionCheck overclaimed =
        check_caption(*manifest, "Tone mapping, colour grading and depth of field.");
    CY_CHECK_FALSE(overclaimed.ok());
    CY_CHECK_EQ(overclaimed.missing, PostStage::DepthOfField);

    // 6. AND THE TEXT PUBLISHED BESIDE THE PICTURE IS THE MANIFEST'S OWN.
    char text[2048] = {};
    const auto written = write_capture_manifest(*manifest, text, sizeof(text));
    CY_REQUIRE(written.has_value());
    CY_CHECK_GT(*written, 0U);
    CY_CHECK(std::strstr(text, "Tonemap") != nullptr);
    CY_CHECK(std::strstr(text, "arbiter pinned") != nullptr);

    // 7. A PUBLICATION CAPTURE IS REFUSED WHILE THE ARBITER IS FREE TO DEGRADE THE FRAME, which is
    //    the specification's own third scenario and the difference between an authored frame and
    //    one the arbiter chose not to render.
    CaptureProvenance unpinned = publication_provenance();
    unpinned.arbiter_pinned = false;
    CY_CHECK_EQ(capture_refusal(frame.report, unpinned), CaptureRefusal::ArbiterUnpinned);
    CY_CHECK_FALSE(capture_manifest(description, frame.report, unpinned).has_value());
    // The same frame is a legitimate DIAGNOSTIC capture. The refusal is about the claim, not the
    // numbers.
    unpinned.purpose = CapturePurpose::Diagnostic;
    CY_CHECK(capture_manifest(description, frame.report, unpinned).has_value());
}

CY_TEST_CASE("the frame passes through anti-aliasing, and the structure under it agrees") {
    // TEMPORAL ANTI-ALIASING IS THE ONE THAT CHANGES THE FRAME'S SHAPE, which is why it is the one
    // a manifest alone cannot certify: a temporal stage in a frame whose prepass produced no
    // velocity is a stage reading a target that was never allocated. So this case asserts the
    // stage AND the structure, and then asserts that removing the stage removes the structure.
    AssemblyDescription with = make_description();
    with.post.temporal_antialiasing = true;
    with.pin_jitter = true;
    with.pinned_jitter_index = 0;

    ExecutedFrame antialiased(allocator());
    CY_REQUIRE(antialiased.run(with));

    const auto manifest = capture_manifest(with, antialiased.report, publication_provenance());
    CY_REQUIRE(manifest.has_value());
    CY_CHECK(manifest->ran(PostStage::TemporalAntiAliasing));
    CY_CHECK_EQ(manifest->stages[manifest->position_of(PostStage::TemporalAntiAliasing)].step, 5U);
    CY_CHECK_EQ(manifest->prepass, PrepassMode::DepthNormalVelocity);
    CY_CHECK(manifest->velocity_written);
    CY_CHECK_NE(antialiased.assembly.resources().velocity, kInvalidResource);
    CY_CHECK_NE(antialiased.assembly.frame().pass_of(FramePassKind::Temporal), kInvalidPass);

    // DETERMINISM AND CAPTURE, which is the requirement a beauty shot is most tempted to skip: the
    // sequence is PINNED, so the same frame index gives the same sub-pixel offset on every run.
    CY_CHECK(manifest->jitter_pinned);

    // AND THE COMPARISON. The same description with the stage removed: no TAA in the list, a
    // depth-only prepass, and NO VELOCITY TARGET AT ALL — "their passes SHALL be absent from the
    // graph and their targets unallocated". If these two frames were the same, nothing in this
    // suite would be measuring anti-aliasing.
    AssemblyDescription without = with;
    without.post.temporal_antialiasing = false;

    ExecutedFrame aliased(allocator());
    CY_REQUIRE(aliased.run(without));
    const auto bare = capture_manifest(without, aliased.report, publication_provenance());
    CY_REQUIRE(bare.has_value());
    CY_CHECK_FALSE(bare->ran(PostStage::TemporalAntiAliasing));
    // NOT `DepthOnly`: `make_description()` leaves ambient occlusion on, which asks for normals.
    // The claim is the narrower and truer one — the prepass stopped producing VELOCITY, which is
    // what the temporal stage was the only consumer of.
    CY_CHECK_NE(bare->prepass, PrepassMode::DepthNormalVelocity);
    CY_CHECK_FALSE(bare->velocity_written);
    CY_CHECK_EQ(aliased.assembly.resources().velocity, kInvalidResource);
    CY_CHECK_EQ(aliased.assembly.frame().pass_of(FramePassKind::Temporal), kInvalidPass);
    CY_CHECK_LT(bare->stage_count, manifest->stage_count);

    // AND THE CAPTION IS REFUSED FOR THE FRAME THAT DID NOT ANTI-ALIAS. This is the failure the
    // whole mechanism exists for: the same sentence under two pictures, true of one and false of
    // the other, and the check tells them apart.
    CY_CHECK(check_caption(*manifest, "1080p, tone mapped, with anti-aliasing.").ok());
    const CaptionCheck wrong = check_caption(*bare, "1080p, tone mapped, with anti-aliasing.");
    CY_CHECK_FALSE(wrong.ok());
    CY_CHECK_EQ(wrong.missing, PostStage::TemporalAntiAliasing);
}

CY_TEST_CASE("a chain with no temporal stage draws an UNJITTERED frame, and one with it does not") {
    // THE REGRESSION. The assembly registered its temporal consumer as needing jitter whatever the
    // chain held, so a frame with no temporal stage was drawn up to half a pixel off — a different
    // half pixel every frame — with nothing to resolve it. `AssemblyReport::jitter` documents zero
    // for exactly this frame; the report now agrees with its own comment.
    AssemblyDescription without = make_description();
    without.post.temporal_antialiasing = false;
    ExecutedFrame aliased(allocator());
    CY_REQUIRE(aliased.run(without));
    CY_CHECK_FALSE(aliased.assembly.temporal().jitter().enabled());
    CY_CHECK_EQ(aliased.report.jitter.x, 0.0F);
    CY_CHECK_EQ(aliased.report.jitter.y, 0.0F);

    // The control: the same frame WITH the stage is jittered, or this case measures nothing.
    ExecutedFrame antialiased(allocator());
    CY_REQUIRE(antialiased.run(make_description()));
    CY_CHECK(antialiased.assembly.temporal().jitter().enabled());
    CY_CHECK_GT(std::fabs(antialiased.report.jitter.x) + std::fabs(antialiased.report.jitter.y),
                0.0F);
}

namespace {

void record_nothing(const PassContext& /*context*/, void* /*user*/) noexcept {}

}  // namespace

CY_TEST_CASE(
    "the temporal history is imported as what the last frame left it in, never discarded") {
    // THE REGRESSION. Both history images were imported as `ImageUse::Undefined` on every frame,
    // and `rhi/types.h` defines that use as "contents are discarded" — so the barrier the graph
    // derived told the device it could throw away the one image the resolve exists to read. A
    // driver that happens to keep the bytes shows nothing, which is why this is asserted on the
    // graph's own record of the import rather than on a picture.
    (void)cy::rhi::null::register_null_backend();
    cy::rhi::DeviceDescription device_description;
    device_description.application_name = "cy_test_integration_render_assembly";
    cy::rhi::BackendSelection selection{};
    const auto device = cy::rhi::create_device(allocator(), "null", device_description, selection);
    CY_REQUIRE(device.has_value());
    {
        FrameAssembly assembly(allocator());
        CY_REQUIRE(assembly.initialize(make_description()).has_value());
        CY_REQUIRE(assembly.attach_device(*device.value()).has_value());

        SpatialIndex index(allocator());
        SpatialEntry entry;
        entry.bounds =
            cy::Aabb::from_center_extents(Vec3{0.0F, 0.0F, -6.0F}, Vec3{0.5F, 0.5F, 0.5F});
        entry.stable_id = 700U;
        entry.radius = 0.9F;
        CY_REQUIRE(index.insert(entry).has_value());
        const cy::render::LightDescription lights[] = {sun(1)};

        // A temporal stage with a recorder, which is what makes the history a history: without
        // one the assembly declares the stage and never marks anything written.
        FrameSinks sinks;
        sinks.passes[static_cast<cy::usize>(FramePassKind::Temporal)] =
            FramePassCallback{&record_nothing, nullptr};

        cy::rhi::ImageUse previous[3] = {};
        cy::rhi::ImageUse current[3] = {};
        for (u32 frame = 0; frame < 3; ++frame) {
            RenderGraph graph(allocator());
            AssemblyReport report;
            CY_REQUIRE(
                assembly.assemble(index, make_view({lights, 1}), sinks, graph, report).has_value());
            CY_REQUIRE_NE(assembly.resources().temporal_previous, kInvalidResource);
            previous[frame] = graph.resource(assembly.resources().temporal_previous).initial_use;
            current[frame] = graph.resource(assembly.resources().temporal_history).initial_use;
            CY_REQUIRE(device.value()->begin_frame().has_value());
            {
                GraphExecutor executor(allocator(), *device.value());
                CY_REQUIRE(assembly.execute(executor, graph, report).has_value());
            }
            CY_REQUIRE(device.value()->end_frame().has_value());
        }
        // The first frame has written nothing yet, so discarding is the truth there.
        CY_CHECK_EQ(previous[0], cy::rhi::ImageUse::Undefined);
        // Every frame after it reads the image the frame before it WROTE and the post pass
        // SAMPLED, and says so to the graph.
        CY_CHECK_EQ(previous[1], cy::rhi::ImageUse::SampledRead);
        CY_CHECK_EQ(previous[2], cy::rhi::ImageUse::SampledRead);
        // The image a frame writes is last frame's previous one, which the resolve sampled.
        CY_CHECK_EQ(current[1], cy::rhi::ImageUse::SampledRead);
        CY_CHECK_EQ(current[2], cy::rhi::ImageUse::SampledRead);
        CY_REQUIRE(device.value()->wait_idle().has_value());
    }
    cy::rhi::destroy_device(allocator(), device.value());
}

CY_TEST_CASE("a frame lent a job system integrates its sky on it, and gets the serial bits") {
    // REGRESSION (M11.c, `m11a:world-budget-on-a-device`). `update_sky()` rebuilds the sky view
    // table and the ambient irradiance whenever the sun or the eye moves, and it did both on the
    // assembling thread: about 1 500 atmosphere ray marches a frame, measured at 4.7 ms of
    // `samples/10-world`'s 7.5 ms submit band on the RTX 5060 host, and doubling to the band's
    // single-frame spikes when a loaded host slowed that thread. The world demo's camera and sun
    // move every frame, so no cache could have saved it; spreading it over the frame's workers did.
    //
    // Two claims, and each one is the other's control. The lent assembly SUBMITS WORK to the job
    // system while it assembles — without it this is a frame that ignored the workers it was given
    // — and what it produces is bit-identical, frame by frame, to an assembly that was never lent
    // one.
    cy::jobs::JobSystem jobs;
    cy::jobs::JobSystemConfig config;
    config.worker_count = 4;
    config.task_slots_per_participant = 256;
    config.deque_capacity = 256;
    config.scratch_bytes_per_participant = cy::usize{64} * 1024;
    CY_REQUIRE(jobs.start(config).has_value());

    FrameAssembly serial(allocator());
    FrameAssembly lent(allocator());
    CY_REQUIRE(serial.initialize(make_description()).has_value());
    CY_REQUIRE(lent.initialize(make_description()).has_value());
    lent.set_jobs(&jobs);

    SpatialIndex index(allocator());
    const cy::render::LightDescription lights[] = {sun(1)};
    u32 rebuilt = 0;
    for (u32 frame = 0; frame < 3; ++frame) {
        // A camera climbing and a sun rising, as a flown day moves them: past both of the
        // table's reuse thresholds on every frame, so every frame integrates.
        AssemblyView view = make_view({lights, 1});
        view.cull.camera_position = Vec3{0.0F, 40.0F * static_cast<f32>(frame), 0.0F};
        view.sun_direction = normalize(Vec3{0.8F, 0.2F + (0.25F * static_cast<f32>(frame)), 0.1F});

        RenderGraph serial_graph(allocator());
        RenderGraph lent_graph(allocator());
        AssemblyReport serial_report;
        AssemblyReport lent_report;
        CY_REQUIRE(
            serial.assemble(index, view, FrameSinks{}, serial_graph, serial_report).has_value());
        const u64 submitted_before = jobs.stats().tasks_submitted;
        CY_REQUIRE(lent.assemble(index, view, FrameSinks{}, lent_graph, lent_report).has_value());
        CY_CHECK_GT(jobs.stats().tasks_submitted, submitted_before);

        CY_CHECK_EQ(lent_report.sky_rebuilt, serial_report.sky_rebuilt);
        rebuilt += lent_report.sky_rebuilt ? 1U : 0U;
        const Vec3 a = serial.sky_irradiance();
        const Vec3 b = lent.sky_irradiance();
        CY_CHECK_GT(a.y, 0.0F);
        CY_CHECK_EQ(b.x, a.x);
        CY_CHECK_EQ(b.y, a.y);
        CY_CHECK_EQ(b.z, a.z);
        const Vec3 up_serial = serial.sky().sample(Vec3{0.2F, 0.3F, 0.9F});
        const Vec3 up_lent = lent.sky().sample(Vec3{0.2F, 0.3F, 0.9F});
        CY_CHECK_EQ(up_lent.x, up_serial.x);
        CY_CHECK_EQ(up_lent.y, up_serial.y);
        CY_CHECK_EQ(up_lent.z, up_serial.z);
    }
    CY_CHECK_EQ(rebuilt, 3U);
    lent.set_jobs(nullptr);
    jobs.shutdown();
}

CY_TEST_CASE(
    "decals are assigned beside the lights as their own element type, in their own order") {
    // `rendering-lighting-and-shadows` — "Decals SHALL participate in cluster assignment as a
    // distinct element type". Before decals reached the frame the Decal header of every cluster was
    // empty whatever the view held, because nothing handed the assembly a decal.
    FrameAssembly assembly(allocator());
    CY_REQUIRE(assembly.initialize(make_description()).has_value());
    SpatialIndex index(allocator());

    cy::rendering::DecalInstance decals[3];
    const Vec3 centres[3] = {Vec3{0.0F, -1.0F, -6.0F}, Vec3{1.5F, -1.0F, -8.0F},
                             Vec3{-1.0F, -1.0F, -5.0F}};
    const cy::i32 orders[3] = {4, -2, 4};
    for (u32 which = 0; which < 3U; ++which) {
        decals[which].id = 10U - which;
        decals[which].center = centres[which];
        decals[which].half_extent = Vec3{0.5F, 0.5F, 0.1F};
        decals[which].axis_x = Vec3{1.0F, 0.0F, 0.0F};
        decals[which].axis_y = Vec3{0.0F, 0.0F, -1.0F};
        decals[which].axis_z = Vec3{0.0F, 1.0F, 0.0F};
        decals[which].sort_order = orders[which];
    }
    // Decal 2 is in no channel: counted, and in no list.
    decals[2].channels = 0;

    const cy::render::LightDescription lights[] = {point_light(Vec3{0.0F, 0.0F, -6.0F}, 2)};
    AssemblyView view = make_view({lights, 1});
    view.decals = cy::Span<const cy::rendering::DecalInstance>(decals, 3);
    RenderGraph graph(allocator());
    AssemblyReport report;
    CY_REQUIRE(assembly.assemble(index, view, FrameSinks{}, graph, report).has_value());

    CY_CHECK_EQ(report.decals, 3U);
    // Ascending sort order, ties on id: decal 1 (order -2), then decal 2 (order 4, id 8), then
    // decal 0 (order 4, id 10).
    const cy::Span<const u32> order = assembly.decal_order();
    CY_REQUIRE_EQ(order.size(), 3U);
    CY_CHECK_EQ(order[0], 1U);
    CY_CHECK_EQ(order[1], 2U);
    CY_CHECK_EQ(order[2], 0U);

    // Every decal list names ranks 0 and 2 — the two decals with a channel — ascending, and never
    // rank 1; the light lists name the light and nothing else.
    const cy::rendering::ClusterAssignment& clusters = assembly.clusters();
    u32 decal_entries = 0;
    bool saw[3] = {false, false, false};
    for (u32 cluster = 0; cluster < report.clusters.clusters; ++cluster) {
        const cy::rendering::ClusterHeader& light =
            clusters.headers[(cluster * cy::rendering::kClusterElementTypeCount) + 0U];
        const cy::rendering::ClusterHeader& decal =
            clusters.headers[(cluster * cy::rendering::kClusterElementTypeCount) + 1U];
        for (u32 entry = 0; entry < light.count; ++entry) {
            CY_CHECK_EQ(clusters.indices[light.offset + entry], 0U);
        }
        for (u32 entry = 0; entry < decal.count; ++entry) {
            const u32 rank = clusters.indices[decal.offset + entry];
            CY_CHECK_LT(rank, 3U);
            if (rank < 3U) {
                saw[rank] = true;
            }
            if (entry > 0U) {
                CY_CHECK_LT(clusters.indices[decal.offset + entry - 1U], rank);
            }
        }
        decal_entries += decal.count;
    }
    CY_CHECK_EQ(report.decal_assignments, decal_entries);
    CY_CHECK(saw[0]);
    CY_CHECK_FALSE(saw[1]);
    CY_CHECK(saw[2]);
}

namespace {

/// A stand-in for an upscaler's `FrameStageDeclaration`: one pass that writes what the frame hands
/// it, and a count of what it was told.
struct ProducedTemporal {
    ScreenSpaceStageInputs seen{};
    u32 executed = 0;
};

PassId declare_produced(RenderGraph& graph, const ScreenSpaceStageInputs& inputs,
                        void* user) noexcept {
    auto* producer = static_cast<ProducedTemporal*>(user);
    producer->seen = inputs;
    PassBuilder builder = graph.add_pass("produced temporal", cy::rhi::QueueKind::Graphics);
    builder.read(inputs.color, cy::rhi::Access::ComputeSampledRead)
        .read(inputs.depth, cy::rhi::Access::ComputeSampledRead)
        .write(inputs.target, cy::rhi::Access::ComputeStorageWrite);
    if (inputs.output_depth != kInvalidResource) {
        builder.write(inputs.output_depth, cy::rhi::Access::ComputeStorageWrite)
            .write(inputs.output_velocity, cy::rhi::Access::ComputeStorageWrite);
    }
    return builder.id();
}

void produced_executed(void* user) noexcept {
    ++static_cast<ProducedTemporal*>(user)->executed;
}

[[nodiscard]] AssemblyDescription make_upscaled_description() noexcept {
    AssemblyDescription description = make_description();
    description.post.temporal_antialiasing = false;
    description.post.temporal_upscaling = true;
    description.produced_temporal_stage = true;
    description.render_width = kWidth / 2U;
    description.render_height = kHeight / 2U;
    return description;
}

/// Assemble and execute one frame on the null device with `producer` as the temporal stage. `owned`
/// is declared before `assembly` by the caller, so the device outlives what the assembly made on
/// it.
[[nodiscard]] bool run_produced(OwnedDevice& owned, FrameAssembly& assembly,
                                ProducedTemporal& producer, AssemblyReport& report) noexcept {
    if (owned.device == nullptr) {
        (void)cy::rhi::null::register_null_backend();
        cy::rhi::DeviceDescription device_description;
        device_description.application_name = "cy_test_integration_render_assembly";
        cy::rhi::BackendSelection selection{};
        auto opened = cy::rhi::create_device(allocator(), "null", device_description, selection);
        if (!opened) {
            return false;
        }
        owned.device = opened.value();
    }
    if (!assembly.attach_device(*owned.device)) {
        return false;
    }
    FrameSinks sinks;
    sinks.temporal = FrameStageDeclaration{&declare_produced, &producer, &produced_executed};
    RenderGraph graph(allocator());
    SpatialIndex index(allocator());
    const cy::render::LightDescription lights[] = {sun(1)};
    if (!assembly.assemble(index, make_view({lights, 1}), sinks, graph, report)) {
        return false;
    }
    if (!owned.device->begin_frame()) {
        return false;
    }
    GraphExecutor executor(allocator(), *owned.device);
    const bool executed = assembly.execute(executor, graph, report).has_value();
    const bool ended = owned.device->end_frame().has_value();
    executor.release();
    return executed && ended && owned.device->wait_idle().has_value();
}

}  // namespace

CY_TEST_CASE("a produced temporal stage renders the scene below the output and is told it ran") {
    OwnedDevice owned;
    FrameAssembly assembly(allocator());
    CY_REQUIRE(assembly.initialize(make_upscaled_description()).has_value());
    CY_CHECK_EQ(assembly.render_width(), kWidth / 2U);
    CY_CHECK_EQ(assembly.render_height(), kHeight / 2U);

    ProducedTemporal producer;
    AssemblyReport report;
    CY_REQUIRE(run_produced(owned, assembly, producer, report));
    // Handed the scene at the render extent and a target at the output extent.
    CY_CHECK_EQ(producer.seen.render_width, kWidth / 2U);
    CY_CHECK_EQ(producer.seen.render_height, kHeight / 2U);
    CY_CHECK_EQ(producer.seen.width, kWidth);
    CY_CHECK_EQ(producer.seen.height, kHeight);
    CY_CHECK_EQ(producer.seen.target, assembly.resources().upscaled);
    // The assembly kept no history of its own beside the producer's.
    CY_CHECK_EQ(assembly.resources().temporal_history, kInvalidResource);
    // `execute` told the producer the frame ran, once, so it can swap its history.
    CY_CHECK_EQ(producer.executed, 1U);
    // The jitter is on, because the chain has a temporal stage.
    CY_CHECK(assembly.temporal().jitter().enabled());
}

CY_TEST_CASE("dynamic resolution moves the render extent between frames, within the output") {
    OwnedDevice owned;
    FrameAssembly assembly(allocator());
    CY_REQUIRE(assembly.initialize(make_upscaled_description()).has_value());
    CY_REQUIRE(assembly.set_render_extent(240, 135).has_value());
    CY_CHECK_EQ(assembly.render_width(), 240U);
    CY_CHECK_EQ(assembly.render_height(), 135U);
    ProducedTemporal producer;
    AssemblyReport report;
    CY_REQUIRE(run_produced(owned, assembly, producer, report));
    CY_CHECK_EQ(producer.seen.render_width, 240U);
    CY_CHECK_EQ(producer.seen.width, kWidth);

    // Refused: empty, larger than the output; the extent is unchanged by a refusal.
    CY_CHECK_FALSE(assembly.set_render_extent(0, 90).has_value());
    CY_CHECK_FALSE(assembly.set_render_extent(kWidth + 2U, kHeight).has_value());
    CY_CHECK_EQ(assembly.render_width(), 240U);
    // The output extent itself is allowed: native rendering through the same reconstruction.
    CY_CHECK(assembly.set_render_extent(kWidth, kHeight).has_value());

    // A frame whose temporal stage is not produced cannot render below its output.
    FrameAssembly resolved(allocator());
    CY_REQUIRE(resolved.initialize(make_description()).has_value());
    CY_CHECK_FALSE(resolved.set_render_extent(kWidth / 2U, kHeight / 2U).has_value());
    CY_CHECK(resolved.set_render_extent(kWidth, kHeight).has_value());
}

CY_TEST_CASE("a frame hands its temporal stage to a producer and takes it back") {
    OwnedDevice owned;
    FrameAssembly assembly(allocator());
    const AssemblyDescription made = make_description();
    CY_REQUIRE(made.post.temporal_antialiasing);
    CY_REQUIRE(assembly.initialize(made).has_value());
    ProducedTemporal producer;
    AssemblyReport report;

    cy::rendering::JitterConfig finer;
    finer.length = 32;
    CY_REQUIRE(assembly.set_temporal_producer(true, finer).has_value());
    CY_REQUIRE(assembly.set_render_extent(kWidth / 2U, kHeight / 2U).has_value());
    CY_REQUIRE(run_produced(owned, assembly, producer, report));
    CY_CHECK_EQ(producer.seen.render_width, kWidth / 2U);
    CY_CHECK_EQ(producer.seen.width, kWidth);
    CY_CHECK_EQ(producer.executed, 1U);
    CY_CHECK_EQ(assembly.temporal().jitter().config().length, 32U);
    CY_CHECK_EQ(assembly.resources().temporal_history, kInvalidResource);

    // Taken back: the whole extent, the frame's own sequence, and no history from before.
    CY_REQUIRE(assembly.set_temporal_producer(false, made.temporal.jitter).has_value());
    CY_CHECK_EQ(assembly.render_width(), kWidth);
    CY_CHECK_EQ(assembly.render_height(), kHeight);
    CY_CHECK_EQ(assembly.temporal().jitter().config().length, made.temporal.jitter.length);
    CY_CHECK_FALSE(assembly.set_render_extent(kWidth / 2U, kHeight / 2U).has_value());

    // Only for a frame that was made with a temporal stage of its own to stand in for.
    AssemblyDescription still = made;
    still.post.temporal_antialiasing = false;
    FrameAssembly without(allocator());
    CY_CHECK_FALSE(without.set_temporal_producer(true, finer).has_value());
    CY_REQUIRE(without.initialize(still).has_value());
    CY_CHECK_FALSE(without.set_temporal_producer(true, finer).has_value());
}

CY_TEST_CASE("a render extent or a produced temporal stage the frame cannot honour is refused") {
    // Below the output with nothing to reconstruct it.
    AssemblyDescription unproduced = make_upscaled_description();
    unproduced.produced_temporal_stage = false;
    FrameAssembly first(allocator());
    CY_CHECK_FALSE(first.initialize(unproduced).has_value());

    // Above the output.
    AssemblyDescription larger = make_upscaled_description();
    larger.render_width = kWidth * 2U;
    FrameAssembly second(allocator());
    CY_CHECK_FALSE(second.initialize(larger).has_value());

    // A produced stage in a chain with no temporal stage.
    AssemblyDescription untemporal = make_upscaled_description();
    untemporal.post.temporal_upscaling = false;
    FrameAssembly third(allocator());
    CY_CHECK_FALSE(third.initialize(untemporal).has_value());

    // Asked for, and the sinks carry no producer: refused at assembly, not declared empty.
    FrameAssembly fourth(allocator());
    CY_REQUIRE(fourth.initialize(make_upscaled_description()).has_value());
    RenderGraph graph(allocator());
    SpatialIndex index(allocator());
    AssemblyReport report;
    const cy::render::LightDescription lights[] = {sun(1)};
    CY_CHECK_FALSE(
        fourth.assemble(index, make_view({lights, 1}), FrameSinks{}, graph, report).has_value());
}
