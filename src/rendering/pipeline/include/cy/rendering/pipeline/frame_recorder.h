#pragma once
// THE RECORD CALLBACKS `FrameSinks` HAS BEEN WAITING FOR. M8.c tasks 1b.1 and 1b.2.
//
// ================================================================================================
// THIS IS THE FILE THE MILESTONE IS ABOUT
// ================================================================================================
//
// `FrameSinks::passes` is a callback per stage and `ForwardFrame` is explicit that a stage with
// none "is declared and records nothing, which is a legitimate frame and what a structural test
// wants". Every caller in the tree wanted the structural frame, so the engine had a frame nothing
// drew into. `FrameRecorder::sinks()` returns that struct with real callbacks in it.
//
// What each one does, and why it is the shape it is:
//
//   Prepare        Copies the ring's lights and draw records into the frame's OWN buffers.
//                  `ForwardFrame` calls that pass "the only pass that writes them" and declares
//                  `Access::TransferWrite` on both; a caller that recorded nothing left the
//                  transfer barrier around a transfer that never happened.
//   DepthPrepass   The opaque draws, depth written and compared GreaterOrEqual, plus normal and
//                  camera motion outputs when the derived prepass mode requests them.
//   Opaque         The same draws, three streams, depth compared EQUAL and not written, shaded
//                  against the cluster's light list and the GPU material table.
//   Transparent    The transparent layer, back to front as the sort produced it, alpha blended,
//                  depth tested and not written.
//   Bloom          `BloomRenderer`'s chain, when one is attached with `set_bloom`.
//   PostProcess    `cy/fullscreen.slang`'s own resolve: exposure, tonemap, straight into the
//                  frame's output. That is the pass that makes the frame's colour visible, and it
//                  is the standard library's own entry point rather than a copy of it.
//
// ================================================================================================
// WHAT IT DOES NOT OWN, AND THE SEAM EACH ABSENCE LEAVES
// ================================================================================================
//
// **Geometry.** `GeometrySource` below is what a caller fills: three stream buffers (and the
// lightmap coordinates when it has them), an index
// buffer and a per-draw lookup. The mesh table is the render server's, and this module holds no
// copy of it for the same reason `FrameAssembly` holds none.
//
// **The sky, the screen-space passes and the interface.** Those stages are declared by the frame
// and left to whoever owns them. `PassExtension` is how a consumer attaches to one — task 1b.4's
// particle renderer is the first, and it reaches the frame through this seam rather than through a
// second frame of its own.
//
// ================================================================================================
// A REFUSAL RATHER THAN A WRONG DRAW
// ================================================================================================
//
// `bind()` fails when the frame's derived prepass mode wants attachments the depth pipeline was not
// created with, or when the frame is multisampled and the pipelines are not. Both would be a
// dynamic-rendering format mismatch — a validation error at draw time, from a pipeline created a
// hundred frames earlier. Creating the missing pipeline here instead is the thing `shader-system`
// forbids outright: "blocking the frame to compile a pipeline state SHALL NOT occur in shipping
// builds".

#include <cy/backends/rhi/device.h>
#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/rendering/assembly/frame_assembly.h>
#include <cy/rendering/pipeline/frame_bindings.h>
#include <cy/rendering/pipeline/frame_pipelines.h>

