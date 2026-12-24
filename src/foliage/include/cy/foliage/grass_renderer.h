#pragma once
// SPDX-License-Identifier: MIT
// Grass generated and drawn on the GPU, in the engine's forward frame.
//
// `foliage` — "Grass is generated on the GPU". The CPU holds patch descriptions and, each frame,
// `GrassField::plan` picks the ones the view needs and how many blades of each the budget allows.
// This uploads those descriptions, a compute pass (`shaders/grass_expand.slang`) expands them into
// blades — the same blades `GrassField::expand` derives — and the frame's depth prepass and opaque
// pass draw them with one indirect draw each for near and far blades. No blade is ever on the CPU.
//
//   grass.prepare(slot, input);            // plan and upload, after begin_frame
//   grass.declare(graph);                  // the expansion, before the frame is assembled
//   sinks.passes[...].reads = ...reads();  // what the two passes read, so the graph orders them
//   recorder: grass.extend(recorder) once  // the draws, as pass extensions
//   grass.set_receiver(draw)               // after assembly: whose record the blades are lit by
//
// SHADOWS. Blades RECEIVE the frame's shadows, ambient occlusion, GI and fog, because the frame's
// own shading lights them. They DO NOT CAST into the sun's shadow map: a blade a centimetre wide is
// under a texel of a map that covers a scene, so it would cast flickering specks at the price
// of drawing every blade a third time. The shader darkens a blade towards its root instead.
//
// VULKAN ONLY, and the fallback is no grass: `choose_grass` says which and why. The ground's own
// texture is what a device without this shows.

#include <cy/backends/rhi/device.h>
#include <cy/core/base/expected.h>
#include <cy/core/math/vec.h>
#include <cy/core/memory/array.h>
#include <cy/foliage/grass.h>
#include <cy/rendering/forward/frame.h>
#include <cy/rendering/graph/frame_timestamps.h>
#include <cy/rendering/graph/graph.h>
#include <cy/rendering/pipeline/frame_pipelines.h>
#include <cy/rendering/pipeline/frame_recorder.h>

