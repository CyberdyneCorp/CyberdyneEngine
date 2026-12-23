#include "stage.h"

#include "coastal_swash.h"
#include "shore_surf.h"
#include "sky_run.h"
#include "wet_sand.h"

#include <cy/backends/rhi/access.h>
#include <cy/backends/rhi/backend.h>
#include <cy/backends/rhi/null/null_device.h>
#include <cy/backends/rhi/pipeline.h>
#include <cy/backends/rhi/validation.h>
#include <cy/core/jobs/parallel.h>
#include <cy/core/math/projection.h>
#include <cy/rendering/assembly/capture_manifest.h>
#include <cy/rendering/assembly/frame_assembly.h>
#include <cy/rendering/decals/decal_table.h>
#include <cy/rendering/fog/fog_pass.h>
#include <cy/rendering/graph/executor.h>
#include <cy/rendering/graph/graph.h>
#include <cy/rendering/pipeline/frame_bindings.h>
#include <cy/rendering/pipeline/frame_pipelines.h>
#include <cy/rendering/pipeline/frame_recorder.h>
#include <cy/rendering/sky/horizon_filter.h>
#include <cy/rendering/sky/tables.h>
#include <cy/rendering/sky_gpu/cloud_density_pass.h>
#include <cy/rendering/upscale/upscale_pass.h>
#include <cy/water/shading.h>

#include <cy_features.h>

#if defined(CY_RENDERER_VULKAN)
#    include <cy/backends/rhi/vulkan/vulkan_backend.h>
#endif
#if defined(CY_RENDERER_METAL)
#    include <cy/backends/rhi-metal/backend.h>
#endif

#include "geometry_memory.h"
#include "golden.h"
#include "shaders/world_dive_msl.h"
#include "shaders/world_dive_spirv.h"
#include "shaders/world_msl.h"
#include "shaders/world_spirv.h"
#include "shaders/world_visual_msl.h"
#include "shaders/world_visual_spirv.h"
#include "water_surface.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <memory>
#include <new>
#include <utility>

namespace cy::sample::world {
namespace {

using cy::rendering::PassContext;
using cy::rendering::ResourceId;
using rhi::Access;
using rhi::QueueKind;

// THE FRAME'S OWN VOCABULARY, brought in by name. M11.c task 3.1: before this rung
// `samples/10-world` linked `cy::rendering-graph`, `cy::rendering-sky` and `cy::rhi` and NOTHING
// ELSE under `src/rendering/`, so the largest picture this project publishes went through no
// assembled frame, no tone mapping and no post chain at all. These are what that sentence stops
// being true.
using cy::rendering::FramePassKind;
using cy::rendering::kInvalidResource;
using cy::rendering::assembly::AssemblyDescription;
using cy::rendering::assembly::AssemblyReport;
using cy::rendering::assembly::AssemblyView;
using cy::rendering::assembly::CaptureManifest;
using cy::rendering::assembly::CaptureProvenance;
using cy::rendering::assembly::CapturePurpose;
using cy::rendering::assembly::FrameAssembly;
using cy::rendering::assembly::FrameSinks;
using cy::rendering::pipeline::FrameBindings;
using cy::rendering::pipeline::FramePipelineKind;
using cy::rendering::pipeline::FramePipelines;
using cy::rendering::pipeline::GlobalsData;

/// The frame's HDR scene colour, which is what makes tone mapping a transformation rather than a
/// no-op: the world's own shading writes radiance here and the resolve is what turns it into
/// something a display can show.
constexpr rhi::Format kSceneFormat = rhi::Format::Rgba16Sfloat;
constexpr rhi::Format kOutputFormat = rhi::Format::Rgba8Unorm;

/// Physical sampling radius for the dome and atmosphere. Detailed water extends beyond it.
constexpr f32 kSkyRadius = 9'000.0F;
constexpr f32 kNearPlane = 1.0F;
/// The vertical field of view, in radians. Named because three places need the same number now:
/// the projection, the cull view and the cluster grid's slice mapping.
constexpr f32 kFieldOfView = 0.95F;

/// What the sky's radiance, in nits, is multiplied by before the emissive path tone maps it. ONE
/// FUNCTION, because the light the air adds to a distant surface must be divided by exactly the
/// number the sky beside it was, or the horizon has a seam the atmosphere did not put there. The
/// frame's own mean sky lands at a quarter of white, which leaves two stops of headroom for the
/// sun's disc and the brightest cloud and keeps the sky brighter than the ground it lights — which
/// is true of every sky and is the first thing a wrong exposure breaks.
[[nodiscard]] f32 sky_radiance_scale(f32 exposure) noexcept {
    return 1.0F / (exposure * 4.0F);
}

/// The aerial perspective volume: 32 by 18 froxels over the frame, 32 slices out to the dome.
///
/// COARSE ON PURPOSE, because what it stores is smooth. Across the screen it varies with the
/// Rayleigh and Mie phase functions and with how steeply a ray climbs out of the dense air, and
/// the sampler interpolates bilinearly; along the view it is an integral, and the sampler
/// interpolates between slices. More distant water uses the final slice. As before,
/// the default exponent puts half the slices inside the nearest quarter of that distance, where a
/// slice is thinnest in the world and a step would be most visible on a surface.
[[nodiscard]] cy::rendering::FroxelVolume aerial_volume() noexcept {
    cy::rendering::FroxelVolume volume;
    volume.width = 32;
    volume.height = 18;
    volume.depth = 32;
    volume.near_plane = kNearPlane;
    volume.far_plane = kSkyRadius;
    volume.depth_exponent = 2.0F;
    return volume;
}

/// The volumetric fog volume: the aerial perspective volume's reach and distribution at three times
/// its resolution across the frame and twice along it, because what it stores is not smooth — a
/// valley's haze ends at the valley's walls — and four sub-steps a slice.
[[nodiscard]] cy::rendering::fog::FogSettings fog_settings() noexcept {
    cy::rendering::fog::FogSettings settings;
    settings.volume.width = 96;
    settings.volume.height = 54;
    settings.volume.depth = 64;
    settings.volume.near_plane = kNearPlane;
    settings.volume.far_plane = kSkyRadius;
    settings.volume.depth_exponent = 2.0F;
    settings.steps_per_slice = 4;
    return settings;
}

[[nodiscard]] u64 aerial_words(const cy::rendering::FroxelVolume& volume) noexcept {
    return cy::rendering::sky::kAerialPerspectiveHeaderWords +
           (static_cast<u64>(volume.width) * volume.height * volume.depth * 2U);
}

/// The most plants drawn in one frame, and the distance beyond which none is.
///
/// A CAP AND NOT A CULL: this artefact has no hierarchical culling, no impostor ladder and no
/// aggregate tier — `foliage` ships all three and `FoliageBudget::ladder()` prices them, and
/// binding them to a render budget is renderer work M10 did not do. So the proxies nearest the
/// camera are drawn, the rest are not, and the number actually drawn is reported every frame rather
/// than implied.
constexpr u32 kMaxDrawnPlants = 7'000;
constexpr u32 kMaxCoastDroplets = 384;
/// The largest angle a spray droplet may subtend from the eye, in radians.
constexpr f32 kMaxDropletRadians = 0.004F;
constexpr f32 kPlantDrawMetres = 620.0F;

/// Triangles in one plant proxy: eight around the crown cone and six around the three-sided trunk.
constexpr u32 kCrownSides = 8;
constexpr u32 kTrunkSides = 3;
constexpr u32 kPlantVertices = (kCrownSides * 3) + (kTrunkSides * 2 * 3);
/// Plant proxies one job writes. Each is about fifty flops of trigonometry and a square root per
/// face; a few hundred of them amortise the task.
constexpr u64 kProxiesPerJob = 256;
/// Ocean vertices per surf job: a third of a ring, a few hundred bed reads.
constexpr u64 kSurfVerticesPerJob = 384;

[[nodiscard]] f64 now_millis() noexcept {
    const auto at = std::chrono::steady_clock::now().time_since_epoch();
    return std::chrono::duration<f64, std::milli>(at).count();
}

/// THE FRAME'S GPU TIME, from four timestamps the frame's own passes write. Slot 0 when the first
/// pass begins, 1 and 2 around the water's two pictures, 3 when the read-back has copied. A device
/// without timestamp queries has no pool, and every recorder below then writes nothing.
enum GpuMark : u32 {
    kMarkFrameBegin = 0,
    kMarkWaterBegin = 1,
    kMarkWaterEnd = 2,
    kMarkFrameEnd = 3,
    kMarkDensityBegin = 4,
    kMarkDensityEnd = 5,
    kMarkCount = 6,
    kNoMark = 0xFFFFFFFFU,
};

void write_mark(const PassContext& context, rhi::QueryPoolHandle pool, u32 mark) noexcept {
    if (!pool.is_null() && mark != kNoMark) {
        context.commands->write_timestamp(pool, mark);
    }
}

struct VisualPush {
    u32 terrain_count = 0;
    u32 sky_start = 0;
    u32 sky_count = 0;
    u32 water_start = 0;
    u32 water_count = 0;
    u32 foam_resolution = 128;
    u32 frame_index = 0;
    u32 cloud_seed = 0;
    f32 time_seconds = 0.0F;
    f32 delta_seconds = 0.0F;
    f32 wetness = 0.0F;
    f32 snow_depth = 0.0F;
    f32 cloud_coverage = 0.0F;
    f32 sun_height = 0.0F;
    f32 exposure = 1.0F;
    /// 1 when the dome's clear sky is the atmosphere's, written into the sky's colour range before
    /// the cloud pass; 0 for the stand-in gradient. `atmosphereSky` in world_visual.slang.
    f32 atmosphere_sky = 0.0F;
    f32 field_origin[4] = {};
};

static_assert(sizeof(VisualPush) == 80);

struct VisualPassState {
    rhi::ComputePipelineHandle pipeline;
    rhi::PipelineLayoutHandle layout;
    rhi::DescriptorSetHandle descriptors;
    VisualPush push;
    u32 groups = 0;
    u32* dispatches = nullptr;
    /// The first pass of the frame resets the timestamps and writes the first.
    rhi::QueryPoolHandle timer;
};

void record_visual(const PassContext& context, void* user) noexcept {
    auto* state = static_cast<VisualPassState*>(user);
    if (!state->timer.is_null()) {
        context.commands->reset_queries(state->timer, 0, kMarkCount);
        write_mark(context, state->timer, kMarkFrameBegin);
    }
    context.commands->bind_compute_pipeline(state->pipeline);
    context.commands->bind_descriptor_sets(
        state->layout, 0, Span<const rhi::DescriptorSetHandle>(&state->descriptors, 1));
    context.commands->push_constants(
        state->layout, rhi::ShaderStage::Compute, 0,
        Span<const u8>(reinterpret_cast<const u8*>(&state->push), sizeof(VisualPush)));
    context.commands->dispatch(state->groups, 1, 1);
    if (state->dispatches != nullptr) {
        ++*state->dispatches;
    }
}

void write_row(f32 (&out)[4], Vec4 row) noexcept {
    out[0] = row.x;
    out[1] = row.y;
    out[2] = row.z;
    out[3] = row.w;
}

void write_vec3(f32 (&out)[4], Vec3 value, f32 w) noexcept {
    out[0] = value.x;
    out[1] = value.y;
    out[2] = value.z;
    out[3] = w;
}

/// Milliseconds between two of the frame's timestamps, read once the device is idle.
[[nodiscard]] Expected<f64, Error> gpu_interval(rhi::Device& device, rhi::QueryPoolHandle pool,
                                                u32 begin, u32 end) noexcept {
    u64 stamps[2] = {};
    const u32 marks[2] = {begin, end};
    for (u32 index = 0; index < 2; ++index) {
        Expected<u32, Error> read =
            device.read_query_results(pool, marks[index], 1, Span<u64>(&stamps[index], 1));
        if (!read) {
            return make_unexpected(read.error());
        }
    }
    if (stamps[1] < stamps[0]) {
        return fail(ErrorCode::Internal, "a later timestamp precedes an earlier one");
    }
    return static_cast<f64>(stamps[1] - stamps[0]) / 1.0e6;
}

/// The frame's GPU time and the water pictures' share of it. Leaves the report unmeasured when the
/// device has no timestamps or a read fails: a timing is never invented.
void read_gpu_time(rhi::Device& device, rhi::QueryPoolHandle pool, bool water,
                   StageReport& out) noexcept {
    if (pool.is_null()) {
        return;
    }
    const Expected<f64, Error> frame = gpu_interval(device, pool, kMarkFrameBegin, kMarkFrameEnd);
    if (!frame) {
        return;
    }
    f64 water_ms = 0.0;
    if (water) {
        const Expected<f64, Error> pictures =
            gpu_interval(device, pool, kMarkWaterBegin, kMarkWaterEnd);
        if (!pictures) {
            return;
        }
        water_ms = *pictures;
    }
    out.gpu_measured = true;
    out.gpu_ms = *frame;
    out.water_gpu_ms = water_ms;
}

/// One run of the frame: a vertex range, an index range and the push block it is drawn with.
struct DrawRun {
    u32 first_index = 0;
    u32 index_count = 0;
    i32 vertex_offset = 0;
    bool dynamic = false;
    /// Drawn with `shaders/water.slang` rather than world.slang. Only the water run, and only with
    /// water shading on.
    bool water = false;
    WorldPush push;
    /// Drawn as these ranges instead of the one above, with the same bindings and push block.
    Span<const IndexRange> parts;
};

struct DrawState {
    const cy::rendering::GraphExecutor* executor = nullptr;
    rhi::GraphicsPipelineHandle pipeline;
    rhi::PipelineLayoutHandle layout;
    rhi::DescriptorSetHandle cloud_shadow;
    rhi::DescriptorSetHandle cloud_volume;
    rhi::BufferHandle static_vertices;
    rhi::BufferHandle static_colours;
    rhi::BufferHandle static_indices;
    rhi::BufferHandle dynamic_vertices;
    rhi::BufferHandle dynamic_colours;
    rhi::BufferHandle dynamic_indices;
    ResourceId color = cy::rendering::kInvalidResource;
    ResourceId depth = cy::rendering::kInvalidResource;
    u32 width = 0;
    u32 height = 0;
    /// The temporal framework's jitter in rendered pixels, applied as the viewport's offset: every
    /// pixel centre stays inside the viewport because the offset is under half a pixel. Zero
    /// without an upscaler.
    Vec2 jitter{0.0F, 0.0F};
    DrawRun runs[5];
    u32 run_count = 0;
    /// The water pipeline and this frame's pictures, when a run is drawn with it. The views are
    /// the graph's, so they are written into the water's set while recording.
    const WaterSurface* water = nullptr;
    WaterTargets water_targets;
    rhi::Device* device = nullptr;
    Status water_bound = ok();
    /// Timestamps written before the pass begins rendering and after it ends. Only the water's
    /// two pictures write any.
    rhi::QueryPoolHandle timer;
    u32 mark_before = kNoMark;
    u32 mark_after = kNoMark;
};

/// The dome ends before the ocean. Put every background run, the dome with or without clouds and
/// the stars, at the reverse-Z clear plane
/// (GreaterOrEqual lets stars cover sky). In the reflection this also removes the water-plane
/// clip from the dome, which would leave the mirror black beyond 9 km. Terrain keeps its clip.
void project_background(DrawState& state, const WorldOptions& options) noexcept {
    if (options.ocean_horizon_metres == 0.0F) {
        return;
    }
    for (u32 i = 0; i < state.run_count; ++i) {
        WorldPush& push = state.runs[i].push;
        if (is_background_run(push.eye[3])) {
            write_row(push.row2, Vec4{0.0F, 0.0F, 0.0F, 0.0F});
        }
    }
}

/// Bind the pipeline a run is drawn with, and the sets that pipeline reads.
void bind_run_pipeline(const PassContext& context, const DrawState& state, bool water,
                       bool volume) noexcept {
    if (water) {
        state.water->bind_pipeline(*context.commands, state.cloud_shadow);
        return;
    }
    context.commands->bind_graphics_pipeline(state.pipeline);
    const rhi::DescriptorSetHandle set = volume ? state.cloud_volume : state.cloud_shadow;
    context.commands->bind_descriptor_sets(state.layout, 0,
                                           Span<const rhi::DescriptorSetHandle>(&set, 1));
}

struct ReadbackState {
    const cy::rendering::GraphExecutor* executor = nullptr;
    ResourceId color = cy::rendering::kInvalidResource;
    rhi::BufferHandle buffer;
    u32 width = 0;
    u32 height = 0;
    rhi::QueryPoolHandle timer;
};

void record_draw(const PassContext& context, void* user) noexcept {
    auto* state = static_cast<DrawState*>(user);
    // BEFORE ANYTHING IS BOUND: a set written after it is bound invalidates what was recorded.
    if (state->water != nullptr) {
        state->water_bound =
            state->water->bind(*state->device, *state->executor, state->water_targets);
    }

    rhi::RenderAttachment color;
    color.view = state->executor->view(state->color);
    color.load = rhi::LoadOp::Clear;
    color.store = rhi::StoreOp::Store;
    // THE TARGET IS THE ASSEMBLED FRAME'S SCENE COLOUR NOW, not a texture this file created. It is
    // `Rgba16Sfloat` and linear, and the values written into it are radiance rather than display
    // values — which is what makes the post chain's exposure and tonemap stages do something.
    // Black, and NOT a stand-in sky: the dome covers every pixel the world does not, so a frame in
    // which black is visible is a frame in which the dome failed to draw — which is information a
    // plausible clear colour would have hidden.
    color.clear.color[0] = 0.0F;
    color.clear.color[1] = 0.0F;
    color.clear.color[2] = 0.0F;
    color.clear.color[3] = 1.0F;

    rhi::RenderingInfo info;
    info.render_area = rhi::Rect2D{0, 0, state->width, state->height};
    info.color_attachments = Span<const rhi::RenderAttachment>(&color, 1);
    info.depth_attachment.view = state->executor->view(state->depth);
    info.depth_attachment.load = rhi::LoadOp::Clear;
    info.depth_attachment.store = rhi::StoreOp::Store;
    // Reversed Z, so the clear is zero and a nearer fragment has a GREATER depth.
    info.depth_attachment.clear = rhi::reversed_z_depth_clear();

    write_mark(context, state->timer, state->mark_before);
    context.commands->begin_rendering(info);
    // The viewport's y runs down the image and clip space's up, so a jitter up is a negative y.
    context.commands->set_viewport(rhi::Viewport{state->jitter.x, -state->jitter.y,
                                                 static_cast<f32>(state->width),
                                                 static_cast<f32>(state->height), 0.0F, 1.0F});
    context.commands->set_scissor(rhi::Rect2D{0, 0, state->width, state->height});
    bind_run_pipeline(context, *state, false, false);

    const u64 offsets[2] = {0, 0};
    bool water_pipeline = false;
    bool volume_bound = false;
    for (u32 index = 0; index < state->run_count; ++index) {
        const DrawRun& run = state->runs[index];
        const bool water = run.water && state->water != nullptr && state->water_bound;
        if ((run.index_count == 0 && run.parts.empty()) || (run.water && !water)) {
            continue;
        }
        const bool volume = marches_clouds(run.push.eye[3]);
        if (water != water_pipeline || volume != volume_bound) {
            bind_run_pipeline(context, *state, water, volume);
            water_pipeline = water;
            volume_bound = volume;
        }
        const rhi::BufferHandle streams[2] = {
            run.dynamic ? state->dynamic_vertices : state->static_vertices,
            run.dynamic ? state->dynamic_colours : state->static_colours};
        context.commands->bind_vertex_buffers(0, Span<const rhi::BufferHandle>(streams, 2),
                                              Span<const u64>(offsets, 2));
        context.commands->bind_index_buffer(
            run.dynamic ? state->dynamic_indices : state->static_indices, 0, true);
        context.commands->push_constants(
            water ? state->water->layout() : state->layout,
            rhi::ShaderStage::Vertex | rhi::ShaderStage::Fragment, 0,
            Span<const u8>(reinterpret_cast<const u8*>(&run.push), sizeof(WorldPush)));
        for (const IndexRange& part : run.parts) {
            context.commands->draw_indexed(part.index_count, 1, part.first_index,
                                           part.vertex_offset, 0);
        }
        if (run.parts.empty()) {
            context.commands->draw_indexed(run.index_count, 1, run.first_index, run.vertex_offset,
                                           0);
        }
    }
    context.commands->end_rendering();
    write_mark(context, state->timer, state->mark_after);
}

void record_readback(const PassContext& context, void* user) noexcept {
    auto* state = static_cast<ReadbackState*>(user);
    rhi::BufferTextureCopy region;
    region.texture_extent = rhi::Extent3D{state->width, state->height, 1};
    context.commands->copy_texture_to_buffer(state->executor->texture(state->color), state->buffer,
                                             Span<const rhi::BufferTextureCopy>(&region, 1));
    write_mark(context, state->timer, kMarkFrameEnd);
}

/// What the tonemapping resolve reads. `cy::rendering-pipeline` owns the pipeline and the sets;
/// this records the one triangle that runs them.
struct ResolveState {
    const cy::rendering::GraphExecutor* executor = nullptr;
    FramePipelines* pipelines = nullptr;
    FrameBindings* bindings = nullptr;
    ResourceId scene = kInvalidResource;
    ResourceId output = kInvalidResource;
    u32 width = 0;
    u32 height = 0;
};

/// THE POST CHAIN, RECORDED. M11.c task 3.1.
///
/// `cy/fullscreen.slang`'s resolve — the engine's own, the same one `cy::rendering-pipeline` binds
/// for every other caller — divides the scene colour by the exposure the globals block carries and
/// runs the tonemap curve `rendering-post-processing` fixes at step 12. Before this rung the world
/// picture reached its PNG straight out of the rasteriser, so `exposure_stops` in the block below
/// is the first exposure this artefact has ever had.
void record_resolve(const PassContext& context, void* user) noexcept {
    auto* state = static_cast<ResolveState*>(user);
    // The scene colour is a transient the graph realised a moment ago, so its view cannot be named
    // before this point — the same reason `FrameRecorder` writes the pass set here.
    if (Status bound = state->bindings->bind_scene_color(state->executor->view(state->scene));
        !bound) {
        return;
    }
    rhi::RenderAttachment color;
    color.view = state->executor->view(state->output);
    color.load = rhi::LoadOp::Clear;
    color.store = rhi::StoreOp::Store;
    color.clear.color[3] = 1.0F;

    rhi::RenderingInfo info;
    info.render_area = rhi::Rect2D{0, 0, state->width, state->height};
    info.color_attachments = Span<const rhi::RenderAttachment>(&color, 1);

    context.commands->begin_rendering(info);
    context.commands->set_viewport(rhi::Viewport{0.0F, 0.0F, static_cast<f32>(state->width),
                                                 static_cast<f32>(state->height), 0.0F, 1.0F});
    context.commands->set_scissor(rhi::Rect2D{0, 0, state->width, state->height});
    // THE PIPELINE FIRST: the RHI binds a set at the bind point of the last pipeline the command
    // buffer bound, so sets bound before it, right after a compute stage such as the temporal
    // upscaler's, land on the compute bind point and the draw finds the water's sets instead.
    context.commands->bind_graphics_pipeline(
        state->pipelines->pipeline(FramePipelineKind::Resolve));
    context.commands->bind_descriptor_sets(state->pipelines->layout(), 0, state->bindings->sets());
    // One oversized triangle from `SV_VertexID`; the resolve pipeline has no vertex bindings.
    context.commands->draw(3, 1, 0, 0);
    context.commands->end_rendering();
}

void count_validation(rhi::ValidationSeverity severity, const char* message, void* user) noexcept {
    if (severity == rhi::ValidationSeverity::Error && user != nullptr) {
        ++*static_cast<u32*>(user);
    }
    std::fprintf(stderr, "RHI validation %s: %s\n",
                 severity == rhi::ValidationSeverity::Error ? "error" : "warning",
                 message != nullptr ? message : "");
}

/// Bytes one job copies in a parallel upload. Large enough that a task is cheap next to it.
constexpr u64 kUploadBytesPerJob = u64{512} * 1024;

[[nodiscard]] Status upload_bytes(rhi::Device& device, rhi::BufferHandle buffer, const void* source,
                                  u64 bytes, jobs::JobSystem* jobs = nullptr) noexcept {
    if (bytes == 0) {
        return ok();
    }
    void* mapped = device.buffer_mapped_pointer(buffer);
    if (mapped == nullptr) {
        return fail(ErrorCode::Internal, "a staged buffer is not mapped");
    }
    // A BLOCK COPY, NOT A BYTE LOOP. The dynamic stream is about eleven megabytes a frame (seven
    // thousand plant proxies of forty-two vertices, plus the sea and the sky), and GCC at -O2 did
    // not turn the byte-at-a-time loop this was into one: a sampling profile of the take put about
    // 2 ms of every frame there. Given workers, the copy is split into disjoint chunks across them,
    // because one thread does not saturate the write path into the mapped buffer.
    auto* to = static_cast<u8*>(mapped);
    const auto* from = static_cast<const u8*>(source);
    if (jobs == nullptr || bytes <= kUploadBytesPerJob) {
        std::memcpy(to, from, static_cast<usize>(bytes));
        return ok();
    }
    const u64 chunks = (bytes + kUploadBytesPerJob - 1) / kUploadBytesPerJob;
    auto body = [to, from, bytes](const jobs::TaskContext& /*task*/, u64 begin, u64 end) noexcept {
        const u64 first = begin * kUploadBytesPerJob;
        const u64 last = std::min(end * kUploadBytesPerJob, bytes);
        std::memcpy(to + first, from + first, static_cast<usize>(last - first));
    };
    return jobs::parallel_for(*jobs, chunks, 1, body, "world.upload");
}

/// How much of a proxy's height is trunk. A boulder has none at all: its cone starts at the ground
/// and is wide, which is what makes the generator's scatter read as rock rather than as a short
/// conifer.
[[nodiscard]] f32 trunk_fraction_of(PlantKind kind) noexcept {
    switch (kind) {
        case PlantKind::Tree:
            return 0.42F;
        case PlantKind::Bush:
            return 0.15F;
        default:
            return 0.0F;
    }
}

[[nodiscard]] f32 clamp01(f32 value) noexcept {
    if (value < 0.0F) {
        return 0.0F;
    }
    return value > 1.0F ? 1.0F : value;
}

struct U32x3 {
    u32 x = 0;
    u32 y = 0;
    u32 z = 0;
};

[[nodiscard]] U32x3 hash_pcg3d(U32x3 value) noexcept {
    U32x3 result{(value.x * 1664525U) + 1013904223U, (value.y * 1664525U) + 1013904223U,
                 (value.z * 1664525U) + 1013904223U};
    result.x += result.y * result.z;
    result.y += result.z * result.x;
    result.z += result.x * result.y;
    result.x ^= result.x >> 16U;
    result.y ^= result.y >> 16U;
    result.z ^= result.z >> 16U;
    result.x += result.y * result.z;
    result.y += result.z * result.x;
    result.z += result.x * result.y;
    return result;
}

[[nodiscard]] f32 value_noise(Vec3 position) noexcept {
    const Vec3 cell{std::floor(position.x), std::floor(position.y), std::floor(position.z)};
    const Vec3 fraction = position - cell;
    const Vec3 weight{fraction.x * fraction.x * (3.0F - (2.0F * fraction.x)),
                      fraction.y * fraction.y * (3.0F - (2.0F * fraction.y)),
                      fraction.z * fraction.z * (3.0F - (2.0F * fraction.z))};
    const U32x3 base{static_cast<u32>(static_cast<i32>(cell.x) + 1024),
                     static_cast<u32>(static_cast<i32>(cell.y) + 1024),
                     static_cast<u32>(static_cast<i32>(cell.z) + 1024)};
    f32 result = 0.0F;
    for (u32 corner = 0; corner < 8U; ++corner) {
        const U32x3 offset{corner & 1U, (corner >> 1U) & 1U, (corner >> 2U) & 1U};
        const U32x3 hashed =
            hash_pcg3d(U32x3{base.x + offset.x, base.y + offset.y, base.z + offset.z});
        const f32 sample = static_cast<f32>(hashed.x >> 8U) * (1.0F / 16777216.0F);
        const f32 blend_x = offset.x != 0U ? weight.x : 1.0F - weight.x;
        const f32 blend_y = offset.y != 0U ? weight.y : 1.0F - weight.y;
        const f32 blend_z = offset.z != 0U ? weight.z : 1.0F - weight.z;
        result += sample * blend_x * blend_y * blend_z;
    }
    return result;
}

[[nodiscard]] f32 smoothstep(f32 low, f32 high, f32 value) noexcept {
    const f32 t = clamp01((value - low) / (high - low));
    return t * t * (3.0F - (2.0F * t));
}

[[nodiscard]] Vec3 blend(Vec3 from, Vec3 to, f32 amount) noexcept {
    return Vec3{from.x + ((to.x - from.x) * amount), from.y + ((to.y - from.y) * amount),
                from.z + ((to.z - from.z) * amount)};
}

[[nodiscard]] f32 cloud_fbm(Vec3 position, Vec3 seed_offset) noexcept {
    const f32 coarse = value_noise(position + seed_offset);
    const f32 detail = value_noise((position * 2.03F) + seed_offset + Vec3{17.0F, 31.0F, 47.0F});
    return (coarse + (detail * 0.5F)) / 1.5F;
}

[[nodiscard]] f32 cloud_density_reference(Vec3 position, const VisualPush& visual,
                                          Vec3 seed_offset) noexcept {
    const f32 height_fraction = clamp01((position.y - 900.0F) / 3400.0F);
    const f32 profile = smoothstep(0.0F, 0.18F, height_fraction) *
                        (1.0F - smoothstep(0.68F, 1.0F, height_fraction));
    const Vec3 advected =
        position - Vec3{visual.time_seconds * 9.0F, 0.0F, visual.time_seconds * 2.5F};
    const f32 base = cloud_fbm(advected / 5200.0F, seed_offset);
    const f32 threshold = 0.70F - (visual.cloud_coverage * 0.38F);
    f32 shape = clamp01((base - threshold) * 4.5F);
    const f32 erosion = value_noise((advected / 780.0F) + seed_offset + Vec3{71.0F, 11.0F, 29.0F});
    shape *= 0.62F + (erosion * 0.58F);
    return shape * profile;
}

/// `standInClear()` in world_visual.slang: the tuned gradient the dome shows with aerial
/// perspective off.
[[nodiscard]] Vec3 stand_in_clear_reference(Vec3 direction, const VisualPush& visual) noexcept {
    const f32 horizon = clamp01((direction.y * 0.5F) + 0.5F);
    const f32 daylight = clamp01((visual.sun_height * 3.0F) + 0.25F);
    const Vec3 clear = blend(Vec3{0.002F, 0.005F, 0.018F}, Vec3{0.16F, 0.43F, 0.92F}, daylight);
    return clear * (0.16F + (0.84F * horizon));
}

[[nodiscard]] Vec3 compose_cloud_reference(Vec3 direction, const VisualPush& visual,
                                           Vec3 clear) noexcept {
    const f32 daylight = clamp01((visual.sun_height * 3.0F) + 0.25F);
    if (direction.y <= 0.025F) {
        return clear;
    }

    const f32 seed = static_cast<f32>(visual.cloud_seed & 255U);
    const Vec3 seed_offset{seed * 0.37F, seed * 0.19F, seed * 0.53F};
    const Vec3 origin{visual.field_origin[2], 0.0F, visual.field_origin[3]};
    const f32 start = 900.0F / direction.y;
    const f32 step_length = 3400.0F / (direction.y * 12.0F);
    f32 transmittance = 1.0F;
    Vec3 scattering{0.0F, 0.0F, 0.0F};
    for (u32 step = 0; step < 12U; ++step) {
        const f32 distance = start + (step_length * (static_cast<f32>(step) + 0.5F));
        const Vec3 position = origin + (direction * distance);
        const f32 density = cloud_density_reference(position, visual, seed_offset);
        const f32 extinction = 1.0F - std::exp(-density * 0.48F);
        const f32 height_fraction = clamp01((position.y - 900.0F) / 3400.0F);
        const Vec3 bright = Vec3{1.00F, 0.94F, 0.84F} * (0.30F + (daylight * 0.70F));
        const Vec3 source =
            blend(Vec3{0.14F, 0.17F, 0.22F}, bright, 0.25F + (height_fraction * 0.75F));
        scattering = scattering + (source * (transmittance * extinction));
        transmittance *= 1.0F - extinction;
        if (transmittance < 0.015F) {
            break;
        }
    }
    return (clear * transmittance) + scattering;
}

[[nodiscard]] Vec3 normalised(Vec3 value) noexcept {
    const f32 magnitude =
        std::sqrt((value.x * value.x) + (value.y * value.y) + (value.z * value.z));
    return magnitude > 1e-6F ? Vec3{value.x / magnitude, value.y / magnitude, value.z / magnitude}
                             : Vec3{0.0F, 1.0F, 0.0F};
}

[[nodiscard]] Vec3 face_normal(Vec3 a, Vec3 b, Vec3 c) noexcept {
    const Vec3 u{b.x - a.x, b.y - a.y, b.z - a.z};
    const Vec3 v{c.x - a.x, c.y - a.y, c.z - a.z};
    return normalised(
        Vec3{(u.y * v.z) - (u.z * v.y), (u.z * v.x) - (u.x * v.z), (u.x * v.y) - (u.y * v.x)});
}

}  // namespace

/// Everything that needs a device, so the header names none of it and a build without the Vulkan
/// backend still compiles this file.
struct Stage::Device {
    explicit Device(Allocator& allocator) noexcept
        : decal_words(allocator),
          aerial(allocator),
          sky_view(allocator),
          aerial_words(allocator),
          assembly(allocator) {}

