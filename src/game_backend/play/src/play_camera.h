// SPDX-License-Identifier: MIT
#pragma once
// The camera a behaviour drives with `Camera.setTarget` and `Camera.overridePose`: one rig, an
// orbit about a target that the world's own solids pull in.

#include <cy/core/base/expected.h>
#include <cy/core/memory/ownership.h>
#include <cy/game_backend/camera_backend.h>
#include <cy/game_backend/camera_collision.h>
#include <cy/servers/camera/server.h>
#include <cy/servers/physics/server.h>

namespace cy::game_backend {

class PlayCamera {
public:
    explicit PlayCamera(Allocator& allocator) noexcept
        : allocator_(&allocator), server_(allocator), adapter_(server_, allocator) {}

    [[nodiscard]] Status start(physics::PhysicsServer& server, physics::WorldHandle world) noexcept;
    void stop() noexcept;
    void set_viewport(const render::ViewportRect& picture) noexcept;

    /// Applies what the behaviours asked for since the last frame. `characters` are bodies the
    /// camera may stand in: the capsule it looks at is one.
    [[nodiscard]] Status frame(f32 seconds, Span<const camera::TargetSample> targets,
                               Span<const physics::BodyHandle> characters) noexcept;

    /// The evaluated camera, or null while no behaviour has asked for one.
    [[nodiscard]] const camera::EvaluatedCamera* driven() const noexcept;
    [[nodiscard]] CameraAdapter& adapter() noexcept { return adapter_; }

private:
    [[nodiscard]] Status apply_framing() noexcept;
    [[nodiscard]] Status evaluate(f32 seconds, Span<const camera::TargetSample> targets) noexcept;

    Allocator* allocator_;
    camera::CameraServer server_;
    CameraAdapter adapter_;
    UniquePtr<CameraCollisionResolver> collision_;
    camera::DefinitionHandle definition_;
    camera::RigHandle rig_;
    render::ViewportRect viewport_{0, 0, 1280, 720};
    u32 revision_ = 0;
    f32 yaw_ = 0.0F;
    f32 pitch_ = 0.0F;
    bool configured_ = false;
};

}  // namespace cy::game_backend
