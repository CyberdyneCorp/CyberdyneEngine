// SPDX-License-Identifier: MIT
#pragma once
// An imported model's surface in the forward frame, for what the frame's own shaders do not draw: a
// cut-out, two sides, and textures that clamp or mirror (shaders/model_surface.slang).
//
// THE MATERIAL IS THE STANDARD ONE and stays in the frame's table: this reads the same factors and
// the same four textures. What it adds is a row a material slot, `SurfaceTraits`, and the pipelines
// a draw of such a material selects. A material with none of the traits is not drawn here.
//
// A DRAW'S BLEND MODE STAYS `Opaque`: the recorder's geometry passes walk the opaque layer, and the
// pipelines selected here do the cutting there.
//
// SPIR-V ONLY. The shaders compile for Metal and no MSL is embedded, so `create` refuses a device
// that takes another format, and a renderer draws the model with the frame's own there: whole, from
// the front, and repeating.

#include <cy/backends/rhi/device.h>
#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/rendering/pipeline/frame_pipelines.h>
#include <cy/rendering/pipeline/frame_recorder.h>

#include <vector>

namespace cy::rendering::model {

/// How a texture goes on past its edge. The values are the shader's.
enum class Wrap : u8 { Repeat, Clamp, Mirror };

/// One of a material's textures: base colour, normal, packed, emissive, in that order.
struct MapTraits {
    Wrap u = Wrap::Repeat;
    Wrap v = Wrap::Repeat;
    /// Its texels, which a texture that repeats does not need.
    u32 width = 0;
    u32 height = 0;
};
inline constexpr u32 kMapCount = 4;

/// What a material asks for beyond the standard surface.
struct SurfaceTraits {
    /// Texels whose alpha is under it are cut out. Zero cuts none.
    f32 cutoff = 0.0F;
    bool two_sided = false;
    MapTraits maps[kMapCount];

    /// Whether a draw covers something other than the front of its triangles.
    [[nodiscard]] bool changes_cover() const noexcept { return cutoff > 0.0F || two_sided; }
    [[nodiscard]] bool wraps() const noexcept;
    [[nodiscard]] bool any() const noexcept { return changes_cover() || wraps(); }
};

class ModelSurface {
public:
    ModelSurface() = default;
    ~ModelSurface();
    ModelSurface(const ModelSurface&) = delete;
    ModelSurface& operator=(const ModelSurface&) = delete;

    /// Whether `device` takes the shaders this module ships and binds the sets they read.
    [[nodiscard]] static bool supported(const rhi::Device& device) noexcept;

    /// `materials` is how many slots the frame's table has. `skinned` makes the pipelines a skinned
    /// draw selects as well.
    [[nodiscard]] Status create(rhi::Device& device, const pipeline::FramePipelines& pipelines,
                                u32 materials, bool skinned) noexcept;
    /// Call with the device idle.
    void destroy() noexcept;
    [[nodiscard]] bool ready() const noexcept { return device_ != nullptr; }

    /// What the material in `slot` asks for, from the next frame placed on. Kept through `create`.
    void set(u32 slot, const SurfaceTraits& traits);
    /// Whether any material asks for anything.
    [[nodiscard]] bool wanted() const noexcept;

    /// Hand the frame recorded in `slot`, `Device::begin_frame`'s answer, the materials as they
    /// are.
    void place(u32 slot) noexcept;

    /// What a draw of `material` binds in a pass of `kind`, for the frame placed last. False where
    /// the frame's own pipeline draws it.
    [[nodiscard]] bool select(pipeline::FramePipelineKind kind, u32 material, bool skinned,
                              pipeline::DrawPipelineSelection& out) const noexcept;

private:
    static constexpr u32 kPasses = 3;
    static constexpr u32 kSides = 2;
    static constexpr u32 kVertexKinds = 2;

    [[nodiscard]] Status create_modules() noexcept;
    [[nodiscard]] Status create_layouts(const pipeline::FramePipelines& pipelines) noexcept;
    [[nodiscard]] Status create_pipelines(const pipeline::FramePipelines& pipelines,
                                          bool skinned) noexcept;
    [[nodiscard]] Status create_sets(u32 materials) noexcept;

    rhi::Device* device_ = nullptr;
    rhi::ShaderModuleHandle vertices_[kVertexKinds][kPasses];
    rhi::ShaderModuleHandle fragments_[kPasses];
    rhi::DescriptorSetLayoutHandle set_layout_;
    rhi::PipelineLayoutHandle layout_;
    rhi::GraphicsPipelineHandle pipelines_[kVertexKinds][kPasses][kSides];
    rhi::BufferHandle rows_[rhi::kMaxFramesInFlight];
    rhi::DescriptorSetHandle sets_[rhi::kMaxFramesInFlight];
    std::vector<SurfaceTraits> traits_;
    u32 capacity_ = 0;
    u32 slot_ = 0;
};

}  // namespace cy::rendering::model