namespace cy::foliage {

// --- Tiers ---------------------------------------------------------------------------------------

/// How much grass a frame can afford; the setting a game offers its player.
enum class GrassTier : u8 { Off = 0, Low, Medium, High };

[[nodiscard]] const char* grass_tier_name(GrassTier tier) noexcept;
/// False, leaving `out` alone, for a name no tier has.
[[nodiscard]] bool parse_grass_tier(const char* name, GrassTier& out) noexcept;

/// What a tier stands for.
struct GrassTierSettings {
    /// The renderer's budget: the foliage ladder scales its distance and density.
    GrassBudget budget;
    /// Nearer than this a blade has nine vertices; further, five.
    f32 near_metres = 12.0F;
    /// The least width a blade is drawn at, in pixels.
    f32 min_pixels = 0.8F;
};

/// The budget and detail a tier is measured at; a start to adjust from.
[[nodiscard]] GrassTierSettings grass_tier_settings(GrassTier tier) noexcept;

/// The tier a device with these capabilities can draw, and why it is not the one asked for (null
/// when it is).
struct GrassChoice {
    GrassTier tier = GrassTier::Off;
    const char* reason = nullptr;
};
/// The tier to run: `wanted`, or Off with the reason on a device that cannot draw grass.
[[nodiscard]] GrassChoice choose_grass(GrassTier wanted,
                                       const rhi::DeviceCapabilities& capabilities) noexcept;

// --- The renderer --------------------------------------------------------------------------------

/// What the renderer reserves when it is created.
struct GrassRendererDescription {
    /// The blade buffer's capacity. `prepare` clamps the budget's ceiling to it.
    u32 max_blades = 300'000;
    /// Patches one frame may expand.
    u32 max_patches = 32'768;
    /// Frames the device may still be reading when the next is prepared.
    u32 frames_ahead = 1;
    /// Copy the blades and the counts back, for a test.
    bool read_back = false;
};

/// The ground a blade takes its colour from: a square texture in the frame's table.
struct GrassGroundTexture {
    u32 slot = rendering::pipeline::kNoMaterialTexture;
    /// The world corner texel (0, 0) covers, and the square's edge.
    f64 corner_x = 0.0;
    f64 corner_z = 0.0;
    f32 metres = 1.0F;
};

/// The blades' size and colour.
struct GrassLook {
    f32 width_metres = 0.014F;
    /// Linear albedo of a tip, and how far a blade tends to it from the ground's colour.
    Vec3 tip{0.24F, 0.36F, 0.08F};
    f32 tip_share = 0.75F;
    /// Sunlight through a blade; zero for none.
    f32 transmission = 0.7F;
};

/// What one frame's grass is made from.
struct GrassFrameInput {
    const GrassField* field = nullptr;
    /// May be null.
    const InteractionField* interaction = nullptr;
    CullView view;
    GrassTierSettings tier;
    GrassLook look;
    GrassGroundTexture ground;
    /// The wind field's velocity at the view, metres a second on the plane.
    Vec3 wind{0.0F, 0.0F, 0.0F};
    f32 time_seconds = 0.0F;
    /// The last frame's wind and time, which the motion vectors are made from.
    Vec3 previous_wind{0.0F, 0.0F, 0.0F};
    f32 previous_time_seconds = 0.0F;
    /// The size of a pixel one metre away, in metres.
    f32 pixel_at_one_metre = 0.001F;
};

/// What the device did, from the last frame of the slot that finished.
struct GrassDeviceReport {
    /// Blades drawn with nine vertices and with five, after the per-blade view test.
    u32 near_blades = 0;
    u32 far_blades = 0;
    bool timed = false;
    f64 expand_ms = 0.0;
    f64 prepass_ms = 0.0;
    f64 opaque_ms = 0.0;
};

/// One expanded blade as the device stores it.
struct GpuGrassBlade {
    f32 root[3];
    u32 height_width;
    u32 yaw_lean;
    u32 phase_flatten;
    u32 push;
    u32 slope;
};
static_assert(sizeof(GpuGrassBlade) == 32);

/// Expands a `GrassField` on the device and draws it in a forward frame. One a frame loop.
class GrassRenderer {
public:
    explicit GrassRenderer(Allocator& allocator) noexcept : plan_(allocator) {}
    ~GrassRenderer();
    GrassRenderer(const GrassRenderer&) = delete;
    GrassRenderer& operator=(const GrassRenderer&) = delete;

    [[nodiscard]] Status create(rhi::Device& device,
                                const rendering::pipeline::FramePipelines& pipelines,
                                const GrassRendererDescription& description) noexcept;
    /// Call with the device idle.
    void destroy() noexcept;
    [[nodiscard]] bool ready() const noexcept { return device_ != nullptr; }

    /// Plan the view and write its patches for the frame recorded in `slot` — `begin_frame`'s
    /// answer, whose last use of it the device has finished.
    [[nodiscard]] Status prepare(u32 slot, const GrassFrameInput& input) noexcept;
    /// `prepare` in its two halves, for a host that works beside the device: `plan` touches nothing
    /// the device reads, and `upload` — of the same input, once the slot is free — is copies.
    [[nodiscard]] Status plan(const GrassFrameInput& input) noexcept;
    [[nodiscard]] Status upload(u32 slot, const GrassFrameInput& input) noexcept;
    /// The passes that expand the blades. Nothing when the view holds no grass.
    [[nodiscard]] Status declare(rendering::RenderGraph& graph) noexcept;
    /// What the prepass and the opaque pass read of it, in the frame declared last.
    [[nodiscard]] Span<const rendering::FrameResourceRead> reads() const noexcept;
    /// Add the draws to the recorder's passes, once.
    [[nodiscard]] Status extend(rendering::pipeline::FrameRecorder& recorder) noexcept;
    /// The draw whose record the blades are lit by: the ground's, so they take the shadows it
    /// takes.
    void set_receiver(u32 draw_index) noexcept;

    /// The plan the last `prepare` made: patches considered, culled and expanded, and the ceiling.
    [[nodiscard]] const GrassReport& planned() const noexcept { return planned_; }
    /// What the device did in the newest frame known to have finished.
    [[nodiscard]] const GrassDeviceReport& device_report() const noexcept { return drawn_; }

