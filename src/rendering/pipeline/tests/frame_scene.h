#pragma once
// The scene both pipeline suites render, and the harness that renders it. M8.c tasks 1b.1 and 1b.2.
//
// ONE SCENE, TWO BACKENDS. `integration.render_pipeline` runs it through the null backend and asks
// what was DECIDED — how many callbacks the sinks carry, how many passes ran, how many draws were
// recorded, how many bytes the Prepare transfer moved. `render.pipeline` runs the same code on a
// Vulkan device with validation and synchronisation validation on and asks what was DRAWN. Neither
// suite has a scene of its own, for the reason tests/render/README.md gives about the golden
// images: a second scene drifts from the first inside a milestone.
//
// THE CONTROL IS BUILT IN. `render(RecordMode::None)` assembles and executes the identical frame
// with an empty `FrameSinks` — which is exactly what every caller in the tree did before this
// milestone. Both suites compare the two, and the device suite writes both pictures out. That is
// task 5.5's before-and-after pair, produced by the same code path rather than by two runs of two
// programs.

#include <cy/backends/rhi/device.h>
#include <cy/core/base/expected.h>
#include <cy/core/math/matrix.h>
#include <cy/core/math/projection.h>
#include <cy/core/memory/array.h>
#include <cy/rendering/assembly/frame_assembly.h>
#include <cy/rendering/particles/particle_renderer.h>
#include <cy/rendering/pipeline/bloom_renderer.h>
#include <cy/rendering/pipeline/frame_recorder.h>

#include <cmath>
#include <numbers>

namespace cy::pipeline_test {

using namespace cy::rendering;
using namespace cy::rendering::pipeline;

inline constexpr u32 kWidth = 480;
inline constexpr u32 kHeight = 270;
inline constexpr u32 kInstanceCount = 12;
inline constexpr u32 kMaterialCount = 4;
/// The four materials' base colours. Box `which` is drawn with material `which % kMaterialCount`,
/// times its tint.
inline constexpr f32 kMaterialColours[kMaterialCount][3] = {
    {0.82F, 0.24F, 0.18F}, {0.20F, 0.62F, 0.85F}, {0.90F, 0.78F, 0.32F}, {0.35F, 0.80F, 0.45F}};
inline constexpr u32 kParticleCount = 512;
/// The cube's vertices: four a face, so each face has its own normal.
inline constexpr u32 kCubeVertices = 24;

/// What the harness supplies to `FrameAssembly::assemble`.
enum class RecordMode : u8 {
    /// An empty `FrameSinks` — the state of every caller in the tree before M8.c. The frame is
    /// assembled, compiled, barriered and executed, and nothing is recorded into it.
    None = 0,
    /// The layer's callbacks.
    Callbacks,
    /// The layer's callbacks plus the particle renderer attached to the transparent stage.
    CallbacksAndParticles,
};

/// A unit cube in the frame's three streams, plus its indices. Twenty-four vertices so each face
/// has its own normal; a shared-vertex cube would shade like a sphere and hide a normal defect.
struct CubeMesh {
    f32 positions[24 * 3] = {};
    u16 normals[24 * 4] = {};
    f32 uvs[24 * 2] = {};
    u16 indices[36] = {};

