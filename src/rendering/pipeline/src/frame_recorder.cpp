// The record callbacks `FrameSinks` has been waiting for. M8.c tasks 1b.1 and 1b.2.

#include <cy/rendering/pipeline/frame_recorder.h>

#include <cy/rendering/pipeline/bloom_renderer.h>
#include <cy/rendering/pipeline/sun_shadows.h>

#include <cy/core/math/matrix.h>

namespace cy::rendering::pipeline {
namespace {

/// Copy a `Mat4` out as four ROWS. `cy::Mat4` is column-major with column vectors, and
/// `cy/frame.slang` takes four rows and dots them — see that file's header for why it is rows and
/// not a matrix type. This is the one place the two conventions meet, which is the point.
void write_rows(const Mat4& matrix, f32 out[16]) noexcept {
    for (u32 row = 0; row < 4; ++row) {
        for (u32 column = 0; column < 4; ++column) {
            out[(row * 4U) + column] = matrix.columns[column][row];
        }
    }
}

// LAST FRAME'S PROJECTION, EXPRESSED ABOUT THIS FRAME'S CAMERA, is the temporal framework's
// `previous_camera_relative_to_clip` — one definition, shared with the temporal upscaler, which
// reprojects through the same matrix. Its comment says why the translation is rebuilt from the
// camera's displacement: handing over the framework's WORLD view put every surface
// `camera_position` metres from where it was, so a still camera anywhere but the origin had motion
// vectors pointing off screen.

[[nodiscard]] FrameRecorder* recorder_of(void* user) noexcept {
    return static_cast<FrameRecorder*>(user);
}

/// The attachment the shading target is. MSAA is refused at `bind()`, so the single-sample colour
/// is the only case that reaches here.
[[nodiscard]] rhi::RenderAttachment color_attachment(const GraphExecutor& executor,
                                                     ResourceId resource, bool clear) noexcept {
    rhi::RenderAttachment attachment;
    attachment.view = executor.view(resource);
    attachment.load = clear ? rhi::LoadOp::Clear : rhi::LoadOp::Load;
    attachment.store = rhi::StoreOp::Store;
    // A dark neutral rather than black: a frame that failed to shade and a frame that cleared are
    // then different pictures, which is the whole reason a capture is worth taking.
    attachment.clear.color[0] = 0.02F;
    attachment.clear.color[1] = 0.025F;
    attachment.clear.color[2] = 0.035F;
    attachment.clear.color[3] = 1.0F;
    return attachment;
}

[[nodiscard]] rhi::RenderAttachment depth_attachment(const GraphExecutor& executor,
                                                     ResourceId resource, bool clear) noexcept {
    rhi::RenderAttachment attachment;
    attachment.view = executor.view(resource);
    attachment.load = clear ? rhi::LoadOp::Clear : rhi::LoadOp::Load;
    attachment.store = rhi::StoreOp::Store;
    // REVERSED-Z. A pass that cleared to 1.0 would look correct until something intersected, which
    // is design.md §3's own warning and is why this is `reversed_z_depth_clear()` and not a
    // literal.
    attachment.clear = rhi::reversed_z_depth_clear();
    return attachment;
}

void set_full_viewport(rhi::CommandBuffer& commands, u32 width, u32 height) noexcept {
    const rhi::Viewport viewport{0.0F, 0.0F, static_cast<f32>(width), static_cast<f32>(height),
                                 0.0F, 1.0F};
    commands.set_viewport(viewport);
    commands.set_scissor(rhi::Rect2D{0, 0, width, height});
}

/// Bind the frame's three sets, ONCE PER PASS SCOPE rather than once per layer that has draws.
///
/// A pass whose own layer is empty still has to leave the sets bound: an extension records after it
/// — the particle renderer binds only its own set 2 and reads the frame block out of set 1 — and a
/// transparent stage with no transparent meshes is the ordinary case rather than a rare one. The
/// first version of this bound only inside `draw_layer`, and the symptom was seventeen
/// "uses set #1 but that set is not bound" on a frame whose transparent layer happened to be empty.
///
/// THE PASS'S PIPELINE IS BOUND FIRST, because a descriptor set binds to the bind point of the last
/// pipeline the command buffer bound (`VulkanCommandBuffer::bind_descriptor_sets`). A frame stage
/// that dispatches compute between two graphics passes — motion blur between the temporal resolve
/// and the post-process — left that bind point at COMPUTE, so the post-process's sets went there,
/// the resolve drew with the temporal pass's set 2 still bound to graphics, and the frame showed
/// the history instead of the blur at every shutter angle (`render.motion_blur` (d)'s open-shutter
/// control, and a Vulkan validation error and a crash in `samples/12-beauty --motion-blur`).
void bind_frame_sets(rhi::CommandBuffer& commands, const FramePipelines& pipelines,
                     const FrameBindings& bindings, FramePipelineKind kind) noexcept {
    bindings.bind_lit(commands, pipelines.pipeline(kind));
    commands.bind_descriptor_sets(pipelines.layout(), 0, bindings.sets());
}

/// The draws of one sort layer, and where they begin in the whole list — which is what the push
/// constant needs, because `cyDrawInstances` is uploaded in the list's own order.
struct LayerRange {
    const render::DrawItem* items = nullptr;
    const GpuDrawInstance* instances = nullptr;
    u32 first = 0;
    u32 count = 0;
};

/// Where a slice of the assembly's draw list is in it.
[[nodiscard]] LayerRange range_of(const FrameAssembly& assembly,
                                  Span<const render::DrawItem> slice) noexcept {
    const DrawList& list = assembly.draws();
    LayerRange range;
    if (slice.empty() || list.items.empty()) {
        return range;
    }
    range.first = static_cast<u32>(slice.data() - list.items.data());
    range.count = static_cast<u32>(slice.size());
    range.items = list.items.data();
    range.instances = list.instances.data();
    return range;
}

void record_extensions(FrameRecorder& recorder, const PassContext& context, FramePassKind kind,
                       u32 width, u32 height, bool inside_rendering) noexcept {
    for (const PassExtension& extension : recorder.extensions()) {
        if (extension.kind != kind || extension.record == nullptr) {
            continue;
        }
        ExtensionContext arguments;
        arguments.commands = context.commands;
        arguments.executor = context.executor;
        arguments.recorder = &recorder;
        arguments.kind = kind;
        arguments.width = width;
        arguments.height = height;
        arguments.inside_rendering = inside_rendering;
        extension.record(arguments, extension.user);
        ++recorder.mutable_report().extensions_run;
    }
}

struct DrawBindingState {
    rhi::GraphicsPipelineHandle pipeline;
    rhi::PipelineLayoutHandle layout;
    rhi::DescriptorSetHandle material_set;
};

[[nodiscard]] bool select_draw_pipeline(FrameRecorder& recorder, FramePipelineKind kind,
                                        const render::DrawItem& item,
                                        const GpuDrawInstance& instance,
                                        DrawPipelineSelection& selected) noexcept {
    selected = {recorder.pipelines()->pipeline(kind), recorder.pipelines()->layout(), {}};
    if (recorder.draw_pipeline() == nullptr) {
        return true;
    }
    DrawPipelineSelection candidate;
    if (!recorder.draw_pipeline()(kind, item, instance, recorder.draw_pipeline_user(), candidate)) {
        return true;
    }
    if (candidate.pipeline.is_null() || candidate.layout.is_null() ||
        candidate.vertex_streams > kForwardPassStreamCount || candidate.skinned ||
        candidate.again_count > DrawPipelineSelection::kMaxRepeats) {
        return false;
    }
    selected = candidate;
    return true;
}

void bind_draw_pipeline(FrameRecorder& recorder, rhi::CommandBuffer& commands,
                        const DrawPipelineSelection& selected, DrawBindingState& bound) noexcept {
    if (!(selected.pipeline == bound.pipeline)) {
        recorder.bindings()->bind_lit(commands, selected.pipeline);
        bound.pipeline = selected.pipeline;
    }
    if (!(selected.layout == bound.layout)) {
        commands.bind_descriptor_sets(selected.layout, 0, recorder.draw_sets());
        bound.layout = selected.layout;
        bound.material_set = {};
    }
    if (!selected.material_set.is_null() && !(selected.material_set == bound.material_set)) {
        commands.bind_descriptor_sets(
            selected.layout, 3, Span<const rhi::DescriptorSetHandle>(&selected.material_set, 1));
        bound.material_set = selected.material_set;
    }
}

/// `selected` with the pipeline of its repeat `which`.
[[nodiscard]] DrawPipelineSelection repeat_of(const DrawPipelineSelection& selected,
                                              u8 which) noexcept {
    DrawPipelineSelection repeat = selected;
    repeat.pipeline = selected.again[which];
    return repeat;
}

/// The vertex buffers one geometry pass binds, in binding order.
struct StreamSet {
    rhi::BufferHandle buffers[kForwardPassStreamCount];
    usize count = 0;

