// SPDX-License-Identifier: MIT
#pragma once
// Depth of field and motion blur as a camera of an authored world has them: a `DepthOfField` and a
// `MotionBlur` on the object that is the `Camera`.
//
// They are the camera's, so a frame has them only when it is seen through one. The editing viewport
// is not, and draws without.

#include "authored_shade.h"

#include <cy/core/base/expected.h>
#include <cy/core/memory/allocator.h>
#include <cy/rendering/assembly/frame_assembly.h>
#include <cy/rendering/depth_of_field/dof_pass.h>
#include <cy/rendering/motion_blur/motion_blur_pass.h>
#include <cy/scene/serialization/worldfile.h>

#include <memory>
#include <optional>

namespace cy::sample::effects {

struct AuthoredFocusSettings {
    bool authored = false;
    /// Metres along the view: what is there is sharp.
    f32 distance = 5.0F;
    /// The blur of what is infinitely far, as a radius in percent of the picture's height. A lens
    /// of any focal length and aperture has one, and unlike them it looks alike at every field of
    /// view.
    f32 blur = 1.0F;

    [[nodiscard]] rendering::depth_of_field::DofSettings lens() const noexcept;
    [[nodiscard]] bool operator==(const AuthoredFocusSettings&) const = default;
};

struct AuthoredMotionSettings {
    bool authored = false;
    /// How much of the time from one picture to the next the shutter is open.
    f32 amount = 0.5F;
    /// The share of the camera's own motion, 1 for all of it.
    f32 camera = 1.0F;

    [[nodiscard]] rendering::motion_blur::MotionBlurSettings shutter(u32 height) const noexcept;
    [[nodiscard]] bool operator==(const AuthoredMotionSettings&) const = default;
};

struct AuthoredLensSettings {
    AuthoredFocusSettings focus;
    AuthoredMotionSettings motion;
};

/// The node of the enabled `Camera` called `identity`, or of the first where it is 0. Null for
/// none.
[[nodiscard]] const scene::serialization::WorldNode* camera_node(
    const scene::serialization::World& world, u64 identity) noexcept;
/// What `camera` has, or nothing where the frame is not seen through one.
[[nodiscard]] AuthoredLensSettings read_lens(const scene::serialization::World& world,
                                             std::optional<u64> camera);

class AuthoredLens {
public:
    AuthoredLens(Allocator& allocator, rhi::Device& device) noexcept
        : allocator_(&allocator), device_(&device) {}

    void look_through(std::optional<u64> camera) noexcept { camera_ = camera; }
    void read(const scene::serialization::World& world) { settings_ = read_lens(world, camera_); }
    /// Make what is asked for and not there yet, for pictures of `output`. Outside a frame.
    [[nodiscard]] Status prepare(EffectExtent output, bool motion_vectors) noexcept;
    /// Before the recorder is bound to the assembly.
    [[nodiscard]] Status attach(rendering::assembly::FrameAssembly& assembly,
                                rendering::RenderGraph& graph,
                                rendering::assembly::AssemblyView& view,
                                const EffectView& seen) noexcept;
    void declare(rendering::assembly::FrameSinks& sinks) noexcept;

    [[nodiscard]] const AuthoredLensSettings& settings() const noexcept { return settings_; }

private:
    [[nodiscard]] rendering::motion_blur::MotionBlurView motion_of(
        const EffectView& seen, const EffectView& before) const noexcept;

    Allocator* allocator_;
    rhi::Device* device_;
    std::optional<u64> camera_;
    AuthoredLensSettings settings_;
    EffectExtent extent_;
    std::unique_ptr<rendering::depth_of_field::DepthOfFieldPass> focus_pass_;
    std::unique_ptr<rendering::motion_blur::MotionBlurPass> motion_pass_;
    bool focuses_ = false;
    bool blurs_ = false;
    /// The view of the frame before.
    std::optional<EffectView> before_;
};

}  // namespace cy::sample::effects
