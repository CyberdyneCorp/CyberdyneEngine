#pragma once
// The per-frame uploads and the descriptor sets that name them. M8.c task 1b.1.
//
// ================================================================================================
// WHY A RING, AND WHY THE DESCRIPTOR SETS ARE PER-FRAME
// ================================================================================================
//
// M3's artefact shipped with this defect and M4's `render.frames` suite exists because of it:
//
// > `allocate_descriptor_set(layout, per_frame)` took the flag, recorded it, and then allocated
// > from the CURRENT frame's pool whichever value it had — and a frame pool is reset the moment its
// > slot comes round. A set the caller asked to be persistent was recycled after `frames_in_flight`
// > frames, and from that frame on every draw bound a `VkDescriptorSet` the driver had already
// > destroyed: 24 validation errors a frame from frame 3, on a run that still printed "exit 0".
//
// So: the buffers are a RING of `frames_in_flight` slots, written into the slot `begin_frame()`
// returned, and the descriptor sets are allocated `per_frame` and rewritten every frame. A single
// buffer written every frame would be overwritten while the previous frame was still reading it,
// which is the same class of defect one indirection further down and is not visible in a one-frame
// test.
//
// ================================================================================================
// EVERY SPAN IS SOMEBODY ELSE'S OUTPUT
// ================================================================================================
//
// `FrameUpload` below is `FrameAssembly`'s report, copied. The lights are `build_gpu_light`'s, the
// headers and indices are `assign_clusters`', the draws are `sort_draw_list`'s, and the material
// bytes are `MaterialTable::bytes()`. Nothing here recomputes any of them: a number that moves
// names the module that moved it, which is the same rule `AssemblyReport` states for itself.
//
// The one span that is NOT the assembly's is `instances`. The GPU scene is the render server's and
// this module holds no second copy of it, exactly as `FrameAssembly` holds no copy of the mesh
// table; a caller that has one publishes its rows.

#include <cy/backends/rhi/device.h>
#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/memory/array.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/rendering/forward/cluster.h>
#include <cy/rendering/forward/draw_list.h>
#include <cy/rendering/lighting/lights.h>
#include <cy/rendering/material/material.h>
#include <cy/rendering/pipeline/frame_pipelines.h>
#include <cy/rendering/pipeline/instance_history.h>

namespace cy::rendering::pipeline {

/// How much of each the ring is sized for. A frame that exceeds one of these is REFUSED naming the
/// number rather than silently truncated: a light list quietly cut short is a frame that renders
/// and is wrong, which is the failure mode this whole layer exists to stop being invisible.
struct BindingCapacity {
    u32 lights = 256;
    u32 cluster_headers = 4096;
    u32 cluster_indices = 16384;
    u32 draws = 4096;
    u32 instances = 4096;
    u32 material_bytes = 16384;