namespace cy::rendering::pipeline {

// The assembly's own vocabulary, brought in by name rather than by a `using namespace`: these four
// are what this file is about, and anything else from that module would be a dependency this layer
// has not admitted to.
using assembly::AssemblyDescription;
using assembly::AssemblyReport;
using assembly::FrameAssembly;
using assembly::FrameSinks;

/// Where one draw's indices and vertices are. Returned by the caller's lookup.
struct DrawGeometry {
    /// Null for a non-indexed draw, in which case `vertex_count` is what is drawn.
    rhi::BufferHandle indices;
    bool wide_indices = false;
    u32 index_count = 0;
    u32 first_index = 0;
    i32 vertex_offset = 0;
    u32 vertex_count = 0;
    /// Where LAST FRAME'S vertices of this draw begin in the same streams, for a mesh deformed on
    /// the device — `skinning::SkinPass::previous_vertex_offset()`, the other half of its
    /// double-buffered output. The depth prepass reads them as `kPreviousPositionStream` and
    /// derives the draw's motion from them, which is `temporal-rendering`'s "skinned motion is
    /// correct without extra work": the previous pose is already stored and this names it.
    ///
    /// FALSE, THE DEFAULT, IS A RIGID MESH: the previous positions are the current ones, the
    /// position stream bound a second time, and the motion is the placement's alone. Appended, so
    /// a brace-initialised lookup written before it keeps its meaning. Read for INDEXED draws: a
    /// non-indexed draw is recorded from vertex zero and has no offset to move.
    bool has_previous_vertices = false;
    i32 previous_vertex_offset = 0;
    /// A SKINNED DRAW, whose position and normal-tangent streams are the skinning pass's own output
    /// buffers rather than the source's — `skinning::SkinnedScene`. When set, `vertex_offset` and
    /// `previous_vertex_offset` are vertex indices INTO THESE BUFFERS, the frame is bound as the
    /// `Rgba16Snorm` `render::PackedNormalTangent` the pass wrote, and the draw binds the frame's
    /// skinned pipelines (`FramePipelines::skinned_pipeline`); the UVs, which skinning does not
    /// touch, are read from the source's streams at `static_vertex_offset`. Each binding carries
    /// its own byte offset and the draw is recorded from vertex zero, so the two vertex ranges
    /// never have to coincide. Indexed draws only, and of the caller's `DrawPipelineFn` only a
    /// pipeline made for skinned draws is taken (`DrawPipelineSelection::skinned`): any other
    /// variant's vertex stage reads the rigid frame encoding.
    ///
    /// NULL, THE DEFAULT, IS EVERY DRAW BEFORE SKINNED DRAWS EXISTED. Appended, as above.
    rhi::BufferHandle skinned_positions;
    rhi::BufferHandle skinned_frames;
    i32 static_vertex_offset = 0;

    [[nodiscard]] bool skinned() const noexcept { return !skinned_positions.is_null(); }
};

/// Where a draw's geometry comes from. False means "this draw has nothing to draw", which is a
/// legitimate answer — a mesh still streaming in — and is counted rather than treated as an error.
using DrawGeometryFn = bool (*)(const render::DrawItem& item, const GpuDrawInstance& instance,
                                void* user, DrawGeometry& out) noexcept;

/// The three vertex streams and the lookup. The caller's, entirely.
struct GeometrySource {
    /// Indexed by `kPositionStream`, `kNormalStream`, `kUvStream`. The depth pass binds the first
    /// alone; the forward passes bind all three.
    rhi::BufferHandle streams[3];
    /// The cooked `TexCoords2` stream, laid out like `streams[kUvStream]` — one `Vec2` per vertex
    /// at the same vertex offsets. Null for a source with no lightmapped mesh, in which case the
    /// forward passes bind the UV0 buffer in its place and no draw reads it.
    rhi::BufferHandle lightmap_uvs;
    DrawGeometryFn geometry = nullptr;
    void* user = nullptr;