    CubeMesh() noexcept {
        static constexpr Vec3 kAxes[6] = {Vec3{1, 0, 0},  Vec3{-1, 0, 0}, Vec3{0, 1, 0},
                                          Vec3{0, -1, 0}, Vec3{0, 0, 1},  Vec3{0, 0, -1}};
        usize vertex = 0;
        usize index = 0;
        for (const Vec3 normal : kAxes) {
            // Any unit vector perpendicular to the normal; the frame reads the tangent from the
            // stream but this scene's materials do not use it, and a zero tangent would encode to a
            // direction rather than to nothing.
            const Vec3 tangent =
                std::fabs(normal.y) > 0.5F ? Vec3{1.0F, 0.0F, 0.0F} : Vec3{0.0F, 1.0F, 0.0F};
            const Vec3 bitangent{(normal.y * tangent.z) - (normal.z * tangent.y),
                                 (normal.z * tangent.x) - (normal.x * tangent.z),
                                 (normal.x * tangent.y) - (normal.y * tangent.x)};
            const auto first = static_cast<u16>(vertex);
            for (u32 corner = 0; corner < 4U; ++corner) {
                const f32 u = (corner == 1U || corner == 2U) ? 1.0F : -1.0F;
                const f32 v = (corner >= 2U) ? 1.0F : -1.0F;
                const Vec3 position{
                    (normal.x * 0.5F) + (tangent.x * u * 0.5F) + (bitangent.x * v * 0.5F),
                    (normal.y * 0.5F) + (tangent.y * u * 0.5F) + (bitangent.y * v * 0.5F),
                    (normal.z * 0.5F) + (tangent.z * u * 0.5F) + (bitangent.z * v * 0.5F)};
                positions[(vertex * 3U) + 0] = position.x;
                positions[(vertex * 3U) + 1] = position.y;
                positions[(vertex * 3U) + 2] = position.z;
                pack_normal_stream(normal, tangent, &normals[vertex * 4U]);
                uvs[(vertex * 2U) + 0] = (u * 0.5F) + 0.5F;
                uvs[(vertex * 2U) + 1] = (v * 0.5F) + 0.5F;
                ++vertex;
            }
            const u16 order[6] = {0, 1, 2, 0, 2, 3};
            for (const u16 step : order) {
                indices[index++] = static_cast<u16>(first + step);
            }
        }
    }
};

/// What a suite in another directory adds to this scene's frame without a scene of its own — the
/// reason this header gives for there being one scene. `render.ambient_occlusion` is the first:
/// it switches a stage on, imports its target and names it in the frame's texture table. Every
/// hook is optional and a scene with none renders exactly the frame it always rendered.
struct FrameSceneHooks {
    void* user = nullptr;
    /// Before the assembly is created, with every field this scene sets but temporal
    /// anti-aliasing, which it switches on unless the hook chose temporal upscaling instead.
    void (*configure)(AssemblyDescription& description, void* user) noexcept = nullptr;
    /// After the view is filled and the recorder's sinks are taken, before `assemble`.
    Status (*before_assemble)(RenderGraph& graph, assembly::AssemblyView& view, FrameSinks& sinks,
                              void* user) noexcept = nullptr;
    /// After `upload_for`, before the upload is written.
    Status (*before_upload)(FrameUpload& upload, void* user) noexcept = nullptr;
    /// Move one box before it is placed. The floor slab is box 0 and is not offered.
    void (*place_box)(u32 which, Vec3& centre, f32& half, void* user) noexcept = nullptr;
    /// The stable identity a box's draws carry — an entity's bits, for a caller that marks boxes
    /// through the ECS. Absent, box `which` is `900 + which`, as it always was.
    u64 (*stable_id)(u32 which, void* user) noexcept = nullptr;
    /// After the upload, before the capture passes and `execute`: where a pass that reads what the
    /// frame produced — `render.grading`'s metering chain — is declared.
    Status (*after_assemble)(RenderGraph& graph, const FrameResources& resources,
                             void* user) noexcept = nullptr;
    /// After the scene fills its `PipelineSetup`, before the pipelines are created: where a suite
    /// that draws skinned meshes asks for the skinned variants.
    void (*pipelines)(PipelineSetup& setup, void* user) noexcept = nullptr;
    /// Box `which`'s geometry, answered by the suite instead of the cube: true and `out` filled
    /// draws what the suite says — a skinned mesh — and false keeps the cube. The floor slab is
    /// box 0 and is offered like any other.
    bool (*geometry)(u32 which, DrawGeometry& out, void* user) noexcept = nullptr;
    /// Box `which` as a box of any proportions: its centre and half extents, after `place_box`.
    /// The floor slab, box 0, is offered too. What a sample that draws its own field as boxes —
    /// a level's ground, a building, a crate — places them with.
    void (*shape_box)(u32 which, Vec3& centre, Vec3& half, void* user) noexcept = nullptr;
    /// Box `which`'s instance tint, which its material's base colour is multiplied by: one, the
    /// scene's, unless the suite says otherwise.
    void (*tint_box)(u32 which, Vec3& tint, void* user) noexcept = nullptr;
    /// The frame's lights, after the scene's sun and two point lights are written: a sample lit by
    /// its own sun replaces them.
    void (*lights)(Array<render::LightDescription>& lights, void* user) noexcept = nullptr;
    /// Box `which`'s layers: `render::kDefaultLayer`, the scene's, unless the suite says otherwise
    /// — a weapon view's suite puts its arms and weapon on a layer of their own. Appended.
    render::LayerMask (*layer_mask)(u32 which, void* user) noexcept = nullptr;
    /// Box `which`'s instance row, after the scene wrote its axis-aligned one: a suite whose box
    /// turns — a weapon carried by a turning camera — writes the whole placement. Called whenever
    /// the scene places the row. Appended.
    void (*place_row)(u32 which, InstanceTransform& row, void* user) noexcept = nullptr;
    /// The particles `RecordMode::CallbacksAndParticles` draws, read each `render`, instead of the
    /// scene's own plume: what a suite that simulates an effect draws in this frame.
    /// Camera-relative to the scene's eye, as a publication makes them.
    Span<const particles::ParticleInstance> (*particles)(void* user) noexcept = nullptr;
    /// The particle ring's capacity when `particles` draws more than the plume's `kParticleCount`.
    u32 particle_capacity = 0;
};

/// The whole thing: the scene, the assembly, the layer, and one render.
class FrameScene {
public:
    explicit FrameScene(Allocator& allocator) noexcept
        : allocator_(&allocator),
          assembly_(allocator),
          index_(allocator),
          graph_(allocator),
          program_(allocator),
          instances_(allocator),
          particles_(allocator),
          lights_(allocator),
          pixels_(allocator),
          boxes_(allocator) {}