    /// Bind the set. `deformed` null binds every stream from its start. Non-null, it is a depth
    /// draw of a mesh whose previous vertices sit elsewhere in the same streams: the draw's own
    /// `vertex_offset` becomes the SMALLER of the two windows' starts and each binding is offset to
    /// its own window, because a vertex buffer offset cannot be negative and the previous half of
    /// a double-buffered output is below the current one on every other frame.
    void bind(rhi::CommandBuffer& commands, DrawGeometry* deformed) const noexcept {
        u64 offsets[kForwardPassStreamCount] = {0, 0, 0, 0};
        if (deformed != nullptr) {
            const i32 base = deformed->vertex_offset < deformed->previous_vertex_offset
                                 ? deformed->vertex_offset
                                 : deformed->previous_vertex_offset;
            const auto current = static_cast<u64>(deformed->vertex_offset - base);
            const auto previous = static_cast<u64>(deformed->previous_vertex_offset - base);
            offsets[kPositionStream] = current * kPositionStreamStride;
            offsets[kNormalStream] = current * kNormalStreamStride;
            offsets[kPreviousPositionStream] = previous * kPositionStreamStride;
            deformed->vertex_offset = base;
        }
        commands.bind_vertex_buffers(0, Span<const rhi::BufferHandle>(buffers, count),
                                     Span<const u64>(offsets, count));
    }
};

[[nodiscard]] StreamSet streams_for(const GeometrySource& geometry,
                                    FramePipelineKind pipeline) noexcept {
    StreamSet set;
    if (pipeline == FramePipelineKind::Shadow) {
        set.buffers[0] = geometry.streams[kPositionStream];
        set.count = 1U;
    } else if (pipeline == FramePipelineKind::Depth) {
        set.buffers[kPositionStream] = geometry.streams[kPositionStream];
        set.buffers[kNormalStream] = geometry.streams[kNormalStream];
        // The previous positions of a rigid mesh ARE its positions: the same buffer, bound again.
        set.buffers[kPreviousPositionStream] = geometry.streams[kPositionStream];
        set.count = kDepthPassStreamCount;
    } else {
        set.buffers[kPositionStream] = geometry.streams[kPositionStream];
        set.buffers[kNormalStream] = geometry.streams[kNormalStream];
        set.buffers[kUvStream] = geometry.streams[kUvStream];
        // The lightmap coordinates, or UV0 in their place: see `GeometrySource::lightmap_uvs`.
        set.buffers[kLightmapUvStream] =
            geometry.lightmap_uvs.is_null() ? geometry.streams[kUvStream] : geometry.lightmap_uvs;
        set.count = kForwardPassStreamCount;
    }
    return set;
}

/// A skinned draw's vertex buffers, each at its own byte offset: the skinning pass's positions and
/// frames at the draw's current window, its previous window for the prepass's motion, and the
/// source's UVs at the mesh's own vertices. Recorded from vertex zero, so none of the windows has
/// to line up with another.
void bind_skinned_streams(rhi::CommandBuffer& commands, const GeometrySource& geometry,
                          FramePipelineKind pipeline, const DrawGeometry& draw,
                          bool variant) noexcept {
    const auto current = static_cast<u64>(draw.vertex_offset);
    const u64 previous =
        draw.has_previous_vertices ? static_cast<u64>(draw.previous_vertex_offset) : current;
    const auto rigid = static_cast<u64>(draw.static_vertex_offset);
    rhi::BufferHandle buffers[kForwardPassStreamCount];
    u64 offsets[kForwardPassStreamCount] = {0, 0, 0, 0};
    buffers[kPositionStream] = draw.skinned_positions;
    offsets[kPositionStream] = current * kPositionStreamStride;
    usize count = 1U;
    if (variant && pipeline != FramePipelineKind::Opaque) {
        buffers[kNormalStream] = draw.skinned_frames;
        offsets[kNormalStream] = current * kNormalStreamStride;
        buffers[kUvStream] = geometry.streams[kUvStream];
        offsets[kUvStream] = rigid * kUvStreamStride;
        buffers[kLightmapUvStream] = draw.skinned_positions;
        offsets[kLightmapUvStream] = previous * kPositionStreamStride;
        count = kForwardPassStreamCount;
    } else if (pipeline == FramePipelineKind::Depth) {
        buffers[kNormalStream] = draw.skinned_frames;
        offsets[kNormalStream] = current * kNormalStreamStride;
        buffers[kPreviousPositionStream] = draw.skinned_positions;
        offsets[kPreviousPositionStream] = previous * kPositionStreamStride;
        count = kDepthPassStreamCount;
    } else if (pipeline != FramePipelineKind::Shadow) {
        buffers[kNormalStream] = draw.skinned_frames;
        offsets[kNormalStream] = current * kNormalStreamStride;
        buffers[kUvStream] = geometry.streams[kUvStream];
        offsets[kUvStream] = rigid * kUvStreamStride;
        buffers[kLightmapUvStream] =
            geometry.lightmap_uvs.is_null() ? geometry.streams[kUvStream] : geometry.lightmap_uvs;
        offsets[kLightmapUvStream] = rigid * kLightmapUvStreamStride;
        count = kForwardPassStreamCount;
    }
    commands.bind_vertex_buffers(0, Span<const rhi::BufferHandle>(buffers, count),
                                 Span<const u64>(offsets, count));
}

/// The caller's pipeline for a skinned draw when it has one, and `standard`, the frame's, when not.
[[nodiscard]] DrawPipelineSelection select_skinned_pipeline(
    const FrameRecorder& recorder, FramePipelineKind kind, const render::DrawItem& item,
    const GpuDrawInstance& instance, rhi::GraphicsPipelineHandle standard) noexcept {
    DrawPipelineSelection candidate;
    if (recorder.draw_pipeline() != nullptr &&
        recorder.draw_pipeline()(kind, item, instance, recorder.draw_pipeline_user(), candidate) &&
        candidate.skinned && !candidate.pipeline.is_null() && !candidate.layout.is_null() &&
        candidate.again_count <= DrawPipelineSelection::kMaxRepeats) {
        return candidate;
    }
    return {standard, recorder.pipelines()->layout(), {}};
}

/// Record one skinned draw through `selected`. False — the draw is
/// skipped and counted — when the pipelines were created without skinned variants, or the draw is
/// not one this path can record: non-indexed, a negative window, or no frames for a pass that
/// shades.
[[nodiscard]] bool record_skinned_draw(FrameRecorder& recorder, rhi::CommandBuffer& commands,
                                       FramePipelineKind pipeline,
                                       const DrawPipelineSelection& selected, u32 index,
                                       const DrawGeometry& draw, DrawBindingState& bound,
                                       rhi::BufferHandle& bound_indices) noexcept {
    const bool shaded = pipeline != FramePipelineKind::Shadow;
    if (selected.pipeline.is_null() || draw.indices.is_null() || draw.vertex_offset < 0 ||
        draw.previous_vertex_offset < 0 || draw.static_vertex_offset < 0 ||
        ((shaded || selected.skinned) && draw.skinned_frames.is_null())) {
        return false;
    }
    bind_draw_pipeline(recorder, commands, selected, bound);
    bind_skinned_streams(commands, recorder.geometry(), pipeline, draw, selected.skinned);
    const DrawPush push{index};
    commands.push_constants(selected.layout, rhi::ShaderStage::Vertex | rhi::ShaderStage::Fragment,
                            0, Span<const u8>(reinterpret_cast<const u8*>(&push), sizeof(push)));
    if (!(draw.indices == bound_indices)) {
        commands.bind_index_buffer(draw.indices, 0, draw.wide_indices);
        bound_indices = draw.indices;
    }
    commands.draw_indexed(draw.index_count, 1, draw.first_index, 0, 0);
    for (u8 repeat = 0; repeat < selected.again_count; ++repeat) {
        bind_draw_pipeline(recorder, commands, repeat_of(selected, repeat), bound);
        commands.draw_indexed(draw.index_count, 1, draw.first_index, 0, 0);
    }
    return true;
}

/// Record one WEAPON VIEW draw through the viewmodel pipeline for this pass — rigid or skinned, as
/// the draw is. False — the draw is skipped and counted — when the pipelines were created without
/// the viewmodel variants (`PipelineSetup::viewmodel`). The caller's `DrawPipelineFn` is not
/// consulted, as it is not for a skinned draw: a material variant's vertex stage projects through
/// the world's rows, and a weapon drawn through them is the weapon in the wall.
[[nodiscard]] bool record_viewmodel_draw(FrameRecorder& recorder, rhi::CommandBuffer& commands,
                                         FramePipelineKind pipeline, const StreamSet& streams,
                                         u32 index, DrawGeometry& draw, DrawBindingState& bound,
                                         rhi::BufferHandle& bound_indices) noexcept {
    const rhi::GraphicsPipelineHandle weapon =
        recorder.pipelines()->viewmodel_pipeline(pipeline, draw.skinned());
    if (weapon.is_null()) {
        return false;
    }
    if (draw.skinned()) {
        const DrawPipelineSelection skinned{weapon, recorder.pipelines()->layout(), {}};
        return record_skinned_draw(recorder, commands, pipeline, skinned, index, draw, bound,
                                   bound_indices);
    }
    // A DEFORMED MESH IN THE PREPASS reads two windows of one stream, as `draw_layer` does for a
    // world draw; everything else reads the streams from their start.
    const bool deformed = pipeline == FramePipelineKind::Depth && draw.has_previous_vertices &&
                          !draw.indices.is_null();
    streams.bind(commands, deformed ? &draw : nullptr);
    const DrawPipelineSelection selected{weapon, recorder.pipelines()->layout(), {}, 0};
    bind_draw_pipeline(recorder, commands, selected, bound);
    const DrawPush push{index};
    commands.push_constants(selected.layout, rhi::ShaderStage::Vertex | rhi::ShaderStage::Fragment,
                            0, Span<const u8>(reinterpret_cast<const u8*>(&push), sizeof(push)));
    if (draw.indices.is_null()) {
        commands.draw(draw.vertex_count, 1, 0, 0);
        return true;
    }
    if (!(draw.indices == bound_indices)) {
        commands.bind_index_buffer(draw.indices, 0, draw.wide_indices);
        bound_indices = draw.indices;
    }
    commands.draw_indexed(draw.index_count, 1, draw.first_index, draw.vertex_offset, 0);
    return true;
}

/// Whether two draws read the same vertices, for draws neither skinned nor deformed.
[[nodiscard]] bool same_rigid_geometry(const DrawGeometry& a, const DrawGeometry& b) noexcept {
    return !a.skinned() && !b.skinned() && !a.has_previous_vertices && !b.has_previous_vertices &&
           a.indices == b.indices && a.wide_indices == b.wide_indices &&
           a.index_count == b.index_count && a.first_index == b.first_index &&
           a.vertex_offset == b.vertex_offset && a.vertex_count == b.vertex_count;
}

/// How many draws from `offset` on are one instanced draw. The records are uploaded in the list's
/// order, so neighbours in it are neighbours in the buffer the vertex stage indexes. The list is
/// left in its order: a run is drawn front to back exactly as its draws were.
[[nodiscard]] u32 instanced_run(const FrameRecorder& recorder, const LayerRange& range, u32 offset,
                                const DrawGeometry& draw) noexcept {
    const GeometrySource& geometry = recorder.geometry();
    const u32 first = range.first + offset;
    const GpuDrawInstance& head = range.instances[first];
    // The flags the walk below decides a draw by, before it asks for a pipeline.
    constexpr u32 kDeciding =
        render::kInstanceCastsShadow | render::kInstanceViewmodel | render::kInstanceShadowOnly;
    u32 run = 1;
    while (offset + run < range.count) {
        const u32 next = first + run;
        const GpuDrawInstance& record = range.instances[next];
        DrawGeometry candidate;
        if (!render::draws_can_merge(range.items[first], range.items[next]) ||
            record.material != head.material || ((record.flags ^ head.flags) & kDeciding) != 0U ||
            !recorder.in_drawn_view(record.instance_slot) ||
            !geometry.geometry(range.items[next], record, geometry.user, candidate) ||
            !same_rigid_geometry(draw, candidate)) {
            break;
        }
        ++run;
    }
    return run;
}

/// Issue one rigid call of `run` instances whose first record is `index`.
void record_rigid_call(FrameRecorder& recorder, rhi::CommandBuffer& commands,
                       rhi::PipelineLayoutHandle layout, u32 index, u32 run,
                       const DrawGeometry& draw, rhi::BufferHandle& bound_indices) noexcept {
    const DrawPush push{index};
    commands.push_constants(layout, rhi::ShaderStage::Vertex | rhi::ShaderStage::Fragment, 0,
                            Span<const u8>(reinterpret_cast<const u8*>(&push), sizeof(push)));
    ++recorder.mutable_report().draw_calls;
    if (draw.indices.is_null()) {
        commands.draw(draw.vertex_count, run, 0, 0);
        return;
    }
    if (!(draw.indices == bound_indices)) {
        commands.bind_index_buffer(draw.indices, 0, draw.wide_indices);
        bound_indices = draw.indices;
    }
    commands.draw_indexed(draw.index_count, run, draw.first_index, draw.vertex_offset, 0);
}

/// Whether a draw belongs to the pass at all.
[[nodiscard]] bool drawn_in(FramePipelineKind pipeline, u32 flags) noexcept {
    return pipeline == FramePipelineKind::Shadow ? (flags & render::kInstanceCastsShadow) != 0U
                                                 : (flags & render::kInstanceShadowOnly) == 0U;
}

/// Add `run` draws of a pass to the triangles of the frame's shadow maps, if it is one of those.
void count_shadow_triangles(FrameRecorder& recorder, FramePipelineKind pipeline,
                            const DrawGeometry& draw, u32 run) noexcept {
    if (pipeline == FramePipelineKind::Shadow) {
        const u32 corners = draw.indices.is_null() ? draw.vertex_count : draw.index_count;
        recorder.mutable_report().shadow_triangles += u64{corners / 3U} * run;
    }
}

/// One geometry pass: bind the state, walk the draws, draw what has geometry.
void draw_items(FrameRecorder& recorder, const PassContext& context, FramePipelineKind pipeline,
                Span<const render::DrawItem> items, u32& counter) noexcept {
    const GeometrySource& geometry = recorder.geometry();
    const LayerRange range = range_of(*recorder.assembly(), items);
    if (range.count == 0) {
        return;
    }
    rhi::CommandBuffer& commands = *context.commands;
    const rhi::GraphicsPipelineHandle pass_pipeline = recorder.pipelines()->pipeline(pipeline);
    recorder.bindings()->bind_lit(commands, pass_pipeline);
    DrawBindingState bound{pass_pipeline, recorder.pipelines()->layout(), {}};

    // THREE STREAMS FOR THE DEPTH PASS, NOT ONE — position, the packed normal, and the previous
    // positions per-object motion is derived from (the position stream again, for a rigid mesh).
    //
    // A REGRESSION FIXED HERE RATHER THAN WORKED AROUND, and it was three commits old when M11.c
    // task 3.7 found it. `6514c3d` ("Execute temporal anti-aliasing in frame pipeline") gave the
    // prepass a normal and a velocity output, so `cyDepthVertex` began reading `NORMAL` and
    // `create_geometry_pipeline` began declaring `depth_only ? 2U : 3U` vertex bindings — and this
    // line, untouched since M8.c, kept binding ONE buffer for the depth pass. Every depth draw
    // since then has fetched attribute 1 from a binding nothing was bound to: two validation
    // errors per draw, 776 of them in a `render.pipeline` run, which is why that suite has been
    // red in this tree since 20 September while the binary built on the 19th still passes.
    // The number here is the pipeline's own, so the two cannot disagree again.
    const bool depth_only = pipeline == FramePipelineKind::Depth;
    const StreamSet streams = streams_for(geometry, pipeline);
    streams.bind(commands, nullptr);
    // A MATERIAL VARIANT THAT ASKS FOR STREAMS READS THE FORWARD ONES, whatever the pass: a graph
    // vertex program may read the UVs, and it derives its previous position by evaluating the
    // graph at the previous time rather than from `kPreviousPositionStream`.
    const StreamSet forward = streams_for(geometry, FramePipelineKind::Opaque);
    usize forward_bound = 0;

    rhi::BufferHandle bound_indices;
    bool offsets_moved = false;
    for (u32 offset = 0; offset < range.count; ++offset) {
        const u32 index = range.first + offset;
        if (!drawn_in(pipeline, range.instances[index].flags) ||
            !recorder.in_drawn_view(range.instances[index].instance_slot)) {
            continue;
        }
        DrawGeometry draw;
        if (!geometry.geometry(range.items[index], range.instances[index], geometry.user, draw)) {
            ++recorder.mutable_report().skipped_draws;
            continue;
        }
        // THE WEAPON VIEW'S DRAWS, through its own pipelines in every pass but the shadow one —
        // which projects from the light, so a weapon that casts casts from where it is in the
        // world. The streams are rebound before the next draw, as after a skinned one.
        if ((range.instances[index].flags & render::kInstanceViewmodel) != 0U &&
            pipeline != FramePipelineKind::Shadow) {
            if (record_viewmodel_draw(recorder, commands, pipeline, streams, index, draw, bound,
                                      bound_indices)) {
                ++counter;
                ++recorder.mutable_report().viewmodel_draws;
            } else {
                ++recorder.mutable_report().skipped_draws;
            }
            offsets_moved = true;
            forward_bound = 0;
            continue;
        }
        if (draw.skinned()) {
            // ITS OWN BUFFERS AND ITS OWN PIPELINE, and the pass's streams are rebound before the
            // next rigid or variant draw: a skinned draw leaves other buffers at bindings 0 and 1.
            const DrawPipelineSelection skinned = select_skinned_pipeline(
                recorder, pipeline, range.items[index], range.instances[index],
                recorder.pipelines()->skinned_pipeline(pipeline));
            if (record_skinned_draw(recorder, commands, pipeline, skinned, index, draw, bound,
                                    bound_indices)) {
                ++counter;
                ++recorder.mutable_report().skinned_draws;
                count_shadow_triangles(recorder, pipeline, draw, 1U);
            } else {
                ++recorder.mutable_report().skipped_draws;
            }
            offsets_moved = true;
            forward_bound = 0;
            continue;
        }
        DrawPipelineSelection selected;
        if (!select_draw_pipeline(recorder, pipeline, range.items[index], range.instances[index],
                                  selected)) {
            ++recorder.mutable_report().skipped_draws;
            continue;
        }
        if (selected.vertex_streams != 0) {
            if (forward_bound != selected.vertex_streams) {
                StreamSet requested = forward;
                requested.count = selected.vertex_streams;
                requested.bind(commands, nullptr);
                forward_bound = selected.vertex_streams;
                offsets_moved = false;
            }
        } else {
            // A DEFORMED MESH IN THE PREPASS reads two windows of one stream; everything else reads
            // the streams from their start, as it always did. See `StreamSet::bind`.
            const bool deformed =
                depth_only && draw.has_previous_vertices && !draw.indices.is_null();
            if (deformed || offsets_moved || forward_bound != 0) {
                streams.bind(commands, deformed ? &draw : nullptr);
                offsets_moved = deformed;
                forward_bound = 0;
            }
        }
        bind_draw_pipeline(recorder, commands, selected, bound);
        const u32 run = selected.instanced && recorder.instancing()
                            ? instanced_run(recorder, range, offset, draw)
                            : 1U;
        record_rigid_call(recorder, commands, selected.layout, index, run, draw, bound_indices);
        for (u8 repeat = 0; repeat < selected.again_count; ++repeat) {
            bind_draw_pipeline(recorder, commands, repeat_of(selected, repeat), bound);
            record_rigid_call(recorder, commands, selected.layout, index, run, draw, bound_indices);
        }
        count_shadow_triangles(recorder, pipeline, draw, run);
        counter += run;
        offset += run - 1U;
    }
}

void draw_layer(FrameRecorder& recorder, const PassContext& context, FramePipelineKind pipeline,
                render::SortLayer layer, u32& counter) noexcept {
    draw_items(recorder, context, pipeline, recorder.assembly()->layer(layer), counter);
}

// --- The callbacks -------------------------------------------------------------------------

/// Stage 1. The transfer `ForwardFrame` declared and nobody recorded.
///
/// The frame's own `lights` and `draw_instances` are graph-owned, device-local and declared
/// `Access::TransferWrite` here; the ring is host-visible. So this is the copy, and the barrier the
/// graph derived around it now guards a transfer that happens.
void record_prepare(const PassContext& context, void* user) noexcept {
    FrameRecorder& recorder = *recorder_of(user);
    const FrameResources& resources = recorder.assembly()->resources();
    const FrameBindings& bindings = *recorder.bindings();

    struct Transfer {
        ResourceId destination = kInvalidResource;
        rhi::BufferHandle source;
        u64 bytes = 0;
    };
    const Transfer transfers[] = {
        {resources.lights, bindings.staged_lights(), bindings.staged_light_bytes()},
        {resources.draw_instances, bindings.staged_draws(), bindings.staged_draw_bytes()},
    };
    for (const Transfer& transfer : transfers) {
        if (transfer.destination == kInvalidResource || transfer.bytes == 0 ||
            transfer.source.is_null()) {
            continue;
        }
        const rhi::BufferHandle destination = context.executor->buffer(transfer.destination);
        if (destination.is_null()) {
            continue;
        }
        rhi::BufferCopy region;
        region.size = transfer.bytes;
        context.commands->copy_buffer(transfer.source, destination,
                                      Span<const rhi::BufferCopy>(&region, 1));
        recorder.mutable_report().uploaded_bytes += transfer.bytes;
    }
    record_extensions(recorder, context, FramePassKind::Prepare, 0, 0, false);
    ++recorder.mutable_report().passes;
}

void record_depth_prepass(const PassContext& context, void* user) noexcept {
    FrameRecorder& recorder = *recorder_of(user);
    FrameAssembly& assembly = *recorder.assembly();
    const FrameResources& resources = assembly.resources();
    // The SCENE's extent: the render extent, below the output when a temporal upscaler reconstructs
    // one from the other.
    const u32 width = assembly.render_width();
    const u32 height = assembly.render_height();

    rhi::RenderingInfo info;
    info.render_area = rhi::Rect2D{0, 0, width, height};
    info.depth_attachment = depth_attachment(*context.executor, resources.depth, true);
    rhi::RenderAttachment colors[2];
    u32 color_count = 0;
    if (resources.normal_roughness != kInvalidResource) {
        colors[color_count++] =
            color_attachment(*context.executor, resources.normal_roughness, true);
    }
    if (resources.velocity != kInvalidResource) {
        colors[color_count++] = color_attachment(*context.executor, resources.velocity, true);
    }
    info.color_attachments = Span<const rhi::RenderAttachment>(colors, color_count);
    context.commands->begin_rendering(info);
    set_full_viewport(*context.commands, width, height);
    bind_frame_sets(*context.commands, *recorder.pipelines(), *recorder.bindings(),
                    FramePipelineKind::Depth);
    draw_layer(recorder, context, FramePipelineKind::Depth, render::SortLayer::Opaque,
               recorder.mutable_report().prepass_draws);
    record_extensions(recorder, context, FramePassKind::DepthPrepass, width, height, true);
    context.commands->end_rendering();
    ++recorder.mutable_report().passes;
}

void set_tile(rhi::CommandBuffer& commands, const rhi::Rect2D& tile) noexcept {
    commands.set_viewport(rhi::Viewport{static_cast<f32>(tile.x), static_cast<f32>(tile.y),
                                        static_cast<f32>(tile.width), static_cast<f32>(tile.height),
                                        0.0F, 1.0F});
    commands.set_scissor(tile);
}

/// The sun's map, and with a `SunShadowAtlas` its cascades beside it, in one pass.
void record_shadow(const PassContext& context, void* user) noexcept {
    FrameRecorder& recorder = *recorder_of(user);
    const bool atlas = recorder.sun_atlas();
    rhi::RenderAttachment color =
        color_attachment(*context.executor, recorder.shadow_color(), true);
    color.clear.color[0] = 0.0F;
    rhi::RenderingInfo info;
    info.render_area = atlas
                           ? rhi::Rect2D{0, 0, kSunAtlasWidth, kSunAtlasHeight}
                           : rhi::Rect2D{0, 0, recorder.shadow_extent(), recorder.shadow_extent()};
    info.color_attachments = Span<const rhi::RenderAttachment>(&color, 1);
    if (recorder.shadow_color() == recorder.shadow_depth()) {
        info.color_attachments = {};
    }
    info.depth_attachment = depth_attachment(*context.executor, recorder.shadow_depth(), true);
    context.commands->begin_rendering(info);
    set_tile(*context.commands, atlas ? sun_world_tile(true) : info.render_area);
    bind_frame_sets(*context.commands, *recorder.pipelines(), *recorder.bindings(),
                    FramePipelineKind::Shadow);
    u32& draws = recorder.mutable_report().sun_shadow_draws;
    recorder.draw_sun_world(true);
    draw_layer(recorder, context, FramePipelineKind::Shadow, render::SortLayer::Opaque, draws);
    draw_items(recorder, context, FramePipelineKind::Shadow, recorder.assembly()->unseen_casters(),
               draws);
    recorder.draw_sun_world(false);
    for (u32 cascade = 0; cascade < recorder.sun_cascades(); ++cascade) {
        set_tile(*context.commands, sun_cascade_tile(cascade));
        recorder.draw_sun_cascade(context, cascade);
    }
    context.commands->end_rendering();
    ++recorder.mutable_report().passes;
}

void record_opaque(const PassContext& context, void* user) noexcept {
    FrameRecorder& recorder = *recorder_of(user);
    FrameAssembly& assembly = *recorder.assembly();
    const FrameResources& resources = assembly.resources();
    // The SCENE's extent: the render extent, below the output when a temporal upscaler reconstructs
    // one from the other.
    const u32 width = assembly.render_width();
    const u32 height = assembly.render_height();

    rhi::RenderAttachment color = color_attachment(*context.executor, resources.color, true);
    if (recorder.black_background()) {
        std::fill_n(color.clear.color, 3, 0.0F);
    }
    rhi::RenderingInfo info;
    info.render_area = rhi::Rect2D{0, 0, width, height};
    info.color_attachments = Span<const rhi::RenderAttachment>(&color, 1);
    // Loaded, not cleared: the prepass wrote it and the opaque pass compares EQUAL against it.
    info.depth_attachment = depth_attachment(*context.executor, resources.depth, false);
    context.commands->begin_rendering(info);
    set_full_viewport(*context.commands, width, height);
    bind_frame_sets(*context.commands, *recorder.pipelines(), *recorder.bindings(),
                    FramePipelineKind::Opaque);
    draw_layer(recorder, context, FramePipelineKind::Opaque, render::SortLayer::Opaque,
               recorder.mutable_report().opaque_draws);
    record_extensions(recorder, context, FramePassKind::Opaque, width, height, true);
    context.commands->end_rendering();
    ++recorder.mutable_report().passes;
}

void record_transparent(const PassContext& context, void* user) noexcept {
    FrameRecorder& recorder = *recorder_of(user);
    FrameAssembly& assembly = *recorder.assembly();
    const FrameResources& resources = assembly.resources();
    // The SCENE's extent: the render extent, below the output when a temporal upscaler reconstructs
    // one from the other.
    const u32 width = assembly.render_width();
    const u32 height = assembly.render_height();

    const rhi::RenderAttachment color = color_attachment(*context.executor, resources.color, false);
    rhi::RenderingInfo info;
    info.render_area = rhi::Rect2D{0, 0, width, height};
    info.color_attachments = Span<const rhi::RenderAttachment>(&color, 1);
    info.depth_attachment = depth_attachment(*context.executor, resources.depth, false);
    context.commands->begin_rendering(info);
    set_full_viewport(*context.commands, width, height);
    // With no transparent pipeline the opaque one stands in for the bind point: the extensions
    // below still read the frame's sets 0 and 1 at the graphics bind point.
    const bool transparent =
        !recorder.pipelines()->pipeline(FramePipelineKind::Transparent).is_null();
    bind_frame_sets(*context.commands, *recorder.pipelines(), *recorder.bindings(),
                    transparent ? FramePipelineKind::Transparent : FramePipelineKind::Opaque);
    if (transparent) {
        draw_layer(recorder, context, FramePipelineKind::Transparent,
                   render::SortLayer::Transparent, recorder.mutable_report().transparent_draws);
    }
    // THE PARTICLE RENDERER'S SEAM. `vfx-system` wants particles composited after the transparent
    // draws and before the tonemap, which is exactly here.
    record_extensions(recorder, context, FramePassKind::Transparent, width, height, true);
    context.commands->end_rendering();
    ++recorder.mutable_report().passes;
}

/// Stage 10. Reproject the last completed history and write this frame's history image.
void record_temporal(const PassContext& context, void* user) noexcept {
    FrameRecorder& recorder = *recorder_of(user);
    FrameAssembly& assembly = *recorder.assembly();
    const FrameResources& resources = assembly.resources();
    const AssemblyDescription& description = assembly.description();
    FrameBindings& bindings = *recorder.bindings();

    if (Status bound = bindings.bind_temporal(context.executor->view(resources.color),
                                              context.executor->view(resources.temporal_previous),
                                              context.executor->view(resources.velocity),
                                              context.executor->view(resources.depth));
        !bound) {
        return;
    }
    const rhi::RenderAttachment color =
        color_attachment(*context.executor, resources.temporal_history, true);
    rhi::RenderingInfo info;
    info.render_area = rhi::Rect2D{0, 0, description.width, description.height};
    info.color_attachments = Span<const rhi::RenderAttachment>(&color, 1);
    context.commands->begin_rendering(info);
    set_full_viewport(*context.commands, description.width, description.height);
    bind_frame_sets(*context.commands, *recorder.pipelines(), bindings,
                    FramePipelineKind::Temporal);
    context.commands->draw(3, 1, 0, 0);
    record_extensions(recorder, context, FramePassKind::Temporal, description.width,
                      description.height, true);
    context.commands->end_rendering();
    ++recorder.mutable_report().temporal_resolves;
    ++recorder.mutable_report().passes;
}

/// Stage 11. `cy/fullscreen.slang`'s own resolve, straight into the frame's output.
void record_post_process(const PassContext& context, void* user) noexcept {
    FrameRecorder& recorder = *recorder_of(user);
    FrameAssembly& assembly = *recorder.assembly();
    const FrameResources& resources = assembly.resources();
    const AssemblyDescription& description = assembly.description();
    FrameBindings& bindings = *recorder.bindings();

    // The scene colour is a transient the graph realised a moment ago, so its view cannot be named
    // before this point. That is why the pass set is written here and the view set is written in
    // `upload`.
    // Whichever scene-referred stage ran last — the shading target, the temporal history or the
    // bloomed colour — which the frame threads through its post chain and publishes here.
    const ResourceId source = resources.post_source;
    if (Status bound = bindings.bind_scene_color(context.executor->view(source)); !bound) {
        return;
    }
    const rhi::RenderAttachment color = color_attachment(*context.executor, resources.output, true);
    rhi::RenderingInfo info;
    info.render_area = rhi::Rect2D{0, 0, description.width, description.height};
    info.color_attachments = Span<const rhi::RenderAttachment>(&color, 1);
    context.commands->begin_rendering(info);
    set_full_viewport(*context.commands, description.width, description.height);
    bind_frame_sets(*context.commands, *recorder.pipelines(), bindings, FramePipelineKind::Resolve);
    // One oversized triangle, its positions derived from `SV_VertexID`. No vertex buffer, which is
    // why this pipeline has no vertex bindings at all.
    context.commands->draw(3, 1, 0, 0);
    record_extensions(recorder, context, FramePassKind::PostProcess, description.width,
                      description.height, true);
    context.commands->end_rendering();
    ++recorder.mutable_report().passes;
}

}  // namespace

i32 bind_draw_positions(rhi::CommandBuffer& commands, const GeometrySource& geometry,
                        const DrawGeometry& draw) noexcept {
    if (!draw.skinned()) {
        const u64 offset = 0;
        commands.bind_vertex_buffers(
            0, Span<const rhi::BufferHandle>(&geometry.streams[kPositionStream], 1),
            Span<const u64>(&offset, 1));
        return draw.vertex_offset;
    }
    const u64 offset =
        static_cast<u64>(draw.vertex_offset < 0 ? 0 : draw.vertex_offset) * kPositionStreamStride;
    commands.bind_vertex_buffers(0, Span<const rhi::BufferHandle>(&draw.skinned_positions, 1),
                                 Span<const u64>(&offset, 1));
    return 0;
}

Status FrameRecorder::initialize(FramePipelines& pipelines, FrameBindings& bindings) noexcept {
    if (!pipelines.ready()) {
        return fail(ErrorCode::InvalidArgument, "frame recorder: the pipelines are not ready");
    }
    if (!bindings.ready()) {
        return fail(ErrorCode::InvalidArgument, "frame recorder: the bindings are not ready");
    }
    pipelines_ = &pipelines;
    bindings_ = &bindings;
    return ok();
}

void FrameRecorder::draw_spot_shadow(const PassContext& context, u32 view) noexcept {
    spot_shadow_ = view;
    if (draw_shadow_view(context, bindings_->spot_shadow_sets(view), report_.spot_shadow_draws)) {
        draw_items(*this, context, FramePipelineKind::Shadow, assembly_->spot_casters(),
                   report_.spot_shadow_draws);
    }
    spot_shadow_ = kNoShadowView;
}

void FrameRecorder::draw_sun_cascade(const PassContext& context, u32 cascade) noexcept {
    sun_cascade_ = cascade;
    (void)draw_shadow_view(context, bindings_->sun_cascade_sets(cascade),
                           report_.sun_cascade_draws);
    sun_cascade_ = kNoShadowView;
}

bool FrameRecorder::draw_shadow_view(const PassContext& context,
                                     Span<const rhi::DescriptorSetHandle> sets,
                                     u32& draws) noexcept {
    if (sets.empty()) {
        return false;
    }
    context.commands->bind_graphics_pipeline(pipelines_->pipeline(FramePipelineKind::Shadow));
    context.commands->bind_descriptor_sets(pipelines_->layout(), 0, sets);
    draw_layer(*this, context, FramePipelineKind::Shadow, render::SortLayer::Opaque, draws);
    draw_items(*this, context, FramePipelineKind::Shadow, assembly_->unseen_casters(), draws);
    return true;
}

Status FrameRecorder::add_extension(const PassExtension& extension) noexcept {
    if (extension.record == nullptr || extension.kind == FramePassKind::Count) {
        return fail(ErrorCode::InvalidArgument,
                    "frame recorder: an extension needs a stage and a "
                    "callback");
    }
    if (extension_count_ >= kMaxPassExtensions) {
        return fail(ErrorCode::OutOfRange, "frame recorder: too many pass extensions");
    }
    extensions_[extension_count_++] = extension;
    return ok();
}

Status FrameRecorder::bind(FrameAssembly& assembly) noexcept {
    if (pipelines_ == nullptr || bindings_ == nullptr) {
        return fail(ErrorCode::Unavailable, "frame recorder: not initialized");
    }
    if (!geometry_.complete()) {
        return fail(ErrorCode::InvalidArgument,
                    "frame recorder: the geometry source has no streams or no lookup — the mesh "
                    "table is the caller's and this layer holds no copy of it");
    }
    const AssemblyDescription& description = assembly.description();
    if (description.color_format != pipelines_->setup().color_format ||
        description.depth_format != pipelines_->setup().depth_format) {
        return fail(ErrorCode::InvalidArgument,
                    "frame recorder: the pipelines were created for different attachment formats "
                    "than the frame declares");
    }
    const PostChainConfig& post = description.post;
    const bool wants_velocity =
        post.temporal_antialiasing || post.temporal_upscaling || post.motion_blur;
    const bool wants_normal = wants_velocity || post.ambient_occlusion ||
                              post.screen_space_reflections || description.normal_prepass;
    if (pipelines_->setup().prepass_normal != wants_normal ||
        pipelines_->setup().prepass_velocity != wants_velocity) {
        return fail(ErrorCode::InvalidArgument,
                    "frame recorder: the depth pipeline attachments do not match the frame's "
                    "derived prepass mode");
    }
    if (post.bloom && bloom_ == nullptr) {
        return fail(ErrorCode::InvalidArgument,
                    "frame recorder: the post chain has bloom in it and no BloomRenderer is "
                    "attached — its passes would be declared and the post-process would read a "
                    "target nothing wrote");
    }
    if (bloom_ != nullptr) {
        bloom_->set_settings(description.bloom);
        bloom_->reset_report();
    }
    if (pipelines_->setup().sample_count != 1) {
        return fail(ErrorCode::NotImplemented,
                    "frame recorder: multisampled frames are not recorded by this layer — the "
                    "shading target would be `color_multisampled` and the resolve a second pass");
    }
    assembly_ = &assembly;
    reset_report();
    return ok();
}

FrameSinks FrameRecorder::sinks() noexcept {
    FrameSinks sinks;
    const auto attach = [&](FramePassKind kind, RecordFn function) noexcept {
        sinks.passes[static_cast<usize>(kind)] = FramePassCallback{function, this};
    };
    attach(FramePassKind::Prepare, &record_prepare);
    if (shadow_color_ != kInvalidResource && shadow_depth_ != kInvalidResource) {
        attach(FramePassKind::Shadow, &record_shadow);
    }
    attach(FramePassKind::DepthPrepass, &record_depth_prepass);
    attach(FramePassKind::Opaque, &record_opaque);
    attach(FramePassKind::Transparent, &record_transparent);
    attach(FramePassKind::Temporal, &record_temporal);
    if (bloom_ != nullptr && assembly_ != nullptr) {
        sinks.passes[static_cast<usize>(FramePassKind::Bloom)] =
            bloom_->sink(assembly_->frame().bloom());
    }
    attach(FramePassKind::PostProcess, &record_post_process);
    return sinks;
}

FrameUpload upload_for(const FrameAssembly& assembly, const AssemblyReport& report,
                       const Mat4& relative_to_clip, const Mat4& relative_to_view,
                       Span<const InstanceTransform> instances, const GlobalsData& globals,
                       const u32 material_offsets[4]) noexcept {
    const AssemblyDescription& description = assembly.description();
    const ClusterAssignment& clusters = assembly.clusters();

    // THE SCENE'S EXTENT, which every quantity below is in pixels of: the jitter is a fraction of a
    // rendered pixel, the shaders' extent is the target they draw into, and the cluster grid tiles
    // it. The render extent, which is the output's unless a temporal upscaler reconstructs one.
    const u32 width = assembly.render_width();
    const u32 height = assembly.render_height();

    FrameUpload upload;
    upload.globals = globals;
    Mat4 jittered = relative_to_clip;
    if (width > 0 && height > 0) {
        const f32 x = report.jitter.x * 2.0F / static_cast<f32>(width);
        const f32 y = report.jitter.y * 2.0F / static_cast<f32>(height);
        for (Vec4& column : jittered.columns) {
            column.x += x * column.w;
            column.y += y * column.w;
        }
    }
    write_rows(jittered, upload.view.relative_to_clip);
    write_rows(previous_camera_relative_to_clip(assembly.temporal()),
               upload.view.previous_relative_to_clip);
    write_rows(relative_to_view, upload.view.relative_to_view);
    const Vec3 ambient = assembly.sky_irradiance();
    upload.view.ambient_and_occlusion[0] = ambient.x;
    upload.view.ambient_and_occlusion[1] = ambient.y;
    upload.view.ambient_and_occlusion[2] = ambient.z;
    upload.view.ambient_and_occlusion[3] = 1.0F;
    upload.view.extent_and_inverse[0] = static_cast<f32>(width);
    upload.view.extent_and_inverse[1] = static_cast<f32>(height);
    upload.view.extent_and_inverse[2] = width == 0 ? 0.0F : 1.0F / static_cast<f32>(width);
    upload.view.extent_and_inverse[3] = height == 0 ? 0.0F : 1.0F / static_cast<f32>(height);

    // The grid is copied field for field rather than translated: `ClusterGrid` is asserted in
    // forward/cluster.h to BE `cy/cluster.slang`'s struct, so a translation here would be a second
    // description of one layout. It is rebuilt from the description rather than read off the
    // assembly because the assembly keeps its grid private — and `make_cluster_grid` is a pure
    // function of the same four numbers, so the two cannot disagree.
    ClusterGrid grid;
    if (Expected<ClusterGrid, Error> made = make_cluster_grid(
            description.clusters, width, height, description.near_plane, description.far_plane);
        made.has_value()) {
        grid = *made;
    }
    upload.view.cluster_dimensions[0] = grid.dimensions[0];
    upload.view.cluster_dimensions[1] = grid.dimensions[1];
    upload.view.cluster_dimensions[2] = grid.dimensions[2];
    upload.view.max_elements_per_cluster = grid.max_elements_per_cluster;
    upload.view.near_plane = grid.near_plane;
    upload.view.far_plane = grid.far_plane;
    upload.view.slice_scale = grid.slice_scale;
    upload.view.slice_bias = grid.slice_bias;

    upload.view.counts[0] = report.lights;
    upload.view.counts[1] = kMaterialBlockBytes / 4U;
    upload.view.counts[2] = kClusterElementTypeCount;
    upload.view.counts[3] = clusters.headers.empty() ? 0U : 1U;
    for (u32 index = 0; index < 4U; ++index) {
        upload.view.material_offsets[index] = material_offsets[index];
    }
    // `upload.view.material_textures` IS DELIBERATELY NOT AN ARGUMENT HERE. It keeps its default of
    // `kNoMaterialTexture`, so every caller written before M11.c task 3.7 uploads the frame it
    // always uploaded and the shader samples nothing. A caller that has made textures resident
    // writes the field on the returned upload and calls `FrameBindings::set_material_textures`;
    // adding a fifth argument would have made every existing caller pass something it has no answer
    // for, which is how a sentinel becomes a zero somebody guessed.
    const HistoryResource* history = assembly.temporal().history(HistoryId{0});
    upload.view.temporal_feedback[0] =
        history != nullptr && history->valid && !report.temporal_invalidated ? 1.0F : 0.0F;
    upload.view.temporal_feedback[1] = 0.9F;
    upload.view.temporal_jitter[0] = report.jitter.x;
    upload.view.temporal_jitter[1] = report.jitter.y;
    upload.view.temporal_jitter[2] = assembly.temporal().jitter().previous().x;
    upload.view.temporal_jitter[3] = assembly.temporal().jitter().previous().y;

    // PER-OBJECT MOTION'S TWO INPUTS, both already held by the temporal framework: how far the
    // camera moved, which rebases last frame's camera-relative rows, and whether history survived.
    // A camera that turned fast drops what is kept of the picture, and still sees the same things
    // where they were: without their motion, the hero it turns about was blurred with the ground.
    upload.camera_motion = assembly.temporal().view().camera_position -
                           assembly.temporal().previous_view().camera_position;
    upload.motion_cut =
        report.temporal_invalidated && report.temporal_cause != TemporalInvalidation::Surfaces;

    upload.lights = assembly.lights();
    // THE DIRECTIONAL LIGHTS BY NAME, so the forward pass does not walk every light for them. More
    // than the block names leaves the walk, which shades the same lights in the same order.
    u32 directional = 0;
    for (u32 index = 0; index < upload.lights.size(); ++index) {
        if (upload.lights[index].kind != kGpuLightDirectional) {
            continue;
        }
        if (directional < kMaxListedDirectionalLights) {
            upload.view.directional_lights[directional] = index;
        }
        ++directional;
    }
    if (directional <= kMaxListedDirectionalLights) {
        upload.view.directional_lights[3] = kDirectionalListed | directional;
    }
    upload.cluster_headers = clusters.headers.span();
    upload.cluster_indices = clusters.indices.span();
    upload.draws = assembly.draws().instances.span();
    upload.instances = instances;
    upload.materials = assembly.materials().bytes();
    return upload;
}

}  // namespace cy::rendering::pipeline