    [[nodiscard]] bool complete() const noexcept {
        return geometry != nullptr && !streams[kPositionStream].is_null() &&
               !streams[kNormalStream].is_null() && !streams[kUvStream].is_null();
    }
};

/// A prepared material pipeline for one draw. Sets 0-2 must accept FrameBindings' frame sets;
/// an optional set 3 carries that material's compiled parameters and requires a layout with that
/// fourth set. The caller creates all of
/// these objects before recording the frame and owns them until the GPU is finished with it.
struct DrawPipelineSelection {
    rhi::GraphicsPipelineHandle pipeline;
    rhi::PipelineLayoutHandle layout;
    rhi::DescriptorSetHandle material_set;
    /// 0 keeps the pass default (shadow: position; depth: position, normal, previous position;
    /// forward: position, normal, UV). Non-zero binds that many FORWARD streams, whatever the pass:
    /// a graph vertex program reads normal or UV and evaluates its own previous position.
    u8 vertex_streams = 0;
    /// The pipeline's vertex stage reads the draw record at `drawIndex + SV_InstanceID` and hands
    /// that index to its fragment stage, so a run of draws may be recorded as one instanced draw.
    /// The recorder merges neighbours whose keys, materials and geometry are the same and asks for
    /// a pipeline once a run: SETTING THIS PROMISES the draws of one material, mesh and surface all
    /// select it. False, the default, is one call a draw.
    bool instanced = false;
    /// The pipeline was made for skinned draws (`FramePipelines::create_surface_variant`). A
    /// skinned draw takes no other, and is drawn by the frame's own when offered one. Its four
    /// streams are the skinning pass's positions and frames, the mesh's UVs, and last frame's
    /// positions — in the opaque pass the lightmap coordinates, as for a rigid draw.
    bool skinned = false;
    /// The draw is recorded again with each of these, in this order and before the next draw: glass
    /// dims what is behind it and then adds its own light. Every one takes `layout`, `material_set`
    /// and the streams. Not with `instanced`.
    static constexpr usize kMaxRepeats = 3;
    rhi::GraphicsPipelineHandle again[kMaxRepeats] = {};
    u8 again_count = 0;
};

/// Return false to use the frame's standard pipeline. A true result must fill non-null pipeline
/// and layout handles that match this pass's attachments and requested vertex streams.
using DrawPipelineFn = bool (*)(FramePipelineKind kind, const render::DrawItem& item,
                                const GpuDrawInstance& instance, void* user,
                                DrawPipelineSelection& out) noexcept;

class BloomRenderer;
class FrameRecorder;

/// What an extension's callback is handed: the graph's own context, plus everything the layer had
/// already bound when the extension was reached.
struct ExtensionContext {
    rhi::CommandBuffer* commands = nullptr;
    const GraphExecutor* executor = nullptr;
    const FrameRecorder* recorder = nullptr;
    FramePassKind kind = FramePassKind::Count;
    u32 width = 0;
    u32 height = 0;
    /// True while a rendering scope is open — every stage but `Prepare`. An extension inside one
    /// records draws; an extension outside one records copies and dispatches.
    bool inside_rendering = false;
};

using ExtensionRecordFn = void (*)(const ExtensionContext& context, void* user) noexcept;

/// A consumer attached to one of the frame's stages.
struct PassExtension {
    FramePassKind kind = FramePassKind::Count;
    ExtensionRecordFn record = nullptr;
    void* user = nullptr;
};

inline constexpr u32 kMaxPassExtensions = 8;

/// What one recorded frame did. Read off the recording itself rather than predicted from the draw
/// list: a draw whose geometry lookup answered false is counted in `skipped`, and a stage whose
/// callback ran is counted in `passes`.
struct RecorderReport {
    u32 passes = 0;
    /// The depth prepass's draws. The same instances the opaque pass draws, counted separately
    /// because they are a second pass over the same list and adding them to `opaque_draws` would
    /// make "how many draws did the frame shade" the wrong number.
    u32 prepass_draws = 0;
    u32 opaque_draws = 0;
    u32 transparent_draws = 0;
    /// Draws whose geometry lookup answered false. Counted ONCE PER PASS that asked, so an
    /// instance whose mesh is still streaming in is counted twice in a frame with a prepass — which
    /// is the honest number for "how many draws did a pass have to skip".
    u32 skipped_draws = 0;
    u32 extensions_run = 0;
    u32 temporal_resolves = 0;
    /// Draws recorded from a skinning pass's output, over every geometry pass — counted once per
    /// pass that drew them, as `skipped_draws` is. Zero in a frame with no skinned draw.
    u32 skinned_draws = 0;
    /// Bytes copied by the Prepare pass into the frame's own buffers.
    u64 uploaded_bytes = 0;
    /// Draws recorded through the weapon view's pipelines, over every geometry pass but the shadow
    /// one — counted once per pass that drew them. Zero in a frame with no weapon view. Appended.
    u32 viewmodel_draws = 0;
    /// Rigid world draw calls recorded, over every geometry pass. The draw counts above count
    /// instances, so this is lower than them by what instancing saved. Appended.
    u32 draw_calls = 0;
    /// Draws recorded into spot shadow maps, once for each map. Appended.
    u32 spot_shadow_draws = 0;
    /// Draws recorded into the sun's maps: the world's, and the cascades', once for each. Appended.
    u32 sun_shadow_draws = 0;
    u32 sun_cascade_draws = 0;
    /// Triangles recorded into shadow maps of every kind. Appended.
    u64 shadow_triangles = 0;

    [[nodiscard]] u32 draws() const noexcept { return opaque_draws + transparent_draws; }
};

/// The callbacks, and the state they read.
///
/// NOT THREAD-SAFE, and one per view — the same contract `FrameAssembly` states for itself. It
/// holds no allocation: everything it reads belongs to the assembly, the pipelines or the caller.
class FrameRecorder {
public:
    FrameRecorder() noexcept = default;

    FrameRecorder(const FrameRecorder&) = delete;
    FrameRecorder& operator=(const FrameRecorder&) = delete;
    FrameRecorder(FrameRecorder&&) = delete;
    FrameRecorder& operator=(FrameRecorder&&) = delete;

    [[nodiscard]] Status initialize(FramePipelines& pipelines, FrameBindings& bindings) noexcept;