    /// The capacity one `AssemblyDescription` implies. The grid's own dimensions decide the header
    /// and index counts, so the two cannot disagree with the assignment that fills them.
    [[nodiscard]] static BindingCapacity for_grid(const ClusterGrid& grid, u32 max_draws,
                                                  u32 max_instances, u32 material_capacity,
                                                  u32 max_lights) noexcept;
};

/// What one frame writes. Every span is a module's own output — see the header comment.
struct FrameUpload {
    GlobalsData globals;
    FrameViewData view;
    Span<const GpuLight> lights;
    Span<const ClusterHeader> cluster_headers;
    Span<const u32> cluster_indices;
    Span<const GpuDrawInstance> draws;
    Span<const InstanceTransform> instances;
    /// `MaterialTable::bytes()`. Uploaded whole rather than by its dirty interval, because the
    /// interval is a transfer optimisation over a device-local table and this ring is host-visible;
    /// the interval belongs with the transfer that uses it, which is not this one.
    Span<const u8> materials;
    /// Per-object motion — `instance_history.h`. On by default: the bindings keep the rows they
    /// uploaded last frame and the prepass derives each instance's motion from them, which is what
    /// "without per-system effort" asks for. Off writes `kNoPreviousInstances` and the prepass
    /// writes camera motion alone, which is the frame from before per-object motion existed.
    bool object_motion = true;
    /// Each row's stable identity, or empty. See `instance_history.h` for what it buys.
    Span<const u64> instance_ids;
    /// This frame's camera position minus last frame's, in world metres. `upload_for` fills it
    /// from the temporal framework, which is where both positions already are.
    Vec3 camera_motion{0.0F, 0.0F, 0.0F};
    /// History means nothing this frame — a cut or a teleport. `upload_for` fills it from
    /// `AssemblyReport::temporal_invalidated`, but for a cut of the picture's surfaces alone.
    bool motion_cut = false;
    /// THE DEVICE'S LIGHT LISTS: buffers the frame's set 1 binds in place of the ring's
    /// `cluster_headers` and `cluster_indices` — `lights_gpu::GpuLightAssignment::headers()` and
    /// `indices()`, written by its dispatch before the opaque pass reads them. Null, the default,
    /// binds the ring's, which `cluster_headers` and `cluster_indices` above fill. Both or neither.
    /// Appended.
    rhi::BufferHandle cluster_headers_buffer;
    rhi::BufferHandle cluster_indices_buffer;
    /// The light records in DEVICE memory, bound in place of the ring's: the buffer the frame's
    /// prepare stage copies `lights` into (`FrameDescription::lights_target`). Null, the default,
    /// binds the ring's, which the shading loop then reads across the bus. Appended.
    rhi::BufferHandle lights_buffer;
    /// For each view of a spot's or a lamp's shadow map the frame draws, from camera-relative space
    /// to its clip space; at most `kMaxLocalShadowViews`. Appended.
    Span<const Mat4> spot_shadows;
    /// For each of the sun's cascades, from camera-relative space to its clip space; at most
    /// `kMaxSunCascades`. Appended.
    Span<const Mat4> sun_cascades;
};

/// The buffers a frame's lights and cluster lists are uploaded to, for a pass that reads
/// them in a set of its own.
struct LightBuffers {
    rhi::BufferHandle lights;
    rhi::BufferHandle cluster_headers;
    rhi::BufferHandle cluster_indices;
};

/// The ring of per-frame buffers, and the descriptor sets that name them.
class FrameBindings {
public:
    FrameBindings() noexcept = default;
    ~FrameBindings();

    FrameBindings(const FrameBindings&) = delete;
    FrameBindings& operator=(const FrameBindings&) = delete;
    FrameBindings(FrameBindings&&) = delete;
    FrameBindings& operator=(FrameBindings&&) = delete;

    /// Create the ring. `pipelines` must be initialized: its set layouts are what the sets are
    /// allocated from.
    [[nodiscard]] Status initialize(rhi::Device& device, const FramePipelines& pipelines,
                                    const BindingCapacity& capacity) noexcept;
    void shutdown() noexcept;

    [[nodiscard]] bool ready() const noexcept { return ready_; }
    [[nodiscard]] const BindingCapacity& capacity() const noexcept { return capacity_; }

    /// Write one frame's data into the ring slot `begin_frame()` returned, allocate this frame's
    /// descriptor sets and point them at it.
    ///
    /// CALL IT INSIDE THE HOST'S DEVICE FRAME, after `Device::begin_frame()` — the sets are
    /// allocated from that frame's pool.
    [[nodiscard]] Status upload(u32 frame_slot, const FrameUpload& upload) noexcept;

    /// Name the material textures this frame's set 0 makes reachable. M11.c task 3.7.
    ///
    /// The slots are the DEVICE's — `MaterialTextureTable::slots()` reports what
    /// `bind_texture_globally` handed out — and this module allocates none of its own, so a
    /// material's slot word means the same thing here as it does in the device's own table.
    /// Held rather than written straight away, because set 0 is allocated again every frame: the
    /// writes go in beside the globals block in `write_sets`, which is the one place that set is
    /// filled.
    ///
    /// REFUSED, NAMING BOTH NUMBERS, when a slot is at or past `kMaterialTextureSlots` or when
    /// there are more entries than the layer holds. A frame that quietly dropped a texture would
    /// sample an unwritten descriptor, which is undefined and looks like a texture.
    [[nodiscard]] Status set_material_textures(Span<const MaterialTextureSlot> slots) noexcept;
    /// How many the last `set_material_textures` accepted. Zero is the state of every caller that
    /// has not asked for one, and of every frame before this task.
    [[nodiscard]] u32 material_textures() const noexcept { return material_texture_count_; }