    ~FrameScene() { release(); }

    FrameScene(const FrameScene&) = delete;
    FrameScene& operator=(const FrameScene&) = delete;

    /// `bloom` non-null puts bloom in the frame's post chain with those settings, recorded by the
    /// scene's own `BloomRenderer` through `FrameRecorder::set_bloom`. Null is the frame this
    /// scene always rendered.
    [[nodiscard]] Status build(rhi::Device& device, const BloomSettings* bloom = nullptr) noexcept;
    void release() noexcept;
    /// Before `build`. See `FrameSceneHooks`.
    void set_hooks(const FrameSceneHooks& hooks) noexcept { hooks_ = hooks; }
    /// Before `build`: the extent the scene renders at, `kWidth` by `kHeight` unless a suite —
    /// one timed at 1080p — says otherwise.
    void set_extent(u32 width, u32 height) noexcept {
        width_ = width;
        height_ = height;
    }
    /// Before `build`: how many lights the frame's ring holds. Sixteen unless a suite with more
    /// lights says otherwise.
    void set_light_capacity(u32 lights) noexcept { light_capacity_ = lights; }
    [[nodiscard]] u32 width() const noexcept { return width_; }
    [[nodiscard]] u32 height() const noexcept { return height_; }
    [[nodiscard]] FrameBindings& bindings() noexcept { return bindings_; }

    [[nodiscard]] Status render(RecordMode mode, AssemblyReport& out) noexcept;

    /// Move box `which` to a new WORLD centre before the next `render`: its instance row and its
    /// spatial index entry both follow. The floor slab, box 0, is not offered. What a suite about
    /// per-object motion moves between two frames, so the frame sees a moving object exactly as a
    /// game's would — its row changes and nothing else says so.
    [[nodiscard]] Status move_box(u32 which, Vec3 centre) noexcept;
    /// Where box `which` is, in world metres.
    [[nodiscard]] Vec3 box_centre(u32 which) const noexcept { return centres_[which]; }
    /// Move the camera to `eye` before the next `render`, looking down -Z as always. Every
    /// instance row is rebased to it — the rows are camera-RELATIVE — and the view the assembly
    /// hands the temporal framework is the world one, so the frame derives camera motion the way a
    /// game's does. The origin, the default, is the frame this scene always rendered.
    void set_eye(Vec3 eye) noexcept;
    [[nodiscard]] Vec3 eye() const noexcept { return eye_; }
    /// Move the camera to `eye` looking along `forward` (unit length, not straight up or down):
    /// `set_eye` with a view of the scene's own choosing. The rows follow as they do there.
    void set_camera(Vec3 eye, Vec3 forward) noexcept;
    [[nodiscard]] Vec3 forward() const noexcept { return forward_; }
    /// The world's vertical field of view from the next `render`: 0.9 radians, the scene's,
    /// unless a suite — the weapon view's, which holds the weapon to it — says otherwise.
    void set_fov(f32 fov_y_radians) noexcept;
    [[nodiscard]] f32 fov() const noexcept { return fov_y_radians_; }
    /// The view's rotation alone: camera-relative to view space.
    [[nodiscard]] const Mat4& relative_view() const noexcept { return relative_view_; }
    /// Draw box `which` as a mesh DEFORMED ON THE DEVICE, the way a skinned mesh is: the vertex
    /// streams hold two copies of the cube — the two halves of a double-buffered output, which is
    /// what `skinning::SkinnedBuffers` is — and the box's draw names its current half and, through
    /// `DrawGeometry::previous_vertex_offset`, last frame's. Last frame's half holds the cube
    /// displaced by `-model_offset`, so the mesh moved by `model_offset` in its own space and
    /// nothing about its placement did. `current_second` puts this frame's vertices in the upper
    /// half, which is the parity where last frame's lie BELOW them in the stream.
    [[nodiscard]] Status deform_box(u32 which, Vec3 model_offset, bool current_second) noexcept;
    [[nodiscard]] u32 deformed_box() const noexcept { return deformed_box_; }
    [[nodiscard]] bool deformed_current_second() const noexcept { return deformed_second_; }