    void set_geometry(const GeometrySource& source) noexcept { geometry_ = source; }
    void set_draw_pipeline(DrawPipelineFn select, void* user) noexcept {
        draw_pipeline_ = select;
        draw_pipeline_user_ = user;
    }
    /// Whether draws whose pipeline is `instanced` are merged. On by default; off records the same
    /// picture one call a draw, which is what a test and a measurement compare with.
    void set_instancing(bool on) noexcept { instancing_ = on; }
    [[nodiscard]] bool instancing() const noexcept { return instancing_; }
    /// Whether what nothing draws is black rather than the frame's dark neutral, which is a few
    /// hundredths of a nit: unseen in daylight, and a grey sky at a night's exposure.
    void set_black_background(bool black) noexcept { black_background_ = black; }
    [[nodiscard]] bool black_background() const noexcept { return black_background_; }
    void set_shadow_targets(ResourceId color, ResourceId depth, u32 extent) noexcept {
        shadow_color_ = color;
        shadow_depth_ = depth;
        shadow_extent_ = extent;
    }
    /// Those targets are a `SunShadowAtlas` that has room for cascades, and the next frame draws
    /// this many of them beside the world's map (`sun_shadows.h`). Unset, the default, is one map
    /// that fills its target.
    void set_sun_atlas(bool atlas, u32 cascades) noexcept {
        sun_atlas_ = atlas;
        sun_cascades_ = atlas ? cascades : 0U;
    }
    [[nodiscard]] bool sun_atlas() const noexcept { return sun_atlas_; }
    [[nodiscard]] u32 sun_cascades() const noexcept { return sun_cascades_; }
    [[nodiscard]] ResourceId shadow_color() const noexcept { return shadow_color_; }
    [[nodiscard]] ResourceId shadow_depth() const noexcept { return shadow_depth_; }
    [[nodiscard]] u32 shadow_extent() const noexcept { return shadow_extent_; }
    [[nodiscard]] const GeometrySource& geometry() const noexcept { return geometry_; }
    [[nodiscard]] DrawPipelineFn draw_pipeline() const noexcept { return draw_pipeline_; }
    [[nodiscard]] void* draw_pipeline_user() const noexcept { return draw_pipeline_user_; }

    /// Attach the recorder for `FramePassKind::Bloom`. Required when the frame's post chain has
    /// bloom in it — `bind()` refuses the frame otherwise — and handed the assembly's
    /// `AssemblyDescription::bloom` settings at every `bind()`. Null detaches it.
    void set_bloom(BloomRenderer* bloom) noexcept { bloom_ = bloom; }
    [[nodiscard]] BloomRenderer* bloom() const noexcept { return bloom_; }

    /// Attach a consumer to a stage. Refuses a stage the layer records itself only for `Prepare` —
    /// everything else composes, because a particle renderer drawing after the transparent draws is
    /// exactly the arrangement `vfx-system` wants.
    [[nodiscard]] Status add_extension(const PassExtension& extension) noexcept;
    void clear_extensions() noexcept { extension_count_ = 0; }
    [[nodiscard]] u32 extension_count() const noexcept { return extension_count_; }

    /// Point the recorder at the frame it is about to record, and check the two ways a pipeline can
    /// disagree with it. Call after `initialize` and before `FrameAssembly::assemble`.
    [[nodiscard]] Status bind(FrameAssembly& assembly) noexcept;

    /// The sinks, with the layer's callbacks in them. `surfaces` is left null: a surface query is
    /// the mesh table's business and `FrameSinks` documents what null gives.
    [[nodiscard]] FrameSinks sinks() noexcept;

    /// Reset the counters. Called by `bind`; exposed so a caller can read a frame's numbers and
    /// then clear them without rebinding.
    void reset_report() noexcept { report_ = RecorderReport{}; }
    [[nodiscard]] const RecorderReport& report() const noexcept { return report_; }

    // --- What the callbacks read. Public because `RecordFn` is a plain function pointer, so the
    // callbacks are free functions and cannot see a private member.

    [[nodiscard]] FrameAssembly* assembly() const noexcept { return assembly_; }
    [[nodiscard]] FramePipelines* pipelines() const noexcept { return pipelines_; }
    [[nodiscard]] FrameBindings* bindings() const noexcept { return bindings_; }
    [[nodiscard]] RecorderReport& mutable_report() noexcept { return report_; }

