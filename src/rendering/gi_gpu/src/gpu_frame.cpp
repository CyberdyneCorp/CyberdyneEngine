// SPDX-License-Identifier: MIT
#include <cy/rendering/gi_gpu/gpu_frame.h>

#include <cy/rendering/graph/upload.h>
#include <cy/rendering/raytracing_gpu/device_structures.h>

#include <algorithm>

namespace cy::rendering::gi_gpu {
namespace {

/// Every probe slot the system's clipmap can hold: a cube of cells a level.
[[nodiscard]] u32 clipmap_probes(const gi::IlluminationSystem& system) noexcept {
    const gi::ProbeCacheSettings& probes = system.radiance().settings();
    const u32 side = (probes.half_extent_probes * 2U) + 1U;
    const u32 lattice = probes.levels * side * side * side;
    return std::max(lattice, static_cast<u32>(system.radiance().probes().size()));
}

/// The field's capacity: every brick of every level's window.
[[nodiscard]] GpuGiSceneDescription scene_for(const gi::IlluminationSystem& system,
                                              GpuGiSceneDescription scene) noexcept {
    const gi::ClipmapSettings& field = system.settings().field;
    const u32 bricks = std::max(field.resolution / 4U, 1U);
    scene.max_levels = std::max(scene.max_levels, field.levels);
    // As many as a frame of the authored world draws.
    scene.max_lights = std::max(scene.max_lights, 256U);
    scene.max_window_bricks = std::max(scene.max_window_bricks, bricks);
    scene.max_brick_slots =
        std::max(scene.max_brick_slots, field.levels * bricks * bricks * bricks);
    // Room for the cards a running world adds: what it holds now, twice over.
    scene.max_cards = std::max(scene.max_cards,
                               (static_cast<u32>(system.surfaces().pages().size()) * 2U) + 1024U);
    return scene;
}

/// A departed thing threw light about as far as it was large.
[[nodiscard]] Aabb lit_by(const Aabb& gone) noexcept {
    const Vec3 size = gone.size();
    const f32 reach = std::max({size.x, size.y, size.z});
    const Vec3 grown{reach, reach, reach};
    return Aabb::from_min_max(gone.min - grown, gone.max + grown);
}

/// The places the system's last update took light from, in as many boxes as the resolve forgets.
[[nodiscard]] u32 forgotten(Span<const Aabb> departures,
                            Aabb (&out)[gi::kScreenHistoryRegions]) noexcept {
    u32 count = 0;
    for (const Aabb& gone : departures) {
        const Aabb box = lit_by(gone);
        if (count < gi::kScreenHistoryRegions) {
            out[count++] = box;
            continue;
        }
        // More than it can hold: the one that this one makes the least larger takes it in.
        const auto growth = [&box](const Aabb& held) {
            const Vec3 merged = merge(held, box).size();
            const Vec3 own = held.size();
            return (merged.x * merged.y * merged.z) - (own.x * own.y * own.z);
        };
        Aabb& into = *std::min_element(out, out + count, [&growth](const Aabb& a, const Aabb& b) {
            return growth(a) < growth(b);
        });
        into = merge(into, box);
    }
    return count;
}

}  // namespace

GpuGiFrame::GpuGiFrame() noexcept = default;

GpuGiFrame::~GpuGiFrame() {
    destroy();
}

bool GpuGiFrame::supported(const rhi::Device& device) noexcept {
    return GpuScreenResolve::supported(device);
}

Status GpuGiFrame::create(Allocator& allocator, rhi::Device& device, gi::IlluminationSystem& system,
                          const GpuGiFrameDescription& desc) noexcept {
    if (device_ != nullptr) {
        return fail(ErrorCode::InvalidArgument, "the device GI frame is already created");
    }
    if (!supported(device)) {
        return fail(ErrorCode::Unsupported,
                    "the device GI needs compute and a shader format it ships");
    }
    if (desc.width == 0 || desc.height == 0) {
        return fail(ErrorCode::InvalidArgument, "GpuGiFrameDescription: a frame has pixels");
    }
    allocator_ = &allocator;
    device_ = &device;
    system_ = &system;
    desc_ = desc;
    desc_.cache.max_probes = desc.max_probes != 0 ? desc.max_probes : clipmap_probes(system);
    Status made = scene_.create(allocator, device, scene_for(system, desc.scene));
    if (made) {
        made = cache_.create(allocator, device, scene_, desc_.cache);
    }
    if (made) {
        cache_.bind_field(system.field());
        // A host-shaded surface cache's radiance is uploaded for the gather; a device-shaded one's
        // is already there.
        cache_.bind_host_surfaces(desc.device_caches ? nullptr : &system.surfaces());
        made = create_hardware();
    }
    if (made && desc.device_caches) {
        made = caches_.create(device, scene_, cache_, system);
    }
    if (made) {
        made = create_resolve();
    }
    if (!made) {
        destroy();
    }
    return made;
}

Status GpuGiFrame::create_resolve() noexcept {
    GpuScreenResolveDescription resolve;
    resolve.width = desc_.width;
    resolve.height = desc_.height;
    resolve.readback = desc_.readback;
    if (Status made = resolve_.create(*allocator_, *device_, cache_, resolve); !made) {
        return made;
    }
    if (desc_.debug_views) {
        GpuGiDebugViewDescription views;
        views.readback = desc_.readback;
        if (Status made = views_.create(*allocator_, *device_, resolve_, views); !made) {
            return made;
        }
    }
    resolve_.set_denoiser(system_->denoiser());
    resolve_.set_field(system_->field());
    resolve_.set_sky(system_->sky_term());
    resolve_.set_timing(true);
    return ok();
}

Status GpuGiFrame::resize(u32 width, u32 height) noexcept {
    if (device_ == nullptr || system_ == nullptr) {
        return fail(ErrorCode::InvalidArgument, "the device GI frame is not created");
    }
    if (width == 0 || height == 0) {
        return fail(ErrorCode::InvalidArgument, "GpuGiFrame::resize: a frame has pixels");
    }
    if (fits(width, height)) {
        return ok();
    }
    (void)device_->wait_idle();
    const gi::ScreenResolveSettings settings = resolve_.settings();
    views_.destroy();
    resolve_.destroy();
    desc_.width = width;
    desc_.height = height;
    if (Status made = create_resolve(); !made) {
        destroy();
        return made;
    }
    resolve_.set_settings(settings);
    return ok();
}

Status GpuGiFrame::create_hardware() noexcept {
    hardware_ = false;
    if (!desc_.hardware || !rt_gpu::DeviceStructures::supported(*device_) ||
        system_->acceleration().diagnostics().instance_count == 0) {
        return ok();
    }
    if (desc_.scene.frames_ahead > 0) {
        // `DeviceStructures` writes its vertex pool and instance table in place, one copy each.
        return fail(ErrorCode::Unsupported,
                    "the hardware tier's structures are written in place, so a host running ahead "
                    "of the device cannot use them; create the GI frame with `hardware` false");
    }
    structures_ = std::make_unique<rt_gpu::DeviceStructures>();
    if (Status made = structures_->create(*allocator_, *device_, {}); !made) {
        structures_.reset();
        return made;
    }
    system_->acceleration().set_mirror(structures_.get());
    (void)system_->acceleration().update();
    // THE STRUCTURES ARE BUILT BEFORE THE FIRST FRAME, so the first frame's ray queries find a
    // traceable scene — `samples/12-beauty`'s order, between the host's frames.
    RenderGraph graph(*allocator_);
    Status declared = structures_->declare(graph);
    if (declared) {
        declared = execute_between_frames(graph, *allocator_, *device_);
    }
    if (!declared) {
        return declared;
    }
    if (Status bound = cache_.bind_hardware(&system_->acceleration(), structures_.get()); !bound) {
        return bound;
    }
    hardware_ = true;
    return ok();
}

void GpuGiFrame::destroy() noexcept {
    if (device_ != nullptr) {
        (void)device_->wait_idle();
    }
    if (system_ != nullptr && structures_ != nullptr &&
        system_->acceleration().mirror() == structures_.get()) {
        system_->acceleration().set_mirror(nullptr);
    }
    // The host shades and gathers again from the next update.
    caches_.destroy();
    views_.destroy();
    resolve_.destroy();
    cache_.destroy();
    scene_.destroy();
    if (structures_ != nullptr) {
        structures_->destroy();
        structures_.reset();
    }
    view_settings_ = GpuGiDebugViewSettings{};
    hardware_ = false;
    system_ = nullptr;
    device_ = nullptr;
    allocator_ = nullptr;
}

Status GpuGiFrame::set_debug_view(const GpuGiDebugViewSettings& settings) noexcept {
    if (system_ == nullptr) {
        return fail(ErrorCode::InvalidArgument, "the device GI frame is not created");
    }
    if (settings.view != gi::GiDebugView::Count) {
        if (!views_.created()) {
            return fail(ErrorCode::Unsupported, "the device GI frame was created without views");
        }
        if (!GpuGiDebugView::draws(settings.view, *system_)) {
            return fail(ErrorCode::Unsupported,
                        "the device does not hold this GI view's data; draw it on the host");
        }
    }
    view_settings_ = settings;
    return ok();
}

Status GpuGiFrame::prepare(RenderGraph& graph, const GpuGiFrameView& view, u64 frame,
                           GpuGiFrameTargets& out) noexcept {
    out = GpuGiFrameTargets{};
    if (system_ == nullptr) {
        return fail(ErrorCode::InvalidArgument, "the device GI frame is not created");
    }
    const gi::IlluminationSystem& system = *system_;
    // Last frame's cost into the budget, and the budget's levers onto this frame's resolve.
    budget_.observe(last_cost());
    gi::ScreenResolveSettings settings = resolve_.settings();
    settings.mode = system.runtime_settings().mode;
    settings.max_ray_distance_metres = system.settings().max_ray_distance_metres;
    settings.reflection_thresholds = system.settings().reflection_thresholds;
    apply_levers(system, settings, resolve_);
    resolve_.set_sky(system.sky_term());
    if (Status synced = resolve_.sync(system.radiance()); !synced) {
        return synced;
    }
    resolve_.set_cache_frame(frame);
    GpuResolveView resolve_view;
    resolve_view.camera = view.eye;
    resolve_view.world_to_clip = view.world_to_clip;
    resolve_view.projection[0] = view.projection.columns[0].x;
    resolve_view.projection[1] = view.projection.columns[1].y;
    resolve_view.projection[2] = view.projection.columns[2].z;
    resolve_view.projection[3] = view.projection.columns[3].z;
    resolve_view.relative_to_view = view.relative_to_view;
    if (Status began = resolve_.begin_frame(resolve_view, frame); !began) {
        return began;
    }
    Aabb gone[gi::kScreenHistoryRegions];
    if (const u32 count = forgotten(system.departures(), gone); count != 0) {
        resolve_.set_invalidated({gone, count});
    }
    if (hardware_) {
        if (Status declared = structures_->declare(graph); !declared) {
            return declared;
        }
    }
    if (desc_.device_caches) {
        if (Status declared = caches_.declare(graph); !declared) {
            return declared;
        }
    }
    if (views_.created()) {
        if (Status prepared = views_.prepare(system, view.eye, frame, view_settings_); !prepared) {
            return prepared;
        }
    }
    out.diffuse = resolve_.import_diffuse(graph);
    out.specular = resolve_.import_specular(graph);
    if (views_.active()) {
        out.debug_view = views_.import_texture(graph);
    }
    return ok();
}

GpuGiCost GpuGiFrame::last_cost() const noexcept {
    GpuGiCost cost;
    const GpuResolveTimes times = resolve_.last_times();
    cost.resolve_ms = times.total_ms;
    cost.resolve_valid = times.valid;
    return caches_.cost(cost);
}

FrameStageDeclaration GpuGiFrame::stage() noexcept {
    return FrameStageDeclaration{&declare_stage, this};
}

PassId GpuGiFrame::declare_stage(RenderGraph& graph, const ScreenSpaceStageInputs& inputs,
                                 void* user) noexcept {
    auto& self = *static_cast<GpuGiFrame*>(user);
    const PassId first = self.resolve_.declare(graph, inputs);
    if (first == kInvalidPass) {
        return first;
    }
    if (Status declared = self.views_.declare(graph); !declared) {
        return kInvalidPass;
    }
    return first;
}

void GpuGiFrame::set_jitter(Vec2 jitter) noexcept {
    resolve_.set_jitter(jitter);
}

bool GpuGiFrame::composites() const noexcept {
    return system_ != nullptr && gi_admission(system_->runtime_settings().mode) != 0U;
}

void GpuGiFrame::write_control(u32 diffuse_slot, u32 specular_slot, u32 out[4]) const noexcept {
    if (system_ == nullptr) {
        return;
    }
    write_gi_control(diffuse_slot, specular_slot, system_->runtime_settings().mode, out);
}

}  // namespace cy::rendering::gi_gpu
