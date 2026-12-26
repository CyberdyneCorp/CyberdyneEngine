// SPDX-License-Identifier: MIT
#pragma once

#if defined(CY_EDITOR_WINDOW_HAS_VFX)

#    include <cy/scene/serialization/worldfile.h>
#    include <cy/vfx/scene_effects.h>

#    include <deque>
#    include <string>

#    include "scene_effect_system.h"

namespace cy::sample::editor_window {

/// The effects of a world's entities, simulated: the editor's open `.cyworld`, or a packaged one.
class SceneVfxRuntime {
public:
    SceneVfxRuntime(Allocator& allocator, std::string project, EffectSource source) noexcept;

    [[nodiscard]] Status initialize() noexcept;
    [[nodiscard]] Status load(const scene::serialization::World& scene) noexcept;
    /// Stop every effect.
    void clear() noexcept;
    [[nodiscard]] Status step(const scene::serialization::World& scene, f32 seconds) noexcept;
    [[nodiscard]] const vfx::SimulationWorld* world() const noexcept {
        return effects_.size() == 0 ? nullptr : &simulation_;
    }
    [[nodiscard]] usize instances() const noexcept { return effects_.size(); }
    [[nodiscard]] Status set_parameter(u64 node, Name emitter, Name parameter,
                                       Span<const f32> value) noexcept;
    [[nodiscard]] Expected<vfx::EffectParameterValue, Error> get_parameter(
        u64 node, Name emitter, Name parameter) const noexcept;

    /// A `.cyvfxdoc` the world plays, once however many objects play it.
    struct System {
        std::string path;
        vfx::CompiledSystem compiled;
    };
    [[nodiscard]] const std::deque<System>& systems() const noexcept { return systems_; }
    /// The node whose effect the last refused `load` was refused for, or 0.
    [[nodiscard]] u64 refused() const noexcept { return effects_.refused(); }

private:
    [[nodiscard]] static Expected<const vfx::CompiledSystem*, Error> resolve(
        std::string_view path, void* context) noexcept;
    [[nodiscard]] Expected<const vfx::CompiledSystem*, Error> system(
        std::string_view path) noexcept;

    Allocator* allocator_;
    std::string project_;
    EffectSource source_;
    vfx::SimulationWorld simulation_;
    vfx::SceneEffects effects_;
    std::deque<System> systems_;
    bool ready_ = false;
};

}  // namespace cy::sample::editor_window

#endif
