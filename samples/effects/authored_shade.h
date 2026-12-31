// SPDX-License-Identifier: MIT
#pragma once
// Two shadows an authored world may ask for beside its lights' own maps, both found in the frame's
// depth: the corners and the contacts that the sky does not reach, and the last centimetres between
// an object and the ground that the sun does not.
//
//   AmbientOcclusion
//     enabled   (bool)
//     radius    (float) how far a surface looks for what hides the sky from it, metres, 0.05 to 10
//     strength  (float) 0 to 4: 1 is what the geometry gives, more is darker
//
//   ContactShadows
//     enabled   (bool)
//     length    (float) how far towards the sun a surface looks, metres, 0.01 to 2
//     strength  (float) 0 to 1
//
// A world has one of each: the first shown. Without them, or with them off, it draws the frame it
// always drew, byte for byte.
//
// OCCLUSION DARKENS THE LIGHT OF THE SKY AND OF THE GI AND NEVER A LAMP'S OR THE SUN'S, and the fog
// in front of a surface not at all. GI already holds what stands farther away than a cell of its
// distance field, so under it the search is no wider than one: `radius_under_gi`.
//
// A CONTACT SHADOW IS THE SUN'S, and what the sun's map darkens too is darkened once: the frame
// takes the darker of the two.

#include <cy/backends/rhi/device.h>
#include <cy/core/base/expected.h>
#include <cy/core/math/matrix.h>
#include <cy/rendering/assembly/frame_assembly.h>
#include <cy/rendering/contact_shadows/contact_pass.h>
#include <cy/rendering/occlusion/occlusion_pass.h>
#include <cy/rendering/pipeline/frame_pipelines.h>
#include <cy/scene/serialization/worldfile.h>

#include <memory>
#include <vector>

namespace cy::sample::effects {

struct AuthoredOcclusionSettings {
    bool authored = false;
    f32 radius = 1.0F;
    f32 strength = 1.0F;

    /// The radius of the search. `gi_cell` is the edge of a cell of the GI that lights the frame's
    /// surfaces, metres, or zero for none.
    [[nodiscard]] f32 radius_under_gi(f32 gi_cell) const noexcept;
};

struct AuthoredContactSettings {
    bool authored = false;
    f32 length = 0.3F;
    f32 strength = 1.0F;

    [[nodiscard]] rendering::contact_shadows::ContactShadowSettings trace() const noexcept;
};

[[nodiscard]] AuthoredOcclusionSettings read_occlusion(const scene::serialization::World& world);
[[nodiscard]] AuthoredContactSettings read_contact(const scene::serialization::World& world);

/// What an effect needs to know of the frame it is in.
struct EffectView {
    /// Without the frame's jitter.
    Mat4 projection = Mat4::identity();
    /// Where the camera is in the world.
    Vec3 eye{0.0F, 0.0F, 0.0F};
    Mat4 relative_to_view = Mat4::identity();
    /// Camera-relative, and whether there is a sun whose shadows are drawn.
    Vec3 to_sun{0.0F, 1.0F, 0.0F};
    bool sun_shadows = false;
    /// As `AuthoredOcclusionSettings::radius_under_gi` takes it.
    f32 gi_cell = 0.0F;
};

struct EffectExtent {
    u32 width = 0;
    u32 height = 0;

    friend bool operator==(const EffectExtent&, const EffectExtent&) = default;
};

class AuthoredShade {
public:
    AuthoredShade(Allocator& allocator, rhi::Device& device) noexcept
        : allocator_(&allocator), device_(&device) {}
    ~AuthoredShade();
    AuthoredShade(const AuthoredShade&) = delete;
    AuthoredShade& operator=(const AuthoredShade&) = delete;

    void read(const scene::serialization::World& world);
    /// Make what the world asks for, at the extent the scene is drawn at. Outside a frame.
    [[nodiscard]] Status prepare(EffectExtent extent) noexcept;
    /// What changes the picture when it changes, for the frame's history. Nothing without either.
    void append_to(std::vector<f32>& said) const;

    /// The textures the forward pass reads, for the frame's table: `occlusion_slot` and
    /// `contact_slot` say where the caller put them, or `kNoMaterialTexture` for nowhere, and then
    /// that effect is not drawn.
    [[nodiscard]] bool wants_occlusion() const noexcept;
    [[nodiscard]] bool wants_contact() const noexcept;
    [[nodiscard]] rhi::TextureViewHandle occlusion_view() const noexcept;
    [[nodiscard]] rhi::TextureViewHandle contact_view() const noexcept;
    void place(rhi::BindlessIndex occlusion_slot, rhi::BindlessIndex contact_slot) noexcept;

    /// Turn the stages on or off in the next assembled frame. Before the recorder is bound.
    [[nodiscard]] Status attach(rendering::assembly::FrameAssembly& assembly,
                                rendering::RenderGraph& graph,
                                rendering::assembly::AssemblyView& view,
                                const EffectView& seen) noexcept;
    void declare(rendering::assembly::FrameSinks& sinks) noexcept;
    /// The assembled frame's jitter, and what its surfaces read.
    [[nodiscard]] Status settle(rendering::pipeline::FrameViewData& data) noexcept;

    [[nodiscard]] const AuthoredOcclusionSettings& occlusion() const noexcept { return occlusion_; }
    [[nodiscard]] const AuthoredContactSettings& contact() const noexcept { return contact_; }
    /// Whether the last frame had it.
    [[nodiscard]] bool occlusion_active() const noexcept { return occlusion_active_; }
    [[nodiscard]] bool contact_active() const noexcept { return contact_active_; }

private:
    [[nodiscard]] Status look(Vec2 jitter) noexcept;

    Allocator* allocator_;
    rhi::Device* device_;
    AuthoredOcclusionSettings occlusion_;
    AuthoredContactSettings contact_;
    std::unique_ptr<rendering::occlusion::AmbientOcclusionPass> occlusion_pass_;
    std::unique_ptr<rendering::contact_shadows::ContactShadowPass> contact_pass_;
    EffectExtent occlusion_extent_;
    EffectExtent contact_extent_;
    rhi::BindlessIndex occlusion_slot_ = rendering::pipeline::kNoMaterialTexture;
    rhi::BindlessIndex contact_slot_ = rendering::pipeline::kNoMaterialTexture;
    EffectView seen_;
    bool occlusion_active_ = false;
    bool contact_active_ = false;
};

}  // namespace cy::sample::effects