    /// Draw the casters of spot shadow view `view` into the attachments being rendered to, whose
    /// viewport the caller has set. Between a frame's `FrameBindings::upload` and its submission.
    void draw_spot_shadow(const PassContext& context, u32 view) noexcept;
    /// The same for one of the sun's cascades.
    void draw_sun_cascade(const PassContext& context, u32 cascade) noexcept;
    /// Whether the view being drawn takes the draws of a GPU scene slot: every pass takes all of
    /// them, but for a spot's map and a cascade's, which take what their own view holds.
    [[nodiscard]] bool in_drawn_view(u32 gpu_slot) const noexcept {
        if (spot_shadow_ != kNoShadowView) {
            return assembly_->spot_casts(gpu_slot, spot_shadow_);
        }
        if (sun_world_) {
            return assembly_->sun_world_casts(gpu_slot);
        }
        return sun_cascade_ == kNoShadowView || assembly_->cascade_casts(gpu_slot, sun_cascade_);
    }
    /// Which of the shadow maps is being drawn: the sun's of the whole world, or cascade or lamp
    /// view so-and-so. For a `FrameGeometrySource` that draws less where a map shows less.
    [[nodiscard]] bool draws_sun_world() const noexcept { return sun_world_; }
    [[nodiscard]] u32 drawn_sun_cascade() const noexcept { return sun_cascade_; }
    [[nodiscard]] u32 drawn_lamp_view() const noexcept { return spot_shadow_; }
    static constexpr u32 kNoShadowView = 0xFFFFFFFFU;
    void draw_sun_world(bool drawing) noexcept { sun_world_ = drawing; }
    /// The sets the pass being recorded draws with.
    [[nodiscard]] Span<const rhi::DescriptorSetHandle> draw_sets() const noexcept {
        if (spot_shadow_ != kNoShadowView) {
            return bindings_->spot_shadow_sets(spot_shadow_);
        }
        return sun_cascade_ == kNoShadowView ? bindings_->sets()
                                             : bindings_->sun_cascade_sets(sun_cascade_);
    }
    [[nodiscard]] Span<const PassExtension> extensions() const noexcept {
        return {extensions_, extension_count_};
    }

private:
    /// The casters of the shadow view just named, through `sets`. False without any.
    [[nodiscard]] bool draw_shadow_view(const PassContext& context,
                                        Span<const rhi::DescriptorSetHandle> sets,
                                        u32& draws) noexcept;

    FrameAssembly* assembly_ = nullptr;
    FramePipelines* pipelines_ = nullptr;
    FrameBindings* bindings_ = nullptr;
    GeometrySource geometry_;
    DrawPipelineFn draw_pipeline_ = nullptr;
    void* draw_pipeline_user_ = nullptr;
    bool instancing_ = true;
    BloomRenderer* bloom_ = nullptr;
    ResourceId shadow_color_ = kInvalidResource;
    ResourceId shadow_depth_ = kInvalidResource;
    u32 shadow_extent_ = 0;
    bool sun_atlas_ = false;
    u32 sun_cascades_ = 0;
    bool black_background_ = false;
    PassExtension extensions_[kMaxPassExtensions];
    u32 extension_count_ = 0;
    /// The shadow view being drawn; at most one of the two is one.
    u32 spot_shadow_ = kNoShadowView;
    u32 sun_cascade_ = kNoShadowView;
    bool sun_world_ = false;
    RecorderReport report_;
};

/// Bind the position stream `draw` reads at binding 0 — the source's, or a skinned draw's own
/// output — and return the vertex offset to record the draw with. For a pass that draws the frame's
/// geometry a second time with positions alone, such as the selection mask, so that it finds a
/// skinned mesh where the frame drew it. A rigid draw rebinds the source's stream from its start,
/// which is the binding such a pass makes once before its loop.
[[nodiscard]] i32 bind_draw_positions(rhi::CommandBuffer& commands, const GeometrySource& geometry,
                                      const DrawGeometry& draw) noexcept;

/// The `FrameUpload` one assembled frame implies, built from the assembly's own outputs.
///
/// A free function rather than a method so that the one place a caller supplies something the
/// assembly does not have — the instance rows — is an argument it cannot forget to pass.
[[nodiscard]] FrameUpload upload_for(const FrameAssembly& assembly, const AssemblyReport& report,
                                     const Mat4& relative_to_clip, const Mat4& relative_to_view,
                                     Span<const InstanceTransform> instances,
                                     const GlobalsData& globals,
                                     const u32 material_offsets[4]) noexcept;

}  // namespace cy::rendering::pipeline