    Expected<rhi::Device*, Error> handle = fail(ErrorCode::Unavailable, "not created");
    rhi::BackendSelection selection{};
    u32 validation_errors = 0;

    rhi::ShaderModuleHandle vertex;
    rhi::ShaderModuleHandle fragment;
    rhi::ShaderModuleHandle dive_fragment;
    rhi::PipelineLayoutHandle layout;
    rhi::GraphicsPipelineHandle pipeline;
    rhi::GraphicsPipelineHandle dive_pipeline;
    rhi::ShaderModuleHandle visual_shaders[3];
    rhi::DescriptorSetLayoutHandle visual_set_layout;
    rhi::PipelineLayoutHandle visual_layout;
    rhi::ComputePipelineHandle visual_pipelines[3];
    rhi::DescriptorSetHandle visual_set;
    rhi::BufferHandle static_vertices;
    rhi::BufferHandle static_colours;
    rhi::BufferHandle static_indices;
    rhi::BufferHandle dynamic_vertices;
    rhi::BufferHandle dynamic_colours;
    rhi::BufferHandle dynamic_indices;
    rhi::BufferHandle foam_previous;
    rhi::BufferHandle foam_next;
    rhi::BufferHandle terrain_fields[4];
    rhi::BufferHandle readback;
    /// The frame's four timestamps (`GpuMark`). Null on a device without timestamp queries.
    rhi::QueryPoolHandle timer;
    /// Set 0 of the lit pipeline: the cloud shadow field's image and where it sits. See
    /// `shaders/world.slang`, which reads both in the fragment stage.
    rhi::DescriptorSetLayoutHandle world_set_layout;
    rhi::DescriptorSetHandle world_set;
    rhi::DescriptorSetHandle cloud_volume_set;
    cy::rendering::sky::CloudDensityPass cloud_density;
    bool density_oracle_pending = true;
    rhi::BufferHandle cloud_shadow_field;
    std::unique_ptr<WetSand> sand;
    rhi::BufferHandle cloud_shadow_placement;
    /// The water pipeline, its set and the pictures it reads. Created whether or not water shading
    /// is on, so that switching it is a per-frame decision; a frame with it off never touches it.
    WaterSurface water;
    /// Binding 2 of the same set: `sky::pack_aerial_perspective()`'s words, sized once for
    /// `aerial_volume()` and holding a switched-off header until a frame with aerial perspective
    /// writes a table.
    rhi::BufferHandle aerial_table;
    /// Binding 3: `decals::pack_decal_table()`'s words. A header's worth of zeroes — no table —
    /// until a frame with the ground marker writes one.
    rhi::BufferHandle decal_table;
    /// The marker, and the words it packed into, kept so a frame does not allocate for them.
    cy::rendering::DecalInstance marker;
    Array<u32> decal_words;
    /// THE FOG, with `--fog`: the march writes `aerial_table`'s layout with the atmosphere's table
    /// composited in, and binding 2 names its buffer instead. See `Stage::set_fog`.
    cy::rendering::fog::FogPass fog;
    /// THE TEMPORAL UPSCALER, with `--upscale`: the frame's `Temporal` stage. See
    /// `Stage::set_upscale`.
    cy::rendering::upscale::TemporalUpscalePass upscale;

    // --- THE ATMOSPHERE, INTEGRATED FOR THIS CAMERA. `atmosphere-sky-and-clouds`, "Aerial
    // perspective". Both are built from the world's own `Atmosphere` and `AtmosphereTables` — the
    // ones its sky lighting is composed from — so the dome's clear sky and the air in front of the
    // terrain are one model evaluated twice, not a sky and a fog.
    cy::rendering::sky::AerialPerspectiveTable aerial;
    cy::rendering::sky::IncrementalSkyView sky_view;
    Array<Vec4> aerial_words;
    bool atmosphere_configured = false;

