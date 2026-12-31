// The frame, assembled. See cy/rendering/assembly/frame_assembly.h for the argument and the order;
// this file is the plumbing.

#include <cy/core/math/projection.h>
#include <cy/rendering/assembly/frame_assembly.h>

#include <cmath>

namespace cy::rendering::assembly {
namespace {

using render::SortLayer;

/// The default surface query: ONE opaque surface per visible instance, whose material is the
/// instance's GPU slot.
///
/// Enough to assemble and sort a frame, and not enough to shade one — which is why `FrameSinks`
/// documents it as the fallback rather than as a default anybody should ship. A caller with a mesh
/// table supplies its own and this is never called.
Span<const DrawSurface> default_surfaces(const VisibleInstance& instance, void* /*user*/) noexcept {
    // Function-local rather than a member, because `SurfaceQueryFn` is a plain function pointer and
    // the span it returns is borrowed only until the next call — `build_draw_list` copies out of it
    // before asking for the next instance's, which is exactly the contract draw_list.h states.
    static thread_local DrawSurface surface;
    surface = DrawSurface{};
    // The SPATIAL slot, not the GPU one: nothing here owns a GPU scene, so `gpu_slot` is whatever
    // the publisher put in the entry and is zero for a `SceneIndex`. `SceneIndex::surface_of` is
    // what a caller with a real mesh table resolves through, and it is keyed by the spatial slot.
    surface.mesh = instance.slot;
    surface.material = instance.slot;
    surface.pipeline = 0;
    surface.blend = render::BlendMode::Opaque;
    return {&surface, 1};
}

/// A view-space position, from a world-space one and the view matrix.
[[nodiscard]] Vec3 to_view_space(const Mat4& view, Vec3 world) noexcept {
    const Vec4 transformed = view * Vec4{world.x, world.y, world.z, 1.0F};
    return Vec3{transformed.x, transformed.y, transformed.z};
}

/// The cluster element one light becomes.
[[nodiscard]] ClusterElement element_of(const render::LightDescription& light, const Mat4& view,
                                        u32 payload_index) noexcept {
    ClusterElement element;
    element.view_position = to_view_space(view, light.transform.translation);
    element.radius = light_bounding_radius(light);
    element.payload_index = payload_index;
    element.layer_mask = light.layer_mask;
    element.type = ClusterElementType::Light;
    if (light.kind == render::LightKind::Spot && element_is_cone(light.outer_cone_radians)) {
        const Vec3 axis = light.transform.rotation * Vec3{0.0F, 0.0F, -1.0F};
        const Vec4 rotated = view * Vec4{axis.x, axis.y, axis.z, 0.0F};
        element.view_direction = Vec3{rotated.x, rotated.y, rotated.z};
        element.cone_cos = std::cos(light.outer_cone_radians);
    }
    return element;
}

/// The cluster element one decal becomes: its oriented box in view space, bounded by the sphere
/// through its corners, and filtered by the decal's own channels — a decal that applies to no
/// channel the view renders is in no list, which is what makes a decal layer of "none" cost
/// nothing.
[[nodiscard]] ClusterElement decal_element_of(const DecalInstance& decal, const Mat4& view,
                                              u32 rank) noexcept {
    ClusterElement element;
    element.view_position = to_view_space(view, decal.center);
    element.payload_index = rank;
    element.layer_mask = decal.channels;
    element.type = ClusterElementType::Decal;
    element.oriented_box = true;
    const Vec3 axes[3] = {decal.axis_x, decal.axis_y, decal.axis_z};
    const f32 halves[3] = {decal.half_extent.x, decal.half_extent.y, decal.half_extent.z};
    f32 radius_squared = 0.0F;
    for (u32 axis = 0; axis < 3U; ++axis) {
        const Vec3 unit = normalized_or(
            axes[axis],
            Vec3{axis == 0U ? 1.0F : 0.0F, axis == 1U ? 1.0F : 0.0F, axis == 2U ? 1.0F : 0.0F});
        const f32 half = halves[axis] > 0.0F ? halves[axis] : 0.0F;
        const Vec4 rotated = view * Vec4{unit.x * half, unit.y * half, unit.z * half, 0.0F};
        element.box_axes[axis] = Vec3{rotated.x, rotated.y, rotated.z};
        radius_squared += half * half;
    }
    element.radius = std::sqrt(radius_squared);
    return element;
}

/// The update class a light's shadow pages are asked for under.
///
/// A directional light's cascades cover the whole view and go stale the moment the camera moves, so
/// they are `Dynamic`; a punctual light's pages are `Normal`. Both are the shadow module's own
/// vocabulary and neither is a number invented here.
[[nodiscard]] UpdateClass update_class_of(render::LightKind kind) noexcept {
    return kind == render::LightKind::Directional ? UpdateClass::Dynamic : UpdateClass::Normal;
}

/// How many clip levels a light's shadow occupies. One page per level, which is the coarse request
/// a frame makes before receiver marking narrows it — `shadows/pages.h` owns the narrowing.
inline constexpr u8 kShadowLevels = 3;

}  // namespace

FrameAssembly::FrameAssembly(Allocator& allocator) noexcept
    : allocator_(&allocator),
      workspace_(allocator),
      results_(allocator),
      viewmodel_results_(allocator),
      casters_(allocator),
      seen_(allocator),
      previous_lod_levels_(allocator),
      draws_(allocator),
      sort_(allocator),
      lights_(allocator),
      elements_(allocator),
      light_elements_(allocator),
      clusters_(allocator),
      decal_order_(allocator),
      materials_(allocator),
      shadows_(allocator),
      sky_(allocator),
      irradiance_terms_(allocator),
      temporal_(allocator),
      frame_(allocator),
      published_(allocator) {}

FrameAssembly::~FrameAssembly() {
    vt_frame_.destroy();
    cull_pass_.destroy();
    if (device_ != nullptr) {
        for (rhi::TextureHandle& image : temporal_images_) {
            if (!image.is_null()) {
                device_->destroy_texture(image);
                image = rhi::TextureHandle{};
            }
        }
    }
}

Status FrameAssembly::initialize(const AssemblyDescription& description) noexcept {
    // Each of these produces a frame that compiles and renders nothing, which is the failure this
    // module exists to stop being invisible.
    if (description.width == 0 || description.height == 0) {
        return fail(ErrorCode::InvalidArgument, "a frame needs a viewport");
    }
    if (!std::isfinite(description.far_plane) || description.far_plane <= description.near_plane) {
        return fail(ErrorCode::InvalidArgument,
                    "the cluster grid's slice mapping is logarithmic in far/near, so the far plane "
                    "must be finite and beyond the near one");
    }
    if (description.material_capacity == 0) {
        return fail(ErrorCode::InvalidArgument,
                    "a frame with no material slots resolves every draw to nothing");
    }
    const u32 render_width =
        description.render_width == 0 ? description.width : description.render_width;
    const u32 render_height =
        description.render_height == 0 ? description.height : description.render_height;
    if (render_width > description.width || render_height > description.height) {
        return fail(ErrorCode::InvalidArgument,
                    "the render extent is larger than the output it is reconstructed to");
    }
    const bool temporal =
        description.post.temporal_antialiasing || description.post.temporal_upscaling;
    if (description.produced_temporal_stage && !temporal) {
        return fail(ErrorCode::InvalidArgument,
                    "a produced temporal stage needs a temporal stage in the post chain");
    }
    if ((render_width != description.width || render_height != description.height) &&
        !description.produced_temporal_stage) {
        return fail(ErrorCode::InvalidArgument,
                    "a render extent below the output needs a temporal stage producer to "
                    "reconstruct the output from it");
    }
    description_ = description;
    render_width_ = render_width;
    render_height_ = render_height;

    const Expected<ClusterGrid, Error> grid =
        make_cluster_grid(description.clusters, render_width_, render_height_,
                          description.near_plane, description.far_plane);
    if (!grid) {
        return make_unexpected(grid.error());
    }
    grid_ = *grid;

    if (Status ready = materials_.initialize(description.material_capacity); !ready) {
        return ready;
    }
    if (Status ready = shadows_.initialize(description.shadows); !ready) {
        return ready;
    }
    if (Status ready = sky_.configure(description.sky); !ready) {
        return ready;
    }
    if (Status ready = temporal_.initialize(description.temporal); !ready) {
        return ready;
    }
    // ONE CONSUMER, and it needs jitter ONLY WHEN THE CHAIN HAS A TEMPORAL STAGE. `needs_jitter` is
    // what makes the projection unjittered when nothing temporal is on. It was registered `true`
    // unconditionally, so every frame without TAA was drawn up to half a pixel off, a different
    // half pixel each frame, with no resolve to average it back: `AssemblyReport::jitter` says
    // "zero is what a chain with no temporal stage gets", and it was not.
    const bool needs_jitter =
        description.post.temporal_antialiasing || description.post.temporal_upscaling;
    const Expected<ConsumerId, Error> consumer =
        temporal_.register_consumer("frame-assembly", needs_jitter);
    if (!consumer) {
        return make_unexpected(consumer.error());
    }
    temporal_consumer_ = *consumer;
    // A PRODUCED TEMPORAL STAGE DECLARES ITS OWN HISTORY, through a consumer of its own; declaring
    // one here as well would report memory nothing allocates.
    if (!description.produced_temporal_stage) {
        HistoryDeclaration history;
        history.format = HistoryFormat::Rgba16F;
        const Expected<HistoryId, Error> declared =
            temporal_.declare_history(temporal_consumer_, history);
        if (!declared) {
            return make_unexpected(declared.error());
        }
        history_ = *declared;
    }
    // PINNED BEFORE THE FIRST FRAME, not per frame: `JitterSequence::pin` fixes the STARTING index,
    // and pinning it again every frame would hold the sequence at one sample — an unjittered frame
    // wearing a temporal stage's cost.
    if (description.pin_jitter) {
        temporal_.pin_jitter(description.pinned_jitter_index);
    }

    initialized_ = true;
    return ok();
}

Status FrameAssembly::attach_device(rhi::Device& device) noexcept {
    if (!initialized_) {
        return fail(ErrorCode::InvalidArgument, "attach a device after initialize()");
    }
    device_ = &device;

    // METAL GAP 7'S CONSUMER, AND THE ONLY ONE IN THE ENGINE. The per-format query has answered
    // since M3 and until M11.d nothing above `src/backends/rhi/` asked it, so a format the device
    // refuses was a backend's problem to solve quietly. THE ENGINE PICKS, HERE, ONCE: the frame's
    // depth format is confirmed against what this device reports and substituted by the engine's
    // own preference order when it is not supported — never dropping the stencil aspect. Today
    // every path defaults to D32Sfloat and no device refuses it, so this normally changes nothing;
    // it is the mechanism being connected rather than a fix for a failure in the tree.
    const rhi::Format supported =
        rhi::select_depth_stencil_format(device.capabilities(), description_.depth_format);
    if (supported == rhi::Format::Undefined) {
        return fail(ErrorCode::Unsupported,
                    "this device supports no depth-stencil format the frame can use");
    }
    description_.depth_format = supported;

    if ((description_.post.temporal_antialiasing || description_.post.temporal_upscaling) &&
        !description_.produced_temporal_stage) {
        rhi::TextureDescription history;
        history.name = "temporal history";
        history.format = description_.color_format;
        history.extent = rhi::Extent3D{description_.width, description_.height, 1};
        history.usage = rhi::TextureUsage::Sampled | rhi::TextureUsage::ColorAttachment;
        for (rhi::TextureHandle& image : temporal_images_) {
            Expected<rhi::TextureHandle, Error> created = device.create_texture(history);
            if (!created.has_value()) {
                return make_unexpected(created.error());
            }
            image = *created;
        }
        temporal_uses_[0] = rhi::ImageUse::Undefined;
        temporal_uses_[1] = rhi::ImageUse::Undefined;
        temporal_images_ready_ = true;
    }

    if (!description_.gpu_culling || !gpu_culling::GpuCullPass::supported(device)) {
        // NOT AN ERROR. A device with no compute queue or no indirect drawing gets the CPU path,
        // and cull.h's own comment says why that is the same answer rather than a lesser one.
        cull_pass_ready_ = false;
        return ok();
    }
    gpu_culling::GpuCullPassDescription desc;
    desc.max_instances = description_.max_instances;
    desc.max_draws = description_.max_draws;
    desc.max_lod_chains = description_.max_lod_chains;
    desc.max_mesh_lods = description_.max_mesh_lods;
    if (Status created = cull_pass_.create(*allocator_, device, desc); !created) {
        return created;
    }
    cull_pass_ready_ = true;
    return ok();
}

Status FrameAssembly::set_render_extent(u32 width, u32 height) noexcept {
    if (!initialized_) {
        return fail(ErrorCode::InvalidArgument, "set the render extent after initialize()");
    }
    if (width == 0 || height == 0 || width > description_.width || height > description_.height) {
        return fail(ErrorCode::InvalidArgument,
                    "the render extent must be non-empty and no larger than the output");
    }
    if ((width != description_.width || height != description_.height) &&
        !description_.produced_temporal_stage) {
        return fail(ErrorCode::InvalidArgument,
                    "a render extent below the output needs a temporal stage producer");
    }
    if (width == render_width_ && height == render_height_) {
        return ok();
    }
    const Expected<ClusterGrid, Error> grid = make_cluster_grid(
        description_.clusters, width, height, description_.near_plane, description_.far_plane);
    if (!grid) {
        return make_unexpected(grid.error());
    }
    grid_ = *grid;
    render_width_ = width;
    render_height_ = height;
    description_.render_width = width;
    description_.render_height = height;
    return ok();
}

Status FrameAssembly::set_temporal_producer(bool produced, const JitterConfig& jitter) noexcept {
    if (!initialized_) {
        return fail(ErrorCode::InvalidArgument, "set the temporal producer after initialize()");
    }
    if (!description_.post.temporal_antialiasing) {
        return fail(ErrorCode::InvalidArgument,
                    "a temporal producer can stand in for temporal anti-aliasing alone");
    }
    description_.produced_temporal_stage = produced;
    temporal_.configure_jitter(jitter);
    temporal_.signal_cut(TemporalInvalidation::Explicit);
    return produced ? ok() : set_render_extent(description_.width, description_.height);
}

Status FrameAssembly::attach_virtual_texture(const vt::VirtualTextureDesc& desc,
                                             const vt::FeedbackSettings& settings) noexcept {
    if (device_ == nullptr) {
        return fail(ErrorCode::InvalidArgument, "attach a device before a virtual texture");
    }
    if (Status created = vt_frame_.create(*allocator_, *device_, desc, settings); !created) {
        return created;
    }
    vt_ready_ = true;
    return ok();
}

Span<const render::DrawItem> FrameAssembly::unseen_casters() const noexcept {
    const u32 first = layer_begin_[static_cast<usize>(SortLayer::Count)];
    return draws_.items.span().subspan(first, spot_begin_ - first);
}

Span<const render::DrawItem> FrameAssembly::spot_casters() const noexcept {
    return draws_.items.span().subspan(spot_begin_);
}

Span<const render::DrawItem> FrameAssembly::layer(SortLayer sort_layer) const noexcept {
    const auto index = static_cast<usize>(sort_layer);
    if (index >= static_cast<usize>(SortLayer::Count)) {
        return {};
    }
    const u32 first = layer_begin_[index];
    const u32 last = layer_begin_[index + 1];
    return {draws_.items.data() + first, last - first};
}

// --- 1. What the frame has switched on -------------------------------------------------------

Status FrameAssembly::decide_features(const AssemblyView& /*view*/, FrameFeatures& features,
                                      AssemblyReport& out) const noexcept {
    PostChainConfig config = description_.post;
    // The prepass is what produces motion vectors, and it is derived from the feature set rather
    // than set — so the honest thing to tell the chain is "the frame will produce them if you need
    // them", which is exactly what `may_enable_motion_vectors` means.
    config.motion_vectors_available =
        config.temporal_antialiasing || config.temporal_upscaling || config.motion_blur;
    const PostChainResult chain =
        build_post_chain(config, out.post_stage, static_cast<u32>(kMaxPostStages));
    out.post_stages = chain.count;
    out.post_refusal = chain.refusal;
    if (!chain.ok()) {
        // A refusal is a configuration error and is reported as one, naming the stage pair. The
        // alternative — quietly dropping a stage the project asked for — is how a project ships
        // without the antialiasing somebody enabled.
        return fail(ErrorCode::InvalidArgument, chain.diagnostic);
    }

    features = FrameFeatures{};
    features.depth_prepass = description_.depth_prepass;
    features.ambient_occlusion = config.ambient_occlusion;
    features.volumetric_fog = config.volumetric_fog;
    features.contact_shadows = description_.contact_shadows;
    features.screen_space_gi = description_.global_illumination;
    features.normal_prepass = description_.normal_prepass;
    features.selection_outlines = description_.selection_outlines;
    features.fog_of_war = description_.fog_of_war;
    features.many_lights = description_.many_lights;
    features.screen_space_reflections = config.screen_space_reflections;
    features.temporal = config.temporal_antialiasing || config.temporal_upscaling;
    features.motion_blur = config.motion_blur;
    features.bloom = config.bloom;
    features.depth_of_field = config.depth_of_field;
    features.reactive_mask = description_.reactive_mask && description_.produced_temporal_stage;
    features.bloom_levels = description_.bloom.mip_count;
    features.post_process = chain.count != 0;
    return ok();
}

// --- 3. Culling -------------------------------------------------------------------------------

namespace {

/// Remove every survivor on one of `layers`, keeping the rest in their order.
[[nodiscard]] Status drop_layers(Array<VisibleInstance>& survivors,
                                 render::LayerMask layers) noexcept {
    usize kept = 0;
    for (usize index = 0; index < survivors.size(); ++index) {
        if ((survivors[index].layer_mask & layers) == 0U) {
            survivors[kept++] = survivors[index];
        }
    }
    return survivors.resize(kept);
}

}  // namespace

Status FrameAssembly::run_cull(const SpatialIndex& index, const AssemblyView& view,
                               AssemblyReport& out) noexcept {
    CullOptions options;
    // THE PRIMARY VIEW DOES NOT DRAW THE WEAPON VIEW'S LAYERS: each of the two views is culled
    // against its own frustum, and an instance is in one list or the other, never both. With no
    // weapon view the mask is the view's own, bit for bit.
    CullView world = view.cull;
    world.layer_mask &= ~view.viewmodel.layers;
    if (Status culled = cull_view(index, world, options, workspace_, results_); !culled) {
        return culled;
    }
    // AN INSTANCE ON A WEAPON LAYER IS THE WEAPON VIEW'S, even when it is on a world layer too:
    // the cull's layer test is "any layer in common", so an arm on both would otherwise be drawn
    // twice — once through each projection.
    if (view.viewmodel.layers != render::kNoLayers) {
        if (Status kept = drop_layers(results_.opaque, view.viewmodel.layers); !kept) {
            return kept;
        }
        if (Status kept = drop_layers(results_.transparent, view.viewmodel.layers); !kept) {
            return kept;
        }
    }
    // Hysteresis state is indexed by spatial slot and belongs to the caller for the reason lod.h
    // gives; the assembly is that caller, and it keeps one band per view across frames.
    if (previous_lod_levels_.size() < index.slot_count()) {
        if (Status sized = previous_lod_levels_.resize(index.slot_count()); !sized) {
            return sized;
        }
    }
    out.cull = results_.stats;
    out.culled_on_device = false;
    return ok();
}

Status FrameAssembly::run_device_cull(const SpatialIndex& index, const AssemblyView& view,
                                      AssemblyReport& out) noexcept {
    if (Status published = publish_gpu_cull_scene(index, published_); !published) {
        return published;
    }
    render::culling::GpuCullView gpu_view;
    write_gpu_cull_view(view.cull, published_.high_water, gpu_view);

    render::culling::GpuCullScene scene;
    scene.instances = published_.instances.span();
    scene.chains = view.lod_chains;
    scene.mesh_lods = view.mesh_lods;
    scene.ranges = published_.any_ranges ? published_.ranges.span()
                                         : Span<const render::culling::GpuVisibilityRange>();
    if (Status uploaded = cull_pass_.upload(scene, gpu_view); !uploaded) {
        return uploaded;
    }
    out.culled_on_device = true;
    return ok();
}

/// The weapon view's own cull: its layers alone, against its own frustum and field of view, from
/// the same camera. Nothing to do in a frame with no weapon view.
Status FrameAssembly::run_viewmodel_cull(const SpatialIndex& index, const AssemblyView& view,
                                         AssemblyReport& out) noexcept {
    viewmodel_results_.clear();
    if (view.viewmodel.layers == render::kNoLayers) {
        return ok();
    }
    CullView weapon = view.cull;
    weapon.frustum = view.viewmodel.frustum;
    weapon.fov_y_radians = view.viewmodel.fov_y_radians;
    weapon.layer_mask &= view.viewmodel.layers;
    CullOptions options;
    if (Status culled = cull_view(index, weapon, options, workspace_, viewmodel_results_);
        !culled) {
        return culled;
    }
    out.viewmodel_visible = viewmodel_results_.stats.visible;
    return ok();
}

// --- 4. The draw list -------------------------------------------------------------------------

Status FrameAssembly::append_draws(Span<const VisibleInstance> visible, const FrameSinks& sinks,
                                   u32 set, u32 clear, u32& count) noexcept {
    const SurfaceQueryFn query = sinks.surfaces != nullptr ? sinks.surfaces : &default_surfaces;
    void* user = sinks.surfaces != nullptr ? sinks.surfaces_user : nullptr;
    DrawList built(*allocator_);
    if (Status made = build_draw_list(visible, query, user, built); !made) {
        return made;
    }
    // The lists JOIN, items and records together, because `sort_draw_list` moves them in step and
    // draw i's record is instances[i] afterwards. Two lists would be two orderings.
    for (usize index = 0; index < built.items.size(); ++index) {
        GpuDrawInstance record = built.instances[index];
        record.flags = (record.flags | set) & ~clear;
        if (Status added = draws_.items.push_back(built.items[index]); !added) {
            return added;
        }
        if (Status added = draws_.instances.push_back(record); !added) {
            return added;
        }
    }
    count += static_cast<u32>(built.items.size());
    return ok();
}

Status FrameAssembly::build_draws(const SpatialIndex& index, const FrameSinks& sinks,
                                  const AssemblyView& view, AssemblyReport& out) noexcept {
    draws_.clear();
    const SurfaceQueryFn query = sinks.surfaces != nullptr ? sinks.surfaces : &default_surfaces;
    void* user = sinks.surfaces != nullptr ? sinks.surfaces_user : nullptr;

    // Opaque and transparent in one list, because the sort key's LAYER field is what separates
    // them and a second list would be a second ordering to keep in step. `layer()` slices it.
    if (Status built = build_draw_list(results_.opaque.span(), query, user, draws_); !built) {
        return built;
    }
    out.opaque = static_cast<u32>(draws_.items.size());
    if (Status added = append_draws(results_.transparent.span(), sinks, 0U, 0U, out.transparent);
        !added) {
        return added;
    }
    // THE WEAPON VIEW'S DRAWS, MARKED. The mark is what the recorder binds the viewmodel pipelines
    // for, and the shadow policy rides on the two flags the shadow pass and the forward pass
    // already read, so neither pass grows a second rule for the weapon.
    const AssemblyViewmodel& weapon = view.viewmodel;
    const u32 clear = (weapon.cast_shadows ? 0U : u32{render::kInstanceCastsShadow}) |
                      (weapon.receive_shadows ? 0U : u32{render::kInstanceReceivesShadow});
    u32 weapon_opaque = 0;
    u32 weapon_transparent = 0;
    if (Status added = append_draws(viewmodel_results_.opaque.span(), sinks,
                                    render::kInstanceViewmodel, clear, weapon_opaque);
        !added) {
        return added;
    }
    if (Status added = append_draws(viewmodel_results_.transparent.span(), sinks,
                                    render::kInstanceViewmodel, clear, weapon_transparent);
        !added) {
        return added;
    }
    out.opaque += weapon_opaque;
    out.transparent += weapon_transparent;
    out.viewmodel_draws = weapon_opaque + weapon_transparent;

    if (Status sorted = sort_draw_list(draws_, sort_); !sorted) {
        return sorted;
    }

    // The layer table, so `layer()` is a subspan rather than a search. A count and a prefix sum:
    // the sort key's most significant field is the layer, so the counts ARE the runs, and a layer
    // with no draws gets an empty range at the right place instead of a special case.
    u32 counts[static_cast<usize>(SortLayer::Count)] = {};
    for (const render::DrawItem& item : draws_.items) {
        counts[static_cast<usize>(render::sort_key_layer(item.key))] += 1;
    }
    u32 running = 0;
    for (usize slot = 0; slot < static_cast<usize>(SortLayer::Count); ++slot) {
        layer_begin_[slot] = running;
        running += counts[slot];
    }
    layer_begin_[static_cast<usize>(SortLayer::Count)] = running;
    out.draws = running;
    out.batches = static_cast<u32>(draws_.batches.size());
    if (Status added = append_unseen_casters(index, view, sinks, out); !added) {
        return added;
    }
    return check_materials(out);
}

Status FrameAssembly::append_unseen_casters(const SpatialIndex& index, const AssemblyView& view,
                                            const FrameSinks& sinks, AssemblyReport& out) noexcept {
    out.casters = {};
    out.unseen_caster_draws = 0;
    spot_begin_ = static_cast<u32>(draws_.items.size());
    shadow_views_.clear();
    sun_world_chosen_ = false;
    shadow_view_words_ =
        (kFirstSpotView + static_cast<u32>(view.spot_shadow_casters.size()) + 31U) / 32U;
    if (view.shadow_casters == nullptr && view.spot_shadow_casters.empty()) {
        return ok();
    }
    seen_.clear();
    if (Status sized = seen_.resize(index.slot_count()); !sized) {
        return sized;
    }
    for (const VisibleInstance& visible : results_.opaque.span()) {
        seen_[visible.slot] = 1;
    }
    if (view.shadow_casters != nullptr) {
        ShadowCullView shadow = *view.shadow_casters;
        shadow.layer_mask &= ~view.viewmodel.layers;
        if (Status culled = cull_shadow_casters(index, shadow, casters_, out.casters); !culled) {
            return culled;
        }
        sun_world_chosen_ =
            shadow.read_beyond > 0.0F || shadow.least_size > 0.0F || shadow.least_angle > 0.0F;
        if (sun_world_chosen_) {
            if (Status marked = mark_casters(kSunWorldView); !marked) {
                return marked;
            }
        }
        Expected<u32, Error> added = append_caster_draws(sinks);
        if (!added.has_value()) {
            return make_unexpected(added.error());
        }
        out.unseen_caster_draws = *added;
        if (Status marked = mark_cascade_casters(index, view, sinks, out); !marked) {
            return marked;
        }
    }
    spot_begin_ = static_cast<u32>(draws_.items.size());
    return append_spot_casters(index, view, sinks);
}

Expected<u32, Error> FrameAssembly::append_caster_draws(const FrameSinks& sinks) noexcept {
    usize kept = 0;
    for (const VisibleInstance& caster : casters_) {
        if (seen_[caster.slot] == 0) {
            seen_[caster.slot] = 1;
            casters_[kept++] = caster;
        }
    }
    if (Status sized = casters_.resize(kept); !sized) {
        return make_unexpected(sized.error());
    }
    const usize first = draws_.items.size();
    u32 added = 0;
    if (Status appended = append_draws(casters_.span(), sinks, 0U, 0U, added); !appended) {
        return make_unexpected(appended.error());
    }
    // Only what the opaque layer would have drawn: a transparent surface casts nothing there.
    usize last = first;
    for (usize at = first; at < draws_.items.size(); ++at) {
        if (render::sort_key_layer(draws_.items[at].key) == SortLayer::Opaque) {
            draws_.items[last] = draws_.items[at];
            draws_.instances[last] = draws_.instances[at];
            ++last;
        }
    }
    if (Status sized = draws_.items.resize(last); !sized) {
        return make_unexpected(sized.error());
    }
    if (Status sized = draws_.instances.resize(last); !sized) {
        return make_unexpected(sized.error());
    }
    return static_cast<u32>(last - first);
}

Status FrameAssembly::mark_casters(u32 view_bit) noexcept {
    for (const VisibleInstance& caster : casters_) {
        const usize first = usize{caster.gpu_slot} * shadow_view_words_;
        if (first >= shadow_views_.size()) {
            if (Status sized = shadow_views_.resize(first + shadow_view_words_); !sized) {
                return sized;
            }
        }
        shadow_views_[first + (view_bit / 32U)] |= 1U << (view_bit % 32U);
    }
    return ok();
}

Status FrameAssembly::mark_cascade_casters(const SpatialIndex& index, const AssemblyView& view,
                                           const FrameSinks& sinks, AssemblyReport& out) noexcept {
    constexpr usize kMost = kSunWorldView;
    const usize count =
        view.sun_cascade_casters.size() < kMost ? view.sun_cascade_casters.size() : kMost;
    for (usize at = 0; at < count; ++at) {
        ShadowCullView shadow = view.sun_cascade_casters[at];
        shadow.layer_mask &= ~view.viewmodel.layers;
        ShadowCullStatistics statistics;
        if (Status culled = cull_shadow_casters(index, shadow, casters_, statistics); !culled) {
            return culled;
        }
        if (Status marked = mark_casters(static_cast<u32>(at)); !marked) {
            return marked;
        }
        // What the world's map left out and the camera does not see is no draw yet.
        if (sun_world_chosen_) {
            Expected<u32, Error> added = append_caster_draws(sinks);
            if (!added.has_value()) {
                return make_unexpected(added.error());
            }
            out.unseen_caster_draws += *added;
        }
    }
    return ok();
}

Status FrameAssembly::append_spot_casters(const SpatialIndex& index, const AssemblyView& view,
                                          const FrameSinks& sinks) noexcept {
    for (usize at = 0; at < view.spot_shadow_casters.size(); ++at) {
        ShadowCullView shadow = view.spot_shadow_casters[at];
        shadow.layer_mask &= ~view.viewmodel.layers;
        ShadowCullStatistics statistics;
        if (Status culled = cull_shadow_casters(index, shadow, casters_, statistics); !culled) {
            return culled;
        }
        if (Status marked = mark_casters(kFirstSpotView + static_cast<u32>(at)); !marked) {
            return marked;
        }
        if (Expected<u32, Error> added = append_caster_draws(sinks); !added.has_value()) {
            return make_unexpected(added.error());
        }
    }
    return ok();
}

/// Every draw's material index, against the table it indexes.
///
/// THIS IS THE JOIN M7's GATE WAS ABOUT, and it is the one that reads worst if it is missing: "the
/// material compiler fills a GPU material table nothing draws with". A draw carries a slot index
/// and the table is `cy::rendering-material`'s; a frame that never compared the two would link the
/// module, report its capacity, and still be drawing with whatever number the surface query
/// happened to produce.
///
/// It COUNTS rather than refuses. A draw whose slot is past the table's end shades with slot zero
/// on the device — the buffer's length is what the descriptor says — and that is a frame with the
/// wrong material on one object, not a frame that must not be rendered. `AssemblyReport` carries
/// the number so it is visible; the alternative, dropping the draw, would make an object disappear
/// for a shading mistake.
Status FrameAssembly::check_materials(AssemblyReport& out) noexcept {
    out.material_slots = materials_.capacity();
    out.material_slots_live = materials_.live();
    out.draws_without_material = 0;
    // `GpuDrawInstance::material` and not `DrawItem`: the sort key packs a material's identity for
    // ORDERING and the record carries the slot the shader indexes, and it is the second of the two
    // a draw actually shades with.
    for (const GpuDrawInstance& record : draws_.instances) {
        if (record.material >= materials_.capacity()) {
            out.draws_without_material += 1;
        }
    }
    // What the caller has to transfer before this frame shades: one interval, because
    // `MaterialTable::dirty_range` is one interval by design and "changed materials SHALL be
    // collected during Prepare and uploaded in one transfer".
    out.material_upload_offset = 0;
    out.material_upload_size = 0;
    (void)materials_.dirty_range(out.material_upload_offset, out.material_upload_size);
    return ok();
}

// --- 5. Lights and clusters -------------------------------------------------------------------

Status FrameAssembly::build_lights(const AssemblyView& view, AssemblyReport& out) noexcept {
    lights_.clear();
    elements_.clear();
    light_elements_.clear();
    LightBuildParameters parameters;
    parameters.camera_origin = view.cull.camera_position;
    out.static_lights = 0;
    out.area_lights = 0;
    for (usize index = 0; index < view.lights.size(); ++index) {
        const render::LightDescription& light = view.lights[index];
        parameters.unit = default_unit_for(light.kind);
        // A STATIC LIGHT IS BAKED WHOLE AND COSTS THE FRAME NOTHING: `rendering-lighting-and-
        // shadows`' "Mobility drives the lighting path". Its record stays — a placeholder no loop
        // shades — because a light's index is its identity to the lightmap's channels and to the
        // stochastic path's history; it is in no cluster list and no candidate set.
        if (light.mobility == render::LightMobility::Static) {
            if (Status added = lights_.push_back(baked_light_placeholder()); !added) {
                return added;
            }
            ++out.static_lights;
            continue;
        }
        if (Status added = lights_.push_back(build_gpu_light(light, parameters)); !added) {
            return added;
        }
        out.area_lights += render::is_area_light(light.kind) ? 1U : 0U;
        // A directional light has an infinite bound and is not clustered: it reaches every cluster,
        // and putting it in every list would be the whole grid holding one index.
        if (light.kind == render::LightKind::Directional) {
            continue;
        }
        // On the device the lights go to the assignment's own list and the host assigns the
        // decals alone; on the host every element goes through one assignment, as it always did.
        Array<ClusterElement>& elements =
            description_.device_light_assignment ? light_elements_ : elements_;
        if (Status added =
                elements.push_back(element_of(light, view.view, static_cast<u32>(index)));
            !added) {
            return added;
        }
    }
    out.lights = static_cast<u32>(lights_.size());
    if (Status decals = add_decal_elements(view, out); !decals) {
        return decals;
    }

    const f32 tan_half_fov = std::tan(view.fov_y_radians * 0.5F);
    const f32 aspect = static_cast<f32>(description_.width) / static_cast<f32>(description_.height);
    if (Status assigned = assign_clusters(grid_, elements_.span(), view.cull.layer_mask,
                                          tan_half_fov, aspect, clusters_);
        !assigned) {
        return assigned;
    }
    out.clusters = clusters_.stats;
    out.decal_assignments = 0;
    const u32 cluster_count = grid_.cluster_count();
    for (u32 cluster = 0; cluster < cluster_count; ++cluster) {
        const usize header = (static_cast<usize>(cluster) * kClusterElementTypeCount) +
                             static_cast<usize>(ClusterElementType::Decal);
        out.decal_assignments += clusters_.headers[header].count;
    }
    return ok();
}

Status FrameAssembly::add_decal_elements(const AssemblyView& view, AssemblyReport& out) noexcept {
    decal_order_.clear();
    out.decals = static_cast<u32>(view.decals.size());
    if (view.decals.empty()) {
        return ok();
    }
    if (Status sized = decal_order_.resize(view.decals.size()); !sized) {
        return sized;
    }
    (void)decal_application_order(view.decals, decal_order_.span());
    for (u32 rank = 0; rank < decal_order_.size(); ++rank) {
        if (Status added = elements_.push_back(
                decal_element_of(view.decals[decal_order_[rank]], view.view, rank));
            !added) {
            return added;
        }
    }
    return ok();
}

namespace {

/// What one light declared, or `Virtual` when the caller declared nothing.
///
/// A caller that passes no `shadow_modes` span gets the mode this module implements, which is what
/// every caller written before M11.c was implicitly asking for. A span SHORTER than the light list
/// is a caller that declared some and not others, and the undeclared ones get the same default —
/// refusing the frame over it would turn a missing declaration into a black screen.
[[nodiscard]] ShadowMode declared_mode_of(const AssemblyView& view, usize index) noexcept {
    return index < view.shadow_modes.size() ? view.shadow_modes[index] : ShadowMode::Virtual;
}

/// Where a light is, in the two numbers "it moved" is a comparison of.
[[nodiscard]] LightPose pose_of(const render::LightDescription& light) noexcept {
    LightPose pose;
    pose.stable_id = light.stable_id;
    pose.position = light.transform.translation;
    pose.direction = normalize(light.transform.forward());
    return pose;
}

/// A LIGHT MOVED, AND THE THRESHOLD IS WHY THIS IS NOT `!=`.
///
/// The sun over a day/night cycle moves a fraction of a degree a frame, and a strict comparison
/// would dirty every page of the directional light every frame — which is a shadow cache switched
/// off by arithmetic. The angular threshold is a tenth of a degree; below it the cached pages are
/// still the right answer, and above it the sun has moved about a page of a 16384-texel clipmap.
[[nodiscard]] bool pose_changed(const LightPose& before, const LightPose& now) noexcept {
    constexpr f32 kCosineThreshold = 0.99999848F;  // cos(0.1 degrees)
    constexpr f32 kPositionThreshold = 0.01F;      // one centimetre
    if (dot(before.direction, now.direction) < kCosineThreshold) {
        return true;
    }
    const Vec3 delta = now.position - before.position;
    return dot(delta, delta) > kPositionThreshold * kPositionThreshold;
}

}  // namespace

// --- 6. Shadow pages --------------------------------------------------------------------------

Status FrameAssembly::invalidate_moved_lights(const AssemblyView& view,
                                              AssemblyReport& out) noexcept {
    for (usize index = 0; index < view.lights.size(); ++index) {
        const render::LightDescription& light = view.lights[index];
        if (!light.casts_shadow) {
            continue;
        }
        const LightPose now = pose_of(light);
        LightPose* previous = nullptr;
        for (LightPose& candidate : light_poses_) {
            if (candidate.stable_id == now.stable_id) {
                previous = &candidate;
                break;
            }
        }
        if (previous == nullptr) {
            // First sight of this light. Nothing is cached for it yet, so there is nothing to
            // dirty and recording the pose is the whole of the work.
            if (Status added = light_poses_.push_back(now); !added) {
                return added;
            }
            continue;
        }
        if (!pose_changed(*previous, now)) {
            continue;
        }
        *previous = now;
        out.shadow_lights_moved += 1;
        const InvalidationReport report =
            invalidate_light(shadows_, static_cast<u32>(index), light.stable_id);
        out.shadow_pages_invalidated += report.pages_dirtied;
    }
    return ok();
}

Status FrameAssembly::request_shadow_pages(const AssemblyView& view, AssemblyReport& out) noexcept {
    shadows_.begin_frame(frame_index_);
    out.shadow_modes.reset();
    out.shadow_substitutions.reset();
    if (Status invalidated = invalidate_moved_lights(view, out); !invalidated) {
        return invalidated;
    }
    for (usize index = 0; index < view.lights.size(); ++index) {
        const render::LightDescription& light = view.lights[index];

        // THE MODE IS SELECTED FOR EVERY LIGHT, INCLUDING THE ONES THAT CAST NO SHADOW, because
        // `ShadowMode::None` is one of the six and a ledger that counted only the casters could not
        // tell "no light declared None" from "no light was asked".
        ShadowModeRequest request;
        request.declared = declared_mode_of(view, index);
        request.casts_shadow = light.casts_shadow;
        const ShadowModeSelection selection = select_shadow_mode(request, view.shadow_profile);
        out.shadow_modes.record(selection);
        // A light whose selected mode allocates no pages asks the cache for none. `Baked` and
        // `None` are the two, and asking anyway would spend a page budget on a light that never
        // samples one.
        if (selection.selected != ShadowMode::Virtual &&
            selection.selected != ShadowMode::Conventional &&
            selection.selected != ShadowMode::RayTraced &&
            selection.selected != ShadowMode::Hybrid) {
            continue;
        }
        for (u8 level = 0; level < kShadowLevels; ++level) {
            VirtualPage page;
            page.light_slot = static_cast<u32>(index);
            page.level = level;
            const PageLookup lookup = shadows_.request(page, update_class_of(light.kind));
            out.shadow_pages_requested += 1;
            // A cache HIT is a page that needs no rasterising this frame — which is the number a
            // shadow budget is spent against, and it is `needs_render` inverted rather than a
            // second word to keep in step.
            out.shadow_pages_resident += (!lookup.needs_render && !lookup.starved) ? 1U : 0U;

            // WHAT A RECEIVER WOULD GET, WALKED THROUGH THE CHAIN THE SPECIFICATION DEFINES.
            // `resolve_shadow_lookup` has been in the tree since M7 and was called by nothing but
            // its own suite, so "the system SHALL degrade along a defined chain" was a function
            // with no consumer. The per-pixel walk stays the shader's; this is the frame's answer
            // for the page it just asked for, and it is what puts a number against the
            // `Approximation` rung — which is reached only when the CALLER says a trace is
            // available this frame.
            FallbackOptions options;
            options.tail_level = 0;
            options.coarser_levels = kShadowLevels;
            options.approximation_available = view.shadow_profile.traced ||
                                              selection.selected == ShadowMode::Hybrid ||
                                              selection.selected == ShadowMode::RayTraced;
            const FallbackResult resolved =
                resolve_shadow_lookup(shadows_, frame_index_, page, options);
            out.shadow_substitutions.record(resolved.substitution);
        }
    }
    return ok();
}

// --- 7. The sky -------------------------------------------------------------------------------

namespace {

/// Every parameter of two atmospheres equal: what decides whether the sky's irradiance can be
/// reused. Field by field rather than by bytes, so a field added to `sky::Atmosphere` and not here
/// is a reviewer's question rather than a silent padding comparison.
[[nodiscard]] bool same_atmosphere(const sky::Atmosphere& a, const sky::Atmosphere& b) noexcept {
    return a.planet_radius == b.planet_radius && a.atmosphere_radius == b.atmosphere_radius &&
           a.rayleigh_scattering == b.rayleigh_scattering &&
           a.rayleigh_scale_height == b.rayleigh_scale_height &&
           a.mie_scattering == b.mie_scattering && a.mie_extinction == b.mie_extinction &&
           a.mie_anisotropy == b.mie_anisotropy && a.mie_scale_height == b.mie_scale_height &&
           a.ozone_absorption == b.ozone_absorption && a.ozone_center == b.ozone_center &&
           a.ozone_width == b.ozone_width && a.ground_albedo == b.ground_albedo &&
           a.stellar_illuminance == b.stellar_illuminance &&
           a.stellar_angular_radius == b.stellar_angular_radius &&
           a.multiple_scattering_factor == b.multiple_scattering_factor;
}

}  // namespace

Status FrameAssembly::update_sky(const AssemblyView& view, AssemblyReport& out) noexcept {
    // THE SKY WANTS A PLANET-CENTRED POSITION AND THE CAMERA IS A WORLD ONE, and the conversion is
    // this line. `cy::rendering::sky`'s frame has its origin at the planet's CENTRE — every
    // function in `atmosphere.h` says so — while the renderer's camera is in world space, where the
    // ground is y = 0. Passing the camera straight through put the eye at the centre of the planet.
    //
    // It went unnoticed because the M7 sky's isotropic multiple-scattering term was added whether
    // or not any sunlight reached the air being integrated, so an eye buried under six thousand
    // kilometres of rock still received a plausible-looking irradiance. M10 attenuated that term by
    // the sun's own transmittance — `sky_radiance()` — and the frame's ambient went to exactly
    // zero, which is what a camera at the planet's centre should always have seen.
    const Vec3 eye = sky::ground_position(view.atmosphere, view.cull.camera_position.y);

    const Expected<bool, Error> rebuilt =
        sky_.follow(view.atmosphere, eye, view.sun_direction, jobs_);
    if (!rebuilt) {
        return make_unexpected(rebuilt.error());
    }
    out.sky_rebuilt = *rebuilt;
    // THE IRRADIANCE IS A FUNCTION OF THE ATMOSPHERE, THE EYE AND THE SUN, and of nothing else, so
    // a frame none of them moved in keeps the last one's rather than integrating every direction
    // again: 3 to 5 ms, serially. The sun and the atmosphere are compared exactly. The eye is
    // allowed the few metres the sky's table is (`sky::same_sky_place`), measured from where the
    // irradiance was integrated so that a slow climb cannot drift: compared exactly, a camera
    // following a walker over a hill paid for the integral every half metre.
    // While the table follows the eye over frames the irradiance waits for it.
    if (sky_irradiance_cached_ && !*rebuilt &&
        (sky_.following() || sky::same_sky_place(view.atmosphere, sky_irradiance_eye_, eye)) &&
        view.sun_direction == sky_irradiance_sun_ &&
        same_atmosphere(view.atmosphere, sky_irradiance_atmosphere_)) {
        out.sky_irradiance_reused = true;
        return ok();
    }
    sky_irradiance_cached_ = false;
    // Upward-facing, which is the ambient term a frame's sky contributes to a horizontal surface —
    // the reference `fit_sky_gradient` is measured against and the number a light meter would read.
    const Vec3 up{0.0F, 1.0F, 0.0F};
    // `sky_irradiance()`'s own default, named so that the serial and the lent forms cannot drift.
    constexpr u32 kAmbientSamples = 32;
    if (jobs_ == nullptr) {
        sky_irradiance_ =
            sky::sky_irradiance(view.atmosphere, eye, view.sun_direction, up, kAmbientSamples);
        remember_sky_irradiance(view, eye);
        return ok();
    }
    const u32 directions = sky::sky_irradiance_directions(kAmbientSamples);
    if (irradiance_terms_.size() < directions) {
        if (Status sized = irradiance_terms_.resize(directions); !sized) {
            return sized;
        }
    }
    const Expected<Vec3, Error> irradiance =
        sky::sky_irradiance(view.atmosphere, eye, view.sun_direction, up, kAmbientSamples, *jobs_,
                            Span<Vec3>(irradiance_terms_.data(), irradiance_terms_.size()));
    if (!irradiance) {
        return make_unexpected(irradiance.error());
    }
    sky_irradiance_ = *irradiance;
    remember_sky_irradiance(view, eye);
    return ok();
}

void FrameAssembly::remember_sky_irradiance(const AssemblyView& view, Vec3 eye) noexcept {
    sky_irradiance_cached_ = true;
    sky_irradiance_eye_ = eye;
    sky_irradiance_sun_ = view.sun_direction;
    sky_irradiance_atmosphere_ = view.atmosphere;
}

// --- 8. The frame -----------------------------------------------------------------------------

Status FrameAssembly::declare_frame(const AssemblyView& view, const FrameFeatures& features,
                                    const FrameSinks& sinks, RenderGraph& graph,
                                    AssemblyReport& out) noexcept {
    // The device passes go in FIRST. They produce what the frame's passes consume — the cull's
    // indirect arguments and the virtual texture's page table — and the graph derives the ordering
    // from the declarations rather than from the order they were added, so this is about reading
    // order rather than about correctness.
    cull_pass_declared_ = false;
    if (out.culled_on_device) {
        if (Status declared = cull_pass_.declare(graph); !declared) {
            return declared;
        }
        cull_pass_declared_ = true;
    }
    vt_declared_ = false;
    if (vt_ready_ && view.page_table != nullptr) {
        if (Status uploaded = vt_frame_.upload_page_table(*view.page_table); !uploaded) {
            return uploaded;
        }
        if (Status declared = vt_frame_.declare(graph); !declared) {
            return declared;
        }
        vt_declared_ = true;
        out.virtual_texture_declared = true;
    }

    // A PRODUCED TEMPORAL STAGE IS ASKED FOR, AND ONLY THEN HANDED OVER: a producer the
    // description did not ask for would leave the assembly's own history unwritten, and a missing
    // one would leave the stage with nothing to declare it.
    if (description_.produced_temporal_stage != (sinks.temporal.declare != nullptr)) {
        return fail(ErrorCode::InvalidArgument,
                    description_.produced_temporal_stage
                        ? "the description asks for a produced temporal stage and the sinks carry "
                          "no producer"
                        : "the sinks carry a temporal producer the description did not ask for");
    }
    FrameDescription description;
    description.width = render_width_;
    description.height = render_height_;
    if (render_width_ != description_.width || render_height_ != description_.height) {
        description.output_width = description_.width;
        description.output_height = description_.height;
    }
    if (features.temporal && description_.produced_temporal_stage) {
        description.temporal_stage = sinks.temporal;
    }
    description.opaque_copy_stage = sinks.opaque_copy;
    temporal_producer_ = description.temporal_stage;
    temporal_produced_ = false;
    description.color_format = description_.color_format;
    description.depth_format = description_.depth_format;
    description.features = features;
    description.cluster_grid = grid_;
    description.light_count = static_cast<u32>(lights_.size());
    description.draw_instance_count = static_cast<u32>(draws_.instances.size());
    description.output = view.output;
    description.shadow_color = view.shadow_color;
    description.shadow_depth = view.shadow_depth;
    description.ambient_occlusion_target = view.ambient_occlusion;
    description.ambient_occlusion_stage = sinks.ambient_occlusion;
    description.contact_shadows_target = view.contact_shadows;
    description.contact_shadows_stage = sinks.contact_shadows;
    description.shadow_drawn = sinks.shadow_drawn;
    description.selection_outlines_stage = sinks.selection_outlines;
    description.depth_of_field_stage = sinks.depth_of_field;
    description.fog_of_war_stage = sinks.fog_of_war;
    description.volumetric_fog_target = view.volumetric_fog;
    description.volumetric_fog_stage = sinks.volumetric_fog;
    description.motion_blur_target = view.motion_blur;
    description.motion_blur_stage = sinks.motion_blur;
    description.bloom_previous = view.bloom_previous;
    description.bloom_current = view.bloom_current;
    description.ui_stage = sinks.ui;
    description.ui_hdr_stage = sinks.ui_hdr;
    description.water_stage = sinks.water;
    description.screen_space_gi_target = view.screen_space_gi;
    description.screen_space_gi_specular_target = view.screen_space_gi_specular;
    description.screen_space_gi_stage = sinks.screen_space_gi;
    if (description_.device_light_assignment) {
        description.cluster_assignment_stage = sinks.cluster_assignment;
        description.cluster_headers_target = view.cluster_headers;
        description.cluster_indices_target = view.cluster_indices;
        description.lights_target = view.lights_buffer;
    }
    many_lights_producer_ = FrameStageDeclaration{};
    if (description_.many_lights) {
        description.many_lights_stage = sinks.many_lights;
        description.many_lights_target = view.many_lights;
        description.many_lights_reservoir_target = view.many_lights_reservoir;
        many_lights_producer_ = sinks.many_lights;
    }
    description.cluster_queue = description_.cluster_queue;
    const bool temporal_images =
        features.temporal && temporal_images_ready_ && !description_.produced_temporal_stage;
    temporal_declared_ =
        temporal_images &&
        sinks.passes[static_cast<usize>(FramePassKind::Temporal)].record != nullptr;
    if (temporal_images) {
        TextureRequest history;
        history.format = description_.color_format;
        history.width = description_.width;
        history.height = description_.height;
        history.name = "temporal previous";
        description.temporal_previous = graph.import_texture(
            history, temporal_images_[temporal_read_], temporal_uses_[temporal_read_]);
        history.name = "temporal current";
        description.temporal_current = graph.import_texture(
            history, temporal_images_[temporal_read_ ^ 1U], temporal_uses_[temporal_read_ ^ 1U]);
    }
    for (u32 kind = 0; kind < kFramePassKindCount; ++kind) {
        description.callbacks[kind] = sinks.passes[kind];
    }

    if (Status built = frame_.build(graph, description); !built) {
        return built;
    }
    temporal_produced_ = frame_.pass_of(FramePassKind::Temporal) != kInvalidPass &&
                         temporal_producer_.declare != nullptr;
    out.prepass = frame_.prepass_mode();
    out.passes_declared = static_cast<u32>(frame_.passes().size());
    return ok();
}

// --- The whole of it --------------------------------------------------------------------------

Status FrameAssembly::assemble(const SpatialIndex& index, const AssemblyView& view,
                               const FrameSinks& sinks, RenderGraph& graph,
                               AssemblyReport& out) noexcept {
    if (!initialized_) {
        return fail(ErrorCode::InvalidArgument, "the assembly was never initialized");
    }
    out = AssemblyReport{};
    ++frame_index_;

    FrameFeatures features;
    if (Status decided = decide_features(view, features, out); !decided) {
        return decided;
    }

    TemporalView temporal_view;
    temporal_view.width = description_.width;
    temporal_view.height = description_.height;
    temporal_view.render_width = render_width_;
    temporal_view.render_height = render_height_;
    temporal_view.view = view.view;
    temporal_view.projection = view.projection;
    temporal_view.camera_position = view.cull.camera_position;
    if (view.cut) {
        temporal_.signal_cut(TemporalInvalidation::Explicit);
    } else if (view.cut_surfaces) {
        temporal_.signal_cut(TemporalInvalidation::Surfaces);
    }
    temporal_.begin_frame(temporal_view);
    out.temporal_frame = temporal_.frame();
    out.temporal_invalidated = temporal_.invalidated_this_frame();
    out.temporal_cause = temporal_.statistics().last_cause;
    out.jitter = temporal_.jitter().current();
    out.jitter_pinned = temporal_.jitter().pinned();
    out.jitter_index = temporal_.jitter().index();

    const bool on_device = cull_pass_ready_ && device_ != nullptr;
    if (on_device && view.viewmodel.layers != render::kNoLayers) {
        // REFUSED RATHER THAN DROPPED: the device dispatch draws from indirect arguments the
        // processor never sees, so there is no draw list to mark, and a weapon view that quietly
        // drew as world geometry would be the clipping the weapon view exists to prevent.
        return fail(ErrorCode::InvalidArgument,
                    "a weapon view needs the processor cull: turn `gpu_culling` off for a frame "
                    "that draws one");
    }
    if (on_device) {
        if (Status culled = run_device_cull(index, view, out); !culled) {
            return culled;
        }
        // The survivors are not known until the dispatch has run, so the draw list is empty at
        // declaration time and the frame's own passes read the indirect arguments instead. The CPU
        // path below is what a caller that needs the list on the CPU asks for by turning
        // `gpu_culling` off.
        results_.clear();
    } else if (Status culled = run_cull(index, view, out); !culled) {
        return culled;
    }
    if (Status culled = run_viewmodel_cull(index, view, out); !culled) {
        return culled;
    }

    if (Status built = build_draws(index, sinks, view, out); !built) {
        return built;
    }
    if (Status built = build_lights(view, out); !built) {
        return built;
    }
    if (Status requested = request_shadow_pages(view, out); !requested) {
        return requested;
    }
    if (Status updated = update_sky(view, out); !updated) {
        return updated;
    }
    return declare_frame(view, features, sinks, graph, out);
}

Status FrameAssembly::execute(GraphExecutor& executor, RenderGraph& graph, AssemblyReport& out,
                              const ExecuteOptions& options) noexcept {
    if (Status declared = graph.status(); !declared) {
        return declared;
    }
    CompileOptions compile;
    const Expected<ExecutionResult, Error> result = executor.execute(graph, compile, options);
    if (!result) {
        return make_unexpected(result.error());
    }
    out.execution = *result;
    out.executed = true;
    if (temporal_declared_) {
        temporal_.mark_history_written(history_);
        // What each history was left in, which is what the next frame imports it as, so the
        // barrier it derives preserves the history instead of discarding it. The resolve SAMPLES
        // the previous one; the one it wrote is sampled by the post pass or, with no post pass,
        // copied out by `ForwardFrame`'s composite blit.
        const bool post_reads_it = frame_.pass_of(FramePassKind::PostProcess) != kInvalidPass;
        temporal_uses_[temporal_read_] = rhi::ImageUse::SampledRead;
        temporal_uses_[temporal_read_ ^ 1U] =
            post_reads_it ? rhi::ImageUse::SampledRead : rhi::ImageUse::TransferSource;
        temporal_read_ ^= 1U;
    }
    // The temporal producer swaps its history only for a frame that ran.
    if (temporal_produced_ && temporal_producer_.executed != nullptr) {
        temporal_producer_.executed(temporal_producer_.user);
    }
    temporal_produced_ = false;
    // THE MANY-LIGHT PATH KEEPS HISTORY TOO — its reservoirs and its accumulation — and swaps it
    // only for a frame that ran, as the temporal producer does.
    if (many_lights_producer_.executed != nullptr) {
        many_lights_producer_.executed(many_lights_producer_.user);
    }
    many_lights_producer_ = FrameStageDeclaration{};

    // The read-backs, after the submit. `GpuCullPass::read_back` says it MUST follow the frame's
    // fence; `execute` waits, which is what makes this legal here rather than a race that shows up
    // as an empty draw list once in fifty runs.
    if (device_ != nullptr && (cull_pass_declared_ || vt_declared_)) {
        if (Status idle = device_->wait_idle(); !idle) {
            return idle;
        }
    }
    if (cull_pass_declared_) {
        const Expected<gpu_culling::GpuCullReadback, Error> readback = cull_pass_.read_back();
        if (!readback) {
            return make_unexpected(readback.error());
        }
        out.cull.visible = readback->counters.visible;
        out.cull.tested = readback->counters.tested;
        out.cull.rejected_by_frustum = readback->counters.rejected_by_frustum;
        out.cull.rejected_by_layer = readback->counters.rejected_by_layer;
        out.cull.rejected_by_range = readback->counters.rejected_by_range;
        out.draws = static_cast<u32>(readback->commands.size());
    }
    if (vt_declared_) {
        const Expected<vt::VirtualTextureFrameReadback, Error> feedback = vt_frame_.read_back();
        if (!feedback) {
            return make_unexpected(feedback.error());
        }
        out.virtual_texture_requests = static_cast<u32>(feedback->requests.size());
        out.virtual_texture_dropped = feedback->dropped;
        out.virtual_texture_bytes_read = feedback->bytes_read;
    }
    return ok();
}

}  // namespace cy::rendering::assembly
