// The per-frame uploads and the descriptor sets that name them. M8.c task 1b.1.

#include <cy/rendering/pipeline/frame_bindings.h>

#include <algorithm>
#include <cstring>

namespace cy::rendering::pipeline {
namespace {

/// One buffer of the ring. Every one of them is `Upload` memory and persistently mapped, which is
/// what `rhi::Device::buffer_mapped_pointer` documents: mapping is not free and a per-frame ring is
/// written every frame.
[[nodiscard]] Expected<rhi::BufferHandle, Error> make_buffer(rhi::Device& device, const char* name,
                                                             u64 bytes,
                                                             rhi::BufferUsage usage) noexcept {
    rhi::BufferDescription description;
    description.name = name;
    // Never zero: a device refuses a zero-size buffer, and a frame with no lights is an ordinary
    // frame rather than an error. One element's worth is the floor.
    description.size = bytes == 0 ? 16U : bytes;
    description.usage = usage;
    description.memory = rhi::MemoryUse::Upload;
    return device.create_buffer(description);
}

template <typename T>
[[nodiscard]] Status copy_span(rhi::Device& device, rhi::BufferHandle buffer, Span<const T> source,
                               u32 capacity, const char* what) noexcept {
    if (source.size() > capacity) {
        return fail(ErrorCode::OutOfRange, what);
    }
    if (source.empty()) {
        return ok();
    }
    void* mapped = device.buffer_mapped_pointer(buffer);
    if (mapped == nullptr) {
        return fail(ErrorCode::Internal, "frame bindings: a ring buffer is not mapped");
    }
    std::memcpy(mapped, source.data(), source.size() * sizeof(T));
    return ok();
}

template <typename T>
[[nodiscard]] Status copy_value(rhi::Device& device, rhi::BufferHandle buffer,
                                const T& value) noexcept {
    void* mapped = device.buffer_mapped_pointer(buffer);
    if (mapped == nullptr) {
        return fail(ErrorCode::Internal, "frame bindings: a constant buffer is not mapped");
    }
    std::memcpy(mapped, &value, sizeof(T));
    return ok();
}

[[nodiscard]] rhi::DescriptorWrite buffer_write(u32 binding, rhi::DescriptorKind kind,
                                                rhi::BufferHandle buffer) noexcept {
    rhi::DescriptorWrite write;
    write.binding = binding;
    write.kind = kind;
    write.buffer = buffer;
    write.buffer_offset = 0;
    write.buffer_range = 0;  // the rest of the buffer
    return write;
}

/// How far apart the shadow views' blocks are: what every device's uniform offsets may be.
constexpr u64 kShadowViewStride = ((sizeof(FrameViewData) + 255U) / 256U) * 256U;

}  // namespace

BindingCapacity BindingCapacity::for_grid(const ClusterGrid& grid, u32 max_draws, u32 max_instances,
                                          u32 material_capacity, u32 max_lights) noexcept {
    BindingCapacity capacity;
    capacity.lights = max_lights;
    // One header per (cluster, element type) and one index per element a cluster may hold. Both
    // come off the grid rather than off a guess, so the ring cannot be smaller than the assignment
    // that fills it.
    const u64 clusters = grid.cluster_count();
    capacity.cluster_headers = static_cast<u32>(clusters * kClusterElementTypeCount) + 1U;
    capacity.cluster_indices =
        static_cast<u32>(clusters * grid.max_elements_per_cluster * kClusterElementTypeCount) + 1U;
    capacity.draws = max_draws;
    capacity.instances = max_instances;
    capacity.material_bytes = material_capacity * kMaterialBlockBytes;
    return capacity;
}

FrameBindings::~FrameBindings() {
    shutdown();
}

Span<const rhi::DescriptorSetHandle> FrameBindings::sets() const noexcept {
    return {sets_, kSetCount};
}

Span<const rhi::DescriptorSetHandle> FrameBindings::spot_shadow_sets(u32 view) const noexcept {
    if (view >= spot_view_count_) {
        return {};
    }
    return {shadow_sets_[kMaxSunCascades + view], kSetCount};
}

Span<const rhi::DescriptorSetHandle> FrameBindings::sun_cascade_sets(u32 index) const noexcept {
    if (index >= cascade_view_count_) {
        return {};
    }
    return {shadow_sets_[index], kSetCount};
}

LightBuffers FrameBindings::light_buffers() const noexcept {
    if (!ready_) {
        return {};
    }
    const Slot& slot = slots_[current_slot_];
    return {slot.lights, slot.cluster_headers, slot.cluster_indices};
}

Status FrameBindings::create_slot(rhi::Device& device, u32 index) noexcept {
    Slot& slot = slots_[index];
    struct Request {
        const char* name;
        u64 bytes;
        rhi::BufferUsage usage;
        rhi::BufferHandle* out;
    };
    const Request requests[] = {
        {"cy frame globals", sizeof(GlobalsData), rhi::BufferUsage::Uniform, &slot.globals},
        {"cy frame view", sizeof(FrameViewData), rhi::BufferUsage::Uniform, &slot.view},
        {"cy frame lights", u64{capacity_.lights} * sizeof(GpuLight),
         rhi::BufferUsage::Storage | rhi::BufferUsage::TransferSource, &slot.lights},
        {"cy frame cluster headers", u64{capacity_.cluster_headers} * sizeof(ClusterHeader),
         rhi::BufferUsage::Storage, &slot.cluster_headers},
        {"cy frame cluster indices", u64{capacity_.cluster_indices} * sizeof(u32),
         rhi::BufferUsage::Storage, &slot.cluster_indices},
        {"cy frame draws", u64{capacity_.draws} * sizeof(GpuDrawInstance),
         rhi::BufferUsage::Storage | rhi::BufferUsage::TransferSource, &slot.draws},
        // TWICE THE CAPACITY: this frame's rows and, after them, each row's previous placement —
        // `instance_history.h`. One buffer rather than two keeps the view set's layout, and every
        // shader compiled against it, exactly as it was.
        {"cy frame instances", u64{capacity_.instances} * 2U * sizeof(InstanceTransform),
         rhi::BufferUsage::Storage, &slot.instances},
        {"cy frame materials", u64{capacity_.material_bytes}, rhi::BufferUsage::Storage,
         &slot.materials},
        {"cy frame shadow views", kShadowViewStride * kUsualShadowViews, rhi::BufferUsage::Uniform,
         &slot.shadow_views},
    };
    for (const Request& request : requests) {
        Expected<rhi::BufferHandle, Error> made =
            make_buffer(device, request.name, request.bytes, request.usage);
        if (!made.has_value()) {
            return make_unexpected(made.error());
        }
        *request.out = *made;
    }
    slot.shadow_view_room = kUsualShadowViews;
    return ok();
}

Status FrameBindings::initialize(rhi::Device& device, const FramePipelines& pipelines,
                                 const BindingCapacity& capacity) noexcept {
    if (ready_) {
        return fail(ErrorCode::InvalidArgument, "frame bindings: already initialized");
    }
    if (!pipelines.ready()) {
        return fail(ErrorCode::InvalidArgument,
                    "frame bindings: the pipelines must be initialized first");
    }
    device_ = &device;
    pipelines_ = &pipelines;
    capacity_ = capacity;
    slot_count_ = device.frames_in_flight();
    if (slot_count_ == 0 || slot_count_ > rhi::kMaxFramesInFlight) {
        device_ = nullptr;
        return fail(ErrorCode::InvalidArgument,
                    "frame bindings: the device reported an impossible frames-in-flight");
    }
    for (u32 index = 0; index < slot_count_; ++index) {
        if (Status made = create_slot(device, index); !made) {
            shutdown();
            return made;
        }
    }
    ready_ = true;
    return ok();
}

Status FrameBindings::write_sets(u32 frame_slot) noexcept {
    rhi::Device& device = *device_;
    const Slot& slot = slots_[frame_slot];

    for (u32 index = 0; index < kSetCount; ++index) {
        // PER-FRAME, DELIBERATELY. See the header comment: a set the caller asked to be persistent
        // and a set allocated from the frame pool are the same object until the frame comes round,
        // which is the defect M4's suite exists for.
        Expected<rhi::DescriptorSetHandle, Error> allocated =
            device.allocate_descriptor_set(pipelines_->set_layout(index), true);
        if (!allocated.has_value()) {
            return make_unexpected(allocated.error());
        }
        sets_[index] = *allocated;
    }

    // Set 0 carries the globals block, the material texture table and sampler, and the Engine
    // environment-field table. A pipeline binds one set per index, so field materials need this
    // table beside the frame globals rather than in a separate per-draw set.
    //
    // Every frame, because the set is allocated every frame; `kMaterialTextureSlots` writes is the
    // ceiling and a frame with no material textures or fields writes globals and its sampler.
    rhi::DescriptorWrite globals[kMaterialTextureSlots + kEnvironmentFieldSlots + 2];
    usize writes = 0;
    globals[writes++] =
        buffer_write(kGlobalBindingGlobals, rhi::DescriptorKind::UniformBuffer, slot.globals);

    // THE SAMPLER IS WRITTEN WHETHER OR NOT THERE ARE TEXTURES, and the asymmetry with the array
    // is a Vulkan rule rather than tidiness. Only the ARRAY is partially bound — a table has holes
    // by construction — and a descriptor that a bound shader statically uses must be valid unless
    // its binding says otherwise. The compiled fragment shader names `cyMaterialSampler` on every
    // path, including the one that samples nothing, so a frame that skipped this write would draw
    // correctly and report a validation error a reader would have to trace back to a texture count.
    rhi::DescriptorWrite sampler;
    sampler.binding = kGlobalBindingMaterialSampler;
    sampler.kind = rhi::DescriptorKind::Sampler;
    sampler.sampler =
        material_sampler_.is_null() ? pipelines_->material_sampler() : material_sampler_;
    globals[writes++] = sampler;

    for (u32 index = 0; index < material_texture_count_; ++index) {
        const MaterialTextureSlot& entry = material_textures_[index];
        rhi::DescriptorWrite texture;
        texture.binding = kGlobalBindingMaterialTextures;
        // THE ARRAY INDEX IS THE DEVICE'S SLOT, which is what makes this set and the device's own
        // table two writings of one numbering rather than two numberings.
        texture.array_index = entry.slot;
        texture.kind = rhi::DescriptorKind::SampledTexture;
        texture.texture_view = entry.view;
        texture.use = rhi::ImageUse::SampledRead;
        globals[writes++] = texture;
    }
    for (u32 index = 0; index < environment_field_count_; ++index) {
        const EnvironmentFieldSlot& entry = environment_fields_[index];
        rhi::DescriptorWrite field = buffer_write(kGlobalBindingEnvironmentFields,
                                                  rhi::DescriptorKind::StorageBuffer, entry.image);
        field.array_index = entry.slot;
        globals[writes++] = field;
    }
    if (Status written = device.update_descriptor_set(
            sets_[kGlobalSet], Span<const rhi::DescriptorWrite>(globals, writes));
        !written) {
        return written;
    }

    return write_view_set(sets_[kViewSet], slot, slot.view, 0U);
}

Status FrameBindings::write_view_set(rhi::DescriptorSetHandle set, const Slot& slot,
                                     rhi::BufferHandle block, u64 offset) noexcept {
    rhi::DescriptorWrite frame =
        buffer_write(kViewBindingFrame, rhi::DescriptorKind::UniformBuffer, block);
    frame.buffer_offset = offset;
    frame.buffer_range = offset == 0U && block == slot.view ? 0U : sizeof(FrameViewData);
    const rhi::DescriptorWrite view[] = {
        frame,
        buffer_write(kViewBindingLights, rhi::DescriptorKind::StorageBuffer,
                     bound_lights_.is_null() ? slot.lights : bound_lights_),
        buffer_write(kViewBindingClusterHeaders, rhi::DescriptorKind::StorageBuffer,
                     bound_headers_.is_null() ? slot.cluster_headers : bound_headers_),
        buffer_write(kViewBindingClusterIndices, rhi::DescriptorKind::StorageBuffer,
                     bound_indices_.is_null() ? slot.cluster_indices : bound_indices_),
        buffer_write(kViewBindingDrawInstances, rhi::DescriptorKind::StorageBuffer, slot.draws),
        buffer_write(kViewBindingInstances, rhi::DescriptorKind::StorageBuffer, slot.instances),
        buffer_write(kViewBindingMaterials, rhi::DescriptorKind::StorageBuffer, slot.materials),
    };
    return device_->update_descriptor_set(
        set, Span<const rhi::DescriptorWrite>(view, kViewBindingCount));
}

Status FrameBindings::make_room_for_views(Slot& slot, u32 views) noexcept {
    if (views <= slot.shadow_view_room) {
        return ok();
    }
    Expected<rhi::BufferHandle, Error> made = make_buffer(
        *device_, "cy frame shadow views", kShadowViewStride * views, rhi::BufferUsage::Uniform);
    if (!made.has_value()) {
        return make_unexpected(made.error());
    }
    // The slot's last frame has ended, or this one would not be writing into it.
    device_->destroy_buffer(slot.shadow_views);
    slot.shadow_views = *made;
    slot.shadow_view_room = views;
    return ok();
}

Status FrameBindings::write_shadow_views(u32 frame_slot, const FrameViewData& view, u32 first,
                                         Span<const Mat4> to_clip) noexcept {
    if (to_clip.empty()) {
        return ok();
    }
    const Slot& slot = slots_[frame_slot];
    auto* mapped = static_cast<u8*>(device_->buffer_mapped_pointer(slot.shadow_views));
    if (mapped == nullptr) {
        return fail(ErrorCode::Internal, "frame bindings: a constant buffer is not mapped");
    }
    for (u32 index = 0; index < to_clip.size(); ++index) {
        FrameViewData lamp = view;
        for (u32 row = 0; row < 4; ++row) {
            for (u32 column = 0; column < 4; ++column) {
                lamp.shadow_to_clip[(row * 4U) + column] = to_clip[index].at(row, column);
            }
        }
        const u32 at = first + index;
        const u64 offset = kShadowViewStride * at;
        std::memcpy(mapped + offset, &lamp, sizeof(lamp));
        Expected<rhi::DescriptorSetHandle, Error> set =
            device_->allocate_descriptor_set(pipelines_->set_layout(kViewSet), true);
        if (!set.has_value()) {
            return make_unexpected(set.error());
        }
        if (Status written = write_view_set(*set, slot, slot.shadow_views, offset); !written) {
            return written;
        }
        for (u32 which = 0; which < kSetCount; ++which) {
            shadow_sets_[at][which] = which == kViewSet ? *set : sets_[which];
        }
    }
    return ok();
}

Status FrameBindings::upload(u32 frame_slot, const FrameUpload& upload) noexcept {
    if (!ready_) {
        return fail(ErrorCode::Unavailable, "frame bindings: not initialized");
    }
    if (frame_slot >= slot_count_) {
        return fail(ErrorCode::OutOfRange, "frame bindings: the frame slot is past the ring");
    }
    rhi::Device& device = *device_;
    const Slot& slot = slots_[frame_slot];

    // The instances first, because where their previous rows begin is a word of the view block.
    Expected<u32, Error> previous_rows = write_instances(slot, upload);
    if (!previous_rows.has_value()) {
        return make_unexpected(previous_rows.error());
    }
    FrameViewData view = upload.view;
    view.motion_control[0] = *previous_rows;
    sized_lights_ =
        view.sun_cascade_blend[2] > 0.0F || view.lamp_shadow_control[1] != 0U ||
        std::ranges::any_of(view.spot_shadow_sizes, [](f32 size) { return size > 0.0F; });

    if (Status written = copy_value(device, slot.globals, upload.globals); !written) {
        return written;
    }
    if (Status written = copy_value(device, slot.view, view); !written) {
        return written;
    }
    if (Status written = copy_span(device, slot.lights, upload.lights, capacity_.lights,
                                   "frame bindings: more lights than the ring was sized for");
        !written) {
        return written;
    }
    if (Status written = copy_span(
            device, slot.cluster_headers, upload.cluster_headers, capacity_.cluster_headers,
            "frame bindings: more cluster headers than the ring was sized for");
        !written) {
        return written;
    }
    if (Status written = copy_span(
            device, slot.cluster_indices, upload.cluster_indices, capacity_.cluster_indices,
            "frame bindings: more cluster indices than the ring was sized for");
        !written) {
        return written;
    }
    if (Status written = copy_span(device, slot.draws, upload.draws, capacity_.draws,
                                   "frame bindings: more draws than the ring was sized for");
        !written) {
        return written;
    }
    if (Status written =
            copy_span(device, slot.materials, upload.materials, capacity_.material_bytes,
                      "frame bindings: the material table is larger than the ring");
        !written) {
        return written;
    }
    if (upload.cluster_headers_buffer.is_null() != upload.cluster_indices_buffer.is_null()) {
        return fail(ErrorCode::InvalidArgument,
                    "frame bindings: the device's cluster headers and indices are bound together");
    }
    bound_lights_ = upload.lights_buffer;
    bound_headers_ = upload.cluster_headers_buffer;
    bound_indices_ = upload.cluster_indices_buffer;
    if (Status written = write_sets(frame_slot); !written) {
        return written;
    }
    spot_view_count_ = 0;
    cascade_view_count_ = 0;
    if (upload.spot_shadows.size() > kMaxLocalShadowViews ||
        upload.sun_cascades.size() > kMaxSunCascades) {
        return fail(ErrorCode::OutOfRange, "frame bindings: more shadow maps than a frame has");
    }
    if (Status room = make_room_for_views(
            slots_[frame_slot], kMaxSunCascades + static_cast<u32>(upload.spot_shadows.size()));
        !room) {
        return room;
    }
    if (Status written = write_shadow_views(frame_slot, view, kMaxSunCascades, upload.spot_shadows);
        !written) {
        return written;
    }
    spot_view_count_ = static_cast<u32>(upload.spot_shadows.size());
    if (Status written = write_shadow_views(frame_slot, view, 0, upload.sun_cascades); !written) {
        return written;
    }
    cascade_view_count_ = static_cast<u32>(upload.sun_cascades.size());
    current_slot_ = frame_slot;
    staged_light_bytes_ = upload.lights.size() * sizeof(GpuLight);
    staged_draw_bytes_ = upload.draws.size() * sizeof(GpuDrawInstance);
    ++uploads_;
    return ok();
}

Expected<u32, Error> FrameBindings::write_instances(const Slot& slot,
                                                    const FrameUpload& upload) noexcept {
    const Span<const InstanceTransform> rows = upload.instances;
    if (Status written = copy_span(*device_, slot.instances, rows, capacity_.instances,
                                   "frame bindings: more instances than the ring was sized for");
        !written) {
        return make_unexpected(written.error());
    }
    if (rows.empty()) {
        history_.reset();
        return kNoPreviousInstances;
    }
    // The previous rows go straight into the ring after the current ones, so there is no second
    // copy of them anywhere; `copy_span` above has already proved the buffer is mapped.
    auto* mapped = static_cast<InstanceTransform*>(device_->buffer_mapped_pointer(slot.instances));
    const RowSink previous(Span<InstanceTransform>(mapped + rows.size(), rows.size()));
    if (Status advanced = history_.advance(rows, upload.instance_ids, upload.camera_motion,
                                           upload.motion_cut, previous);
        !advanced) {
        return make_unexpected(advanced.error());
    }
    // OFF STILL KEEPS THE ROWS, so a frame that turns it on has a previous frame to derive from.
    return upload.object_motion ? static_cast<u32>(rows.size()) : kNoPreviousInstances;
}

rhi::BufferHandle FrameBindings::staged_lights() const noexcept {
    return ready_ ? slots_[current_slot_].lights : rhi::BufferHandle{};
}

rhi::BufferHandle FrameBindings::staged_draws() const noexcept {
    return ready_ ? slots_[current_slot_].draws : rhi::BufferHandle{};
}

Status FrameBindings::set_material_textures(Span<const MaterialTextureSlot> slots) noexcept {
    if (slots.size() > kMaterialTextureSlots) {
        return fail(ErrorCode::OutOfRange,
                    "frame bindings: more material textures than set 0 declares slots for");
    }
    for (const MaterialTextureSlot& entry : slots) {
        // REFUSED RATHER THAN DROPPED, and the whole list is refused rather than the entry: a
        // frame that bound some of its textures would shade some of its surfaces from a descriptor
        // nothing wrote, and no picture says which.
        if (entry.slot >= kMaterialTextureSlots) {
            return fail(ErrorCode::OutOfRange,
                        "frame bindings: a material texture's slot is past what set 0 declares");
        }
        if (entry.view.is_null()) {
            return fail(ErrorCode::InvalidArgument,
                        "frame bindings: a material texture has no view to bind");
        }
    }
    material_texture_count_ = 0;
    for (const MaterialTextureSlot& entry : slots) {
        material_textures_[material_texture_count_++] = entry;
    }
    return ok();
}

Status FrameBindings::set_environment_fields(Span<const EnvironmentFieldSlot> slots) noexcept {
    if (!slots.empty() &&
        (device_ == nullptr || device_->descriptor_model() != rhi::DescriptorModel::Bindless)) {
        return fail(ErrorCode::Unsupported,
                    "frame bindings: environment fields require a bindless device");
    }
    if (slots.size() > kEnvironmentFieldSlots) {
        return fail(ErrorCode::OutOfRange,
                    "frame bindings: more environment fields than set 0 declares slots for");
    }
    for (usize index = 0; index < slots.size(); ++index) {
        const EnvironmentFieldSlot& entry = slots[index];
        if (entry.slot >= kEnvironmentFieldSlots) {
            return fail(ErrorCode::OutOfRange,
                        "frame bindings: an environment field's slot is past what set 0 declares");
        }
        if (entry.image.is_null()) {
            return fail(ErrorCode::InvalidArgument,
                        "frame bindings: an environment field has no image buffer to bind");
        }
        for (usize previous = 0; previous < index; ++previous) {
            if (slots[previous].slot == entry.slot) {
                return fail(ErrorCode::InvalidArgument,
                            "frame bindings: two environment fields name the same slot");
            }
        }
    }
    environment_field_count_ = 0;
    for (const EnvironmentFieldSlot& entry : slots) {
        environment_fields_[environment_field_count_++] = entry;
    }
    return ok();
}

Status FrameBindings::reallocate_pass_set() noexcept {
    // A DESCRIPTOR SET A COMMAND BUFFER HAS ALREADY BOUND MAY NOT BE UPDATED, and this is the
    // second regression M11.c task 3.7 found in this layer rather than brought to it.
    //
    // The pass set is written from INSIDE a record callback, because the scene colour and the
    // history are transients whose views do not exist until the graph has realised them — the
    // comment in `record_post_process` says so. By then `bind_frame_sets` has bound all three sets
    // in the depth, opaque and transparent passes of the same command buffer, so writing this one
    // in place invalidates that command buffer: "vkCmdBeginRendering() was called in
    // VkCommandBuffer X which is invalid because bound VkDescriptorSet Y was destroyed or updated",
    // and then every later command in the frame repeats it. 776 of those in a `render.pipeline`
    // run, from `6514c3d` — which added a SECOND mid-frame write, `bind_temporal`, ahead of the one
    // that was already there — until here.
    //
    // A FRESH SET RATHER THAN A BARRIER OR A FLAG: sets are allocated per frame from the frame's
    // own pool and each of these two writes fills every binding its own pass reads, so taking a new
    // one costs an allocation out of a pool that is reset each time the slot comes round, and the
    // set the earlier passes bound stays exactly as they bound it. Every pass binds the sets again
    // before it draws, so the new handle is the one its draw reads.
    Expected<rhi::DescriptorSetHandle, Error> allocated =
        device_->allocate_descriptor_set(pipelines_->set_layout(kPassSet), true);
    if (!allocated.has_value()) {
        return make_unexpected(allocated.error());
    }
    sets_[kPassSet] = *allocated;
    return ok();
}

Status FrameBindings::bind_scene_color(rhi::TextureViewHandle view) noexcept {
    if (!ready_ || sets_[kPassSet].is_null()) {
        return fail(ErrorCode::Unavailable, "frame bindings: no pass set to write");
    }
    if (Status fresh = reallocate_pass_set(); !fresh) {
        return fresh;
    }
    rhi::DescriptorWrite writes[2];
    writes[0].binding = kPassBindingSceneColor;
    writes[0].kind = rhi::DescriptorKind::SampledTexture;
    writes[0].texture_view = view;
    writes[0].use = rhi::ImageUse::SampledRead;
    writes[1].binding = kPassBindingSampler;
    writes[1].kind = rhi::DescriptorKind::Sampler;
    writes[1].sampler = pipelines_->linear_clamp();
    return device_->update_descriptor_set(sets_[kPassSet],
                                          Span<const rhi::DescriptorWrite>(writes, 2));
}

Status FrameBindings::bind_temporal(rhi::TextureViewHandle current, rhi::TextureViewHandle history,
                                    rhi::TextureViewHandle velocity,
                                    rhi::TextureViewHandle depth) noexcept {
    if (!ready_ || sets_[kPassSet].is_null()) {
        return fail(ErrorCode::Unavailable, "frame bindings: no pass set to write");
    }
    if (Status fresh = reallocate_pass_set(); !fresh) {
        return fresh;
    }
    rhi::DescriptorWrite writes[kPassBindingCount];
    const rhi::TextureViewHandle views[] = {current, history, velocity, depth};
    const u32 bindings[] = {kPassBindingSceneColor, kPassBindingHistory, kPassBindingVelocity,
                            kPassBindingDepth};
    for (u32 index = 0; index < 4; ++index) {
        writes[index].binding = bindings[index];
        writes[index].kind = rhi::DescriptorKind::SampledTexture;
        writes[index].texture_view = views[index];
        writes[index].use = rhi::ImageUse::SampledRead;
    }
    writes[4].binding = kPassBindingSampler;
    writes[4].kind = rhi::DescriptorKind::Sampler;
    writes[4].sampler = pipelines_->linear_clamp();
    return device_->update_descriptor_set(
        sets_[kPassSet], Span<const rhi::DescriptorWrite>(writes, kPassBindingCount));
}

void FrameBindings::shutdown() noexcept {
    if (device_ == nullptr) {
        return;
    }
    rhi::Device& device = *device_;
    for (Slot& slot : slots_) {
        rhi::BufferHandle* handles[] = {
            &slot.globals,         &slot.view,  &slot.lights,    &slot.cluster_headers,
            &slot.cluster_indices, &slot.draws, &slot.instances, &slot.materials,
            &slot.shadow_views};
        for (rhi::BufferHandle* handle : handles) {
            if (!handle->is_null()) {
                device.destroy_buffer(*handle);
                *handle = rhi::BufferHandle{};
            }
        }
    }
    for (rhi::DescriptorSetHandle& set : sets_) {
        set = rhi::DescriptorSetHandle{};
    }
    history_.reset();
    device_ = nullptr;
    pipelines_ = nullptr;
    slot_count_ = 0;
    spot_view_count_ = 0;
    cascade_view_count_ = 0;
    current_slot_ = 0;
    staged_light_bytes_ = 0;
    staged_draw_bytes_ = 0;
    uploads_ = 0;
    material_texture_count_ = 0;
    environment_field_count_ = 0;
    ready_ = false;
}

}  // namespace cy::rendering::pipeline