    // --- THE ASSEMBLED FRAME. M11.c task 3.1. --------------------------------------------------
    //
    // `FrameAssembly` is the renderer's own frame: the post chain decides the feature set, the
    // temporal framework advances one jitter, the shadow cache spends its budget, the sky table
    // updates, and thirteen stages go into the graph in the specification's order. This program
    // supplies the record callback for the stage its geometry belongs in and `cy::rendering-
    // pipeline` supplies the tonemapping resolve; neither existed in this file before M11.c.
    FrameAssembly assembly;
    FramePipelines pipelines;
    FrameBindings bindings;
    /// The display-referred image the resolve writes and the readback copies. Imported into the
    /// frame every frame, because the resolve clears it.
    rhi::TextureHandle output;
    /// The sun, as the frame's light list. One directional light, which is what this world has.
    cy::render::LightDescription sun;
    VisualPush last_visual;
    bool frame_ready = false;
};

Stage::Stage(Allocator& allocator) noexcept
    : allocator_(&allocator),
      terrain_detail_(allocator),
      terrain_selection_(allocator),
      terrain_picks_(allocator),
      terrain_seen_(allocator),
      terrain_mirrored_(allocator),
      shore_points_(allocator),
      dynamic_vertices_(allocator),
      dynamic_colours_(allocator),
      dynamic_indices_(allocator),
      drawn_plants_(allocator),
      terrain_colours_(allocator),
      pixels_(allocator) {}

Stage::~Stage() {
    close();
}

const char* Stage::absence() const noexcept {
    if (device_ == nullptr) {
        return "the stage was never opened";
    }
    // EMPTY IS AS UNHELPFUL AS NULL, and it is the case that actually happens: a host whose Vulkan
    // loader finds no driver at all reports a selection with a reason that is present and blank,
    // and the message a reader then gets is "no graphics device answered ()". Measured by running
    // this program with `VK_DRIVER_FILES` pointed at a file that does not exist.
    const char* reason = device_->selection.reason;
    return (reason != nullptr && reason[0] != '\0') ? reason
                                                    : "no backend reported a reason, which on this "
                                                      "platform usually means the Vulkan loader "
                                                      "found no driver";
}

const char* Stage::backend_name() const noexcept {
    return device_ != nullptr ? device_->selection.selected : "none";
}

const char* Stage::device_name() const noexcept {
    return device_ != nullptr && device_->handle.has_value()
               ? device_->handle.value()->capabilities().device_name()
               : "none";
}

void Stage::set_jobs(jobs::JobSystem* jobs) noexcept {
    jobs_ = jobs;
    if (device_ != nullptr) {
        device_->assembly.set_jobs(jobs);
    }
}

Status Stage::open(u32 width, u32 height) noexcept {
    width_ = width;
    height_ = height;
    const cy::rendering::upscale::Extent2D render =
        upscale_ ? cy::rendering::upscale::render_extent_for(
                       cy::rendering::upscale::Extent2D{width, height},
                       cy::rendering::upscale::upscale_mode_scale(upscale_mode_))
                 : cy::rendering::upscale::Extent2D{width, height};
    render_width_ = render.width;
    render_height_ = render.height;
    device_ = new (std::nothrow) Device(*allocator_);
    if (device_ == nullptr) {
        return fail(ErrorCode::OutOfMemory, "the stage did not allocate");
    }
#if defined(CY_RENDERER_VULKAN)
    (void)rhi::vulkan::register_vulkan_backend();
#endif
#if defined(CY_RENDERER_METAL)
    (void)rhi::metal::register_metal_backend();
#endif
    (void)rhi::null::register_null_backend();

    rhi::DeviceDescription description;
    description.application_name = "cy_sample_world";
    // VALIDATION ON, AND ITS ERRORS REPORTED AS A NUMBER rather than as a log line nobody reads.
    description.enable_validation = true;
    description.enable_synchronisation_validation = true;
#if defined(__APPLE__) && defined(CY_RENDERER_METAL)
    constexpr const char* backend = rhi::metal::kMetalBackendName;
#else
    constexpr const char* backend = "vulkan";
#endif
    device_->handle = rhi::create_device(*allocator_, backend, description, device_->selection);
    if (!device_->handle.has_value()) {
        return ok();
    }
    const rhi::BackendKind selected = device_->handle.value()->capabilities().backend();
    if (selected != rhi::BackendKind::Vulkan && selected != rhi::BackendKind::Metal) {
        return ok();
    }
    device_->handle.value()->set_validation_callback(&count_validation,
                                                     &device_->validation_errors);
    available_ = true;
    return create_pipeline();
}

Status Stage::create_world_pipeline(bool dive) noexcept {
    rhi::Device& device = *device_->handle.value();
    const bool metal = device.capabilities().native_shader_format() == rhi::ShaderFormat::Msl;
    rhi::ShaderModuleDescription fragment;
    fragment.name = dive ? "world dive fragment" : "world fragment";
    fragment.stage = rhi::ShaderStage::Fragment;
    if (metal) {
        fragment.entry_point = "worldFragment";
        const auto regular =
            Span<const char>(std::data(kWorldFragmentMsl), std::size(kWorldFragmentMsl) - 1);
        const auto submerged = Span<const char>(std::data(kWorldDiveFragmentMsl),
                                                std::size(kWorldDiveFragmentMsl) - 1);
        const auto source = dive ? submerged : regular;
        fragment.native = Span<const u8>(reinterpret_cast<const u8*>(source.data()), source.size());
        fragment.native_format = rhi::ShaderFormat::Msl;
    } else {
        fragment.entry_point = "main";
        fragment.spirv =
            dive ? Span<const u32>(kWorldDiveFragmentSpirv) : Span<const u32>(kWorldFragmentSpirv);
    }
    Expected<rhi::ShaderModuleHandle, Error> fragment_module =
        device.create_shader_module(fragment);
    if (!fragment_module) {
        return make_unexpected(fragment_module.error());
    }

    // TWO BINDINGS, and the split is the point: geometry that never moves is uploaded once, and the
    // colours the environment substrate produces are uploaded every frame. Interleaving them would
    // mean re-sending a hundred and fifty thousand terrain positions so that a snowfall can be
    // seen.
    const rhi::VertexBinding bindings[2] = {{0, sizeof(Vertex), rhi::VertexInputRate::PerVertex},
                                            {1, sizeof(Vec3), rhi::VertexInputRate::PerVertex}};
    const rhi::VertexAttribute attributes[3] = {{0, 0, rhi::Format::Rgb32Sfloat, 0},
                                                {1, 0, rhi::Format::Rgb32Sfloat, sizeof(Vec3)},
                                                {2, 1, rhi::Format::Rgb32Sfloat, 0}};

    // THE FRAME'S SCENE COLOUR AND NOT THE SWAPCHAIN'S FORMAT. M11.c task 3.1: this pipeline now
    // draws into `FrameResources::color`, which is linear `Rgba16Sfloat`, and the tonemapping
    // resolve is what produces the 8-bit image. A pipeline created for `Rgba8Unorm` against an
    // `Rgba16Sfloat` attachment is a dynamic-rendering format mismatch — a validation error at draw
    // time from a pipeline created long before.
    rhi::ColorAttachmentState color;
    color.format = kSceneFormat;

    rhi::GraphicsPipelineDescription pipeline;
    pipeline.name = dive ? "world dive" : "world";
    pipeline.layout = device_->layout;
    pipeline.vertex_shader = device_->vertex;
    pipeline.fragment_shader = *fragment_module;
    pipeline.vertex_bindings = Span<const rhi::VertexBinding>(bindings, 2);
    pipeline.vertex_attributes = Span<const rhi::VertexAttribute>(attributes, 3);
    pipeline.color_attachments = Span<const rhi::ColorAttachmentState>(&color, 1);
    // NO CULLING. The sky dome is seen from inside, the ocean patch's winding is the surface
    // generator's and a plant proxy's cone is closed at neither end; the fragment stage turns the
    // facet towards the eye instead, so nothing disappears for a reason a viewer cannot see.
    pipeline.rasterisation.cull_mode = rhi::CullMode::None;
    pipeline.depth_stencil.format = rhi::Format::D32Sfloat;
    pipeline.depth_stencil.depth_test_enable = true;
    pipeline.depth_stencil.depth_write_enable = true;
    Expected<rhi::GraphicsPipelineHandle, Error> created =
        device.create_graphics_pipeline(pipeline);
    if (!created) {
        device.destroy_shader_module(*fragment_module);
        return make_unexpected(created.error());
    }
    (dive ? device_->dive_fragment : device_->fragment) = *fragment_module;
    (dive ? device_->dive_pipeline : device_->pipeline) = *created;
    return ok();
}

Status Stage::create_pipeline() noexcept {
    rhi::Device& device = *device_->handle.value();

    const bool metal = device.capabilities().native_shader_format() == rhi::ShaderFormat::Msl;

    rhi::ShaderModuleDescription vertex;
    vertex.name = "world vertex";
    vertex.stage = rhi::ShaderStage::Vertex;
    if (metal) {
        vertex.entry_point = "worldVertex";
        vertex.native = Span<const u8>(reinterpret_cast<const u8*>(kWorldVertexMsl),
                                       sizeof(kWorldVertexMsl) - 1);
        vertex.native_format = rhi::ShaderFormat::Msl;
    } else {
        vertex.entry_point = "main";
        vertex.spirv = Span<const u32>(kWorldVertexSpirv, sizeof(kWorldVertexSpirv) / sizeof(u32));
    }
    Expected<rhi::ShaderModuleHandle, Error> vertex_module = device.create_shader_module(vertex);
    if (!vertex_module) {
        return make_unexpected(vertex_module.error());
    }
    device_->vertex = *vertex_module;

    if (Status bound = create_cloud_shadow_binding(); !bound) {
        return bound;
    }
    const rhi::PushConstantRange range{rhi::ShaderStage::Vertex | rhi::ShaderStage::Fragment, 0,
                                       sizeof(WorldPush)};
    rhi::PipelineLayoutDescription layout;
    layout.name = "world layout";
    layout.set_layouts = Span<const rhi::DescriptorSetLayoutHandle>(&device_->world_set_layout, 1);
    layout.push_constants = Span<const rhi::PushConstantRange>(&range, 1);
    Expected<rhi::PipelineLayoutHandle, Error> layout_handle =
        device.create_pipeline_layout(layout);
    if (!layout_handle) {
        return make_unexpected(layout_handle.error());
    }
    device_->layout = *layout_handle;

    if (Status made = create_world_pipeline(false); !made) {
        return made;
    }
    if (Status made = device_->water.create(device, device_->world_set_layout, kSceneFormat,
                                            render_width_, render_height_);
        !made) {
        return made;
    }

    rhi::BufferDescription readback;
    readback.name = "world colour readback";
    readback.size = static_cast<u64>(width_) * height_ * sizeof(u32);
    readback.usage = rhi::BufferUsage::TransferDestination;
    readback.memory = rhi::MemoryUse::Readback;
    Expected<rhi::BufferHandle, Error> buffer = device.create_buffer(readback);
    if (!buffer) {
        return make_unexpected(buffer.error());
    }
    device_->readback = *buffer;
    if (device.capabilities().has(rhi::Capability::TimestampQueries)) {
        rhi::QueryPoolDescription timer;
        timer.name = "world frame timestamps";
        timer.kind = rhi::QueryKind::Timestamp;
        timer.count = kMarkCount;
        Expected<rhi::QueryPoolHandle, Error> pool = device.create_query_pool(timer);
        if (!pool) {
            return make_unexpected(pool.error());
        }
        device_->timer = *pool;
    }
    if (Status sized = pixels_.resize(static_cast<usize>(width_) * height_); !sized) {
        return sized;
    }
    return create_frame();
}

// ================================================================================================
// THE ASSEMBLED FRAME. M11.c task 3.1.
// ================================================================================================
//
// THE SENTENCE THIS METHOD EXISTS TO MAKE FALSE, from this rung's own ledger: "`samples/10-world`
// links neither `cy::rendering-assembly` nor the post, temporal, forward or shadow libraries, so
// the world picture never passes through tone mapping or anti-aliasing at all."
//
// WHAT IS CLAIMED, AND IT IS NARROWER THAN "THE WORLD GOES THROUGH THE RENDERER". The frame is the
// engine's: `FrameAssembly` decides the feature set from the post chain, advances the temporal
// framework, requests the sun's shadow pages, updates the sky table and declares the stages into
// the render graph, and `cy::rendering-pipeline`'s resolve tonemaps the result. The GEOMETRY is
// still this file's — the world is not in a mesh table, its vertices are not the render server's
// three streams, and its shading is still per-vertex colour computed on the processor. So this
// program draws ITS geometry INSIDE the engine's frame through `FrameSinks::passes`, which is
// exactly the seam `ForwardFrame` documents: "ForwardFrame knows the frame STRUCTURE and the caller
// knows how to draw".
//
// WHAT IS STILL ABSENT AND IS NOT CLAIMED: no anti-aliasing IN THIS PROGRAM. The engine's temporal
// resolve exists — `cy::rendering-pipeline`'s `FrameRecorder` records `FramePassKind::Temporal`
// with `cy/fullscreen.slang`'s `temporalResolve`, and `render.pipeline` measures it accumulating —
// but this program supplies its own sinks, draws its own geometry with no velocity output and no
// jitter, and runs no depth prepass to write motion vectors. Switching `temporal_antialiasing` on
// here would put a stage in the manifest that no pass of THIS frame ran, which is the exact
// dishonesty `capture_manifest.h` exists to detect. The chain this frame runs is the three
// unconditional stages, and the manifest says three.
//
// WITH `--upscale` THERE IS ONE TEMPORAL STAGE, AND THIS PROGRAM RUNS IT. `upscale::
// TemporalUpscalePass` produces the frame's `Temporal` stage: the world is drawn at the mode's
// render extent with the framework's jitter as the viewport's offset, and the reconstruction
// reprojects by the camera from the depth the opaque pass wrote, because there are still no motion
// vectors. Water and foliage that move under a still camera are rectified rather than reprojected.

Status Stage::create_frame() noexcept {
    rhi::Device& device = *device_->handle.value();

    AssemblyDescription description;
    description.width = width_;
    description.height = height_;
    description.render_width = render_width_;
    description.render_height = render_height_;
    description.near_plane = kNearPlane;
    description.far_plane = kFarPlane;
    description.clusters = cy::rendering::ClusterGridConfig{16, 8, 24};
    description.color_format = kSceneFormat;
    description.depth_format = rhi::Format::D32Sfloat;
    description.material_capacity = 4;
    description.max_draws = 16;
    description.max_instances = 16;
    // No instances reach the cull — see the header note — so the device dispatch would be a
    // dispatch over nothing. The CPU path is the same answer at no cost.
    description.gpu_culling = false;
    // NO DEPTH PREPASS, and the reason is a validation hazard rather than a preference: this
    // program's geometry is not in the frame's draw list — it draws its own buffers in the opaque
    // stage — so a declared prepass would record nothing, and the opaque pass's `LoadOp::Clear` on
    // a depth target the graph had barriered for a READER is a write-after-write the
    // synchronisation validator reports three times a frame. With the prepass off, `ForwardFrame`
    // declares the opaque pass as the depth WRITER, which is what this frame actually is.
    description.depth_prepass = false;
    // THE LOWEST SKY TABLE, DELIBERATELY. This world composes its own sky on the processor, dome
    // vertex by dome vertex, and the assembly's table is read only for the frame's ambient term.
    // A higher quality here would be a second atmosphere integration per frame for a number one
    // shader reads.
    description.sky = cy::rendering::sky::SkyTableQuality::Low;
    // PINNED, because a capture has to be reproducible: `m10:world-still` requires two runs at one
    // seed to draw the byte-identical still, and `temporal-rendering`'s determinism requirement is
    // what makes that a property of the engine rather than of the machine.
    // An upscaler is what the jitter is for, so it is not pinned with one; its sequence is the
    // framework's own and a run from the same seed still draws the same frames.
    description.pin_jitter = !upscale_;
    if (upscale_) {
        // TEMPORAL UPSCALING: the world below the output and the frame's `Temporal` stage
        // reconstructing it. No velocity target — this program writes none — so the reconstruction
        // reprojects by the camera; no reactive mask, because nothing translucent is drawn.
        description.post.temporal_upscaling = true;
        description.produced_temporal_stage = true;
        description.temporal.jitter = cy::rendering::upscale::jitter_config_for(
            cy::rendering::upscale::Extent2D{width_, height_},
            cy::rendering::upscale::Extent2D{render_width_, render_height_});
    }
    if (Status made = device_->assembly.initialize(description); !made) {
        return made;
    }
    if (Status attached = device_->assembly.attach_device(device); !attached) {
        return attached;
    }
    if (upscale_) {
        if (Status made = create_upscale(); !made) {
            return made;
        }
    }

    cy::rendering::pipeline::PipelineSetup setup;
    setup.color_format = kSceneFormat;
    setup.depth_format = rhi::Format::D32Sfloat;
    setup.output_format = kOutputFormat;
    // Neither is recorded by this program: its geometry is one opaque pass of its own, and the
    // layer's transparent pipeline would be a pipeline state created for a pass nothing binds.
    setup.transparency = false;
    if (Status made = device_->pipelines.initialize(device, setup); !made) {
        return made;
    }

    Expected<cy::rendering::ClusterGrid, Error> grid = cy::rendering::make_cluster_grid(
        description.clusters, render_width_, render_height_, kNearPlane, kFarPlane);
    if (!grid.has_value()) {
        return make_unexpected(grid.error());
    }
    const cy::rendering::pipeline::BindingCapacity capacity =
        cy::rendering::pipeline::BindingCapacity::for_grid(*grid, description.max_draws,
                                                           description.max_instances,
                                                           description.material_capacity, 4);
    if (Status made = device_->bindings.initialize(device, device_->pipelines, capacity); !made) {
        return made;
    }

    rhi::TextureDescription output;
    output.name = "world output";
    output.format = kOutputFormat;
    output.extent = rhi::Extent3D{width_, height_, 1};
    output.usage = rhi::TextureUsage::ColorAttachment | rhi::TextureUsage::TransferSource;
    Expected<rhi::TextureHandle, Error> created = device.create_texture(output);
    if (!created.has_value()) {
        return make_unexpected(created.error());
    }
    device_->output = *created;
    device_->frame_ready = true;
    return ok();
}

Status Stage::create_upscale() noexcept {
    cy::rendering::upscale::UpscalePassDescription description;
    description.output = cy::rendering::upscale::Extent2D{width_, height_};
    description.depth_format = rhi::Format::D32Sfloat;
    if (Status made = device_->upscale.create(*allocator_, *device_->handle.value(), description);
        !made) {
        return made;
    }
    return device_->upscale.bind_temporal(device_->assembly.temporal());
}

/// The cloud shadow placement, `WorldCloudShadow::placement` in shaders/world.slang.
// Use the existing per-frame storage binding. Legacy and auxiliary draws only read word zero.
struct CloudShadowPlacement {
    f32 origin_x = 0.0F;
    f32 origin_z = 0.0F;
    f32 enabled = 0.0F;
    f32 unused = 0.0F;
    f32 water_extinction[4] = {};
    f32 water_source_and_level[4] = {};
};

static_assert(sizeof(CloudShadowPlacement) == 48, "three float4s, as the shader declares them");

/// Words in the placeholder image bound before the first frame: a field image's header and
/// nothing else. It is never read — the placement says "off" until a frame uploads a real one.
constexpr u64 kPlaceholderCloudShadowWords = 16;

Status Stage::create_cloud_shadow_binding() noexcept {
    rhi::Device& device = *device_->handle.value();
    rhi::DescriptorBinding bindings[4] = {};
    for (u32 index = 0; index < 4; ++index) {
        bindings[index].binding = index;
        bindings[index].kind = rhi::DescriptorKind::StorageBuffer;
        bindings[index].count = 1;
        bindings[index].stages = rhi::ShaderStage::Fragment;
    }
    rhi::DescriptorSetLayoutDescription set_description;
    set_description.name = "world cloud shadow";
    set_description.bindings = Span<const rhi::DescriptorBinding>(bindings, 4);
    auto set_layout = device.create_descriptor_set_layout(set_description);
    if (!set_layout) {
        return make_unexpected(set_layout.error());
    }
    device_->world_set_layout = *set_layout;

    rhi::BufferDescription description;
    description.name = "world cloud shadow field";
    description.size = kPlaceholderCloudShadowWords * sizeof(u32);
    description.usage = rhi::BufferUsage::Storage;
    description.memory = rhi::MemoryUse::Upload;
    auto field = device.create_buffer(description);
    if (!field) {
        return make_unexpected(field.error());
    }
    device_->cloud_shadow_field = *field;
    cloud_shadow_bytes_ = description.size;
    std::memset(device.buffer_mapped_pointer(*field), 0, static_cast<usize>(description.size));

    description.name = "world cloud shadow placement";
    description.size = sizeof(CloudShadowPlacement);
    if (wet_sand_) {
        device_->sand.reset(new (std::nothrow) WetSand);
        if (!device_->sand) {
            return fail(ErrorCode::OutOfMemory, "wet sand history");
        }
    }
    if (device_->sand) {
        description.size += sizeof(WetSand::Field);
    }
    auto placement = device.create_buffer(description);
    if (!placement) {
        return make_unexpected(placement.error());
    }
    device_->cloud_shadow_placement = *placement;
    const CloudShadowPlacement off;
    std::memcpy(device.buffer_mapped_pointer(*placement), &off, sizeof(off));

    // THE AERIAL PERSPECTIVE TABLE STARTS SWITCHED OFF: an unbuilt table packs its header alone
    // with `enabled` zero, which the lit path reads as "leave every surface as it was lit".
    description.name = "world aerial perspective";
    description.size = aerial_words(aerial_volume()) * sizeof(Vec4);
    auto aerial = device.create_buffer(description);
    if (!aerial) {
        return make_unexpected(aerial.error());
    }
    device_->aerial_table = *aerial;
    std::memset(device.buffer_mapped_pointer(*aerial), 0, static_cast<usize>(description.size));
    if (Status packed = cy::rendering::sky::pack_aerial_perspective(device_->aerial, 1.0F,
                                                                    device_->aerial_words);
        !packed) {
        return packed;
    }
    std::memcpy(device.buffer_mapped_pointer(*aerial), device_->aerial_words.data(),
                device_->aerial_words.size() * sizeof(Vec4));

    // THE DECAL TABLE STARTS EMPTY: zeroes are no table at all — the magic word is missing — and
    // the lit path reads one word and leaves every surface as it was lit.
    description.name = "world decal table";
    description.size = cy::rendering::decals::kDecalHeaderWords * sizeof(u32);
    auto decals = device.create_buffer(description);
    if (!decals) {
        return make_unexpected(decals.error());
    }
    device_->decal_table = *decals;
    decal_bytes_ = description.size;
    std::memset(device.buffer_mapped_pointer(*decals), 0, static_cast<usize>(description.size));

    auto set = device.allocate_descriptor_set(device_->world_set_layout, false);
    if (!set) {
        return make_unexpected(set.error());
    }
    device_->world_set = *set;
    rhi::DescriptorWrite writes[4] = {};
    writes[0].binding = 0;
    writes[0].kind = rhi::DescriptorKind::StorageBuffer;
    writes[0].buffer = device_->cloud_shadow_field;
    writes[1].binding = 1;
    writes[1].kind = rhi::DescriptorKind::StorageBuffer;
    writes[1].buffer = device_->cloud_shadow_placement;
    writes[2].binding = 2;
    writes[2].kind = rhi::DescriptorKind::StorageBuffer;
    writes[2].buffer = device_->aerial_table;
    writes[3].binding = 3;
    writes[3].kind = rhi::DescriptorKind::StorageBuffer;
    writes[3].buffer = device_->decal_table;
    return device.update_descriptor_set(device_->world_set,
                                        Span<const rhi::DescriptorWrite>(writes, 4));
}

static f32 diffuse_cloud_sky(const WorldOptions& options) noexcept {
    if (!options.gpu_clouds || !options.authored_cloud_cover) {
        return 0.0F;
    }
    const auto recipe = cy::rendering::sky::cloud_cover_recipe(options.cloud_cover);
    const f32 coverage = options.cloud_coverage_override >= 0.0F ? options.cloud_coverage_override
                                                                 : recipe.map_coverage;
    return recipe.diffuse_sky * std::clamp((coverage - 0.55F) / 0.35F, 0.0F, 1.0F);
}

static Vec3 diffuse_cloud_radiance(Vec3 light, f32 amount) noexcept {
    if (amount <= 0.0F) {
        return light;
    }
    const f32 white = (light.x * 0.2126F) + (light.y * 0.7152F) + (light.z * 0.0722F);
    return light * (1.0F - amount) + Vec3{white, white, white} * amount;
}

static cy::rendering::sky::CloudDensityFrame cloud_density_frame(const World& world,
                                                                 const WorldVec3d& eye) noexcept {
    const auto inputs = world.reference_sky_inputs(eye);
    return {inputs.clouds,
            {static_cast<f32>(eye.x), static_cast<f32>(eye.y), static_cast<f32>(eye.z)},
            inputs.atmosphere->planet_radius,
            inputs.time_seconds,
            inputs.cloud_quality};
}

Status Stage::upload_cloud_volume(const World& world, const WorldVec3d& eye) noexcept {
    rhi::Device& device = *device_->handle.value();
    if (device_->cloud_density.volume().is_null()) {
        auto desc =
            cy::rendering::sky::cloud_render_profile(world.options().cloud_render_tier).volume;
        desc.readback = true;  // A sample checks its output; game views need not map the brick.
        if (Status made = device_->cloud_density.create(device, desc); !made) {
            return made;
        }
        auto sky_set = device.allocate_descriptor_set(device_->world_set_layout, false);
        if (!sky_set) {
            return make_unexpected(sky_set.error());
        }
        device_->cloud_volume_set = *sky_set;
        // The marched sky reads the brick at binding 3. The placement and the aerial table are
        // the lit set's, because the dive shader's medium reads the water's height and optics
        // from the placement on every run; the brick there gave the clouded sky garbage medium
        // under --water-dive. The shadow field, which grows, is never read by the sky run.
        rhi::DescriptorWrite writes[4] = {};
        const rhi::BufferHandle buffers[4] = {
            device_->cloud_density.volume(), device_->cloud_shadow_placement, device_->aerial_table,
            device_->cloud_density.volume()};
        for (u32 i = 0; i < 4; ++i) {
            writes[i].binding = i;
            writes[i].kind = rhi::DescriptorKind::StorageBuffer;
            writes[i].buffer = buffers[i];
        }
        if (Status bound =
                device.update_descriptor_set(*sky_set, Span<const rhi::DescriptorWrite>(writes));
            !bound) {
            return bound;
        }
    }
    return device_->cloud_density.prepare(cloud_density_frame(world, eye));
}

Status Stage::verify_density_agreement(const World& world, const WorldVec3d& eye, f32& worst,
                                       u32& nonzero) const noexcept {
    const auto result = device_->cloud_density.compare(cloud_density_frame(world, eye));
    if (!result) {
        return make_unexpected(result.error());
    }
    worst = result->worst_error;
    nonzero = result->occupied_probes;
    return worst <= 2e-5F ? ok()
                          : fail(ErrorCode::InvalidArgument,
                                 "GPU cloud density disagrees with the CPU oracle");
}

Status Stage::upload_decals(Span<const u32> words) noexcept {
    rhi::Device& device = *device_->handle.value();
    const u64 bytes = words.size() * sizeof(u32);
    if (bytes > decal_bytes_) {
        // Grown as the cloud shadow field grows, and for the same reason it is safe here: every
        // previous frame is idle before `shoot()` uploads, and this frame records after this.
        rhi::BufferDescription description;
        description.name = "world decal table";
        description.size = bytes;
        description.usage = rhi::BufferUsage::Storage;
        description.memory = rhi::MemoryUse::Upload;
        auto grown = device.create_buffer(description);
        if (!grown) {
            return make_unexpected(grown.error());
        }
        rhi::DescriptorWrite write;
        write.binding = 3;
        write.kind = rhi::DescriptorKind::StorageBuffer;
        write.buffer = *grown;
        if (Status updated = device.update_descriptor_set(
                device_->world_set, Span<const rhi::DescriptorWrite>(&write, 1));
            !updated) {
            device.destroy_buffer(*grown);
            return updated;
        }
        device.destroy_buffer(device_->decal_table);
        device_->decal_table = *grown;
        decal_bytes_ = bytes;
    }
    return upload_bytes(device, device_->decal_table, words.data(), bytes);
}

/// Use the same wave field that the rendered surface uses for the local camera-side test.
[[nodiscard]] f64 surface_near_eye(const World& world, const WorldVec3d& eye) noexcept {
    const auto* model = world.ocean_model();
    return model != nullptr ? water::evaluate_displacement(*model, water::BandSelection::All, eye.x,
                                                           eye.z, world.water_time())
                                  .height
                            : world.options().sea_level;
}

[[nodiscard]] static water::OceanMaterial ocean_material(const World& world) noexcept {
    const auto& authored = world.options().authored_ocean;
    return authored ? authored->material : water::OceanMaterial{};
}

/// The wet-sand coverage table rides behind the placement in the same buffer.
Status Stage::write_sand_coverage(rhi::Device& device) noexcept {
    if (!device_->sand) {
        return ok();
    }
    auto* mapped = static_cast<u8*>(device.buffer_mapped_pointer(device_->cloud_shadow_placement));
    if (mapped == nullptr) {
        return fail(ErrorCode::Internal, "wet sand buffer is not mapped");
    }
    const auto& coverage = device_->sand->coverage;
    std::memcpy(mapped + sizeof(CloudShadowPlacement), coverage.data(), sizeof(coverage));
    return ok();
}

/// The dive medium's extinction, in-scatter source and the surface height over the eye.
static void write_dive_medium(const World& world, const WorldVec3d& eye,
                              CloudShadowPlacement& placement) noexcept {
    const water::WaterOptics optics = ocean_material(world).optics();
    const f64 height = surface_near_eye(world, eye);
    const auto dive = water::underwater_state(optics, height, eye.y, 0.32F);
    const Vec3 source = water::water_in_scatter(optics, 1.0e6F);
    write_vec3(placement.water_extinction, dive.extinction, dive.caustic_strength);
    write_vec3(placement.water_source_and_level, source, static_cast<f32>(height));
}

Status Stage::upload_cloud_shadow(const World& world, const WorldVec3d& eye) noexcept {
    rhi::Device& device = *device_->handle.value();
    CloudShadowPlacement placement;
    if (world.cloud_shadows()) {
        auto image = world.cloud_shadow_image();
        if (!image) {
            return make_unexpected(image.error());
        }
        const u64 bytes = image->words.size() * sizeof(u32);
        if (bytes > cloud_shadow_bytes_) {
            // The image grows when the field's written area gains a tile. Every previous frame is
            // idle before `shoot()` uploads, so the buffer is replaced here and the set moved to
            // it before this frame is recorded — the terrain field images' own arrangement.
            rhi::BufferDescription description;
            description.name = "world cloud shadow field";
            description.size = bytes;
            description.usage = rhi::BufferUsage::Storage;
            description.memory = rhi::MemoryUse::Upload;
            auto grown = device.create_buffer(description);
            if (!grown) {
                return make_unexpected(grown.error());
            }
            rhi::DescriptorWrite write;
            write.binding = 0;
            write.kind = rhi::DescriptorKind::StorageBuffer;
            write.buffer = *grown;
            if (Status updated = device.update_descriptor_set(
                    device_->world_set, Span<const rhi::DescriptorWrite>(&write, 1));
                !updated) {
                device.destroy_buffer(*grown);
                return updated;
            }
            device.destroy_buffer(device_->cloud_shadow_field);
            device_->cloud_shadow_field = *grown;
            cloud_shadow_bytes_ = bytes;
        }
        if (Status uploaded =
                upload_bytes(device, device_->cloud_shadow_field, image->words.data(), bytes);
            !uploaded) {
            return uploaded;
        }
        // The f64 subtraction `environment::image_local()` makes, once: a fragment's world-relative
        // position plus this is its position relative to the image's origin corner.
        placement.origin_x = static_cast<f32>(world.centre().x - image->origin_x);
        placement.origin_z = static_cast<f32>(world.centre().z - image->origin_z);
        placement.enabled = 1.0F;
    }
    if (Status written = write_sand_coverage(device); !written) {
        return written;
    }
    if (underwater_) {
        write_dive_medium(world, eye, placement);
    }
    return upload_bytes(device, device_->cloud_shadow_placement, &placement, sizeof(placement));
}

/// The camera basis both froxel volumes are built in — the atmosphere's table and the fog's — so
/// the fog's march can read the air out of the table along its own rays. The frustum is symmetric,
/// so which way `right` points does not matter as long as both are built and sampled with the same
/// one.
[[nodiscard]] static cy::rendering::sky::AerialPerspectiveTable::View volume_view(
    const WorldVec3d& eye, const WorldVec3d& target, u32 width, u32 height) noexcept {
    const Vec3 forward =
        normalised(Vec3{static_cast<f32>(target.x - eye.x), static_cast<f32>(target.y - eye.y),
                        static_cast<f32>(target.z - eye.z)});
    cy::rendering::sky::AerialPerspectiveTable::View view;
    view.forward = forward;
    // Any axis the camera is not looking along will do for the reference; this orbit never looks
    // straight down, but a basis that collapsed if it did would put the whole table on one ray.
    const Vec3 reference =
        std::fabs(forward.y) < 0.99F ? Vec3{0.0F, 1.0F, 0.0F} : Vec3{1.0F, 0.0F, 0.0F};
    view.right = normalised(cross(forward, reference));
    view.up = cross(view.right, forward);
    view.tan_half_fov_y = std::tan(kFieldOfView * 0.5F);
    view.tan_half_fov_x =
        view.tan_half_fov_y * (static_cast<f32>(width) / static_cast<f32>(height));
    return view;
}

Status Stage::update_aerial_perspective(const World& world, const WorldVec3d& eye,
                                        const WorldVec3d& target, StageReport& out) noexcept {
    namespace sky = cy::rendering::sky;
    out.aerial_ms = 0.0;
    if (!world.aerial_perspective()) {
        return ok();
    }
    const f64 began = now_millis();
    if (!device_->atmosphere_configured) {
        if (Status configured = device_->aerial.configure(aerial_volume()); !configured) {
            return configured;
        }
        if (Status configured = device_->sky_view.configure(sky::SkyTableQuality::Medium);
            !configured) {
            return configured;
        }
        device_->atmosphere_configured = true;
    }

    // CAMERA-RELATIVE, as the table requires: only the eye's ALTITUDE reaches the atmosphere, and
    // the basis is the camera's. The frustum is symmetric, so which way `right` points does not
    // matter as long as the table is built and sampled with the same one — and the shader samples
    // with the words this table packs.
    const sky::Atmosphere& atmosphere = world.atmosphere();
    const sky::AtmosphereTables& tables = world.atmosphere_tables();
    const f32 altitude = static_cast<f32>(eye.y) > 1.0F ? static_cast<f32>(eye.y) : 1.0F;
    const Vec3 view_position = sky::ground_position(atmosphere, altitude);
    const Vec3 sun = world.sun_direction();
    const sky::AerialPerspectiveTable::View view = volume_view(eye, target, width_, height_);

    // THE CLEAR SKY THE DOME IS DRAWN WITH, from the same tables the volume reads: rebuilt in full,
    // because this take moves the sun five degrees a frame and a row budget would draw a sky
    // integrated for a sun that has already moved.
    auto sky_update =
        device_->sky_view.update_aerial(atmosphere, tables, view_position, sun, 0, jobs_);
    if (!sky_update) {
        return make_unexpected(sky_update.error());
    }
    if (Status updated =
            device_->aerial.update(atmosphere, tables, view_position, view, sun, jobs_);
        !updated) {
        return updated;
    }
    if (Status packed = sky::pack_aerial_perspective(
            device_->aerial, sky_radiance_scale(world.lighting().exposure), device_->aerial_words);
        !packed) {
        return packed;
    }
    out.aerial_ms = now_millis() - began;
    return upload_bytes(*device_->handle.value(), device_->aerial_table,
                        device_->aerial_words.data(), device_->aerial_words.size() * sizeof(Vec4));
}

Status Stage::create_visual_pipelines() noexcept {
    rhi::Device& device = *device_->handle.value();
    rhi::DescriptorBinding bindings[10] = {};
    for (u32 index = 0; index < 10; ++index) {
        bindings[index].binding = index;
        bindings[index].kind = rhi::DescriptorKind::StorageBuffer;
        bindings[index].count = 1;
        bindings[index].stages = rhi::ShaderStage::Compute;
    }
    rhi::DescriptorSetLayoutDescription set_description;
    set_description.name = "world visual producers";
    set_description.bindings = Span<const rhi::DescriptorBinding>(bindings, 10);
    auto set_layout = device.create_descriptor_set_layout(set_description);
    if (!set_layout) {
        return make_unexpected(set_layout.error());
    }
    device_->visual_set_layout = *set_layout;

    const rhi::PushConstantRange range{rhi::ShaderStage::Compute, 0, sizeof(VisualPush)};
    rhi::PipelineLayoutDescription layout_description;
    layout_description.name = "world visual layout";
    layout_description.set_layouts =
        Span<const rhi::DescriptorSetLayoutHandle>(&device_->visual_set_layout, 1);
    layout_description.push_constants = Span<const rhi::PushConstantRange>(&range, 1);
    auto layout = device.create_pipeline_layout(layout_description);
    if (!layout) {
        return make_unexpected(layout.error());
    }
    device_->visual_layout = *layout;

    struct Request {
        const char* name;
        const char* entry;
        const u32* spirv;
        usize spirv_words;
        const char* msl;
        usize msl_bytes;
    };
    const Request requests[3] = {
        {"world terrain visual", "shadeTerrain", kWorldShadeTerrainSpirv,
         sizeof(kWorldShadeTerrainSpirv) / sizeof(u32), kWorldShadeTerrainMsl,
         sizeof(kWorldShadeTerrainMsl) - 1},
        {"world cloud visual", "shadeClouds", kWorldShadeCloudsSpirv,
         sizeof(kWorldShadeCloudsSpirv) / sizeof(u32), kWorldShadeCloudsMsl,
         sizeof(kWorldShadeCloudsMsl) - 1},
        {"world foam visual", "evolveFoam", kWorldEvolveFoamSpirv,
         sizeof(kWorldEvolveFoamSpirv) / sizeof(u32), kWorldEvolveFoamMsl,
         sizeof(kWorldEvolveFoamMsl) - 1},
    };
    const bool metal = device.capabilities().native_shader_format() == rhi::ShaderFormat::Msl;
    for (u32 index = 0; index < 3; ++index) {
        rhi::ShaderModuleDescription shader;
        shader.name = requests[index].name;
        shader.stage = rhi::ShaderStage::Compute;
        if (metal) {
            shader.entry_point = requests[index].entry;
            shader.native = Span<const u8>(reinterpret_cast<const u8*>(requests[index].msl),
                                           requests[index].msl_bytes);
            shader.native_format = rhi::ShaderFormat::Msl;
        } else {
            shader.entry_point = "main";
            shader.spirv = Span<const u32>(requests[index].spirv, requests[index].spirv_words);
        }
        auto module = device.create_shader_module(shader);
        if (!module) {
            return make_unexpected(module.error());
        }
        device_->visual_shaders[index] = *module;
        rhi::ComputePipelineDescription pipeline;
        pipeline.name = requests[index].name;
        pipeline.layout = device_->visual_layout;
        pipeline.shader = *module;
        pipeline.workgroup_size[0] = 64;
        auto created = device.create_compute_pipeline(pipeline);
        if (!created) {
            return make_unexpected(created.error());
        }
        device_->visual_pipelines[index] = *created;
    }

    auto descriptor_set = device.allocate_descriptor_set(device_->visual_set_layout, false);
    if (!descriptor_set) {
        return make_unexpected(descriptor_set.error());
    }
    device_->visual_set = *descriptor_set;
    const rhi::BufferHandle resources[10] = {
        device_->static_vertices,   device_->static_colours,    device_->dynamic_vertices,
        device_->dynamic_colours,   device_->foam_previous,     device_->foam_next,
        device_->terrain_fields[0], device_->terrain_fields[1], device_->terrain_fields[2],
        device_->terrain_fields[3]};
    rhi::DescriptorWrite writes[10] = {};
    for (u32 index = 0; index < 10; ++index) {
        writes[index].binding = index;
        writes[index].kind = rhi::DescriptorKind::StorageBuffer;
        writes[index].buffer = resources[index];
    }
    return device.update_descriptor_set(device_->visual_set,
                                        Span<const rhi::DescriptorWrite>(writes, 10));
}

namespace {

/// Where a patch stands in the terrain's rows of tiles.
[[nodiscard]] u32 tile_of(const World& world, const TerrainPatch& patch, u32 side) noexcept {
    const auto along = [&world](f64 metres) {
        return static_cast<u32>(
            std::lround(metres / static_cast<f64>(world.terrain_tile_metres())));
    };
    return (along(patch.origin.z) * side) + along(patch.origin.x);
}

[[nodiscard]] u32 tiles_per_side(const World& world) noexcept {
    return static_cast<u32>(
        std::lround(std::sqrt(static_cast<f64>(world.terrain_patches().size()))));
}

}  // namespace

/// The terrain's vertices, its full-detail tiles in rows and the coarser levels' after them, and
/// the triangle lists all of them are drawn with.
Status Stage::lay_terrain(const World& world, const WorldVec3d& middle, Array<Vertex>& vertices,
                          Array<u32>& indices) noexcept {
    const u32 side = tiles_per_side(world);
    Array<Vec3> positions(*allocator_);
    Array<Vec3> normals(*allocator_);
    const usize count = world.terrain_patches().size() * terrain::kDetailTileVertices;
    Status done = positions.resize(count);
    done = done ? normals.resize(count) : done;
    if (!done) {
        return done;
    }
    for (const TerrainPatch& patch : world.terrain_patches()) {
        const usize first = usize{tile_of(world, patch, side)} * terrain::kDetailTileVertices;
        if (patch.mesh.positions.size() != terrain::kDetailTileVertices || first >= count) {
            return fail(ErrorCode::InvalidArgument, "the terrain's tiles are not a square of rows");
        }
        for (usize index = 0; index < patch.mesh.positions.size(); ++index) {
            const Vec3& local = patch.mesh.positions[index];
            // WORLD-RELATIVE, not absolute: the mesh's positions are relative to its tile's corner
            // and the corner is absolute, so the two are composed in f64 and the result is offset
            // by the world's centre before it becomes an f32.
            positions[first + index] = Vec3{
                static_cast<f32>(patch.origin.x + static_cast<f64>(local.x) - middle.x), local.y,
                static_cast<f32>(patch.origin.z + static_cast<f64>(local.z) - middle.z)};
            normals[first + index] = patch.mesh.normals[index];
        }
    }
    done = terrain_detail_.build({side, side, positions.span(), normals.span(), {}});
    done = done ? positions.append(terrain_detail_.positions()) : done;
    done = done ? normals.append(terrain_detail_.normals()) : done;
    done = done ? vertices.resize(positions.size()) : done;
    for (u32 pattern = 0; done && pattern < terrain::kEdgePatterns; ++pattern) {
        done = terrain::append_edge_pattern(pattern, indices);
    }
    if (!done) {
        return done;
    }
    for (usize index = 0; index < vertices.size(); ++index) {
        vertices[index].position = positions[index];
        vertices[index].normal = normals[index];
    }
    terrain_selection_.reset();
    return ok();
}

/// Keep the chosen tiles a view sees. With `mirror`, the view is the water's reflection: the
/// camera's own, looking at the terrain mirrored in that level.
Status Stage::cull_terrain(const cy::Frustum& frustum, const f32* mirror,
                           Array<IndexRange>& out) const noexcept {
    out.clear();
    for (const terrain::DetailPick& pick : terrain_picks_) {
        const terrain::DetailNode& node = terrain_detail_.nodes()[pick.node];
        // A quad wider than the box: the upscaler moves the picture by part of a pixel.
        const Vec3 reach{node.quad_metres, node.quad_metres, node.quad_metres};
        cy::Aabb box{node.bounds.min - reach, node.bounds.max + reach};
        if (mirror != nullptr) {
            const f32 low = (2.0F * *mirror) - box.max.y;
            box.max.y = (2.0F * *mirror) - box.min.y;
            box.min.y = low;
        }
        if (!frustum.intersects(box)) {
            continue;
        }
        const IndexRange range{pick.coarser_edges * terrain::kPatternIndices,
                               terrain::kPatternIndices,
                               static_cast<i32>(pick.node * terrain::kDetailTileVertices)};
        if (Status kept = out.push_back(range); !kept) {
            return kept;
        }
    }
    return ok();
}

/// This frame's tiles for the camera, and the ones its own view draws.
Status Stage::choose_terrain(Vec3 eye, const cy::Frustum& frustum, StageReport& out) noexcept {
    const terrain::DetailView view{eye, terrain::pixels_per_radian(render_height_, kFieldOfView)};
    if (Status picked =
            terrain_selection_.select(terrain_detail_, view, terrain_policy_, terrain_picks_);
        !picked) {
        return picked;
    }
    if (Status culled = cull_terrain(frustum, nullptr, terrain_seen_); !culled) {
        return culled;
    }
    out.terrain_tiles = static_cast<u32>(terrain_picks_.size());
    out.terrain_tiles_drawn = static_cast<u32>(terrain_seen_.size());
    out.terrain_triangles = out.terrain_tiles_drawn * (terrain::kPatternIndices / 3);
    return ok();
}

Status Stage::stage_world(const World& world) noexcept {
    if (!available_) {
        return fail(ErrorCode::Unavailable, "no graphics device answered");
    }
    rhi::Device& device = *device_->handle.value();
    const WorldVec3d middle = world.centre();

    Array<Vertex> vertices(*allocator_);
    Array<u32> indices(*allocator_);
    if (Status laid = lay_terrain(world, middle, vertices, indices); !laid) {
        return laid;
    }
    terrain_vertices_ = static_cast<u32>(vertices.size());
    if (Status sized = terrain_colours_.resize(vertices.size()); !sized) {
        return sized;
    }

    rhi::BufferDescription description;
    description.name = "world terrain geometry";
    description.size = vertices.size() * sizeof(Vertex);
    description.usage = rhi::BufferUsage::Vertex | rhi::BufferUsage::Storage;
    // EVERY STREAM BELOW IS CREATED FROM THIS DESCRIPTION, so this one line places all six: the
    // terrain's three and the dynamic three. See geometry_memory.h for why and what it costs.
    description.memory = geometry_memory(device.capabilities());
    Expected<rhi::BufferHandle, Error> buffer = device.create_buffer(description);
    if (!buffer) {
        return make_unexpected(buffer.error());
    }
    device_->static_vertices = *buffer;
    if (Status uploaded =
            upload_bytes(device, device_->static_vertices, vertices.data(), description.size);
        !uploaded) {
        return uploaded;
    }

    description.name = "world terrain colours";
    description.size = vertices.size() * sizeof(Vec3);
    description.usage = rhi::BufferUsage::Vertex | rhi::BufferUsage::Storage;
    buffer = device.create_buffer(description);
    if (!buffer) {
        return make_unexpected(buffer.error());
    }
    device_->static_colours = *buffer;

    description.name = "world terrain indices";
    description.size = indices.size() * sizeof(u32);
    description.usage = rhi::BufferUsage::Index;
    buffer = device.create_buffer(description);
    if (!buffer) {
        return make_unexpected(buffer.error());
    }
    device_->static_indices = *buffer;
    if (Status uploaded =
            upload_bytes(device, device_->static_indices, indices.data(), description.size);
        !uploaded) {
        return uploaded;
    }

    // The dynamic half is sized ONCE, for the worst frame: the whole sky dome, the whole ocean
    // patch and the plant cap. A buffer that grew would mean a device allocation inside the frame
    // loop, which is the thing every other artefact in this repository avoids.
    const u64 sky_vertices = world.sky_dome().size();
    const u64 water_vertices = 8'192;
    const u64 star_vertices = static_cast<u64>(world.stars().size() + 4'096) * 3;
    constexpr u64 contact_vertices = u64{12} * 36;
    const u64 capacity = sky_vertices + water_vertices + star_vertices +
                         (static_cast<u64>(kMaxDrawnPlants) * kPlantVertices) +
                         (static_cast<u64>(kMaxCoastDroplets) * 3U) + contact_vertices;
    dynamic_capacity_ = static_cast<u32>(capacity);
    sky_vertices_ = static_cast<u32>(sky_vertices);
    const u64 index_capacity = static_cast<u64>(world.sky_indices().size()) + (water_vertices * 6) +
                               star_vertices +
                               (static_cast<u64>(kMaxDrawnPlants) * kPlantVertices) +
                               (static_cast<u64>(kMaxCoastDroplets) * 3U) + contact_vertices;

    description.name = "world dynamic geometry";
    description.size = capacity * sizeof(Vertex);
    description.usage = rhi::BufferUsage::Vertex | rhi::BufferUsage::Storage;
    buffer = device.create_buffer(description);
    if (!buffer) {
        return make_unexpected(buffer.error());
    }
    device_->dynamic_vertices = *buffer;

    description.name = "world dynamic colours";
    description.size = capacity * sizeof(Vec3);
    description.usage = rhi::BufferUsage::Vertex | rhi::BufferUsage::Storage;
    buffer = device.create_buffer(description);
    if (!buffer) {
        return make_unexpected(buffer.error());
    }
    device_->dynamic_colours = *buffer;

    description.name = "world dynamic indices";
    description.size = index_capacity * sizeof(u32);
    description.usage = rhi::BufferUsage::Index;
    buffer = device.create_buffer(description);
    if (!buffer) {
        return make_unexpected(buffer.error());
    }
    device_->dynamic_indices = *buffer;

    constexpr u64 foam_cells = u64{128} * u64{128};
    description.name = "world foam previous";
    description.size = foam_cells * sizeof(f32);
    description.usage = rhi::BufferUsage::Storage;
    description.memory = rhi::MemoryUse::Upload;
    buffer = device.create_buffer(description);
    if (!buffer) {
        return make_unexpected(buffer.error());
    }
    device_->foam_previous = *buffer;
    std::memset(device.buffer_mapped_pointer(*buffer), 0, static_cast<usize>(description.size));
    description.name = "world foam next";
    buffer = device.create_buffer(description);
    if (!buffer) {
        return make_unexpected(buffer.error());
    }
    device_->foam_next = *buffer;
    std::memset(device.buffer_mapped_pointer(*buffer), 0, static_cast<usize>(description.size));

    for (u32 index = 0; index < 4; ++index) {
        auto image = world.terrain_field_image(index);
        if (!image) {
            return make_unexpected(image.error());
        }
        description.name = "world terrain field image";
        description.size = image->words.size() * sizeof(u32);
        description.usage = rhi::BufferUsage::Storage;
        description.memory = rhi::MemoryUse::Upload;
        buffer = device.create_buffer(description);
        if (!buffer) {
            return make_unexpected(buffer.error());
        }
        device_->terrain_fields[index] = *buffer;
        field_image_bytes_[index] = description.size;
        if (Status uploaded = upload_bytes(device, *buffer, image->words.data(), description.size);
            !uploaded) {
            return uploaded;
        }
    }

    // THE DYNAMIC HALF IS FAULTED HERE, NOT BY THE FIRST FRAME OF THE TAKE. Mapping a buffer
    // commits no page; the first write to each one does. The warm-up frame `open_stage()` draws
    // before the take writes almost none of these — the world has not advanced yet, so it has no
    // plants and no sea — which left the first frame of every take paying to fault in about eleven
    // megabytes of proxy streams: 2 to 3 ms more `stage_build` on frame 0 than on any other frame,
    // in every one of ten measured takes. Touching every page once, here, is what the warm-up
    // comment in `main.cpp` already promised.
    if (Status reserved = dynamic_vertices_.reserve(sky_vertices + water_vertices + star_vertices +
                                                    contact_vertices);
        !reserved) {
        return reserved;
    }
    if (Status reserved = dynamic_colours_.reserve(sky_vertices + water_vertices + star_vertices +
                                                   contact_vertices);
        !reserved) {
        return reserved;
    }
    if (Status reserved = dynamic_indices_.reserve(index_capacity); !reserved) {
        return reserved;
    }
    if (Status reserved = drawn_plants_.reserve(kMaxDrawnPlants); !reserved) {
        return reserved;
    }
    dynamic_index_capacity_ = static_cast<u32>(index_capacity);
    const rhi::BufferHandle dynamic[3] = {device_->dynamic_vertices, device_->dynamic_colours,
                                          device_->dynamic_indices};
    const u64 dynamic_bytes[3] = {capacity * sizeof(Vertex), capacity * sizeof(Vec3),
                                  index_capacity * sizeof(u32)};
    for (u32 index = 0; index < 3; ++index) {
        void* mapped = device.buffer_mapped_pointer(dynamic[index]);
        if (mapped == nullptr) {
            return fail(ErrorCode::Internal, "a dynamic buffer is not mapped");
        }
        std::memset(mapped, 0, static_cast<usize>(dynamic_bytes[index]));
    }
    if (Status made = create_visual_pipelines(); !made) {
        return made;
    }
    return fog_ ? create_fog(world) : ok();
}

Status Stage::create_fog(const World& world) noexcept {
    rhi::Device& device = *device_->handle.value();
    cy::rendering::fog::FogPassDescription description;
    description.settings = fog_settings();
    description.target = cy::rendering::fog::FogTarget::AerialTable;
    if (Status made = device_->fog.create(*allocator_, device, description); !made) {
        return made;
    }
    // THE MEDIUM IS THE GRADE FILE'S, AND ITS FLOOR IS THE WORLD'S: a haze of the committed
    // meteorological visibility at sea level, thinning by e every committed scale height above
    // it, so it lies in the valleys and the hills stand out of it.
    cy::rendering::fog::FogMedium medium;
    medium.height.extinction =
        cy::rendering::fog::extinction_for_visibility(fog_visibility_metres_);
    medium.height.base_height = static_cast<f32>(world.options().sea_level);
    medium.height.scale_height = fog_scale_height_;
    medium.height.albedo = Vec3{fog_albedo_, fog_albedo_, fog_albedo_};
    medium.height.anisotropy = fog_anisotropy_;
    device_->fog.set_medium(medium);
    // Binding 2 names the fog's table from now on: it IS the aerial perspective table, with the
    // fog in it.
    rhi::DescriptorWrite write;
    write.binding = 2;
    write.kind = rhi::DescriptorKind::StorageBuffer;
    write.buffer = device_->fog.target_buffer();
    return device.update_descriptor_set(device_->world_set,
                                        Span<const rhi::DescriptorWrite>(&write, 1));
}

// ================================================================================================
// THE PER-FRAME STREAMS
// ================================================================================================

namespace {

/// One plant's proxy — an eight-sided crown cone over a three-sided trunk prism — written into
/// `kPlantVertices` consecutive slots of each stream. `first` is the slot's index in the dynamic
/// vertex buffer, which the identity index run points at.
///
/// A FUNCTION OF ITS OWN PLANT ONLY, so the proxies are written in parallel: each writes its own
/// block and nothing else, and the streams hold the same bits whichever worker wrote which plant.
void write_plant_proxy(const PlantDraw& plant, const Vec3& base, u32 first, Vertex* vertices,
                       Vec3* colours, u32* indices) noexcept {
    const f32 trunk_fraction = trunk_fraction_of(plant.kind);
    const f32 trunk_height = plant.height * trunk_fraction;
    const f32 trunk_radius = plant.radius * (plant.kind == PlantKind::Tree ? 0.16F : 0.25F);
    const Vec3 apex{base.x + plant.crown_offset.x, base.y + plant.height,
                    base.z + plant.crown_offset.z};
    const Vec3 crown_base{base.x + (plant.crown_offset.x * 0.25F), base.y + trunk_height,
                          base.z + (plant.crown_offset.z * 0.25F)};

    u32 written = 0;

    // Each rim angle is shared by the two faces either side of it, so its cosine and sine are
    // taken once. Side `s` spans angles `s` and `s + 1`, written with the same expression the
    // faces used to evaluate twice each, so the proxy's vertices are unchanged bit for bit.
    f32 crown_cos[kCrownSides + 1];
    f32 crown_sin[kCrownSides + 1];
    for (u32 side = 0; side <= kCrownSides; ++side) {
        const f32 angle = plant.yaw + (6.28318F * static_cast<f32>(side) / kCrownSides);
        crown_cos[side] = std::cos(angle);
        crown_sin[side] = std::sin(angle);
    }
    // The crown: a cone whose apex carries the full wind displacement and whose skirt carries a
    // quarter of it, which is the shear a trunk-and-branch response produces along the plant.
    for (u32 side = 0; side < kCrownSides; ++side) {
        const Vec3 left{crown_base.x + (crown_cos[side] * plant.radius), crown_base.y,
                        crown_base.z + (crown_sin[side] * plant.radius)};
        const Vec3 right{crown_base.x + (crown_cos[side + 1] * plant.radius), crown_base.y,
                         crown_base.z + (crown_sin[side + 1] * plant.radius)};
        const Vec3 normal = face_normal(apex, left, right);
        const Vec3 corners[3] = {apex, left, right};
        for (const Vec3& corner : corners) {
            vertices[written] = Vertex{corner, normal};
            colours[written] = plant.crown_colour;
            ++written;
        }
    }
    // The trunk: a three-sided prism, leaning by a quarter of the crown's displacement.
    f32 trunk_cos[kTrunkSides + 1];
    f32 trunk_sin[kTrunkSides + 1];
    for (u32 side = 0; side <= kTrunkSides; ++side) {
        const f32 angle = plant.yaw + (6.28318F * static_cast<f32>(side) / kTrunkSides);
        trunk_cos[side] = std::cos(angle);
        trunk_sin[side] = std::sin(angle);
    }
    for (u32 side = 0; side < kTrunkSides; ++side) {
        const Vec3 low_a{base.x + (trunk_cos[side] * trunk_radius), base.y,
                         base.z + (trunk_sin[side] * trunk_radius)};
        const Vec3 low_b{base.x + (trunk_cos[side + 1] * trunk_radius), base.y,
                         base.z + (trunk_sin[side + 1] * trunk_radius)};
        const Vec3 high_a{low_a.x + (plant.crown_offset.x * 0.25F), base.y + trunk_height,
                          low_a.z + (plant.crown_offset.z * 0.25F)};
        const Vec3 high_b{low_b.x + (plant.crown_offset.x * 0.25F), base.y + trunk_height,
                          low_b.z + (plant.crown_offset.z * 0.25F)};
        const Vec3 normal = face_normal(low_a, high_a, low_b);
        const Vec3 corners[6] = {low_a, high_a, low_b, low_b, high_a, high_b};
        for (const Vec3& corner : corners) {
            vertices[written] = Vertex{corner, normal};
            colours[written] = plant.trunk_colour;
            ++written;
        }
    }
    for (u32 vertex = 0; vertex < kPlantVertices; ++vertex) {
        indices[vertex] = first + vertex;
    }
}

/// What the parallel proxy write shares, read-only, between its partitions.
struct ProxyWrite {
    Span<const PlantDraw> plants;
    Span<const u32> chosen;
    f32 middle_x = 0.0F;
    f32 middle_z = 0.0F;
    u32 first_vertex = 0;
    Vertex* vertices = nullptr;
    Vec3* colours = nullptr;
    u32* indices = nullptr;
};

void write_proxies(const ProxyWrite& write, u64 begin, u64 end) noexcept {
    for (u64 slot = begin; slot < end; ++slot) {
        const PlantDraw& plant = write.plants[write.chosen[slot]];
        const Vec3 base{plant.position.x - write.middle_x, plant.position.y,
                        plant.position.z - write.middle_z};
        const usize offset = static_cast<usize>(slot) * kPlantVertices;
        write_plant_proxy(plant, base, write.first_vertex + static_cast<u32>(offset),
                          write.vertices + offset, write.colours + offset, write.indices + offset);
    }
}

}  // namespace

void Stage::update_wet_sand(const World& world, u32 water_base, Span<const u32> indices) noexcept {
    const auto middle = world.centre();
    auto& sand = *device_->sand;
    const auto bed = [&](float x, float z) {
        return world.ocean_visual_bed_depth(middle.x + static_cast<f64>(x),
                                            middle.z + static_cast<f64>(z));
    };
    if (sand.begin(world.state().seconds, 1.0F / world.options().take_fps, bed)) {
        const auto point = [&](u32 i) {
            const auto& p = dynamic_vertices_[water_base + i].position;
            return WetSand::point(p.x, p.z, p.y - static_cast<f32>(world.options().sea_level),
                                  dynamic_colours_[water_base + i].z - 1.0F);
        };
        for (usize i = 0; i + 2 < indices.size(); i += 3) {
            sand.triangle(point(indices[i]), point(indices[i + 1]), point(indices[i + 2]));
        }
    }
}

/// Per-vertex colour of the sea: red the breaking indicator over the body's deep colour; with
/// detail on, green the world-space foam history and blue above one tagging the coastal swash.
Vec3 Stage::ocean_vertex_colour(const World& world, Vec3 deep, f32 breaking, f32 coastal_foam,
                                const WorldVec3d& at) const noexcept {
    // The foam is the surface's own breaking indicator, which comes from the Jacobian of the
    // Gerstner map rather than from a threshold on height.
    const f32 white = clamp01(breaking);
    Vec3 colour{deep.x + ((0.85F - deep.x) * white), deep.y + ((0.88F - deep.y) * white),
                deep.z + ((0.92F - deep.z) * white)};
    if (water_shading_ && water_detail_ > 0.0F) {
        // Blue above one tags the optional coastal path; legacy interpolation never reaches it.
        if (world.coastal_swash_enabled()) {
            colour.z = 1.0F + coastal_foam;
        }
        colour.y = world.ocean_foam_at(at);
    }
    return colour;
}

namespace {

/// The sea this frame's waves are built from: the world's, with the authored wind unless the
/// weather drives it.
water::OceanParams frame_sea(const World& world) noexcept {
    const auto& authored = world.options().authored_ocean;
    water::OceanParams sea = world.ocean_params();
    sea.wind_speed_mps = authored && !authored->weather_driven ? authored->params.wind_speed_mps
                                                               : world.state().wind_speed_mps;
    return sea;
}

/// The spectral normal with the surf's slope added and the spectral slope scaled by `keep`.
Vec3 surf_normal(Vec3 n, f32 keep, f32 slope_x, f32 slope_z) noexcept {
    if (keep == 1.0F && slope_x == 0.0F && slope_z == 0.0F) {
        return n;
    }
    const f32 up = std::max(n.y, 0.05F);
    const f32 sx = (keep * n.x / up) - slope_x;
    const f32 sz = (keep * n.z / up) - slope_z;
    return normalized_or(Vec3{sx, 1.0F, sz}, n);
}

}  // namespace

Status Stage::lay_surf(const World& world, const WorldVec3d& middle) noexcept {
    surf_.prepare(frame_sea(world), world.shore_slope(), world.water_time());
    const water::OceanSurface& ocean = world.ocean();
    const Span<const Vec3> positions = ocean.positions();
    if (Status sized = shore_points_.resize(positions.size()); !sized) {
        return sized;
    }
    // Each vertex reads the bed and writes only its own point, so the rows can go to workers.
    auto lay = [this, &world, &ocean, positions, middle](const jobs::TaskContext& /*task*/,
                                                         u64 begin, u64 end) noexcept {
        const auto bed = [&world](f64 x, f64 z) { return world.ocean_visual_bed_depth(x, z); };
        const WorldVec3d& origin = ocean.origin();
        for (u64 index = begin; index < end; ++index) {
            const Vec3 p = positions[index];
            ShoreSurf::Point& shore = shore_points_[index];
            shore = ShoreSurf::Point{};
            shore.height = p.y;
            const f32 cell = ocean.cell_metres_at(p.x, p.z);
            if (!surf_.resolves(cell)) {
                continue;
            }
            const f64 x = origin.x + static_cast<f64>(p.x);
            const f64 z = origin.z + static_cast<f64>(p.z);
            const ShoreBed under = sample_shore_bed(bed, x, z, surf_.reach(), surf_.dry_height());
            shore = surf_.at(under, p.y, static_cast<f32>(x - middle.x),
                             static_cast<f32>(z - middle.z), cell);
        }
    };
    if (jobs_ == nullptr) {
        lay(jobs::TaskContext{}, 0, positions.size());
        return ok();
    }
    return jobs::parallel_for(*jobs_, positions.size(), kSurfVerticesPerJob, lay, "world.surf");
}

Status Stage::push_ocean(const World& world, const WorldVec3d& middle, StageReport& out) noexcept {
    // --- THE OCEAN, as `water::OceanSurface::build()` generated it this frame.
    const water::OceanSurface& ocean = world.ocean();
    const u32 water_base = static_cast<u32>(dynamic_vertices_.size());
    water_first_vertex_ = water_base;
    water_vertices_ = static_cast<u32>(ocean.positions().size());
    water_first_index_ = static_cast<u32>(dynamic_indices_.size());
    const water::WaterOptics optics = ocean_material(world).optics();
    const Span<const Vec3> positions = ocean.positions();
    const Span<const Vec3> normals = ocean.normals();
    const Span<const f32> breaking = ocean.breaking();
    // THE WATER'S COLOUR IS THE BODY'S OWN OPTICS, not a painted blue. `water_column_colour()` is
    // src/water/'s Beer-Lambert absorption plus its in-scatter term over a nominal column, which is
    // what makes deep water darken AND shift hue with nothing authored. The column is the same for
    // every vertex, so it is evaluated once per frame rather than once per vertex.
    const bool crest_foam = water_shading_ && water_detail_ > 0.0F;
    // Red is the current breaker. In opt-in mode green carries the world-space foam history,
    // sampled at the displaced position, not the rest lattice or a screen-space lookup.
    const Vec3 deep = crest_foam
                          ? Vec3{0.02F, 0.05F, 0.07F}
                          : water::water_column_colour(optics, 14.0F, Vec3{0.02F, 0.05F, 0.07F});
    const bool coastal = crest_foam && world.coastal_swash_enabled();
    if (coastal) {
        if (Status laid = lay_surf(world, middle); !laid) {
            return laid;
        }
    }
    const WorldVec3d& origin = ocean.origin();
    for (usize index = 0; index < positions.size(); ++index) {
        const f32 foam = breaking.empty() ? 0.0F : breaking[index];
        const Vec3 p = positions[index];
        const f64 x = origin.x + static_cast<f64>(p.x);
        const f64 z = origin.z + static_cast<f64>(p.z);
        const f32 local_x = static_cast<f32>(origin.x - middle.x) + p.x;
        const f32 local_z = static_cast<f32>(origin.z - middle.z) + p.z;
        ShoreSurf::Point shore;
        shore.height = p.y;
        if (coastal) {
            shore = shore_points_[index];
        }
        Vertex vertex;
        vertex.position = Vec3{local_x + shore.forward_x, static_cast<f32>(origin.y) + shore.height,
                               local_z + shore.forward_z};
        vertex.normal = surf_normal(normals[index], shore.keep, shore.slope_x, shore.slope_z);
        if (Status pushed = dynamic_vertices_.push_back(vertex); !pushed) {
            return pushed;
        }
        const Vec3 colour = ocean_vertex_colour(world, deep, foam, shore.foam,
                                                {x, origin.y + static_cast<f64>(p.y), z});
        if (Status pushed = dynamic_colours_.push_back(colour); !pushed) {
            return pushed;
        }
    }
    const auto water_indices = drawable_ocean_indices(positions.size(), ocean.indices());
    if (coastal && !water_indices.empty()) {
        stitch_swash(dynamic_vertices_.data() + water_base, positions.size());
        if (device_->sand) {
            update_wet_sand(world, water_base, water_indices);
        }
    }
    for (const u32 index : water_indices) {
        if (Status pushed = dynamic_indices_.push_back(water_base + index); !pushed) {
            return pushed;
        }
    }
    water_index_count_ = static_cast<u32>(dynamic_indices_.size()) - water_first_index_;
    out.water_triangles = water_index_count_ / 3;
    return ok();
}

Status Stage::push_triangle(const Vec3 (&corners)[3], Vec3 normal, Vec3 colour) noexcept {
    for (const Vec3 corner : corners) {
        const u32 next = static_cast<u32>(dynamic_vertices_.size());
        if (Status pushed = dynamic_vertices_.push_back(Vertex{corner, normal}); !pushed) {
            return pushed;
        }
        if (Status pushed = dynamic_colours_.push_back(colour); !pushed) {
            return pushed;
        }
        if (Status pushed = dynamic_indices_.push_back(next); !pushed) {
            return pushed;
        }
    }
    return ok();
}

Status Stage::push_coast_spray(const World& world, Vec3 relative_eye, StageReport& out) noexcept {
    const bool coastal = water_shading_ && water_detail_ > 0.0F && world.coastal_swash_enabled();
    if (!coastal || !world.options().coastal_spray) {
        return ok();
    }
    // Share the existing dynamic opaque draw, not the water or reflection surfaces.
    // Free droplets are microgeometry; this is not a volumetric mist treatment.
    const Span<const Vec3> positions = world.ocean().positions();
    u32 emitted = 0;
    const f32 phase = static_cast<f32>(std::fmod(
        world.state().seconds * static_cast<f64>(world.options().seconds_per_day) / 86400.0,
        4096.0));
    for (usize index = 0; index < positions.size() && emitted < kMaxCoastDroplets; ++index) {
        const usize vertex_index = static_cast<usize>(water_first_vertex_) + index;
        const f32 foam = dynamic_colours_[vertex_index].z - 1.0F;
        const Vec3 anchor = dynamic_vertices_[vertex_index].position;
        const Vec3 to_eye = relative_eye - anchor;
        if (dot(to_eye, to_eye) > (150.0F * 150.0F) || positions[index].y < 0.025F) {
            continue;
        }
        const CoastDroplet spray = coast_droplet(foam, phase, static_cast<u32>(index));
        if (spray.radius <= 0.0F) {
            continue;
        }
        const Vec3 lateral = normalized_or(Vec3{to_eye.z, 0.0F, -to_eye.x}, Vec3{1.0F, 0.0F, 0.0F});
        // A droplet is far smaller than a pixel's worth of geometry can show; cap its angular size
        // so one near the camera is a fleck, not a dark facet. Lit from above like the foam it
        // left: a normal facing the eye put every droplet into its own shadow against the sun.
        const f32 radius =
            std::min(spray.radius, kMaxDropletRadians * std::sqrt(dot(to_eye, to_eye)));
        const Vec3 centre = anchor + Vec3{0.0F, spray.height, 0.0F} + (lateral * spray.drift);
        const Vec3 corners[] = {
            centre - (lateral * radius),
            centre + (lateral * radius),
            centre + Vec3{0.0F, radius * 1.8F, 0.0F},
        };
        if (Status pushed =
                push_triangle(corners, Vec3{0.0F, 1.0F, 0.0F}, Vec3{0.90F, 0.93F, 0.95F});
            !pushed) {
            return pushed;
        }
        ++emitted;
    }
    out.shore_spray_droplets = emitted;
    return ok();
}

Status Stage::push_box(Vec3 c, Vec3 h, Vec3 colour) noexcept {
    const Vec3 v[] = {{c.x - h.x, c.y - h.y, c.z - h.z}, {c.x + h.x, c.y - h.y, c.z - h.z},
                      {c.x - h.x, c.y + h.y, c.z - h.z}, {c.x + h.x, c.y + h.y, c.z - h.z},
                      {c.x - h.x, c.y - h.y, c.z + h.z}, {c.x + h.x, c.y - h.y, c.z + h.z},
                      {c.x - h.x, c.y + h.y, c.z + h.z}, {c.x + h.x, c.y + h.y, c.z + h.z}};
    constexpr u32 faces[][6] = {{0, 2, 1, 1, 2, 3}, {4, 5, 6, 5, 7, 6}, {0, 4, 2, 4, 6, 2},
                                {1, 3, 5, 5, 3, 7}, {0, 1, 4, 1, 5, 4}, {2, 6, 3, 3, 6, 7}};
    constexpr Vec3 face_normals[] = {{0, 0, -1}, {0, 0, 1},  {-1, 0, 0},
                                     {1, 0, 0},  {0, -1, 0}, {0, 1, 0}};
    for (u32 face = 0; face < 6; ++face) {
        const u32* corner = faces[face];
        const Vec3 first[3] = {v[corner[0]], v[corner[1]], v[corner[2]]};
        const Vec3 second[3] = {v[corner[3]], v[corner[4]], v[corner[5]]};
        if (Status stored = push_triangle(first, face_normals[face], colour); !stored) {
            return stored;
        }
        if (Status stored = push_triangle(second, face_normals[face], colour); !stored) {
            return stored;
        }
    }
    return ok();
}

Status Stage::push_contact_actors(const World& world, const WorldVec3d& middle) noexcept {
    const auto& actors = world.contact_actors();
    if (!actors.ready) {
        return ok();
    }
    const auto relative = [&middle](const WorldVec3d& at) {
        return Vec3{static_cast<f32>(at.x - middle.x), static_cast<f32>(at.y),
                    static_cast<f32>(at.z - middle.z)};
    };
    const Vec3 craft = relative(actors.craft);
    const Vec3 foot = relative(actors.walker);
    struct Box {
        Vec3 centre;
        Vec3 half;
        Vec3 colour;
    };
    const Box boxes[] = {
        {craft + Vec3{0, 0.32F, 0}, {1.7F, 0.34F, 0.92F}, {0.72F, 0.20F, 0.04F}},
        {craft + Vec3{-0.3F, 0.86F, 0}, {0.65F, 0.35F, 0.57F}, {0.95F, 0.78F, 0.35F}},
        {foot + Vec3{0, 1.17F, 0}, {0.22F, 0.39F, 0.31F}, {0.12F, 0.53F, 0.73F}},
        {foot + Vec3{0, 1.74F, 0}, {0.16F, 0.18F, 0.16F}, {0.77F, 0.50F, 0.29F}},
        {foot + Vec3{0, 0.45F, -0.15F}, {0.12F, 0.45F, 0.11F}, {0.18F, 0.21F, 0.24F}},
        {foot + Vec3{0, 0.45F, 0.15F}, {0.12F, 0.45F, 0.11F}, {0.18F, 0.21F, 0.24F}},
    };
    for (const Box& box : boxes) {
        if (Status drawn = push_box(box.centre, box.half, box.colour); !drawn) {
            return drawn;
        }
    }
    // A fixed six-dot ballistic burst. No allocation or particle state grows with time.
    const f32 age = actors.splash_age;
    if (age >= 0.42F) {
        return ok();
    }
    for (u32 i = 0; i < 6; ++i) {
        const f32 angle = static_cast<f32>(i) * (6.2831853F / 6.0F);
        const Vec3 offset{std::cos(angle) * 3.2F * age, age * (2.8F - (5.0F * age)),
                          std::sin(angle) * 3.2F * age};
        const f32 radius = 0.085F * (1.0F - (age / 0.42F));
        if (Status drawn = push_box(relative(actors.splash) + offset, {radius, radius, radius},
                                    {0.78F, 0.91F, 0.98F});
            !drawn) {
            return drawn;
        }
    }
    return ok();
}

Status Stage::build_dynamic(const World& world, const WorldVec3d& eye, StageReport& out) noexcept {
    dynamic_vertices_.clear();
    dynamic_colours_.clear();
    dynamic_indices_.clear();
    const WorldVec3d middle = world.centre();
    const Vec3 relative_eye{static_cast<f32>(eye.x - middle.x), static_cast<f32>(eye.y),
                            static_cast<f32>(eye.z - middle.z)};
    const f32 exposure = world.lighting().exposure;

    // The reference uses the capture camera rather than the lighting integral's focus.
    const bool reference_clouds = world.options().reference_clouds;
    const auto reference_sky = reference_clouds ? world.reference_sky_inputs(eye)
                                                : cy::rendering::sky::SkyCompositionInputs{};
    const f32 sky_scale = sky_radiance_scale(exposure);
    const f32 diffuse = diffuse_cloud_sky(world.options());
    sky_first_index_ = 0;
    for (const SkyVertex& sky : world.sky_dome()) {
        Vertex vertex;
        vertex.position = Vec3{relative_eye.x + (sky.direction.x * kSkyRadius),
                               relative_eye.y + (sky.direction.y * kSkyRadius),
                               relative_eye.z + (sky.direction.z * kSkyRadius)};
        vertex.normal = sky.direction;
        if (Status pushed = dynamic_vertices_.push_back(vertex); !pushed) {
            return pushed;
        }
        // The exposure divide happens HERE and not in the shader, because the shader's emissive
        // path has to receive a number it can tone map and the radiance `compose_sky()` answers is
        // in nits. With aerial perspective on, this is the atmosphere's clear sky in this
        // direction, which the cloud pass composes its clouds over instead of the stand-in
        // gradient; off, the cloud pass overwrites it with the gradient as it always has.
        Vec3 radiance = sky.radiance;
        if (reference_clouds) {
            radiance = cy::rendering::sky::compose_sky(reference_sky, sky.direction).radiance;
        } else if (world.aerial_perspective()) {
            radiance = device_->sky_view.sample(sky.direction);
        }
        if (Status pushed =
                dynamic_colours_.push_back(diffuse_cloud_radiance(radiance, diffuse) * sky_scale);
            !pushed) {
            return pushed;
        }
    }
    if (filter_horizon_ && world.options().gpu_clouds && world.aerial_perspective() &&
        !reference_clouds) {
        const auto dome = world.sky_dome();
        cy::rendering::sky::filter_sky_horizon(
            dynamic_colours_.span(), world.options().sky_segments,
            [dome](usize i) { return dome[i].direction.y; }, world.atmosphere().planet_radius,
            static_cast<f32>(eye.y));
    }
    for (const u32 index : world.sky_indices()) {
        if (Status pushed = dynamic_indices_.push_back(index); !pushed) {
            return pushed;
        }
    }
    sky_index_count_ = static_cast<u32>(dynamic_indices_.size());
    out.sky_triangles = sky_index_count_ / 3;

    // --- THE STARS, as the point lights they are. Drawn on the dome's own radius so the depth
    // test puts them behind everything, and emissive with the sky.
    star_first_index_ = static_cast<u32>(dynamic_indices_.size());
    out.stars_drawn = 0;
    for (const StarDraw& star : world.stars()) {
        if (star.radiance.x + star.radiance.y + star.radiance.z <= 0.004F) {
            continue;
        }
        // A screen-facing triangle at the star's own direction. Two axes perpendicular to the
        // direction, sized by the angular half-size the magnitude relation gave it.
        const Vec3 up =
            std::abs(star.direction.y) > 0.9F ? Vec3{1.0F, 0.0F, 0.0F} : Vec3{0.0F, 1.0F, 0.0F};
        const Vec3 right = normalised(Vec3{(up.y * star.direction.z) - (up.z * star.direction.y),
                                           (up.z * star.direction.x) - (up.x * star.direction.z),
                                           (up.x * star.direction.y) - (up.y * star.direction.x)});
        const Vec3 over =
            normalised(Vec3{(star.direction.y * right.z) - (star.direction.z * right.y),
                            (star.direction.z * right.x) - (star.direction.x * right.z),
                            (star.direction.x * right.y) - (star.direction.y * right.x)});
        const f32 radius = star.angular_size * kSkyRadius * 0.995F;
        const Vec3 centre{relative_eye.x + (star.direction.x * kSkyRadius * 0.99F),
                          relative_eye.y + (star.direction.y * kSkyRadius * 0.99F),
                          relative_eye.z + (star.direction.z * kSkyRadius * 0.99F)};
        const u32 first = static_cast<u32>(dynamic_vertices_.size());
        for (u32 corner = 0; corner < 3; ++corner) {
            const f32 angle = 2.0944F * static_cast<f32>(corner);
            const f32 cosine = std::cos(angle) * radius * 2.0F;
            const f32 sine = std::sin(angle) * radius * 2.0F;
            Vertex vertex;
            vertex.position = Vec3{centre.x + (right.x * cosine) + (over.x * sine),
                                   centre.y + (right.y * cosine) + (over.y * sine),
                                   centre.z + (right.z * cosine) + (over.z * sine)};
            vertex.normal = star.direction;
            if (Status pushed = dynamic_vertices_.push_back(vertex); !pushed) {
                return pushed;
            }
            if (Status pushed = dynamic_colours_.push_back(star.radiance); !pushed) {
                return pushed;
            }
            if (Status pushed = dynamic_indices_.push_back(first + corner); !pushed) {
                return pushed;
            }
        }
        ++out.stars_drawn;
    }
    star_index_count_ = static_cast<u32>(dynamic_indices_.size()) - star_first_index_;

    if (Status pushed = push_ocean(world, middle, out); !pushed) {
        return pushed;
    }

    // --- THE FOLIAGE, one proxy per plant near the camera. Chosen in order first — the nearest
    // `kMaxDrawnPlants` inside the draw distance, exactly as a single loop chose them — and then
    // written, each proxy into its own fixed block, across the world's workers when it has them.
    //
    // THE PROXIES ARE WRITTEN STRAIGHT INTO THE MAPPED DYNAMIC BUFFERS, after the sky, stars and
    // sea that `upload_dynamic()` copies in front of them. They are about eleven megabytes a frame
    // and nothing on the processor reads them back, so staging them in an array first cost a
    // zero-fill, a write and a copy of all eleven for nothing. The previous frame is idle before
    // `shoot()` builds this one, so no draw is still reading what is overwritten here.
    foliage_first_index_ = static_cast<u32>(dynamic_indices_.size());
    if (Status pushed = push_coast_spray(world, relative_eye, out); !pushed) {
        return pushed;
    }
    if (Status pushed = push_contact_actors(world, middle); !pushed) {
        return pushed;
    }
    const u32 extra_indices = static_cast<u32>(dynamic_indices_.size()) - foliage_first_index_;
    drawn_plants_.clear();
    const Span<const PlantDraw> plants = world.plants();
    for (u32 index = 0; index < plants.size() && drawn_plants_.size() < kMaxDrawnPlants; ++index) {
        const PlantDraw& plant = plants[index];
        const f32 dx = (plant.position.x - static_cast<f32>(middle.x)) - relative_eye.x;
        const f32 dz = (plant.position.z - static_cast<f32>(middle.z)) - relative_eye.z;
        if ((dx * dx) + (dz * dz) > kPlantDrawMetres * kPlantDrawMetres) {
            continue;
        }
        if (Status pushed = drawn_plants_.push_back(index); !pushed) {
            return pushed;
        }
    }
    out.plants_drawn = static_cast<u32>(drawn_plants_.size());
    const usize first_vertex = dynamic_vertices_.size();
    const usize first_index = dynamic_indices_.size();
    const usize proxy_slots = drawn_plants_.size() * kPlantVertices;
    if (first_vertex + proxy_slots > dynamic_capacity_ ||
        first_index + proxy_slots > dynamic_index_capacity_) {
        return fail(ErrorCode::OutOfRange, "the frame's proxies exceed the dynamic buffers");
    }
    rhi::Device& device = *device_->handle.value();
    auto* vertices = static_cast<Vertex*>(device.buffer_mapped_pointer(device_->dynamic_vertices));
    auto* colours = static_cast<Vec3*>(device.buffer_mapped_pointer(device_->dynamic_colours));
    auto* indices = static_cast<u32*>(device.buffer_mapped_pointer(device_->dynamic_indices));
    if (vertices == nullptr || colours == nullptr || indices == nullptr) {
        return fail(ErrorCode::Internal, "a dynamic buffer is not mapped");
    }
    ProxyWrite write;
    write.plants = plants;
    write.chosen = drawn_plants_.span();
    write.middle_x = static_cast<f32>(middle.x);
    write.middle_z = static_cast<f32>(middle.z);
    write.first_vertex = static_cast<u32>(first_vertex);
    write.vertices = vertices + first_vertex;
    write.colours = colours + first_vertex;
    write.indices = indices + first_index;
    if (jobs_ == nullptr) {
        write_proxies(write, 0, drawn_plants_.size());
    } else {
        auto body = [&write](const jobs::TaskContext& /*task*/, u64 begin, u64 end) noexcept {
            write_proxies(write, begin, end);
        };
        if (Status ran = jobs::parallel_for(*jobs_, drawn_plants_.size(), kProxiesPerJob, body,
                                            "world.proxies");
            !ran) {
            return ran;
        }
    }
    foliage_index_count_ = extra_indices + static_cast<u32>(proxy_slots);
    out.foliage_triangles = static_cast<u32>(proxy_slots) / 3;

    return ok();
}

Status Stage::upload_dynamic(const World& world, f32& field_origin_x,
                             f32& field_origin_z) noexcept {
    rhi::Device& device = *device_->handle.value();
    f64 origin_x = 0.0;
    f64 origin_z = 0.0;
    for (u32 index = 0; index < 4; ++index) {
        auto image = world.terrain_field_image(index);
        if (!image) {
            return make_unexpected(image.error());
        }
        const u64 bytes = image->words.size() * sizeof(u32);
        if (bytes > field_image_bytes_[index]) {
            // Gameplay fields can publish another tile after the stage is created. Every previous
            // frame is idle before this function is entered, so grow the upload buffer here and
            // move the persistent descriptor to it before the new frame is recorded.
            rhi::BufferDescription description;
            description.name = "world terrain field image";
            description.size = bytes;
            description.usage = rhi::BufferUsage::Storage;
            description.memory = rhi::MemoryUse::Upload;
            auto grown = device.create_buffer(description);
            if (!grown) {
                return make_unexpected(grown.error());
            }
            if (Status uploaded = upload_bytes(device, *grown, image->words.data(), bytes);
                !uploaded) {
                device.destroy_buffer(*grown);
                return uploaded;
            }
            rhi::DescriptorWrite write;
            write.binding = 6U + index;
            write.kind = rhi::DescriptorKind::StorageBuffer;
            write.buffer = *grown;
            if (Status updated = device.update_descriptor_set(
                    device_->visual_set, Span<const rhi::DescriptorWrite>(&write, 1));
                !updated) {
                device.destroy_buffer(*grown);
                return updated;
            }
            device.destroy_buffer(device_->terrain_fields[index]);
            device_->terrain_fields[index] = *grown;
            field_image_bytes_[index] = bytes;
        } else if (Status uploaded = upload_bytes(device, device_->terrain_fields[index],
                                                  image->words.data(), bytes);
                   !uploaded) {
            return uploaded;
        }
        if (index == 0) {
            origin_x = image->origin_x;
            origin_z = image->origin_z;
        } else if (image->origin_x != origin_x || image->origin_z != origin_z) {
            return fail(ErrorCode::InvalidArgument,
                        "terrain field images do not share one local origin");
        }
    }
    field_origin_x = static_cast<f32>(world.centre().x - origin_x);
    field_origin_z = static_cast<f32>(world.centre().z - origin_z);
    if (Status uploaded = upload_bytes(device, device_->dynamic_vertices, dynamic_vertices_.data(),
                                       dynamic_vertices_.size() * sizeof(Vertex), jobs_);
        !uploaded) {
        return uploaded;
    }
    if (Status uploaded = upload_bytes(device, device_->dynamic_colours, dynamic_colours_.data(),
                                       dynamic_colours_.size() * sizeof(Vec3), jobs_);
        !uploaded) {
        return uploaded;
    }
    return upload_bytes(device, device_->dynamic_indices, dynamic_indices_.data(),
                        dynamic_indices_.size() * sizeof(u32), jobs_);
}

// ================================================================================================
// WATER SHADING — `water`'s "Water surface shading" and "Caustics"
// ================================================================================================
//
// Two pictures the water shader reads, each drawn with world.slang's own pipeline from a copy of
// the frame's runs, and the parameters it is given. See water_surface.h for what each picture is
// and shaders/water.slang for what is done with them.

struct Stage::WaterFrame {
    DrawState refraction;
    DrawState reflection;
    WaterTargets targets;
    /// The opaque pass's reads: the three water pictures, and the fog table when there is one.
    cy::rendering::FrameResourceRead reads[5];
};

Status Stage::declare_water(const World& world, const WorldVec3d& eye,
                            cy::rendering::RenderGraph& graph, const Mat4& world_to_clip,
                            Span<const ResourceId> vertex_inputs, ResourceId cloud_volume,
                            WaterFrame& out) noexcept {
    rhi::Device& device = *device_->handle.value();
    WaterView view;
    view.world_to_clip = world_to_clip;
    view.width = render_width_;
    view.height = render_height_;
    view.level = static_cast<f32>(world.options().sea_level);
    view.seconds = static_cast<f32>(world.state().seconds);
    view.centre = world.centre();
    view.water_time = world.water_time();
    if (water_sky_probe_ && world.aerial_perspective()) {
        const auto& sky = world.lighting().reflection_sky;
        const f32 scale = sky_radiance_scale(world.lighting().exposure) * sky.intensity;
        view.sky_horizon = sky.horizon * scale;
        view.sky_zenith = sky.zenith * scale;
        // The sky fit's ground term is a lighting proxy, not a real reflected hillside. Keep a
        // dim lower hemisphere instead of letting a downward normal sample a fictitious cliff.
        view.sky_ground = sky.horizon * (scale * 0.19F);
        view.has_sky_probe = true;
    }
    view.underwater = underwater_;
    view.camera_height = eye.y;
    view.camera_surface_height =
        underwater_ ? surface_near_eye(world, eye) : static_cast<f64>(view.level);
    const water::OceanParams sea = frame_sea(world);
    const water::OceanSurface& ocean = world.ocean();
    view.detail_stride = water_detail_stride_;
    view.mesh_near_cell_metres = ocean.params().near_cell_metres;
    view.mesh_ring_quads = ocean.params().ring_quads;
    view.mesh_extent_metres =
        ocean.params().visual_horizon_metres > 0.0F ? ocean.grid_extent_metres() : 0.0F;
    const water::OceanMaterial material = ocean_material(world);
    auto params =
        ocean_parameters(material, view, world.ocean_model(), sea, water_detail_, shallow_water_);
    if (!params) {
        return make_unexpected(params.error());
    }
    if (Status uploaded = device_->water.upload(device, *params); !uploaded) {
        return uploaded;
    }
    out.targets = device_->water.import(graph);

    // THE REFRACTION: the terrain alone, from the frame's own camera.
    out.refraction.runs[0] = out.refraction.runs[1];
    // Only shade the exposed beach. Keep the transmitted bed colour unchanged.
    out.refraction.runs[0].push.light[3] = 0.0F;
    out.refraction.run_count = 1;
    out.refraction.color = out.targets.refraction;
    out.refraction.depth = out.targets.refraction_depth;

    // THE REFLECTION: every run but the water's, mirrored in the water's mean level.
    Vec4 rows[4];
    mirrored_rows(world_to_clip, view.level, rows);
    // Sky and terrain stay where they are; the stars and the plants move down over the water.
    out.reflection.runs[2] = out.reflection.runs[3];
    out.reflection.runs[3] = out.reflection.runs[4];
    out.reflection.run_count = 4;
    const bool looking_out = underwater_ && view.camera_surface_height > eye.y;
    if (looking_out) {
        out.reflection.pipeline = device_->dive_pipeline;
    }
    const cy::Frustum frustum = cy::Frustum::from_view_projection(world_to_clip);
    if (Status culled =
            cull_terrain(frustum, looking_out ? nullptr : &view.level, terrain_mirrored_);
        !culled) {
        return culled;
    }
    out.reflection.runs[1].parts = terrain_mirrored_.span();
    for (u32 index = 0; index < out.reflection.run_count; ++index) {
        WorldPush& push = out.reflection.runs[index].push;
        if (looking_out) {
            // The second scene copy supplies above-water sky/objects to the submerged surface.
            // It uses the original projection and masks submerged fragments instead of mirroring.
            push.ambient[3] = -1.0F;
        } else {
            write_row(push.row0, rows[0]);
            write_row(push.row1, rows[1]);
            write_row(push.row2, rows[2]);
            write_row(push.row3, rows[3]);
        }
    }
    out.reflection.color = out.targets.reflection;
    out.reflection.depth = out.targets.reflection_depth;

    const struct {
        const char* name;
        DrawState* state;
    } passes[2] = {{"world water refraction", &out.refraction},
                   {"world water reflection", &out.reflection}};
    for (const auto& pass : passes) {
        auto builder = graph.add_pass(pass.name, QueueKind::Graphics);
        for (const ResourceId input : vertex_inputs) {
            builder.read(input, Access::VertexAttributeRead);
        }
        if (cloud_volume != kInvalidResource && pass.state == &out.reflection) {
            builder.read(cloud_volume, Access::FragmentStorageRead);
        }
        // Both pictures are drawn with the lit path, which reads the fog table at binding 2.
        if (fog_table_ != kInvalidResource) {
            builder.read(fog_table_, Access::FragmentStorageRead);
        }
        builder.write(pass.state->color, Access::ColorAttachmentWrite)
            .write(pass.state->depth, Access::DepthStencilAttachmentWrite)
            .record(&record_draw, pass.state);
    }
    out.reads[0] = {out.targets.refraction, Access::FragmentSampledRead};
    out.reads[1] = {out.targets.refraction_depth, Access::FragmentSampledRead};
    out.reads[2] = {out.targets.reflection, Access::FragmentSampledRead};
    return graph.status();
}

Status Stage::ensure_dive_pipeline() noexcept {
    if (!underwater_ || !device_->dive_pipeline.is_null()) {
        return ok();
    }
    return create_world_pipeline(true);
}

void Stage::report_dive(const World& world, const WorldVec3d& eye,
                        StageReport& out) const noexcept {
    if (!underwater_) {
        return;
    }
    const auto dive = water::underwater_state(ocean_material(world).optics(),
                                              surface_near_eye(world, eye), eye.y, 0.32F);
    out.dive_depth = dive.depth_metres;
    out.dive_fraction = dive.submerged_fraction;
}

namespace {

/// Draw the camera's runs with the dive pipeline once the eye is under the surface.
void apply_underwater(DrawState& state, rhi::GraphicsPipelineHandle dive_pipeline) noexcept {
    state.pipeline = dive_pipeline;
    // Apply the eye-to-fragment medium only to camera-visible geometry, not the water lookup
    // passes or the water surface (which integrates its own underwater paths).
    for (u32 index = 0; index < state.run_count; ++index) {
        if (!state.runs[index].water) {
            state.runs[index].push.ambient[3] = 1.0F;
        }
    }
}

}  // namespace

u32 Stage::legacy_foam_vertices() const noexcept {
    // The opt-in path preserves the spectral breaker's per-vertex mask instead of replacing it
    // with the legacy periodic proxy. The legacy foam state retains its old update and layout.
    return water_shading_ && water_detail_ > 0.0F ? 0U : water_vertices_;
}

bool Stage::wet_sand_drawn() const noexcept {
    return device_->sand != nullptr && water_detail_ > 0.0F;
}

Status Stage::shoot(const World& world, const WorldVec3d& eye, const WorldVec3d& target,
                    const char* png_path, StageReport& out) noexcept {
    if (!available_) {
        return fail(ErrorCode::Unavailable, "no graphics device answered");
    }
    rhi::Device& device = *device_->handle.value();

    if (Status made = ensure_dive_pipeline(); !made) {
        return made;
    }

    f64 mark = now_millis();
    if (Status integrated = update_aerial_perspective(world, eye, target, out); !integrated) {
        return integrated;
    }
    if (Status built = build_dynamic(world, eye, out); !built) {
        return built;
    }
    f32 field_origin_x = 0.0F;
    f32 field_origin_z = 0.0F;
    if (Status uploaded = upload_dynamic(world, field_origin_x, field_origin_z); !uploaded) {
        return uploaded;
    }
    if (Status uploaded = upload_cloud_shadow(world, eye); !uploaded) {
        return uploaded;
    }
    if (world.options().gpu_clouds) {
        const f64 start_cloud = now_millis();
        if (Status uploaded = upload_cloud_volume(world, eye); !uploaded) {
            return uploaded;
        }
        out.cloud_prepare_ms = now_millis() - start_cloud;
        out.cloud_density_workgroups = device_->cloud_density.prepared_workgroups();
    }
    out.build_ms = now_millis() - mark;

    mark = now_millis();
    const Expected<u32, Error> began = device.begin_frame();
    if (!began) {
        return make_unexpected(began.error());
    }
    const u32 slot = *began;

    cy::rendering::RenderGraph graph(*allocator_);

    const auto import_buffer = [&graph, &device](const char* name, rhi::BufferHandle handle,
                                                 rhi::BufferUsage usage) noexcept {
        cy::rendering::BufferRequest request;
        request.name = name;
        const rhi::BufferDescription* description = device.buffer_description(handle);
        request.size = description != nullptr ? description->size : 0;
        request.extra_usage = usage;
        return graph.import_buffer(request, handle);
    };
    ResourceId cloud_volume = kInvalidResource;
    if (world.options().gpu_clouds) {
        const cy::rendering::sky::CloudDensityTiming timing{
            device_->timer, kMarkDensityBegin, kMarkDensityEnd, kMarkCount, kMarkFrameBegin};
        cloud_volume =
            device_->cloud_density.declare(graph, device_->density_oracle_pending, timing);
        device_->density_oracle_pending = false;
        if (cloud_volume == kInvalidResource) {
            (void)device.end_frame();
            return fail(ErrorCode::InvalidArgument, "cloud density graph declaration failed");
        }
    }
    const ResourceId terrain_vertices =
        import_buffer("world terrain visual input", device_->static_vertices,
                      rhi::BufferUsage::Storage | rhi::BufferUsage::Vertex);
    const ResourceId terrain_colours =
        import_buffer("world terrain visual output", device_->static_colours,
                      rhi::BufferUsage::Storage | rhi::BufferUsage::Vertex);
    const ResourceId dynamic_vertices =
        import_buffer("world dynamic visual input", device_->dynamic_vertices,
                      rhi::BufferUsage::Storage | rhi::BufferUsage::Vertex);
    const ResourceId dynamic_colours =
        import_buffer("world dynamic visual output", device_->dynamic_colours,
                      rhi::BufferUsage::Storage | rhi::BufferUsage::Vertex);
    const ResourceId foam_previous =
        import_buffer("world foam previous", device_->foam_previous, rhi::BufferUsage::Storage);
    const ResourceId foam_next =
        import_buffer("world foam next", device_->foam_next, rhi::BufferUsage::Storage);
    ResourceId terrain_fields[4];
    for (u32 index = 0; index < 4; ++index) {
        terrain_fields[index] = import_buffer("world terrain field", device_->terrain_fields[index],
                                              rhi::BufferUsage::Storage);
    }

    VisualPush visual;
    visual.terrain_count = terrain_vertices_;
    visual.sky_count = sky_vertices_;
    visual.water_start = water_first_vertex_;
    visual.water_count = legacy_foam_vertices();
    visual.frame_index = visual_frame_index_++;
    visual.time_seconds = static_cast<f32>(world.state().seconds);
    visual.delta_seconds = 1.0F / 60.0F;
    visual.wetness = world.state().wetness;
    visual.snow_depth = world.state().snow_depth_metres;
    visual.cloud_coverage = world.state().cloud_coverage;
    visual.cloud_seed = static_cast<u32>(world.options().seed ^ (world.options().seed >> 32U));
    visual.sun_height =
        std::sin(world.state().sun_elevation_degrees * (std::numbers::pi_v<f32> / 180.0F));
    visual.exposure = world.lighting().exposure;
    visual.atmosphere_sky = world.aerial_perspective() ? 1.0F : 0.0F;
    visual.field_origin[0] = field_origin_x;
    visual.field_origin[1] = field_origin_z;
    visual.field_origin[2] = static_cast<f32>(eye.x);
    visual.field_origin[3] = static_cast<f32>(eye.z);
    device_->last_visual = visual;

    VisualPassState terrain_visual{
        device_->visual_pipelines[0],
        device_->visual_layout,
        device_->visual_set,
        visual,
        (terrain_vertices_ + 63U) / 64U,
        &out.terrain_dispatches,
        world.options().gpu_clouds ? rhi::QueryPoolHandle{} : device_->timer};
    VisualPassState cloud_visual{
        device_->visual_pipelines[1], device_->visual_layout, device_->visual_set,   visual,
        (sky_vertices_ + 63U) / 64U,  &out.cloud_dispatches,  rhi::QueryPoolHandle{}};
    const u32 foam_work = water_vertices_ > (128U * 128U) ? water_vertices_ : (128U * 128U);
    VisualPassState foam_visual{
        device_->visual_pipelines[2], device_->visual_layout, device_->visual_set,   visual,
        (foam_work + 63U) / 64U,      &out.foam_dispatches,   rhi::QueryPoolHandle{}};
    graph.add_pass("world terrain substrate", QueueKind::Graphics)
        .read(terrain_vertices, Access::ComputeStorageRead)
        .read(terrain_fields[0], Access::ComputeStorageRead)
        .read(terrain_fields[1], Access::ComputeStorageRead)
        .read(terrain_fields[2], Access::ComputeStorageRead)
        .read(terrain_fields[3], Access::ComputeStorageRead)
        .write(terrain_colours, Access::ComputeStorageWrite)
        .record(&record_visual, &terrain_visual);
    if (!world.options().reference_clouds && !world.options().gpu_clouds) {
        graph.add_pass("world visual clouds", QueueKind::Graphics)
            .read(dynamic_vertices, Access::ComputeStorageRead)
            .write(dynamic_colours, Access::ComputeStorageWrite)
            .record(&record_visual, &cloud_visual);
    }
    graph.add_pass("world visual foam", QueueKind::Graphics)
        .read(dynamic_vertices, Access::ComputeStorageRead)
        .read(foam_previous, Access::ComputeStorageRead)
        .write(foam_next, Access::ComputeStorageWrite)
        .write(dynamic_colours, Access::ComputeStorageWrite)
        .record(&record_visual, &foam_visual);

    const WorldVec3d middle = world.centre();
    const Vec3 relative_eye{static_cast<f32>(eye.x - middle.x), static_cast<f32>(eye.y),
                            static_cast<f32>(eye.z - middle.z)};
    const Vec3 relative_target{static_cast<f32>(target.x - middle.x), static_cast<f32>(target.y),
                               static_cast<f32>(target.z - middle.z)};
    const f32 aspect = static_cast<f32>(width_) / static_cast<f32>(height_);
    const Mat4 projection = perspective_reversed_z(kFieldOfView, aspect, kNearPlane, kFarPlane);
    const Mat4 camera = look_at(relative_eye, relative_target);
    const Mat4 world_to_clip = projection * camera;

    const Lighting& lighting = world.lighting();

    // --- The view the assembly is handed -------------------------------------------------------
    //
    // ONE DIRECTIONAL LIGHT, AND IT IS THE WORLD'S OWN SUN rather than a light invented for the
    // frame. `lighting.sun_travel` points FROM the surface TO the sun, which is what both the
    // assembly's sky table and this file's shader mean by it, so the frame's shadow request, its
    // ambient term and the picture's own shading cannot disagree about where the sun is.
    device_->sun.kind = cy::render::LightKind::Directional;
    device_->sun.transform = cy::Transform::identity();
    device_->sun.transform.rotation =
        cy::Quat::from_to(Vec3{0.0F, 0.0F, -1.0F}, -normalised(lighting.sun_travel));
    device_->sun.intensity = 100'000.0F;
    device_->sun.color[0] = lighting.sun_colour.x;
    device_->sun.color[1] = lighting.sun_colour.y;
    device_->sun.color[2] = lighting.sun_colour.z;
    device_->sun.casts_shadow = true;
    device_->sun.stable_id = 1;

    AssemblyView view;
    view.fov_y_radians = kFieldOfView;
    view.projection = projection;
    view.view = camera;
    view.cull.frustum = cy::Frustum::from_view_projection(world_to_clip);
    view.cull.camera_position = relative_eye;
    view.cull.camera_forward = normalised(relative_target - relative_eye);
    view.cull.fov_y_radians = kFieldOfView;
    view.lights = Span<const cy::render::LightDescription>(&device_->sun, 1);
    view.sun_direction = normalised(lighting.sun_travel);
    if (ground_marker_) {
        // THE MARKER IS WHERE THE CAMERA LOOKS: the world's middle, on the ground, in the frame's
        // world-relative space (x and z from the middle, y absolute). Its size is authored — an
        // RTS move order's ring, 50 m across so it reads at this orbit's kilometre — and its box is
        // 40 m deep so it reaches the ground over the relief under it; the angle fade leaves the
        // steep faces inside it bare. The distance fade is set past the orbit's farthest point:
        // a free parameter, and it exists so a marker far from the camera costs nothing.
        cy::rendering::DecalInstance& marker = device_->marker;
        marker = cy::rendering::DecalInstance{};
        marker.id = 1;
        marker.center = Vec3{0.0F, world.ground_height(middle.x, middle.z), 0.0F};
        marker.axis_x = Vec3{1.0F, 0.0F, 0.0F};
        marker.axis_y = Vec3{0.0F, 0.0F, -1.0F};
        marker.axis_z = Vec3{0.0F, 1.0F, 0.0F};
        marker.half_extent = Vec3{25.0F, 25.0F, 20.0F};
        marker.fade_start = 3000.0F;
        marker.fade_end = 4000.0F;
        marker.weights.albedo = 1.0F;
        marker.weights.normal = 0.0F;
        marker.weights.roughness = 0.0F;
        view.decals = Span<const cy::rendering::DecalInstance>(&device_->marker, 1);
    }

    // IMPORTED WITH `Undefined`, and that is the truth rather than a shortcut: the resolve clears
    // the image, so last frame's contents are discarded and the graph derives the transition from
    // there.
    cy::rendering::TextureRequest output_request;
    output_request.name = "world output";
    output_request.format = kOutputFormat;
    output_request.width = width_;
    output_request.height = height_;
    output_request.extra_usage = rhi::TextureUsage::TransferSource;
    view.output = graph.import_texture(output_request, device_->output, rhi::ImageUse::Undefined);

    // --- What this program records into the frame ----------------------------------------------

    WorldPush push;
    for (usize row = 0; row < 4; ++row) {
        const Vec4 values = world_to_clip.row(row);
        switch (row) {
            case 0:
                write_row(push.row0, values);
                break;
            case 1:
                write_row(push.row1, values);
                break;
            case 2:
                write_row(push.row2, values);
                break;
            default:
                write_row(push.row3, values);
                break;
        }
    }
    write_vec3(push.light, lighting.sun_travel, 0.0F);
    write_vec3(push.eye, relative_eye, 0.0F);
    // UNDER CLOUD SHADOWS THE SUN IS PLACED BEFORE THE CLOUDS, because the field attenuates it per
    // fragment; `sun_colour` already carries the cloud over the viewer and would shade every
    // surface under that cloud twice. Off, the picture is exactly the one before cloud shadows.
    write_vec3(push.sun, world.cloud_shadows() ? lighting.clear_sun_colour : lighting.sun_colour,
               0.0F);
    write_vec3(push.ambient, lighting.ambient, 0.0F);

    DrawState state;
    state.pipeline = device_->pipeline;
    state.layout = device_->layout;
    state.cloud_shadow = device_->world_set;
    state.cloud_volume = device_->cloud_volume_set;
    state.static_vertices = device_->static_vertices;
    state.static_colours = device_->static_colours;
    state.static_indices = device_->static_indices;
    state.dynamic_vertices = device_->dynamic_vertices;
    state.dynamic_colours = device_->dynamic_colours;
    state.dynamic_indices = device_->dynamic_indices;
    state.width = render_width_;
    state.height = render_height_;

    // The sky, emissive, first — so that a frame in which it failed to draw shows black rather than
    // a plausible background this file invented.
    state.runs[0].first_index = sky_first_index_;
    state.runs[0].index_count = sky_index_count_;
    state.runs[0].dynamic = true;
    state.runs[0].push = push;
    state.runs[0].push.eye[3] =
        sky_run_mode(world.options().gpu_clouds, world.options().cloud_showcase);
    if (world.options().gpu_clouds) {
        const auto profile =
            cy::rendering::sky::cloud_render_profile(world.options().cloud_render_tier);
        state.runs[0].push.light[3] = static_cast<f32>(profile.max_view_steps);
        const f32 self_shadow = static_cast<f32>(world.options().cloud_self_shadow);
        Vec3 sun = lighting.clear_sun_colour;
        Vec3 ambient = lighting.ambient;
        if (world.options().cloud_showcase) {
            const Vec3 zenith = device_->sky_view.sample({0.0F, 1.0F, 0.0F}) *
                                sky_radiance_scale(lighting.exposure);
            ambient = zenith * 0.78F + lighting.ambient * 0.55F;
            sun = sun * 1.9F;
        }
        const f32 diffuse = diffuse_cloud_sky(world.options());
        write_vec3(state.runs[0].push.ambient, diffuse_cloud_radiance(ambient, diffuse), 0.0F);
        write_vec3(state.runs[0].push.sun, sun, self_shadow);
    }

    if (Status chosen = choose_terrain(relative_eye, view.cull.frustum, out); !chosen) {
        (void)device.end_frame();
        return chosen;
    }
    state.runs[1].parts = terrain_seen_.span();
    state.runs[1].dynamic = false;
    state.runs[1].push = push;
    state.runs[1].push.light[3] = wet_sand_drawn() ? 1.0F : 0.0F;

    state.runs[2].first_index = water_first_index_;
    state.runs[2].index_count = water_index_count_;
    state.runs[2].dynamic = true;
    state.runs[2].push = push;
    state.runs[2].push.light[3] = state.runs[1].push.light[3];
    // The specular lobe is water's alone. See the shader.
    state.runs[2].push.sun[3] = 24.0F;

    state.runs[3].first_index = star_first_index_;
    state.runs[3].index_count = star_index_count_;
    state.runs[3].dynamic = true;
    state.runs[3].push = push;
    state.runs[3].push.eye[3] = kRunEmissive;

    state.runs[4].first_index = foliage_first_index_;
    state.runs[4].index_count = foliage_index_count_;
    state.runs[4].dynamic = true;
    state.runs[4].push = push;
    state.run_count = 5;

    const ResourceId visual_inputs[4] = {terrain_vertices, terrain_colours, dynamic_vertices,
                                         dynamic_colours};
    // THE FOG, declared before the water's pictures and the frame, because both draw with the lit
    // path and the lit path reads its table. `rendering-post-processing`'s "Volumetric fog",
    // composited with the atmosphere's own table: the march reads the air out of `aerial_table`
    // along its rays and writes both media into one table of the same layout, which binding 2
    // names. This world has no directional shadow map, so the medium is lit unshadowed.
    fog_table_ = kInvalidResource;
    if (fog_) {
        cy::rendering::fog::FogFrame fog;
        const cy::rendering::sky::AerialPerspectiveTable::View basis =
            volume_view(eye, target, width_, height_);
        fog.view.eye = relative_eye;
        fog.view.forward = basis.forward;
        fog.view.right = basis.right;
        fog.view.up = basis.up;
        fog.view.tan_half_fov_x = basis.tan_half_fov_x;
        fog.view.tan_half_fov_y = basis.tan_half_fov_y;
        // The lit path's own light, in its own units: the sun after the atmosphere and the clouds
        // over the viewer, and the sky's ambient.
        fog.light.to_sun = normalised(lighting.sun_travel) * -1.0F;
        fog.light.sun_illuminance = lighting.sun_colour;
        fog.light.ambient_radiance = lighting.ambient;
        fog.air = import_buffer("world aerial perspective", device_->aerial_table,
                                rhi::BufferUsage::Storage);
        if (Status set = device_->fog.set_frame(fog); !set) {
            (void)device.end_frame();
            return set;
        }
        cy::rendering::ScreenSpaceStageInputs inputs;
        inputs.target = device_->fog.import_target(graph);
        inputs.width = render_width_;
        inputs.height = render_height_;
        if (device_->fog.declare(graph, inputs) == cy::rendering::kInvalidPass) {
            (void)device.end_frame();
            return fail(ErrorCode::InvalidArgument, "the fog march refused its inputs");
        }
        fog_table_ = inputs.target;
    }
    // THE WATER'S TWO PICTURES, declared before the frame so the graph schedules them first. Both
    // are drawn from copies of the runs above; the frame's own run 2 is then drawn with the water
    // pipeline, which samples them. Off, none of this exists and the frame is the one before.
    WaterFrame water_frame;
    out.water_shaded = water_shading_;
    report_dive(world, eye, out);
    if (water_shading_) {
        water_frame.refraction = state;
        water_frame.reflection = state;
        if (Status declared =
                declare_water(world, eye, graph, world_to_clip,
                              Span<const ResourceId>(visual_inputs, 4), cloud_volume, water_frame);
            !declared) {
            (void)device.end_frame();
            return declared;
        }
        out.terrain_tiles_in_pictures =
            static_cast<u32>(terrain_seen_.size() + terrain_mirrored_.size());
        project_background(state, world.options());
        project_background(water_frame.reflection, world.options());
        water_frame.refraction.timer = device_->timer;
        water_frame.refraction.mark_before = kMarkWaterBegin;
        water_frame.reflection.timer = device_->timer;
        water_frame.reflection.mark_after = kMarkWaterEnd;
        state.runs[2].water = true;
        state.water = &device_->water;
        state.water_targets = water_frame.targets;
        state.device = &device;
    }

    if (underwater_) {
        apply_underwater(state, device_->dive_pipeline);
    }

    ResolveState resolve;
    resolve.pipelines = &device_->pipelines;
    resolve.bindings = &device_->bindings;
    resolve.width = width_;
    resolve.height = height_;

    // THE TWO CALLBACKS, AND WHICH STAGES THEY ARE ON. The world's geometry records in the frame's
    // OPAQUE stage and the tonemapping resolve in its POST-PROCESS stage — the same two seams
    // `FrameSinks` leaves for every other caller. Every other stage the frame declares runs with no
    // callback, which `ForwardFrame` calls "a legitimate frame": this program has no transparent
    // layer, no screen-space effects and no interface.
    FrameSinks sinks;
    sinks.passes[static_cast<usize>(FramePassKind::Opaque)] = cy::rendering::FramePassCallback{
        &record_draw, &state, Span<const ResourceId>(visual_inputs, 4)};
    usize opaque_reads = water_shading_ ? 3U : 0U;
    if (fog_table_ != kInvalidResource) {
        water_frame.reads[opaque_reads++] = {fog_table_, Access::FragmentStorageRead};
    }
    if (cloud_volume != kInvalidResource) {
        water_frame.reads[opaque_reads++] = {cloud_volume, Access::FragmentStorageRead};
    }
    if (opaque_reads != 0U) {
        sinks.passes[static_cast<usize>(FramePassKind::Opaque)].reads =
            Span<const cy::rendering::FrameResourceRead>(water_frame.reads, opaque_reads);
    }
    sinks.passes[static_cast<usize>(FramePassKind::PostProcess)] =
        cy::rendering::FramePassCallback{&record_resolve, &resolve};
    if (upscale_) {
        cy::rendering::upscale::UpscaleSettings settings;
        settings.mode = upscale_mode_;
        // The resolve's own exposure, so the reconstruction weighs a highlight as bright as the
        // picture will show it.
        settings.exposure = std::exp2(exposure_stops_);
        device_->upscale.set_settings(settings);
        sinks.temporal = cy::rendering::upscale::stage_of(device_->upscale);
    }

    cy::rendering::SpatialIndex index(*allocator_);
    AssemblyReport report;
    if (Status assembled = device_->assembly.assemble(index, view, sinks, graph, report);
        !assembled) {
        (void)device.end_frame();
        return assembled;
    }
    out.frame_passes = report.passes_declared;
    out.post_stages = report.post_stages;
    out.render_width = render_width_;
    out.render_height = render_height_;
    if (upscale_) {
        // THE ONE JITTER, from the temporal framework, in rendered pixels. The water's two
        // pictures are not jittered: they are sampled, not resolved.
        state.jitter = report.jitter;
    }
    if (ground_marker_) {
        // A PAINTED MARKER, not a light: a yellow road paint's linear albedo, lit by the sun
        // through the same cloud shadow and seen through the same air as the ground it is on.
        cy::rendering::decals::DecalMaterial paint;
        paint.albedo = Vec3{0.80F, 0.55F, 0.06F};
        paint.shape = cy::rendering::decals::DecalShape::Ring;
        paint.shape_a = 0.8F;
        paint.shape_b = 0.1F;
        const cy::rendering::assembly::AssemblyDescription& described =
            device_->assembly.description();
        auto grid =
            cy::rendering::make_cluster_grid(described.clusters, render_width_, render_height_,
                                             described.near_plane, described.far_plane);
        if (!grid) {
            (void)device.end_frame();
            return make_unexpected(grid.error());
        }
        cy::rendering::decals::DecalTableInput table;
        table.decals = Span<const cy::rendering::DecalInstance>(&device_->marker, 1);
        table.order = device_->assembly.decal_order();
        table.materials = Span<const cy::rendering::decals::DecalMaterial>(&paint, 1);
        table.clusters = &device_->assembly.clusters();
        table.grid = *grid;
        table.view = camera;
        table.width = render_width_;
        table.height = render_height_;
        if (Status packed = cy::rendering::decals::pack_decal_table(table, device_->decal_words);
            !packed) {
            (void)device.end_frame();
            return packed;
        }
        if (Status uploaded = upload_decals(device_->decal_words.span()); !uploaded) {
            (void)device.end_frame();
            return uploaded;
        }
        out.decal_assignments = report.decal_assignments;
    }

    // The resources the callbacks draw into are the FRAME's, and they are named only after
    // `assemble` has declared them.
    const cy::rendering::FrameResources& resources = device_->assembly.resources();
    state.color = resources.color;
    state.depth = resources.depth;
    // With an upscaler the resolve reads its reconstruction at the output extent.
    resolve.scene = upscale_ ? resources.upscaled : resources.color;
    resolve.output = resources.output;

    // --- The uploads the resolve reads ---------------------------------------------------------
    //
    // THE EXPOSURE IS CONTENT. M11.c task 3.3: `samples/10-world/frame.cypost` carries it, this
    // file reads it, and the resolve divides by it before it tonemaps. A number typed here would
    // be a grade nobody could change without a compiler.
    GlobalsData globals;
    globals.exposure_stops = exposure_stops_;
    const u32 material_offsets[4] = {0, 0, 0, 0};
    const cy::rendering::pipeline::FrameUpload upload = cy::rendering::pipeline::upload_for(
        device_->assembly, report, world_to_clip, camera,
        Span<const cy::rendering::pipeline::InstanceTransform>(), globals, material_offsets);
    if (Status uploaded = device_->bindings.upload(slot, upload); !uploaded) {
        (void)device.end_frame();
        return uploaded;
    }

    // --- The read-back, declared as a write so the graph cannot cull it -------------------------

    ReadbackState readback;
    readback.color = resources.output;
    readback.buffer = device_->readback;
    readback.width = width_;
    readback.height = height_;
    readback.timer = device_->timer;

    cy::rendering::BufferRequest readback_request;
    readback_request.name = "world colour readback";
    readback_request.size = static_cast<u64>(width_) * height_ * sizeof(u32);
    readback_request.extra_usage = rhi::BufferUsage::TransferDestination;
    const ResourceId color_out = graph.import_buffer(readback_request, device_->readback);
    graph.add_pass("world readback", QueueKind::Graphics)
        .read(readback.color, Access::TransferRead)
        .write(color_out, Access::TransferWrite)
        .record(&record_readback, &readback);
    graph.add_pass("world host", QueueKind::Graphics)
        .read(color_out, Access::HostRead)
        .side_effect();
    if (Status declared = graph.status(); !declared) {
        (void)device.end_frame();
        return declared;
    }

    Status frame = ok();
    {
        cy::rendering::GraphExecutor executor(*allocator_, device);
        state.executor = &executor;
        water_frame.refraction.executor = &executor;
        water_frame.reflection.executor = &executor;
        resolve.executor = &executor;
        readback.executor = &executor;
        frame = device_->assembly.execute(executor, graph, report);
        if (frame) {
            frame = device.wait_idle();
        }
        if (frame && water_shading_ && !state.water_bound) {
            frame = state.water_bound;
        }
        out.submit_ms = now_millis() - mark;
        if (frame) {
            read_gpu_time(device, device_->timer, water_shading_, out);
            if (world.options().gpu_clouds && !device_->timer.is_null()) {
                const auto density =
                    gpu_interval(device, device_->timer, kMarkDensityBegin, kMarkDensityEnd);
                if (density) {
                    out.cloud_density_timed = true;
                    out.cloud_density_gpu_ms = *density;
                }
            }
        }
        if (frame && png_path != nullptr) {
            frame = write_png(png_path);
        }
        executor.release();
    }
    if (Status ended = device.end_frame(); !ended && frame) {
        frame = ended;
    }
    if (frame) {
        std::swap(device_->foam_previous, device_->foam_next);
        rhi::DescriptorWrite foam_writes[2] = {};
        foam_writes[0].binding = 4;
        foam_writes[0].kind = rhi::DescriptorKind::StorageBuffer;
        foam_writes[0].buffer = device_->foam_previous;
        foam_writes[1].binding = 5;
        foam_writes[1].kind = rhi::DescriptorKind::StorageBuffer;
        foam_writes[1].buffer = device_->foam_next;
        if (Status updated = device.update_descriptor_set(
                device_->visual_set, Span<const rhi::DescriptorWrite>(foam_writes, 2));
            !updated) {
            frame = updated;
        }
    }

    // --- WHAT THE FRAME SAYS IT DID ------------------------------------------------------------
    //
    // The manifest is built from `AssemblyReport` and from nothing this file believes. It is a
    // PUBLICATION capture because the artefact is published: `capture_manifest` refuses one whose
    // frame never executed, and would refuse one taken while a budget arbiter was free to degrade
    // it — this program runs no arbiter at all, which is what `arbiter_pinned` says here.
    if (frame) {
        CaptureProvenance provenance;
        provenance.title = "samples/10-world";
        provenance.purpose = CapturePurpose::Publication;
        provenance.arbiter_pinned = true;
        provenance.ev100 = -exposure_stops_;
        provenance.quality = cy::rendering::post_quality_preset(cy::rendering::QualityLevel::High);
        const Expected<CaptureManifest, Error> manifest = cy::rendering::assembly::capture_manifest(
            device_->assembly.description(), report, provenance);
        if (!manifest.has_value()) {
            return make_unexpected(manifest.error());
        }
        out.manifest = *manifest;
        out.manifest_valid = true;
    }

    out.validation_errors = device_->validation_errors;
    return frame;
}

Status Stage::verify_terrain_agreement(const World& world, f32& worst_error,
                                       u32& compared) const noexcept {
    worst_error = 0.0F;
    compared = 0;
    if (!available_ || device_ == nullptr || !device_->handle.has_value()) {
        return fail(ErrorCode::Unavailable, "terrain agreement needs a graphics device");
    }
    const auto* device_colours = static_cast<const Vec3*>(
        device_->handle.value()->buffer_mapped_pointer(device_->static_colours));
    if (device_colours == nullptr) {
        return fail(ErrorCode::Internal,
                    "terrain agreement could not map the device colour stream");
    }
    constexpr f32 kTolerance = 0.0008F;
    const u32 side = tiles_per_side(world);
    Array<Vec3> reference(*allocator_);
    if (Status sized =
            reference.resize(world.terrain_patches().size() * terrain::kDetailTileVertices);
        !sized) {
        return sized;
    }
    for (const TerrainPatch& patch : world.terrain_patches()) {
        if (patch.colours.size() != terrain::kDetailTileVertices) {
            return fail(ErrorCode::InvalidArgument,
                        "terrain reference did not shade every staged vertex");
        }
        std::ranges::copy(
            patch.colours.span(),
            reference.data() + (usize{tile_of(world, patch, side)} * terrain::kDetailTileVertices));
    }
    const auto compare = [&](u32 vertex, const Vec3& expected) {
        const Vec3 actual = device_colours[vertex];
        worst_error = std::max({worst_error, std::abs(actual.x - expected.x),
                                std::abs(actual.y - expected.y), std::abs(actual.z - expected.z)});
        ++compared;
    };
    for (u32 vertex = 0; vertex < reference.size(); ++vertex) {
        compare(vertex, reference[vertex]);
    }
    // A coarser tile's vertices stand on full-detail ones, and are shaded alike.
    for (u32 node = terrain_detail_.level_zero_count(); node < terrain_detail_.nodes().size();
         ++node) {
        for (u32 at = 0; at < terrain::kDetailTileVertices; ++at) {
            const u32 vertex = (node * terrain::kDetailTileVertices) + at;
            if (!terrain_detail_.nodes()[node].whole) {
                ++compared;  // Never drawn.
                continue;
            }
            compare(vertex, reference[terrain_detail_.source_vertex(node, at % terrain::kTileVerts,
                                                                    at / terrain::kTileVerts)]);
        }
    }
    if (compared == 0 || compared != terrain_vertices_) {
        return fail(ErrorCode::InvalidArgument,
                    "terrain agreement did not compare the complete device stream");
    }
    if (!std::isfinite(worst_error) || worst_error > kTolerance) {
        std::fprintf(stderr,
                     "terrain agreement: %u vertices, worst channel error %.8f (tolerance %.8f)\n",
                     compared, static_cast<double>(worst_error), static_cast<double>(kTolerance));
        return fail(ErrorCode::InvalidArgument,
                    "terrain device shading exceeds the CPU-reference tolerance");
    }
    return ok();
}

Status Stage::verify_cloud_agreement(const World& world, f32& worst_error,
                                     u32& compared) const noexcept {
    worst_error = 0.0F;
    compared = 0;
    if (!available_ || device_ == nullptr || !device_->handle.has_value()) {
        return fail(ErrorCode::Unavailable, "cloud agreement needs a graphics device");
    }
    const auto* device_colours = static_cast<const Vec3*>(
        device_->handle.value()->buffer_mapped_pointer(device_->dynamic_colours));
    if (device_colours == nullptr || dynamic_vertices_.size() < sky_vertices_ ||
        dynamic_colours_.size() < sky_vertices_) {
        return fail(ErrorCode::Internal, "cloud agreement could not read the complete sky stream");
    }
    constexpr f32 kTolerance = 0.002F;
    for (u32 index = 0; index < sky_vertices_; ++index) {
        const Vec3 direction = normalised(dynamic_vertices_[index].normal);
        const Vec3 clear = device_->last_visual.atmosphere_sky > 0.5F
                               ? dynamic_colours_[index]
                               : stand_in_clear_reference(direction, device_->last_visual);
        const Vec3 reference =
            (world.options().reference_clouds || world.options().gpu_clouds)
                ? dynamic_colours_[index]
                : compose_cloud_reference(direction, device_->last_visual, clear);
        const Vec3 actual = device_colours[index];
        // RELATIVE ABOVE ONE. With aerial perspective on, the clear sky is the atmosphere's
        // radiance over the exposure, and on the warm-up frame — drawn before the world's first
        // tick, at the default exposure of one — that is over a thousand, where a float carries
        // about a ten-thousandth of absolute precision. Below one this is the absolute tolerance
        // it always was, so the stand-in sky is held exactly as before.
        const auto error_of = [](f32 got, f32 want) {
            const f32 magnitude = std::abs(want) > 1.0F ? std::abs(want) : 1.0F;
            return std::abs(got - want) / magnitude;
        };
        const f32 errors[3] = {error_of(actual.x, reference.x), error_of(actual.y, reference.y),
                               error_of(actual.z, reference.z)};
        for (const f32 error : errors) {
            if (!std::isfinite(error)) {
                return fail(ErrorCode::InvalidArgument, "the cloud colour stream is non-finite");
            }
            worst_error = error > worst_error ? error : worst_error;
        }
    }
    compared = sky_vertices_;
    if (compared == 0 || !std::isfinite(worst_error) || worst_error > kTolerance) {
        return fail(ErrorCode::InvalidArgument,
                    "cloud device shading exceeds the CPU-reference tolerance");
    }
    return ok();
}

Status Stage::verify_foam_output(u32& active_cells) const noexcept {
    active_cells = 0;
    if (!available_ || device_ == nullptr || !device_->handle.has_value()) {
        return fail(ErrorCode::Unavailable, "foam validation needs a graphics device");
    }
    const auto* foam = static_cast<const f32*>(
        device_->handle.value()->buffer_mapped_pointer(device_->foam_previous));
    if (foam == nullptr) {
        return fail(ErrorCode::Internal, "foam validation could not map the output buffer");
    }
    constexpr u32 kCells = 128U * 128U;
    for (u32 index = 0; index < kCells; ++index) {
        if (!std::isfinite(foam[index])) {
            return fail(ErrorCode::InvalidArgument,
                        "foam device output contains a non-finite cell");
        }
        active_cells += foam[index] > 0.0F ? 1U : 0U;
    }
    if (active_cells == 0) {
        return fail(ErrorCode::InvalidArgument, "foam device output contains no active cell");
    }
    return ok();
}

Status Stage::read_grade(const char* path) noexcept {
    // THE GRADE IS A COMMITTED FILE AND NOT A DEFAULT IN THIS FUNCTION. A missing file is an error:
    // a shot that silently fell back to zero stops is an ungraded shot photographed as a graded
    // one, which is the same class of claim `capture_manifest` refuses one level up.
    std::FILE* file = std::fopen(path, "r");
    if (file == nullptr) {
        return fail(ErrorCode::NotFound, "the committed grade could not be opened");
    }
    bool saw_exposure = false;
    char line[256];
    while (std::fgets(line, sizeof(line), file) != nullptr) {
        if (line[0] == '#' || line[0] == '\n') {
            continue;
        }
        char key[64] = {};
        int consumed = 0;
        if (std::sscanf(line, "%63[a-z_-] = %n", key, &consumed) != 1 || consumed == 0) {
            continue;
        }
        // `strtod` RATHER THAN `%lf`: `sscanf` reports no conversion error, so a grade file with
        // `exposure-stops = kittens` in it would be read as 0 and the shot would be published at a
        // stop nobody chose.
        char* end = nullptr;
        const double value = std::strtod(line + consumed, &end);
        if (end == line + consumed) {
            continue;
        }
        if (std::strcmp(key, "exposure-stops") == 0) {
            exposure_stops_ = static_cast<f32>(value);
            saw_exposure = true;
        } else if (std::strcmp(key, "contrast") == 0) {
            grade_contrast_ = static_cast<f32>(value);
        } else if (std::strcmp(key, "saturation") == 0) {
            grade_saturation_ = static_cast<f32>(value);
        } else if (std::strcmp(key, "fog-visibility") == 0) {
            fog_visibility_metres_ = static_cast<f32>(value);
        } else if (std::strcmp(key, "fog-scale-height") == 0) {
            fog_scale_height_ = static_cast<f32>(value);
        } else if (std::strcmp(key, "fog-albedo") == 0) {
            fog_albedo_ = static_cast<f32>(value);
        } else if (std::strcmp(key, "fog-anisotropy") == 0) {
            fog_anisotropy_ = static_cast<f32>(value);
        }
    }
    (void)std::fclose(file);
    if (!saw_exposure) {
        return fail(ErrorCode::InvalidArgument,
                    "the grade file names no `exposure-stops`, so the shot has no exposure");
    }
    return ok();
}

Status Stage::write_manifest(const StageReport& report, const char* path) noexcept {
    if (!report.manifest_valid) {
        return fail(ErrorCode::InvalidArgument,
                    "no frame executed, so there is no stage list to publish");
    }
    char text[4096] = {};
    const Expected<usize, Error> written =
        cy::rendering::assembly::write_capture_manifest(report.manifest, text, sizeof(text));
    if (!written.has_value()) {
        return make_unexpected(written.error());
    }
    std::FILE* file = std::fopen(path, "w");
    if (file == nullptr) {
        return fail(ErrorCode::Io, "the manifest could not be written");
    }
    const usize wrote = std::fwrite(text, 1, *written, file);
    (void)std::fclose(file);
    return wrote == *written ? ok() : fail(ErrorCode::Io, "the manifest was written short");
}

Status Stage::write_png(const char* path) noexcept {
    rhi::Device& device = *device_->handle.value();
    const auto* mapped = static_cast<const u32*>(device.buffer_mapped_pointer(device_->readback));
    if (mapped == nullptr) {
        return fail(ErrorCode::Internal, "the colour readback buffer is not mapped");
    }
    for (usize texel = 0; texel < pixels_.size(); ++texel) {
        pixels_[texel] = mapped[texel];
    }
    render_test::Image image(*allocator_);
    if (Status adopted = render_test::adopt(image, pixels_.span(), width_, height_); !adopted) {
        return adopted;
    }
    return render_test::write_png(path, image);
}

namespace {
/// The dive pipeline is made on the first underwater frame, so either handle may be null.
void destroy_dive_pipeline(rhi::Device& device, rhi::GraphicsPipelineHandle pipeline,
                           rhi::ShaderModuleHandle fragment) noexcept {
    if (!pipeline.is_null()) {
        device.destroy_graphics_pipeline(pipeline);
    }
    if (!fragment.is_null()) {
        device.destroy_shader_module(fragment);
    }
}
}  // namespace

void Stage::close() noexcept {
    if (device_ == nullptr) {
        return;
    }
    if (device_->handle.has_value()) {
        rhi::Device& device = *device_->handle.value();
        (void)device.wait_idle();
        // THE FRAME'S OWN OBJECTS FIRST, and before the device is destroyed: both hold device
        // handles and both state the same contract every device-owning object in this tree does.
        device_->fog.destroy();
        device_->upscale.destroy();
        device_->bindings.shutdown();
        device_->pipelines.shutdown();
        if (!device_->output.is_null()) {
            device.destroy_texture(device_->output);
            device_->output = rhi::TextureHandle{};
        }
        for (auto& pipeline : device_->visual_pipelines) {
            if (!pipeline.is_null()) {
                device.destroy_compute_pipeline(pipeline);
            }
        }
        if (!device_->visual_layout.is_null()) {
            device.destroy_pipeline_layout(device_->visual_layout);
        }
        if (!device_->visual_set_layout.is_null()) {
            device.destroy_descriptor_set_layout(device_->visual_set_layout);
        }
        for (auto& shader : device_->visual_shaders) {
            if (!shader.is_null()) {
                device.destroy_shader_module(shader);
            }
        }
        destroy_dive_pipeline(device, device_->dive_pipeline, device_->dive_fragment);
        device.destroy_graphics_pipeline(device_->pipeline);
        device.destroy_pipeline_layout(device_->layout);
        device.destroy_shader_module(device_->vertex);
        device.destroy_shader_module(device_->fragment);
        device.destroy_buffer(device_->static_vertices);
        device.destroy_buffer(device_->static_colours);
        device.destroy_buffer(device_->static_indices);
        device.destroy_buffer(device_->dynamic_vertices);
        device.destroy_buffer(device_->dynamic_colours);
        device.destroy_buffer(device_->dynamic_indices);
        device.destroy_buffer(device_->foam_previous);
        device.destroy_buffer(device_->foam_next);
        for (auto& field : device_->terrain_fields) {
            device.destroy_buffer(field);
        }
        device.destroy_buffer(device_->readback);
        if (!device_->timer.is_null()) {
            device.destroy_query_pool(device_->timer);
        }
        device.destroy_buffer(device_->cloud_shadow_field);
        device.destroy_buffer(device_->cloud_shadow_placement);
        device_->water.destroy(device);
        device.destroy_buffer(device_->aerial_table);
        device.destroy_buffer(device_->decal_table);
        device_->cloud_density.destroy();
        if (!device_->world_set_layout.is_null()) {
            device.destroy_descriptor_set_layout(device_->world_set_layout);
        }
        rhi::destroy_device(*allocator_, device_->handle.value());
    }
    delete device_;
    device_ = nullptr;
    available_ = false;
}

}  // namespace cy::sample::world