    /// Sample the materials' textures with `sampler` from the next upload on, or with
    /// `FramePipelines::material_sampler` where it is null. The caller keeps it alive. A frame that
    /// a temporal upscaler reconstructs wants the mips of its output.
    void set_material_sampler(rhi::SamplerHandle sampler) noexcept { material_sampler_ = sampler; }

    /// Name packed Engine field images reachable by `cyFieldSampleScene` in this frame.
    /// The caller keeps each buffer alive until the frame has finished using its descriptors.
    /// Empty is valid for frames without field materials; a missing or out-of-range slot is
    /// refused before any descriptors are written. Non-empty tables require a bindless device.
    [[nodiscard]] Status set_environment_fields(Span<const EnvironmentFieldSlot> slots) noexcept;
    [[nodiscard]] u32 environment_fields() const noexcept { return environment_field_count_; }

    /// Point the pass set's texture at the frame's scene colour, for the tonemapping resolve.
    /// Separate from `upload` because the view only exists once the graph has realised its
    /// transients, which is after `upload` and inside the record callback's own frame.
    [[nodiscard]] Status bind_scene_color(rhi::TextureViewHandle view) noexcept;
    [[nodiscard]] Status bind_temporal(rhi::TextureViewHandle current,
                                       rhi::TextureViewHandle history,
                                       rhi::TextureViewHandle velocity,
                                       rhi::TextureViewHandle depth) noexcept;

    /// The three sets, in the order a `bind_descriptor_sets(layout, 0, sets)` wants them.
    [[nodiscard]] Span<const rhi::DescriptorSetHandle> sets() const noexcept;
    /// The sets of spot shadow view `view`: the frame's, but for a view block whose shadow rows are
    /// that lamp's (`FrameUpload::spot_shadows`). Every shadow pipeline draws into a lamp's map
    /// with them as it draws into the sun's.
    [[nodiscard]] Span<const rhi::DescriptorSetHandle> spot_shadow_sets(u32 view) const noexcept;
    /// The same for one of the sun's cascades (`FrameUpload::sun_cascades`).
    [[nodiscard]] Span<const rhi::DescriptorSetHandle> sun_cascade_sets(u32 index) const noexcept;
    /// Those of the frame last uploaded.
    [[nodiscard]] LightBuffers light_buffers() const noexcept;

    /// The ring slot the last `upload` wrote, as transfer SOURCES.
    ///
    /// `ForwardFrame`'s Prepare stage is "the only pass that writes" the frame's own `lights` and
    /// `draw_instances` buffers, and declares `Access::TransferWrite` on both. These are what it
    /// copies FROM, so that pass records the transfer it was declared for instead of leaving a
    /// derived barrier around a transfer that never happened.
    [[nodiscard]] rhi::BufferHandle staged_lights() const noexcept;
    [[nodiscard]] rhi::BufferHandle staged_draws() const noexcept;
    /// The bytes the last upload actually wrote into each, which is what a copy region is sized by.
    [[nodiscard]] u64 staged_light_bytes() const noexcept { return staged_light_bytes_; }
    [[nodiscard]] u64 staged_draw_bytes() const noexcept { return staged_draw_bytes_; }
    /// Whether a light of the last upload has a shadow as soft as its size makes it. The other
    /// program of a pipeline that lights surfaces is for a frame without one: `kUnsizedLights`.
    [[nodiscard]] bool sized_lights() const noexcept { return sized_lights_; }
    /// `pipeline`, in the program that is for this frame.
    void bind_lit(rhi::CommandBuffer& commands,
                  rhi::GraphicsPipelineHandle pipeline) const noexcept {
        if (sized_lights_) {
            commands.bind_graphics_pipeline(pipeline);
        } else {
            commands.bind_graphics_pipeline_alternative(pipeline);
        }
    }
    /// How many frames have been uploaded. What a many-frame case reads to know the ring turned.
    [[nodiscard]] u64 uploads() const noexcept { return uploads_; }
    /// What the last upload derived about per-object motion.
    [[nodiscard]] const InstanceHistoryReport& motion() const noexcept { return history_.report(); }

private:
    struct Slot {
        rhi::BufferHandle globals;
        rhi::BufferHandle view;
        rhi::BufferHandle lights;
        rhi::BufferHandle cluster_headers;
        rhi::BufferHandle cluster_indices;
        rhi::BufferHandle draws;
        rhi::BufferHandle instances;
        rhi::BufferHandle materials;
        rhi::BufferHandle shadow_views;
        u32 shadow_view_room = 0;
    };

