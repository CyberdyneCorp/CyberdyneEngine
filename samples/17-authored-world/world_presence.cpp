// SPDX-License-Identifier: MIT
#include "world_presence.h"

#include <cy/game_backend/authored_play.h>

#include <algorithm>

#if defined(CY_WORLD_HAS_ANIMATION)
#    include "play_animation.h"
#endif
#if defined(CY_EDITOR_WINDOW_HAS_VFX)
#    include "scene_vfx_parameters.h"
#    include "scene_vfx_runtime.h"
#endif

namespace sample::authored {

using cy::Status;
namespace ser = cy::scene::serialization;
namespace window = cy::sample::editor_window;

namespace {

#if defined(CY_EDITOR_WINDOW_HAS_VFX)
[[nodiscard]] bool has_effects(const ser::World& world) noexcept {
    return std::ranges::any_of(world.types(), [&](const ser::WorldTypeDecl& type) {
        return world.text(type.name) == "cy::vfx::Effect";
    });
}
#endif

}  // namespace

struct WorldPresence::Parts {
    const ser::World* world = nullptr;
#if defined(CY_WORLD_HAS_ANIMATION)
    std::unique_ptr<window::PlayAnimation> animation;
#endif
#if defined(CY_EDITOR_WINDOW_HAS_VFX)
    std::unique_ptr<window::SceneVfxRuntime> effects;
    window::SceneVfxParameters parameters;
#endif

    [[nodiscard]] Status animate(cy::Allocator& allocator, const std::string& project,
                                 cy::gameplay::PlaySession& session, cy::abi::Host& host,
                                 std::string& detail);
    [[nodiscard]] Status play_effects(cy::Allocator& allocator, const std::string& project,
                                      cy::gameplay::PlaySession& session, cy::abi::Host& host,
                                      std::string& detail);
};

Status WorldPresence::Parts::animate([[maybe_unused]] cy::Allocator& allocator,
                                     [[maybe_unused]] const std::string& project,
                                     [[maybe_unused]] cy::gameplay::PlaySession& session,
                                     [[maybe_unused]] cy::abi::Host& host,
                                     [[maybe_unused]] std::string& detail) {
#if defined(CY_WORLD_HAS_ANIMATION)
    // Only a behaviour attaches an animator.
    if (!cy::game_backend::has_behaviours(*world)) {
        return cy::ok();
    }
    detail = "the world's animation";
    animation = std::make_unique<window::PlayAnimation>(allocator, project.c_str());
    if (Status started = animation->start(session); !started) {
        return started;
    }
    if (!animation->problems().empty()) {
        const cy::game_backend::RigProblem& problem = animation->problems().front();
        detail = "the animation rig '" + problem.rig + "': " + problem.reason;
        return cy::fail(cy::ErrorCode::InvalidArgument, "it cannot be animated");
    }
    host.game.animation = animation->backend();
#endif
    return cy::ok();
}

Status WorldPresence::Parts::play_effects([[maybe_unused]] cy::Allocator& allocator,
                                          [[maybe_unused]] const std::string& project,
                                          [[maybe_unused]] cy::gameplay::PlaySession& session,
                                          [[maybe_unused]] cy::abi::Host& host,
                                          [[maybe_unused]] std::string& detail) {
#if defined(CY_EDITOR_WINDOW_HAS_VFX)
    if (!has_effects(*world)) {
        return cy::ok();
    }
    detail = "the world's effects";
    effects = std::make_unique<window::SceneVfxRuntime>(allocator, project,
                                                        &window::stored_effect_system);
    if (Status ready = effects->initialize(); !ready) {
        return ready;
    }
    if (Status loaded = effects->load(*world); !loaded) {
        const cy::u32 index = world->index_of(effects->refused());
        if (index < world->nodes().size()) {
            detail = "the effect of '" + std::string(world->text(world->nodes()[index].name)) + "'";
        }
        return loaded;
    }
    parameters.bind(effects.get(), &session, world);
    host.bind_vfx_effects(&parameters);
#endif
    return cy::ok();
}

WorldPresence::WorldPresence(cy::Allocator& allocator) noexcept : allocator_(&allocator) {}

WorldPresence::~WorldPresence() {
    stop();
}

Status WorldPresence::start(const std::string& project, cy::gameplay::PlaySession& session,
                            const ser::World& world, cy::abi::Host& host, std::string& detail) {
    parts_ = std::make_unique<Parts>();
    parts_->world = &world;
    if (Status animated = parts_->animate(*allocator_, project, session, host, detail); !animated) {
        return animated;
    }
    return parts_->play_effects(*allocator_, project, session, host, detail);
}

void WorldPresence::stop() noexcept {
    parts_.reset();
}

Status WorldPresence::animate([[maybe_unused]] cy::f32 seconds) noexcept {
#if defined(CY_WORLD_HAS_ANIMATION)
    if (parts_ != nullptr && parts_->animation != nullptr) {
        return parts_->animation->tick(seconds);
    }
#endif
    return cy::ok();
}

Status WorldPresence::step_effects([[maybe_unused]] cy::f32 seconds) noexcept {
#if defined(CY_EDITOR_WINDOW_HAS_VFX)
    if (parts_ != nullptr && parts_->effects != nullptr) {
        return parts_->effects->step(*parts_->world, seconds);
    }
#endif
    return cy::ok();
}

Status WorldPresence::begin_frame() noexcept {
#if defined(CY_WORLD_HAS_ANIMATION)
    if (parts_ != nullptr && parts_->animation != nullptr) {
        return parts_->animation->begin_frame();
    }
#endif
    return cy::ok();
}

cy::Span<const window::AnimatedNode> WorldPresence::posed(
    [[maybe_unused]] cy::Vec3 eye, [[maybe_unused]] cy::f32 pixels_per_radian,
    [[maybe_unused]] cy::Span<const cy::u64> hidden) {
#if defined(CY_WORLD_HAS_ANIMATION)
    if (parts_ != nullptr && parts_->animation != nullptr) {
        const cy::game_backend::PoseViewer viewer{eye, pixels_per_radian};
        return parts_->animation->posed_for(*parts_->world, viewer, hidden);
    }
#endif
    return {};
}

cy::u64 WorldPresence::poses_worked_out() const noexcept {
#if defined(CY_WORLD_HAS_ANIMATION)
    if (parts_ != nullptr && parts_->animation != nullptr) {
        return parts_->animation->animation().poses_worked_out();
    }
#endif
    return 0;
}

const cy::vfx::SimulationWorld* WorldPresence::effects() const noexcept {
#if defined(CY_EDITOR_WINDOW_HAS_VFX)
    if (parts_ != nullptr && parts_->effects != nullptr) {
        return parts_->effects->world();
    }
#endif
    return nullptr;
}

cy::u32 WorldPresence::rig_count() const noexcept {
#if defined(CY_WORLD_HAS_ANIMATION)
    if (parts_ != nullptr && parts_->animation != nullptr) {
        return static_cast<cy::u32>(parts_->animation->rigs().size());
    }
#endif
    return 0;
}

cy::u32 WorldPresence::effect_count() const noexcept {
#if defined(CY_EDITOR_WINDOW_HAS_VFX)
    if (parts_ != nullptr && parts_->effects != nullptr) {
        return static_cast<cy::u32>(parts_->effects->instances());
    }
#endif
    return 0;
}

}  // namespace sample::authored