    /// Point every material's base colour at one slot of the global texture table, and declare to
    /// the frame where a material's slot word lives. M11.c task 3.7.
    ///
    /// `resident` is what `MaterialTextureTable::slots()` reported: the (slot, view) pairs the
    /// frame's own set 0 has to name, because that set carries the globals block at binding 0 and
    /// the table at binding 1 and a pipeline binds one set per index.
    ///
    /// Called with a different slot, this is the NEGATIVE CONTROL the whole comparison rests on:
    /// the same scene, the same lights, the same material constants, and a different texture.
    [[nodiscard]] Status bind_material_texture(rhi::BindlessIndex slot,
                                               Span<const MaterialTextureSlot> resident) noexcept;
    /// The other three maps of every material: a normal map, occlusion-roughness-metallic, and
    /// emission, `kNoMaterialTexture` for one left out. The roughness and metallic factors become
    /// one, so that the picture is the whole answer, and `emission` is the glow a white one gives.
    [[nodiscard]] Status bind_material_maps(rhi::BindlessIndex normal, rhi::BindlessIndex orm,
                                            rhi::BindlessIndex glow, Vec4 emission,
                                            Span<const MaterialTextureSlot> resident) noexcept;
    /// What the last `bind_material_texture` declared, or `kNoMaterialTexture` — which is what a
    /// scene that never called it uploads, and what makes its picture the picture it always was.
    [[nodiscard]] u32 material_texture_offset() const noexcept {
        return material_texture_offsets_[0];
    }

    [[nodiscard]] const RecorderReport& recorded() const noexcept { return recorder_.report(); }
    [[nodiscard]] const particles::ParticleReport& particle_report() const noexcept {
        return effect_.report();
    }
    [[nodiscard]] FrameRecorder& recorder() noexcept { return recorder_; }
    [[nodiscard]] const FrameRecorder& recorder() const noexcept { return recorder_; }
    [[nodiscard]] const BloomRenderer& bloom() const noexcept { return bloom_; }
    [[nodiscard]] const FramePipelines& pipelines() const noexcept { return pipelines_; }
    [[nodiscard]] FrameAssembly& assembly() noexcept { return assembly_; }
    /// The standard program every material of the scene is an instance of, and those instances'
    /// slots in `assembly().materials()` — what a texture reloader binds a material use to.
    [[nodiscard]] const MaterialProgram& material_program() const noexcept { return program_; }
    [[nodiscard]] Span<const u32> material_slots() const noexcept {
        return {material_slots_, kMaterialCount};
    }
    /// The frame's set 0 texture table, for a hook that owns a texture the frame samples.
    [[nodiscard]] Status set_frame_textures(Span<const MaterialTextureSlot> slots) noexcept {
        return bindings_.set_material_textures(slots);
    }
    [[nodiscard]] Status set_frame_fields(Span<const EnvironmentFieldSlot> slots) noexcept {
        return bindings_.set_environment_fields(slots);
    }
    [[nodiscard]] const Mat4& projection() const noexcept { return projection_; }
    [[nodiscard]] const Mat4& view() const noexcept { return view_; }
    /// Each instance's box as it was BUILT — camera-relative at the default eye, which is the
    /// world — in instance order: the floor slab first. `move_box` does not update it.
    [[nodiscard]] Span<const Aabb> boxes() const noexcept { return boxes_.span(); }
    /// The last frame's output, Rgba8Unorm, row-major from the top-left. Empty until a device
    /// render with `read_back` on.
    [[nodiscard]] Span<const u32> pixels() const noexcept { return pixels_.span(); }
    void set_read_back(bool on) noexcept { read_back_ = on; }
    /// How many texels differ from `other` by more than one 8-bit step in any channel.
    [[nodiscard]] u32 differing_texels(Span<const u32> other) const noexcept;

