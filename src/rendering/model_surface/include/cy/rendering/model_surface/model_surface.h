// SPDX-License-Identifier: MIT
#pragma once
// An imported model's surface in the forward frame, for what the frame's own shaders do not draw: a
// cut-out, two sides, textures that clamp or mirror, and what is seen through
// (shaders/model_surface.slang).
//
// THE MATERIAL IS THE STANDARD ONE and stays in the frame's table: this reads the same factors and
// the same four textures. What it adds is a row a material slot, `SurfaceTraits`, and the pipelines
// a draw of such a material selects. A material with none of the traits is not drawn here.
//
// A CUT-OUT'S BLEND MODE STAYS `Opaque`: the recorder's geometry passes walk the opaque layer, and
// the pipelines selected here do the cutting there. A draw that is seen through is `Translucent`,
// in the transparent layer. One whose material `casts_when_opaque` is given a second surface,
// opaque and `kInstanceShadowOnly`, for the texels that are opaque enough to cast.
//
// SPIR-V ONLY. The shaders compile for Metal and no MSL is embedded, so `create` refuses a device
// that takes another format, and a renderer draws the model with the frame's own there: whole, from
// the front, and repeating.

#include <cy/backends/rhi/device.h>
#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/math/vec.h>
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

/// Whether what is behind a surface is seen through it.
enum class SeeThrough : u8 {
    None,
    /// As much as its alpha leaves open: `SurfaceTraits::cutoff` is not read.
    Blend,
    /// Through the surface itself, tinted by it, as well.
    Glass
};

/// What a material asks for beyond the standard surface.
struct SurfaceTraits {
    /// Texels whose alpha is under it are cut out. Zero cuts none.
    f32 cutoff = 0.0F;
    bool two_sided = false;
    SeeThrough see_through = SeeThrough::None;
    /// Of glass: how much of the light that it does not reflect goes through. The base colour's
    /// alpha is how much of this a place has, or, with `alpha_is_cover`, how much glass there is.
    f32 transmission = 0.0F;
    bool alpha_is_cover = false;
    MapTraits maps[kMapCount];

    /// Whether a draw covers something other than the front of its triangles.
    [[nodiscard]] bool changes_cover() const noexcept { return cutoff > 0.0F || two_sided; }
    [[nodiscard]] bool wraps() const noexcept;
    [[nodiscard]] bool any() const noexcept {
        return changes_cover() || wraps() || see_through != SeeThrough::None;
    }
    /// Whether the shadow map takes the texels that are half opaque or more. Glass throws none.
    [[nodiscard]] bool casts_when_opaque() const noexcept {
        return see_through == SeeThrough::Blend;
    }
};

/// The light about a see-through surface, for it to reflect: radiance.
struct Surroundings {
    Vec3 zenith;
    Vec3 horizon;
    Vec3 ground;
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
    /// How a draw of `material` is seen through. `None` until `create`, and where it is not
    /// supported: the frame draws it solid.
    [[nodiscard]] SeeThrough see_through(u32 material) const noexcept;
    /// `SurfaceTraits::casts_when_opaque` of `material`.
    [[nodiscard]] bool casts_when_opaque(u32 material) const noexcept;

    /// Whether any material is seen through, and `create` has run.
    [[nodiscard]] bool sees_through() const noexcept;

    /// What glass reflects in the frame placed last.
    void surround(const Surroundings& light) noexcept;

    /// Hand the frame recorded in `slot`, `Device::begin_frame`'s answer, the materials as they
    /// are.
    void place(u32 slot) noexcept;

    /// What a draw of `material` binds in a pass of `kind`, for the frame placed last. False where
    /// the frame's own pipeline draws it.
    [[nodiscard]] bool select(pipeline::FramePipelineKind kind, u32 material, bool skinned,
                              pipeline::DrawPipelineSelection& out) const noexcept;

    /// Whether a material has holes, which are where its texture says and so where its vertices
    /// are.
    [[nodiscard]] bool cuts(u32 material) const noexcept {
        return material < traits_.size() && traits_[material].cutoff > 0.0F;
    }

private:
    static constexpr u32 kPasses = 3;
    static constexpr u32 kSides = 2;
    static constexpr u32 kVertexKinds = 2;

    [[nodiscard]] Status create_modules() noexcept;
    [[nodiscard]] Status create_layouts(const pipeline::FramePipelines& pipelines) noexcept;
    [[nodiscard]] Status create_pipelines(const pipeline::FramePipelines& pipelines,
                                          bool skinned) noexcept;
    [[nodiscard]] Status create_see_through(const pipeline::FramePipelines& pipelines,
                                            u32 vertex) noexcept;
    void select_see_through(const SurfaceTraits& traits, u32 vertex,
                            pipeline::DrawPipelineSelection& out) const noexcept;
    [[nodiscard]] Status create_sets(u32 materials) noexcept;

    rhi::Device* device_ = nullptr;
    rhi::ShaderModuleHandle vertices_[kVertexKinds][kPasses];
    rhi::ShaderModuleHandle fragments_[kPasses];
    rhi::DescriptorSetLayoutHandle set_layout_;
    rhi::PipelineLayoutHandle layout_;
    rhi::GraphicsPipelineHandle pipelines_[kVertexKinds][kPasses][kSides];
    /// By `pipeline::SeeThroughEffect`, and the back faces before the front ones.
    static constexpr u32 kEffects = 3;
    rhi::ShaderModuleHandle see_through_fragments_[2];
    rhi::GraphicsPipelineHandle see_through_[kVertexKinds][kEffects][kSides];
    rhi::BufferHandle rows_[rhi::kMaxFramesInFlight];
    rhi::BufferHandle about_[rhi::kMaxFramesInFlight];
    rhi::DescriptorSetHandle sets_[rhi::kMaxFramesInFlight];
    std::vector<SurfaceTraits> traits_;
    u32 capacity_ = 0;
    u32 slot_ = 0;
};

}  // namespace cy::rendering::model
