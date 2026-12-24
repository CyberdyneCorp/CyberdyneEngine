// The scene both pipeline suites render, and the harness that renders it. M8.c tasks 1b.1 and 1b.2.

#include "frame_scene.h"

#include <cy/rendering/material/standard.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <numbers>
#include <utility>

namespace cy::pipeline_test {
namespace {

/// One opaque surface per instance, whose material is the instance's own slot modulo the table.
/// `FrameSinks::surfaces` null would give one surface per instance too, with material == slot —
/// this one exists so several materials are exercised rather than one.
Span<const DrawSurface> query_surfaces(const VisibleInstance& instance, void* user) noexcept {
    auto* storage = static_cast<DrawSurface*>(user);
    storage->pipeline = 0;
    storage->material = instance.gpu_slot % kMaterialCount;
    storage->mesh = 1;
    storage->surface = 0;
    storage->blend = render::BlendMode::Opaque;
    return {storage, 1};
}

/// Where a draw's geometry is. One mesh in this scene, so the answer is the same for every draw —
/// which is the honest shape of the seam: the LOOKUP is the caller's, not the data.
bool cube_geometry(const render::DrawItem& /*item*/, const GpuDrawInstance& instance, void* user,
                   DrawGeometry& out) noexcept {
    auto* scene = static_cast<FrameScene*>(user);
    const FrameSceneHooks& hooks = scene->hooks();
    if (hooks.geometry != nullptr && hooks.geometry(instance.instance_slot, out, hooks.user)) {
        return true;
    }
    out.indices = scene->index_buffer();
    out.wide_indices = false;
    out.index_count = 36;
    out.first_index = 0;
    out.vertex_offset = 0;
    // A DEFORMED BOX reads its current half of the doubled streams and names last frame's; every
    // other box is the first half, rigid, exactly as before `deform_box` existed.
    if (instance.instance_slot == scene->deformed_box()) {
        const i32 upper = static_cast<i32>(kCubeVertices);
        out.vertex_offset = scene->deformed_current_second() ? upper : 0;
        out.previous_vertex_offset = scene->deformed_current_second() ? 0 : upper;
        out.has_previous_vertices = true;
    }
    return true;
}

[[nodiscard]] Status upload_bytes(rhi::Device& device, rhi::BufferHandle buffer, const void* source,
                                  u64 bytes, u64 offset = 0) noexcept {
    void* mapped = device.buffer_mapped_pointer(buffer);
    if (mapped == nullptr) {
        return fail(ErrorCode::Internal, "pipeline test: a geometry buffer is not mapped");
    }
    const auto* from = static_cast<const u8*>(source);
    auto* to = static_cast<u8*>(mapped) + offset;
    for (u64 index = 0; index < bytes; ++index) {
        to[index] = from[index];
    }
    return ok();
}

[[nodiscard]] Expected<rhi::BufferHandle, Error> make_upload(rhi::Device& device, const char* name,
                                                             u64 bytes,
                                                             rhi::BufferUsage usage) noexcept {
    rhi::BufferDescription description;
    description.name = name;
    description.size = bytes;
    description.usage = usage;
    description.memory = rhi::MemoryUse::Upload;
    return device.create_buffer(description);
}

/// The display-referred format the frame's output is imported in. `Rgba8Unorm` rather than
/// `Rgba8Srgb`: `cy/fullscreen.slang`'s resolve does not apply the transfer function because a
/// swapchain is normally sRGB and the hardware applies it on write, so a UNORM capture is the one
/// that reads back the numbers the shader produced.
inline constexpr rhi::Format kOutputFormat = rhi::Format::Rgba8Unorm;

/// The readback pass: the frame's output into a host-visible buffer.
struct Readback {
    ResourceId output = kInvalidResource;
    rhi::BufferHandle buffer;
    u32 width = kWidth;
    u32 height = kHeight;
};

void record_readback(const PassContext& context, void* user) noexcept {
    auto* readback = static_cast<Readback*>(user);
    rhi::BufferTextureCopy region;
    region.texture_extent = rhi::Extent3D{readback->width, readback->height, 1};
    context.commands->copy_texture_to_buffer(context.executor->texture(readback->output),
                                             readback->buffer,
                                             Span<const rhi::BufferTextureCopy>(&region, 1));
}

}  // namespace

Status FrameScene::create_geometry(rhi::Device& device) noexcept {
    struct Request {
        const char* name;
        const void* source;
        u64 bytes;
        rhi::BufferUsage usage;
        rhi::BufferHandle* out;
    };
    // THE VERTEX STREAMS HOLD THE CUBE TWICE — the two halves `deform_box` draws a deformed box
    // from — and every other draw reads the first half, so a scene that deforms nothing draws the
    // bytes it always drew. The indices are the cube's once: a draw's vertex offset picks the half.
    const Request requests[] = {
        {"cube positions", mesh_.positions, sizeof(mesh_.positions), rhi::BufferUsage::Vertex,
         &positions_},
        {"cube normals", mesh_.normals, sizeof(mesh_.normals), rhi::BufferUsage::Vertex, &normals_},
        {"cube uvs", mesh_.uvs, sizeof(mesh_.uvs), rhi::BufferUsage::Vertex, &uvs_},
        {"cube indices", mesh_.indices, sizeof(mesh_.indices), rhi::BufferUsage::Index, &indices_},
    };
    for (const Request& request : requests) {
        const u32 copies = request.out == &indices_ ? 1U : 2U;
        Expected<rhi::BufferHandle, Error> made =
            make_upload(device, request.name, request.bytes * copies, request.usage);
        if (!made.has_value()) {
            return make_unexpected(made.error());
        }
        *request.out = *made;
        for (u32 copy = 0; copy < copies; ++copy) {
            if (Status written = upload_bytes(device, *request.out, request.source, request.bytes,
                                              request.bytes * copy);
                !written) {
                return written;
            }
        }
    }
    return ok();
}

Status FrameScene::deform_box(u32 which, Vec3 model_offset, bool current_second) noexcept {
    if (!built_ || which == 0 || which >= kInstanceCount) {
        return fail(ErrorCode::InvalidArgument,
                    "pipeline test: only a built scene's boxes 1 to 11 can be deformed");
    }
    deformed_box_ = which;
    deformed_second_ = current_second;
    // This frame's half is the cube as it is; last frame's is the cube before it moved.
    f32 previous[kCubeVertices * 3] = {};
    for (u32 vertex = 0; vertex < kCubeVertices; ++vertex) {
        previous[(vertex * 3U) + 0] = mesh_.positions[(vertex * 3U) + 0] - model_offset.x;
        previous[(vertex * 3U) + 1] = mesh_.positions[(vertex * 3U) + 1] - model_offset.y;
        previous[(vertex * 3U) + 2] = mesh_.positions[(vertex * 3U) + 2] - model_offset.z;
    }
    const u64 half = sizeof(mesh_.positions);
    if (Status written =
            upload_bytes(*device_, positions_, mesh_.positions, half, current_second ? half : 0U);
        !written) {
        return written;
    }
    return upload_bytes(*device_, positions_, previous, half, current_second ? 0U : half);
}

Status FrameScene::create_materials() noexcept {
    if (Status described =
            describe_standard_material(program_, Name::intern("standard"),
                                       render::ShadingModel::Lit, render::BlendMode::Opaque);
        !described) {
        return described;
    }
    const StandardParameters ids;
    // THE OFFSETS ARE DERIVED, WHICH IS THE POINT. `cy/frame.slang` reads base colour, roughness,
    // metallic and emission out of the GPU material table at word offsets it is TOLD, and this is
    // where they are looked up. A hardcoded number here would be a second description of a layout
    // `describe_standard_material` already decides.
    const ParameterId wanted[4] = {ids.base_color_factor, ids.roughness_factor, ids.metallic_factor,
                                   ids.emission_color};
    for (u32 index = 0; index < 4U; ++index) {
        const MaterialParameter* parameter = program_.find(wanted[index]);
        if (parameter == nullptr) {
            return fail(ErrorCode::NotFound,
                        "pipeline test: the standard material lacks a parameter the frame reads");
        }
        material_offsets_[index] = parameter->offset / 4U;
    }

    MaterialTable& table = assembly_.materials();
    for (u32 slot = 0; slot < kMaterialCount; ++slot) {
        Expected<u32, Error> allocated = table.allocate();
        if (!allocated.has_value()) {
            return make_unexpected(allocated.error());
        }
        material_slots_[slot] = *allocated;
        if (Status defaults = apply_standard_defaults(program_, table, *allocated, ids);
            !defaults) {
            return defaults;
        }
        const Vec4 colour{kMaterialColours[slot][0], kMaterialColours[slot][1],
                          kMaterialColours[slot][2], 1.0F};
        if (Status set = table.set_color(program_, *allocated, ids.base_color_factor, colour);
            !set) {
            return set;
        }
        if (Status set = table.set_float(program_, *allocated, ids.roughness_factor,
                                         0.25F + (0.2F * static_cast<f32>(slot)));
            !set) {
            return set;
        }
        if (Status set = table.set_float(program_, *allocated, ids.metallic_factor,
                                         slot == 2U ? 1.0F : 0.0F);
            !set) {
            return set;
        }
    }
    return ok();
}

Status FrameScene::fill_index() noexcept {
    if (Status sized = instances_.resize(kInstanceCount); !sized) {
        return sized;
    }
    if (Status sized = boxes_.resize(kInstanceCount); !sized) {
        return sized;
    }
    for (u32 which = 0; which < kInstanceCount; ++which) {
        // Eleven boxes on a ring the camera looks into, and one wide slab under them so the frame
        // has a floor for the point lights to fall on. A scene with nothing but floating boxes
        // photographs as floating boxes, and a reader cannot tell a shading defect from the layout.
        const bool floor = which == 0;
        const f32 angle = static_cast<f32>(which) * 0.5711986643F;
        const f32 radius = 2.1F + (static_cast<f32>(which % 3U) * 0.55F);
        Vec3 centre =
            floor ? Vec3{0.0F, -1.9F, -8.0F}
                  : Vec3{radius * std::cos(angle), -1.1F + (0.42F * static_cast<f32>(which % 4U)),
                         -6.4F - (radius * std::sin(angle) * 0.9F)};
        f32 half = floor ? 6.0F : 0.34F + (0.09F * static_cast<f32>(which % 5U));
        if (!floor && hooks_.place_box != nullptr) {
            hooks_.place_box(which, centre, half, hooks_.user);
        }
        Vec3 extents{half, floor ? 0.125F : half, half};
        if (hooks_.shape_box != nullptr) {
            hooks_.shape_box(which, centre, extents, hooks_.user);
            half = std::max({extents.x, extents.y, extents.z});
        }

        SpatialEntry entry;
        entry.bounds = Aabb::from_center_extents(centre, extents);
        boxes_[which] = entry.bounds;
        entry.stable_id =
            hooks_.stable_id != nullptr ? hooks_.stable_id(which, hooks_.user) : 900U + which;
        entry.gpu_slot = which;
        if (hooks_.layer_mask != nullptr) {
            entry.layer_mask = hooks_.layer_mask(which, hooks_.user);
        }
        // The half-diagonal of a cube of this half-extent: sqrt(3), which is what bounds a box
        // by a sphere and is spelled from the standard library rather than as a literal.
        entry.radius = half * std::numbers::sqrt3_v<f32>;
        Expected<u32, Error> slot = index_.insert(entry);
        if (!slot.has_value()) {
            return make_unexpected(slot.error());
        }
        index_slots_[which] = *slot;
        centres_[which] = centre;
        heights_[which] = extents.y;

        // The instance's placement, model to CAMERA-RELATIVE. The camera is at the origin looking
        // down -Z in this scene, so the camera-relative position IS the position — which is the
        // arrangement design.md §3 wants and the reason there is no world matrix anywhere here.
        InstanceTransform& transform = instances_[which];
        transform.row0[0] = extents.x * 2.0F;
        transform.row1[1] = extents.y * 2.0F;
        transform.row2[2] = extents.z * 2.0F;
        transform.row0[3] = centre.x - eye_.x;
        transform.row1[3] = centre.y - eye_.y;
        transform.row2[3] = centre.z - eye_.z;
        Vec3 tint{1.0F, 1.0F, 1.0F};
        if (hooks_.tint_box != nullptr) {
            hooks_.tint_box(which, tint, hooks_.user);
        }
        transform.tint[0] = tint.x;
        transform.tint[1] = tint.y;
        transform.tint[2] = tint.z;
        transform.tint[3] = 1.0F;
        if (hooks_.place_row != nullptr) {
            hooks_.place_row(which, transform, hooks_.user);
        }
    }

    if (Status sized = lights_.resize(3); !sized) {
        return sized;
    }
    lights_[0].kind = render::LightKind::Directional;
    lights_[0].intensity = 22000.0F;
    // THE DIRECTION IS THE TRANSFORM'S FORWARD, and an identity rotation means (0, 0, -1): a sun
    // that travels straight away from the camera and leaves every horizontal surface unlit. The sun
    // here comes from above and behind the camera's right shoulder, which is what puts light on
    // both the boxes' faces and the floor.
    lights_[0].transform = Transform::from_translation(Vec3{0.0F, 12.0F, 4.0F});
    lights_[0].transform.rotation =
        Quat::look_rotation(normalize(Vec3{-0.28F, -0.82F, -0.50F}), Vec3{0.0F, 1.0F, 0.0F});
    lights_[0].color[0] = 1.0F;
    lights_[0].color[1] = 0.96F;
    lights_[0].color[2] = 0.88F;
    lights_[0].stable_id = 1;
    for (u32 which = 1; which < 3U; ++which) {
        lights_[which].kind = render::LightKind::Point;
        lights_[which].intensity = 9000.0F;
        lights_[which].range = 16.0F;
        lights_[which].transform =
            Transform::from_translation(Vec3{which == 1U ? -3.2F : 3.2F, 1.4F, -5.4F});
        lights_[which].color[0] = which == 1U ? 0.4F : 1.0F;
        lights_[which].color[1] = which == 1U ? 0.7F : 0.5F;
        lights_[which].color[2] = which == 1U ? 1.0F : 0.3F;
        lights_[which].stable_id = 1 + which;
    }
    if (hooks_.lights != nullptr) {
        hooks_.lights(lights_, hooks_.user);
    }
    return ok();
}

Status FrameScene::fill_particles() noexcept {
    if (Status sized = particles_.resize(kParticleCount); !sized) {
        return sized;
    }
    // A plume: a deterministic pseudo-random spray, so the picture is the same every run and a
    // difference between two captures is a difference in the renderer.
    u32 state = 0x9E3779B9U;
    const auto next = [&state]() noexcept {
        state = (state * 1664525U) + 1013904223U;
        return static_cast<f32>(state >> 8U) / static_cast<f32>(1U << 24U);
    };
    for (u32 which = 0; which < kParticleCount; ++which) {
        const f32 age = static_cast<f32>(which) / static_cast<f32>(kParticleCount);
        const f32 spread = 0.25F + (age * 1.1F);
        particles_[which].position[0] = -0.75F + ((next() - 0.5F) * spread);
        particles_[which].position[1] = -1.5F + (age * 2.2F) + ((next() - 0.5F) * 0.15F);
        // In FRONT of the boxes rather than among them: the effect is what the picture is of, and a
        // plume behind an opaque wall photographs as an opaque wall.
        particles_[which].position[2] = -3.4F + ((next() - 0.5F) * spread);
        particles_[which].size = 0.07F + ((1.0F - age) * 0.17F);
        // RADIANCE, NOT A COLOUR. The frame's colour target is scene-referred and the tonemap is
        // downstream, so a particle's emission is in the same physical range as a light's — a
        // colour of 1 would be invisible at the exposure a 22 000 lux sun is viewed through, and
        // that is a real property of a physically-based frame rather than a fudge factor.
        const f32 glow = 13000.0F * (1.0F - (age * 0.75F));
        particles_[which].color[0] = glow;
        particles_[which].color[1] = glow * (0.30F + (0.45F * (1.0F - age)));
        particles_[which].color[2] = glow * (0.05F + (0.12F * (1.0F - age)));
        particles_[which].color[3] = 0.85F * (1.0F - age) * (1.0F - age);
    }
    return ok();
}

Status FrameScene::build(rhi::Device& device, const BloomSettings* bloom) noexcept {
    device_ = &device;

    AssemblyDescription description;
    description.width = width_;
    description.height = height_;
    description.near_plane = 0.1F;
    description.far_plane = 120.0F;
    description.clusters = ClusterGridConfig{32, 24, 32};
    description.material_capacity = kMaterialCount;
    description.max_draws = 64;
    description.max_instances = 64;
    // The CPU cull path, deliberately: the device dispatch produces the same `CullResults` and this
    // suite is about what is RECORDED rather than about where the cull ran.
    description.gpu_culling = false;
    if (hooks_.configure != nullptr) {
        hooks_.configure(description, hooks_.user);
    }
    // Temporal antialiasing, unless the hook chose the other temporal stage: the two are one step
    // of the chain, and a scene a temporal upscaler reconstructs has the upscaler instead.
    if (!description.post.temporal_upscaling) {
        description.post.temporal_antialiasing = true;
    }
    if (bloom != nullptr) {
        description.post.bloom = true;
        description.bloom = *bloom;
    }
    if (Status made = assembly_.initialize(description); !made) {
        return made;
    }
    if (Status attached = assembly_.attach_device(device); !attached) {
        return attached;
    }

    PipelineSetup setup;
    setup.color_format = description.color_format;
    setup.depth_format = description.depth_format;
    setup.output_format = kOutputFormat;
    setup.prepass_normal = true;
    setup.prepass_velocity = true;
    if (hooks_.pipelines != nullptr) {
        hooks_.pipelines(setup, hooks_.user);
    }
    if (Status made = pipelines_.initialize(device, setup); !made) {
        return made;
    }

    Expected<ClusterGrid, Error> grid = make_cluster_grid(
        description.clusters, width_, height_, description.near_plane, description.far_plane);
    if (!grid.has_value()) {
        return make_unexpected(grid.error());
    }
    const BindingCapacity capacity =
        BindingCapacity::for_grid(*grid, description.max_draws, description.max_instances,
                                  description.material_capacity, light_capacity_);
    if (Status made = bindings_.initialize(device, pipelines_, capacity); !made) {
        return made;
    }
    if (Status made = recorder_.initialize(pipelines_, bindings_); !made) {
        return made;
    }
    if (bloom != nullptr) {
        if (Status made = bloom_.initialize(device, pipelines_); !made) {
            return made;
        }
        recorder_.set_bloom(&bloom_);
    }
    const u32 particle_capacity =
        hooks_.particle_capacity > kParticleCount ? hooks_.particle_capacity : kParticleCount;
    if (Status made = effect_.initialize(device, pipelines_, particle_capacity); !made) {
        return made;
    }
    if (Status made = create_geometry(device); !made) {
        return made;
    }
    if (Status made = create_materials(); !made) {
        return made;
    }
    if (Status made = fill_index(); !made) {
        return made;
    }
    if (Status made = fill_particles(); !made) {
        return made;
    }

    GeometrySource geometry;
    geometry.streams[kPositionStream] = positions_;
    geometry.streams[kNormalStream] = normals_;
    geometry.streams[kUvStream] = uvs_;
    geometry.geometry = &cube_geometry;
    geometry.user = this;
    recorder_.set_geometry(geometry);

    near_plane_ = description.near_plane;
    far_plane_ = description.far_plane;
    projection_ =
        perspective_reversed_z(fov_y_radians_, static_cast<f32>(width_) / static_cast<f32>(height_),
                               description.near_plane, description.far_plane);
    view_ = look_at(Vec3{0.0F, 0.0F, 0.0F}, Vec3{0.0F, 0.0F, -1.0F}, Vec3{0.0F, 1.0F, 0.0F});
    relative_view_ = view_;
    set_eye(eye_);

    rhi::BufferDescription readback_description;
    readback_description.name = "pipeline readback";
    readback_description.size = readback_bytes();
    readback_description.usage = rhi::BufferUsage::TransferDestination;
    readback_description.memory = rhi::MemoryUse::Readback;
    Expected<rhi::BufferHandle, Error> readback = device.create_buffer(readback_description);
    if (!readback.has_value()) {
        return make_unexpected(readback.error());
    }
    readback_ = *readback;

    rhi::TextureDescription output;
    output.name = "pipeline output";
    output.format = kOutputFormat;
    output.extent = rhi::Extent3D{width_, height_, 1};
    output.usage = rhi::TextureUsage::ColorAttachment | rhi::TextureUsage::TransferSource;
    Expected<rhi::TextureHandle, Error> created = device.create_texture(output);
    if (!created.has_value()) {
        return make_unexpected(created.error());
    }
    output_ = *created;
    built_ = true;
    return ok();
}

Status FrameScene::read_pixels() noexcept {
    if (Status sized = pixels_.resize(usize{width_} * usize{height_}); !sized) {
        return sized;
    }
    const auto* mapped = static_cast<const u32*>(device_->buffer_mapped_pointer(readback_));
    if (mapped == nullptr) {
        return fail(ErrorCode::Internal, "pipeline test: the readback buffer is not mapped");
    }
    for (usize index = 0; index < pixels_.size(); ++index) {
        pixels_[index] = mapped[index];
    }
    return ok();
}

Status FrameScene::render(RecordMode mode, AssemblyReport& out) noexcept {
    if (!built_) {
        return fail(ErrorCode::Unavailable, "pipeline test: build() was not called");
    }
    rhi::Device& device = *device_;
    Expected<u32, Error> began = device.begin_frame();
    if (!began.has_value()) {
        return make_unexpected(began.error());
    }
    const u32 slot = *began;

    recorder_.clear_extensions();
    effect_.reset_report();
    if (mode == RecordMode::CallbacksAndParticles) {
        const Span<const particles::ParticleInstance> drawn =
            hooks_.particles != nullptr ? hooks_.particles(hooks_.user) : particles_.span();
        if (Status uploaded = effect_.upload(slot, drawn); !uploaded) {
            return uploaded;
        }
        if (Status added = recorder_.add_extension(effect_.extension()); !added) {
            return added;
        }
    }

    graph_.reset();
    assembly::AssemblyView view;
    view.fov_y_radians = fov_y_radians_;
    view.view = view_;
    view.projection = projection_;
    view.cull.frustum = Frustum::from_view_projection(projection_ * view_);
    view.cull.camera_position = eye_;
    view.cull.camera_forward = forward_;
    view.cull.fov_y_radians = view.fov_y_radians;
    view.lights = lights_.span();
    view.sun_direction = Vec3{0.35F, 0.86F, 0.37F};

    // IMPORTED, not frame-owned, and `Undefined` every frame because the resolve clears it: the
    // graph derives the transition from whatever the previous frame left it in, and "the contents
    // are discarded" is the truth here rather than a shortcut.
    TextureRequest request;
    request.name = "pipeline output";
    request.format = kOutputFormat;
    request.width = width_;
    request.height = height_;
    request.extra_usage = rhi::TextureUsage::TransferSource;
    view.output = graph_.import_texture(request, output_, rhi::ImageUse::Undefined);

    DrawSurface surface;
    FrameSinks sinks;
    if (mode == RecordMode::None) {
        // THE CONTROL. This is exactly what every caller in the tree supplied before M8.c: a
        // surface query and no record callbacks at all.
        sinks.surfaces = &query_surfaces;
        sinks.surfaces_user = &surface;
    } else {
        if (Status bound = recorder_.bind(assembly_); !bound) {
            return bound;
        }
        sinks = recorder_.sinks();
        sinks.surfaces = &query_surfaces;
        sinks.surfaces_user = &surface;
    }
    if (hooks_.before_assemble != nullptr) {
        if (Status hooked = hooks_.before_assemble(graph_, view, sinks, hooks_.user); !hooked) {
            return hooked;
        }
    }

    if (Status assembled = assembly_.assemble(index_, view, sinks, graph_, out); !assembled) {
        return assembled;
    }

    if (mode != RecordMode::None) {
        // The upload happens after `assemble` because the light records and the cluster lists are
        // its outputs, and before `execute` because the record callbacks read the sets it writes.
        GlobalsData globals;
        // EV-like exposure, and it has to be here rather than in the shader: the frame's colour
        // target holds illuminance in physical units — a 22 000 lux sun on a 0.8 albedo surface is
        // a few thousand nits — and `cy/fullscreen.slang`'s resolve divides by 2^-stops before it
        // tonemaps. Zero stops photographs a physically-lit scene as a white rectangle, which is
        // exactly what the first run of this suite produced.
        globals.exposure_stops = -11.4F;
        FrameUpload upload =
            upload_for(assembly_, out, projection_ * relative_view_, relative_view_,
                       instances_.span(), globals, material_offsets_);
        // WHERE THE MATERIAL'S TEXTURE SLOTS ARE, which `upload_for` does not take: every caller
        // in the tree predates the field, and one that says nothing gets `kNoMaterialTexture` and
        // the constant-shaded frame it has always uploaded. See `bind_material_texture`.
        for (u32 index = 0; index < 4U; ++index) {
            upload.view.material_textures[index] = material_texture_offsets_[index];
        }
        if (getenv("CY_PIPELINE_DEBUG") != nullptr && !upload.lights.empty()) {
            const GpuLight& light = upload.lights[0];
            std::fprintf(stderr, "light0 intensity=%f colour=(%f %f %f) kind=%u\n",
                         static_cast<double>(light.intensity), static_cast<double>(light.color[0]),
                         static_cast<double>(light.color[1]), static_cast<double>(light.color[2]),
                         light.kind);
            const auto* words = reinterpret_cast<const f32*>(upload.materials.data());
            std::fprintf(stderr,
                         "material0 base=(%f %f %f) rough=%f metal=%f offsets=%u %u %u %u\n",
                         static_cast<double>(words[material_offsets_[0]]),
                         static_cast<double>(words[material_offsets_[0] + 1]),
                         static_cast<double>(words[material_offsets_[0] + 2]),
                         static_cast<double>(words[material_offsets_[1]]),
                         static_cast<double>(words[material_offsets_[2]]), material_offsets_[0],
                         material_offsets_[1], material_offsets_[2], material_offsets_[3]);
        }
        if (hooks_.before_upload != nullptr) {
            if (Status hooked = hooks_.before_upload(upload, hooks_.user); !hooked) {
                return hooked;
            }
        }
        if (Status uploaded = bindings_.upload(slot, upload); !uploaded) {
            return uploaded;
        }
    }

    if (hooks_.after_assemble != nullptr) {
        if (Status hooked = hooks_.after_assemble(graph_, assembly_.resources(), hooks_.user);
            !hooked) {
            return hooked;
        }
    }

    Readback readback;
    readback.output = assembly_.resources().output;
    readback.buffer = readback_;
    readback.width = width_;
    readback.height = height_;
    if (read_back_ && readback.output != kInvalidResource) {
        // THE DESTINATION IS IMPORTED AND THE WRITE IS DECLARED, and both halves are load-bearing.
        // `rhi-and-render-graph`'s culling rule drops a pass whose output nothing consumes, and the
        // first version of this declared a READ of the output and no write at all — so the graph
        // culled the capture, the copy never happened, and every committed picture was uniformly
        // zero. A write to an imported resource is a culling root, which is what makes this
        // survive.
        BufferRequest capture_request;
        capture_request.name = "pipeline capture";
        capture_request.size = readback_bytes();
        capture_request.extra_usage = rhi::BufferUsage::TransferDestination;
        const ResourceId destination = graph_.import_buffer(capture_request, readback_);
        graph_.add_pass("capture", rhi::QueueKind::Graphics)
            .read(readback.output, rhi::Access::TransferRead)
            .write(destination, rhi::Access::TransferWrite)
            .record(&record_readback, &readback);
        // The host boundary declared as a dependency, so the graph emits the transfer-to-host
        // barrier rather than this suite relying on coherent memory and a fence. M3 spike, 6f.
        graph_.add_pass("capture host", rhi::QueueKind::Graphics)
            .read(destination, rhi::Access::HostRead)
            .side_effect();
    }

    GraphExecutor executor(*allocator_, device);
    Status executed = assembly_.execute(executor, graph_, out);
    if (executed) {
        executed = device.wait_idle();
    }
    if (executed && read_back_ && readback.output != kInvalidResource) {
        executed = read_pixels();
    }
    executor.release();
    if (Status ended = device.end_frame(); !ended && executed) {
        return ended;
    }
    return executed;
}

void FrameScene::place_row(u32 which) noexcept {
    InstanceTransform& transform = instances_[which];
    transform.row0[3] = centres_[which].x - eye_.x;
    transform.row1[3] = centres_[which].y - eye_.y;
    transform.row2[3] = centres_[which].z - eye_.z;
    if (hooks_.place_row != nullptr) {
        hooks_.place_row(which, transform, hooks_.user);
    }
}

void FrameScene::set_fov(f32 fov_y_radians) noexcept {
    fov_y_radians_ = fov_y_radians;
    if (built_) {
        projection_ = perspective_reversed_z(fov_y_radians_,
                                             static_cast<f32>(width_) / static_cast<f32>(height_),
                                             near_plane_, far_plane_);
    }
}

Status FrameScene::move_box(u32 which, Vec3 centre) noexcept {
    if (which == 0 || which >= kInstanceCount || instances_.size() != kInstanceCount) {
        return fail(ErrorCode::InvalidArgument,
                    "pipeline test: only a built scene's boxes 1 to 11 can be moved");
    }
    centres_[which] = centre;
    place_row(which);
    return index_.update(
        index_slots_[which],
        Aabb::from_center_extents(centre, Vec3{instances_[which].row0[0] * 0.5F, heights_[which],
                                               instances_[which].row2[2] * 0.5F}));
}

void FrameScene::set_camera(Vec3 eye, Vec3 forward) noexcept {
    eye_ = eye;
    forward_ = forward;
    view_ = look_at(eye, eye + forward, Vec3{0.0F, 1.0F, 0.0F});
    relative_view_ = look_at(Vec3{0.0F, 0.0F, 0.0F}, forward, Vec3{0.0F, 1.0F, 0.0F});
    for (u32 which = 0; which < instances_.size(); ++which) {
        place_row(which);
    }
}

void FrameScene::set_eye(Vec3 eye) noexcept {
    eye_ = eye;
    // THE SAME ROTATION, MOVED: the scene always looks down -Z, and a view built from the eye and
    // a target one metre ahead of it is `relative_view_` with the eye's translation — at the
    // origin, the matrix this scene always used, bit for bit.
    view_ = look_at(eye, Vec3{eye.x, eye.y, eye.z - 1.0F}, Vec3{0.0F, 1.0F, 0.0F});
    for (u32 which = 0; which < instances_.size(); ++which) {
        place_row(which);
    }
}

Status FrameScene::bind_material_texture(rhi::BindlessIndex slot,
                                         Span<const MaterialTextureSlot> resident) noexcept {
    if (!built_) {
        return fail(ErrorCode::Unavailable, "pipeline test: build() was not called");
    }
    const StandardParameters ids;
    // THE OFFSET IS DERIVED, exactly as the four constant offsets above it are: it is a property
    // of the program's layout, and a literal here would be a second description of it.
    const MaterialParameter* parameter = program_.find(ids.base_color_texture);
    if (parameter == nullptr) {
        return fail(ErrorCode::NotFound,
                    "pipeline test: the standard material has no base colour texture slot");
    }
    material_texture_offsets_[0] = parameter->offset / 4U;

    MaterialTable& table = assembly_.materials();
    for (const u32 material : material_slots_) {
        if (Status set = table.set_texture(program_, material, ids.base_color_texture, slot);
            !set) {
            return set;
        }
    }
    return bindings_.set_material_textures(resident);
}

Status FrameScene::bind_material_maps(rhi::BindlessIndex normal, rhi::BindlessIndex orm,
                                      rhi::BindlessIndex glow, Vec4 emission,
                                      Span<const MaterialTextureSlot> resident) noexcept {
    if (!built_) {
        return fail(ErrorCode::Unavailable, "pipeline test: build() was not called");
    }
    const StandardParameters ids;
    const std::pair<ParameterId, rhi::BindlessIndex> maps[] = {
        {ids.normal_texture, normal}, {ids.orm_texture, orm}, {ids.emission_texture, glow}};
    MaterialTable& table = assembly_.materials();
    for (const u32 material : material_slots_) {
        for (u32 word = 0; word < 3U; ++word) {
            const MaterialParameter* parameter = program_.find(maps[word].first);
            if (parameter == nullptr) {
                return fail(ErrorCode::NotFound,
                            "pipeline test: the standard material lacks a texture slot");
            }
            material_texture_offsets_[word + 1U] = parameter->offset / 4U;
            if (Status set =
                    table.set_texture(program_, material, maps[word].first, maps[word].second);
                !set) {
                return set;
            }
        }
        if (Status set = table.set_float(program_, material, ids.roughness_factor, 1.0F); !set) {
            return set;
        }
        if (Status set = table.set_float(program_, material, ids.metallic_factor, 1.0F); !set) {
            return set;
        }
        if (Status set = table.set_color(program_, material, ids.emission_color, emission); !set) {
            return set;
        }
    }
    return bindings_.set_material_textures(resident);
}

u32 FrameScene::differing_texels(Span<const u32> other) const noexcept {
    if (other.size() != pixels_.size()) {
        return static_cast<u32>(pixels_.size() > other.size() ? pixels_.size() : other.size());
    }
    u32 differing = 0;
    for (usize index = 0; index < pixels_.size(); ++index) {
        const u32 a = pixels_[index];
        const u32 b = other[index];
        for (u32 channel = 0; channel < 4U; ++channel) {
            const auto left = static_cast<i32>((a >> (channel * 8U)) & 0xFFU);
            const auto right = static_cast<i32>((b >> (channel * 8U)) & 0xFFU);
            if (left - right > 1 || right - left > 1) {
                ++differing;
                break;
            }
        }
    }
    return differing;
}

void FrameScene::release() noexcept {
    if (device_ == nullptr) {
        return;
    }
    (void)device_->wait_idle();
    effect_.shutdown();
    bindings_.shutdown();
    bloom_.shutdown();
    pipelines_.shutdown();
    if (!output_.is_null()) {
        device_->destroy_texture(output_);
        output_ = rhi::TextureHandle{};
    }
    rhi::BufferHandle* buffers[] = {&positions_, &normals_, &uvs_, &indices_, &readback_};
    for (rhi::BufferHandle* handle : buffers) {
        if (!handle->is_null()) {
            device_->destroy_buffer(*handle);
            *handle = rhi::BufferHandle{};
        }
    }
    device_ = nullptr;
    built_ = false;
}

}  // namespace cy::pipeline_test