    // Public because the geometry lookup is a plain function pointer.
    [[nodiscard]] rhi::BufferHandle index_buffer() const noexcept { return indices_; }
    [[nodiscard]] const FrameSceneHooks& hooks() const noexcept { return hooks_; }

private:
    [[nodiscard]] Status create_geometry(rhi::Device& device) noexcept;
    [[nodiscard]] Status create_materials() noexcept;
    [[nodiscard]] Status fill_index() noexcept;
    [[nodiscard]] Status fill_particles() noexcept;
    [[nodiscard]] Status read_pixels() noexcept;
    /// Write box `which`'s camera-relative row from its world centre and the eye.
    void place_row(u32 which) noexcept;

    Allocator* allocator_ = nullptr;
    rhi::Device* device_ = nullptr;
    FrameAssembly assembly_;
    SpatialIndex index_;
    RenderGraph graph_;
    MaterialProgram program_;
    FramePipelines pipelines_;
    FrameBindings bindings_;
    FrameRecorder recorder_;
    BloomRenderer bloom_;
    particles::ParticleRenderer effect_;
    Array<InstanceTransform> instances_;
    Array<particles::ParticleInstance> particles_;
    Array<render::LightDescription> lights_;
    Array<u32> pixels_;
    Array<Aabb> boxes_;
    FrameSceneHooks hooks_{};

    CubeMesh mesh_;
    rhi::BufferHandle positions_;
    rhi::BufferHandle normals_;
    rhi::BufferHandle uvs_;
    rhi::BufferHandle indices_;
    rhi::BufferHandle readback_;
    /// The frame's output, IMPORTED rather than frame-owned. A frame that creates its own output
    /// creates it in the colour format — `Rgba16Sfloat` here — and this suite wants the 8-bit
    /// display-referred image a swapchain would hold, which is also what a PNG is. Importing it is
    /// exactly what a windowed host does with its swapchain image.
    rhi::TextureHandle output_;
    u32 material_offsets_[4] = {0, 0, 0, 0};
    /// Word offsets of the material block's texture slots; x is the base colour texture's. "None"
    /// until `bind_material_texture` says otherwise.
    u32 material_texture_offsets_[4] = {kNoMaterialTexture, kNoMaterialTexture, kNoMaterialTexture,
                                        kNoMaterialTexture};
    /// The slots `create_materials` allocated, in order, rather than the assumption that a fresh
    /// table hands out 0, 1, 2, 3.
    u32 material_slots_[kMaterialCount] = {};
    Mat4 view_ = Mat4::identity();
    /// The view's rotation alone: what the frame's camera-relative rows are drawn through.
    Mat4 relative_view_ = Mat4::identity();
    Mat4 projection_ = Mat4::identity();
    Vec3 eye_{0.0F, 0.0F, 0.0F};
    Vec3 forward_{0.0F, 0.0F, -1.0F};
    Vec3 centres_[kInstanceCount] = {};
    f32 heights_[kInstanceCount] = {};
    u32 index_slots_[kInstanceCount] = {};
    /// The box `deform_box` named, or `kInstanceCount` for none.
    u32 deformed_box_ = kInstanceCount;
    bool deformed_second_ = false;
    bool read_back_ = false;
    bool built_ = false;
    u32 width_ = kWidth;
    u32 height_ = kHeight;
    f32 fov_y_radians_ = 0.9F;
    f32 near_plane_ = 0.1F;
    f32 far_plane_ = 120.0F;
    u32 light_capacity_ = 16;

    [[nodiscard]] u64 readback_bytes() const noexcept {
        return u64{width_} * u64{height_} * sizeof(u32);
    }
};

}  // namespace cy::pipeline_test
