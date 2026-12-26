// SPDX-License-Identifier: MIT
#pragma once

#if defined(CY_EDITOR_WINDOW_HAS_VFX)

#    include <cy/abi/host.h>
#    include <cy/gameplay/play/session.h>
#    include <cy/scene/serialization/worldfile.h>

#    include "scene_vfx_runtime.h"

namespace cy::sample::editor_window {

/// What a behaviour's `Effects` entries reach while a world plays: the parameters of the effect its
/// entity's node has. Play and a packaged game bind the same one.
class SceneVfxParameters final : public abi::VfxEffectBackend {
public:
    /// Each outlives this, or the next `bind`; `effects` may be null.
    void bind(SceneVfxRuntime* effects, const gameplay::PlaySession* play,
              const scene::serialization::World* authored) noexcept {
        effects_ = effects;
        play_ = play;
        authored_ = authored;
    }

    [[nodiscard]] CyResult set(CyEntity entity, const char* emitter, const char* parameter,
                               const CyVar& value) noexcept override;
    [[nodiscard]] CyResult get(CyEntity entity, const char* emitter, const char* parameter,
                               CyVar& out_value) noexcept override;

private:
    [[nodiscard]] u64 scene_node(CyEntity entity) const noexcept;

    SceneVfxRuntime* effects_ = nullptr;
    const gameplay::PlaySession* play_ = nullptr;
    const scene::serialization::World* authored_ = nullptr;
};

}  // namespace cy::sample::editor_window

#endif