    [[nodiscard]] Status create_slot(rhi::Device& device, u32 index) noexcept;
    /// This frame's rows, then — with per-object motion on — every row's previous placement.
    /// Returns the index of the first previous row, or `kNoPreviousInstances`.
    [[nodiscard]] Expected<u32, Error> write_instances(const Slot& slot,
                                                       const FrameUpload& upload) noexcept;
    [[nodiscard]] Status write_sets(u32 frame_slot) noexcept;
    /// Take a NEW pass set out of this frame's pool, because the two calls below write theirs from
    /// inside a record callback and a set a command buffer has already bound may not be updated.
    /// See the comment on the definition: the alternative was 776 validation errors a run.
    [[nodiscard]] Status reallocate_pass_set() noexcept;
    /// Have the slot's shadow view blocks hold `views` of them.
    [[nodiscard]] Status make_room_for_views(Slot& slot, u32 views) noexcept;
    /// The sets of the shadow views from `first` on, one for each matrix of `to_clip`.
    [[nodiscard]] Status write_shadow_views(u32 frame_slot, const FrameViewData& view, u32 first,
                                            Span<const Mat4> to_clip) noexcept;
    /// The view set's writes, with the view block at `offset` of `block`.
    [[nodiscard]] Status write_view_set(rhi::DescriptorSetHandle set, const Slot& slot,
                                        rhi::BufferHandle block, u64 offset) noexcept;

    rhi::Device* device_ = nullptr;
    const FramePipelines* pipelines_ = nullptr;
    BindingCapacity capacity_;
    Slot slots_[rhi::kMaxFramesInFlight];
    u32 slot_count_ = 0;
    rhi::DescriptorSetHandle sets_[kSetCount];
    /// The sun's cascades' views, then the spots' and the lamps'.
    static constexpr u32 kShadowViews = kMaxSunCascades + kMaxLocalShadowViews;
    /// How many a slot has room for before a frame asks for more.
    static constexpr u32 kUsualShadowViews = kMaxSunCascades + kMaxSpotShadows;
    rhi::DescriptorSetHandle shadow_sets_[kShadowViews][kSetCount];
    u32 spot_view_count_ = 0;
    u32 cascade_view_count_ = 0;
    /// The material textures set 0 names, held across frames because the set is not.
    MaterialTextureSlot material_textures_[kMaterialTextureSlots];
    u32 material_texture_count_ = 0;
    rhi::SamplerHandle material_sampler_;
    EnvironmentFieldSlot environment_fields_[kEnvironmentFieldSlots];
    u32 environment_field_count_ = 0;
    u32 current_slot_ = 0;
    /// Last frame's rows. The ring cannot hold them: with one frame in flight the slot they were
    /// written to is the slot this frame writes.
    InstanceHistory history_{system_allocator(MemoryDomain::Renderer)};
    /// `FrameUpload::cluster_headers_buffer` and `cluster_indices_buffer` of the last upload.
    rhi::BufferHandle bound_lights_;
    rhi::BufferHandle bound_headers_;
    rhi::BufferHandle bound_indices_;
    u64 staged_light_bytes_ = 0;
    u64 staged_draw_bytes_ = 0;
    u64 uploads_ = 0;
    bool sized_lights_ = false;
    bool ready_ = false;
};

}  // namespace cy::rendering::pipeline