    /// With `read_back`, once the frame has finished: its blades, near ones first.
    [[nodiscard]] Status read_blades(Array<GpuGrassBlade>& out) const noexcept;

private:
    struct Slot {
        rhi::BufferHandle frame;
        rhi::BufferHandle patches;
        rhi::BufferHandle chunks;
        rhi::BufferHandle primitives;
        rhi::BufferHandle trail;
        rhi::BufferHandle blades;
        rhi::BufferHandle arguments;
        /// The commands with no instances, copied over `arguments` before each expansion.
        rhi::BufferHandle cleared;
        rhi::BufferHandle counts;
        rhi::BufferHandle copied;
        rhi::DescriptorSetHandle expand_set;
        rhi::DescriptorSetHandle draw_set;
        bool drawn = false;
    };

    [[nodiscard]] Status create_expand_pipeline() noexcept;
    [[nodiscard]] Status create_draw_pipelines(
        const rendering::pipeline::FramePipelines& pipelines) noexcept;
    [[nodiscard]] Expected<rhi::GraphicsPipelineHandle, Error> create_draw_pipeline(
        const rendering::pipeline::PipelineSetup& setup, rhi::ShaderModuleHandle fragment,
        bool prepass) const noexcept;
    [[nodiscard]] Status create_module(const char* name, rhi::ShaderStage stage,
                                       Span<const u32> spirv,
                                       rhi::ShaderModuleHandle& out) noexcept;
    [[nodiscard]] Status create_buffer(const char* name, u64 bytes, rhi::BufferUsage usage,
                                       rhi::MemoryUse memory, rhi::BufferHandle& out) noexcept;
    [[nodiscard]] Status create_indices() noexcept;
    [[nodiscard]] Status create_slot(Slot& slot) noexcept;
    [[nodiscard]] Status write_sets(Slot& slot) noexcept;

    void upload_frame(const Slot& slot, const GrassFrameInput& input,
                      const GrassBudget& budget) noexcept;
    [[nodiscard]] Status pack_patches(const GrassFrameInput& input) noexcept;
    void upload_interaction(const Slot& slot, const GrassFrameInput& input) noexcept;
    void read_last(Slot& slot) noexcept;
    [[nodiscard]] GrassBudget budget_of(const GrassFrameInput& input) const noexcept;

    static void record_clear(const rendering::PassContext& context, void* user) noexcept;
    static void record_expand(const rendering::PassContext& context, void* user) noexcept;
    static void record_copy(const rendering::PassContext& context, void* user) noexcept;
    static void record_draw(const rendering::pipeline::ExtensionContext& context,
                            void* user) noexcept;

    rhi::Device* device_ = nullptr;
    GrassRendererDescription description_;
    rhi::ShaderModuleHandle modules_[4];
    rhi::DescriptorSetLayoutHandle expand_layout_;
    rhi::PipelineLayoutHandle expand_pipeline_layout_;
    rhi::ComputePipelineHandle expand_;
    rhi::DescriptorSetLayoutHandle draw_layout_;
    rhi::PipelineLayoutHandle draw_pipeline_layout_;
    rhi::GraphicsPipelineHandle prepass_;
    rhi::GraphicsPipelineHandle opaque_;
    rhi::BufferHandle indices_;
    Slot slots_[rhi::kMaxFramesInFlight];
    rendering::FrameTimestamps timestamps_;

    Array<GrassPlanEntry> plan_;
    /// The planned patches as the shader reads them: `GpuPatch` and `GpuChunk` words.
    Array<u32> patch_words_;
    Array<u32> chunk_words_;
    GrassReport planned_;
    GrassDeviceReport drawn_;
    rendering::FrameResourceRead reads_[2];
    rendering::ResourceId arguments_id_ = rendering::kInvalidResource;
    u32 slot_ = 0;
    u32 chunks_ = 0;
    /// Declared this frame, so the extensions draw.
    bool declared_ = false;
};

}  // namespace cy::foliage
