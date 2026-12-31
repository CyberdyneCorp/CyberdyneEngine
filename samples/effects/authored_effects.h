// SPDX-License-Identifier: MIT
#pragma once
// Every effect of this library, in the order `AuthoredFrame` asks of them. A frame calls each step
// once.

#include "authored_decals.h"
#include "authored_grade.h"
#include "authored_lens.h"
#include "authored_shade.h"
#include "authored_upscale.h"
#include "frame_slots.h"

#include <cy/rendering/assembly/frame_assembly.h>
#include <cy/scene/serialization/worldfile.h>

#include <optional>
#include <vector>

namespace cy::sample::effects {

class AuthoredEffects {
public:
    AuthoredEffects(Allocator& allocator, rhi::Device& device) noexcept
        : upscale_(allocator, device),
          shade_(allocator, device),
          decals_(allocator, device),
          grade_(allocator),
          lens_(allocator, device) {}

    /// What the world asks for, and what that needs of the device. `assembly` renders at the extent
    /// the world asks for from here on. `material` samples the materials' textures. Outside a
    /// frame.
    [[nodiscard]] Status update(const scene::serialization::World& world,
                                rendering::assembly::FrameAssembly& assembly,
                                const rhi::SamplerDescription& material, const DecalImages& images,
                                const std::string& project) noexcept;
    /// What a player set in place of the world's.
    void prefer(const UpscaleChoice& choice) noexcept { upscale_.prefer(choice); }
    /// Which `Camera` of the world the next pictures are seen through, 0 for its first, or none:
    /// what a camera has of its own is drawn for no other.
    void look_through(std::optional<u64> camera) noexcept { lens_.look_through(camera); }
    /// The decals a game has placed, until it says otherwise.
    void place_decals(Span<const PlacedDecal> placed) { decals_.place(placed); }
    /// The world's objects that the next frames do not draw, and so nothing of theirs: identities
    /// in ascending order.
    void hide(Span<const u64> hidden) { decals_.hide(hidden); }
    /// What changes the picture when it changes. Nothing for a world that asks for nothing.
    [[nodiscard]] Span<const f32> said() const noexcept { return {said_.data(), said_.size()}; }
    /// Put what the forward pass reads into the frame's texture table; how many it then has.
    [[nodiscard]] usize bind(Span<rendering::pipeline::MaterialTextureSlot> table,
                             usize bound) noexcept;
    /// Before the recorder is bound to the assembly.
    [[nodiscard]] Status attach(rendering::assembly::FrameAssembly& assembly,
                                rendering::RenderGraph& graph,
                                rendering::assembly::AssemblyView& view,
                                const EffectView& seen) noexcept;
    /// With the recorder's sinks, before the frame is assembled. `stops` is its exposure.
    void declare(rendering::assembly::FrameSinks& sinks, f32 stops) noexcept {
        upscale_.declare(sinks, stops);
        shade_.declare(sinks);
        decals_.declare(sinks);
        lens_.declare(sinks);
    }
    /// With the assembled frame's data, before it is uploaded.
    [[nodiscard]] Status settle(rendering::pipeline::FrameViewData& data) noexcept {
        decals_.settle(data);
        return shade_.settle(data);
    }

    [[nodiscard]] const AuthoredUpscale& upscale() const noexcept { return upscale_; }
    [[nodiscard]] const AuthoredShade& shade() const noexcept { return shade_; }
    [[nodiscard]] const AuthoredDecals& decals() const noexcept { return decals_; }
    [[nodiscard]] const AuthoredGrade& grade() const noexcept { return grade_; }
    [[nodiscard]] const AuthoredLens& lens() const noexcept { return lens_; }

private:
    AuthoredUpscale upscale_;
    AuthoredShade shade_;
    AuthoredDecals decals_;
    AuthoredGrade grade_;
    AuthoredLens lens_;
    std::vector<f32> said_;
};

}  // namespace cy::sample::effects
