// SPDX-License-Identifier: MIT
#pragma once
// Every effect of this library, in the order `AuthoredFrame` asks of them. A frame calls each step
// once.

#include "authored_shade.h"
#include "frame_slots.h"

#include <cy/rendering/assembly/frame_assembly.h>
#include <cy/scene/serialization/worldfile.h>

#include <vector>

namespace cy::sample::effects {

class AuthoredEffects {
public:
    AuthoredEffects(Allocator& allocator, rhi::Device& device) noexcept
        : shade_(allocator, device) {}

    /// What the world asks for, and what that needs of the device. Outside a frame.
    [[nodiscard]] Status update(const scene::serialization::World& world,
                                EffectExtent extent) noexcept;
    /// What changes the picture when it changes. Nothing for a world that asks for nothing.
    [[nodiscard]] Span<const f32> said() const noexcept { return {said_.data(), said_.size()}; }
    /// Put what the forward pass reads into the frame's texture table; how many it then has.
    [[nodiscard]] usize bind(Span<rendering::pipeline::MaterialTextureSlot> table,
                             usize bound) noexcept;
    /// Before the recorder is bound to the assembly.
    [[nodiscard]] Status attach(rendering::assembly::FrameAssembly& assembly,
                                rendering::RenderGraph& graph,
                                rendering::assembly::AssemblyView& view,
                                const EffectView& seen) noexcept {
        return shade_.attach(assembly, graph, view, seen);
    }
    /// With the recorder's sinks, before the frame is assembled.
    void declare(rendering::assembly::FrameSinks& sinks) noexcept { shade_.declare(sinks); }
    /// With the assembled frame's data, before it is uploaded.
    [[nodiscard]] Status settle(rendering::pipeline::FrameViewData& data) noexcept {
        return shade_.settle(data);
    }

    [[nodiscard]] const AuthoredShade& shade() const noexcept { return shade_; }

private:
    AuthoredShade shade_;
    std::vector<f32> said_;
};

}  // namespace cy::sample::effects
