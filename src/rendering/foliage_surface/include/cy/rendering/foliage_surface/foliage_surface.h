// SPDX-License-Identifier: MIT
#pragma once
// Plants drawn by the forward frame: a cut-out, two-sided surface that the wind moves and light
// comes through (shaders/foliage_surface.slang). The renderer owns the frame, the geometry and the
// materials. This owns the pipelines a plant's draws select in the depth, shadow and opaque passes,
// and set 3: the wind now and at the frame before, and what each material's species answers it
// with.
//
// THE MATERIAL IS THE STANDARD ONE (`cy/rendering/material/standard.h`), and the shader reads these
// of its parameters from the frame's own table:
//
//   base_color_factor, base_color_texture   the leaf, its cut-out in alpha
//   alpha_cutoff                            zero is wood: nothing is cut out
//   subsurface_color                        what light keeps of itself going through; black is
//                                           opaque
//   normal_texture                          R, G the slope: two channels, so BC5 holds it
//   detail_texture                          R how open the texel is to the sky: BC4 holds it
//   roughness_factor
//
// A DRAW'S BLEND MODE STAYS `Opaque`. `BlendMode::Masked` says what the material is; the recorder's
// geometry passes walk the opaque layer, and the pipelines selected here do the cutting there.
//
// SPIR-V ONLY. The shaders compile for Metal and no MSL is embedded, so `create` refuses a device
// that takes another format.

#include <cy/backends/rhi/device.h>
#include <cy/core/base/expected.h>
#include <cy/core/math/vec.h>
#include <cy/core/memory/array.h>
#include <cy/rendering/pipeline/frame_pipelines.h>
#include <cy/rendering/pipeline/frame_recorder.h>

namespace cy::rendering::foliage {

/// Where in a material's block the shader finds what the frame's own shaders do not read, in 32-bit
/// words: `MaterialParameter::offset / 4`.
struct MaterialWords {
    u32 alpha_cutoff = 0;
    u32 subsurface_color = 0;
    u32 normal_texture = 0;
    /// `detail_texture`'s.
    u32 openness_texture = 0;
};

/// What a material's plant answers the wind with: `foliage::SpeciesDeclaration`'s fields.
struct WindResponse {
    /// Metres of sway a metre a second of wind makes at the top.
    f32 amplitude = 0.0F;
    f32 stiffness = 0.0F;
    /// `foliage::terms_for_detail`'s answer: 0 still, 1 sway, 2 branches, 4 leaves.
    u32 terms = 0;
};

/// The air over the scene, and when.
struct WindFrame {
    /// Metres a second, in world axes.
    Vec3 wind{0.0F, 0.0F, 0.0F};
    /// Turns.
    f32 phase = 0.0F;
    /// Wraps at the caller's leisure; both frames of a motion vector are then on one side of it.
    f32 seconds = 0.0F;
};

/// Where a vertex is on its plant.
struct VertexPlace {
    f32 height = 0.0F;
    f32 radial = 0.0F;
    /// 0 buried in the crown, 1 under the open sky.
    f32 openness = 1.0F;
    f32 phase = 0.0F;
};

/// One vertex of a plant in the frame's normal and lightmap-coordinate streams.
void pack_place(Vec3 normal, const VertexPlace& place, u16 out_normal[4], Vec2& out_uv2) noexcept;

/// `InstanceTransform::tint`'s fourth component for a plant turned by `yaw` radians: its own phase,
/// in turns, as `foliage::FoliageInstance::yaw` stores it.
[[nodiscard]] f32 instance_phase(f32 yaw) noexcept;

class FoliageSurface {
public:
    FoliageSurface() = default;
    ~FoliageSurface();
    FoliageSurface(const FoliageSurface&) = delete;
    FoliageSurface& operator=(const FoliageSurface&) = delete;

    /// Whether `device` takes the shaders this module ships and binds the sets they read. A
    /// renderer that must run elsewhere draws its plants another way there.
    [[nodiscard]] static bool supported(const rhi::Device& device) noexcept;

    /// `responses` is indexed by a material's slot in the frame's table, and covers every slot.
    [[nodiscard]] Status create(rhi::Device& device, const pipeline::FramePipelines& pipelines,
                                const MaterialWords& words,
                                Span<const WindResponse> responses) noexcept;
    /// Call with the device idle.
    void destroy() noexcept;
    [[nodiscard]] bool ready() const noexcept { return device_ != nullptr; }

    /// The air for the frame recorded in `slot`, `Device::begin_frame`'s answer. The frame placed
    /// before this one is what motion vectors are measured from; the first has moved nowhere.
    void place(u32 slot, const WindFrame& wind) noexcept;

    /// What a plant's draw binds in a pass of `kind`, for the frame placed last. False in a pass
    /// that draws no plant. `two_sided` is a leaf's; wood is drawn from the front alone.
    [[nodiscard]] bool select(pipeline::FramePipelineKind kind, bool two_sided,
                              pipeline::DrawPipelineSelection& out) const noexcept;

private:
    static constexpr u32 kPasses = 3;
    static constexpr u32 kSides = 2;

    [[nodiscard]] Status create_modules() noexcept;
    [[nodiscard]] Status create_layouts(const pipeline::FramePipelines& pipelines) noexcept;
    [[nodiscard]] Status create_pipelines(const pipeline::FramePipelines& pipelines) noexcept;
    [[nodiscard]] Status create_sets(Span<const WindResponse> responses) noexcept;
    [[nodiscard]] Status create_buffer(const char* name, u64 bytes,
                                       rhi::BufferHandle& out) noexcept;

    rhi::Device* device_ = nullptr;
    MaterialWords words_;
    rhi::ShaderModuleHandle vertices_[kPasses];
    rhi::ShaderModuleHandle fragments_[kPasses];
    rhi::DescriptorSetLayoutHandle set_layout_;
    rhi::PipelineLayoutHandle layout_;
    rhi::GraphicsPipelineHandle pipelines_[kPasses][kSides];
    rhi::BufferHandle species_;
    rhi::BufferHandle frames_[rhi::kMaxFramesInFlight];
    rhi::DescriptorSetHandle sets_[rhi::kMaxFramesInFlight];
    WindFrame placed_;
    bool placed_once_ = false;
    u32 slot_ = 0;
};

}  // namespace cy::rendering::foliage
