// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_THIRD_PERSON_HERO_MOTION_H
#define CY_SAMPLE_THIRD_PERSON_HERO_MOTION_H
// hero_motion.h — what the hero's cook works out from the clips themselves: when each foot comes
// down, how fast a stride really travels, and the pose program those two decide.
//
// THE FEET DECIDE, not a number typed beside the clip's name. A clip that plays at a speed its
// stride does not have slides its feet over the ground, so the blend space puts each stride at the
// speed its planted foot goes backwards; and a marker that is not where the foot lands blends a
// walk's left step into a run's right one.

#include <cy/animation/clip.h>
#include <cy/animation/skeleton.h>
#include <cy/core/base/expected.h>
#include <cy/graph/lower_pose.h>

#include "hero_set.h"

namespace sample::tps {

/// The rig's joints the cook, the game and foot placement ask for by name.
struct HeroLeg {
    const char* thigh;
    const char* shin;
    const char* foot;
    const char* toe;
};
inline constexpr const char* kHeroHips = "hips";
inline constexpr HeroLeg kHeroLegs[2] = {{"thigh.L", "shin.L", "foot.L", "toe.L"},
                                         {"thigh.R", "shin.R", "foot.R", "toe.R"}};

struct Stride {
    /// Seconds into the clip each foot comes down, left then right.
    cy::f32 lands[2] = {0.0F, 0.0F};
    /// Metres a second the ground passes under a planted foot.
    cy::f32 speed = 0.0F;
};

/// Measure a looping stride. Fails on a clip that never plants a foot or never lifts one.
[[nodiscard]] cy::Status measure_stride(const cy::animation::Skeleton& skeleton,
                                        const cy::animation::Clip& clip, Stride& out);

/// What the program needs of the cooked clips.
struct HeroMotion {
    cy::f32 durations[kHeroClips] = {};
    /// Where the walk and the jog sit in the blend space.
    cy::f32 walk_speed = 0.0F;
    cy::f32 jog_speed = 0.0F;
    /// The foot joint's height over the sole.
    cy::f32 ankle_height = 0.0F;
    cy::u16 joints = 0;
};

/// The name the cook gives each clip, which the program asks for.
[[nodiscard]] const char* hero_clip_name(HeroClip clip) noexcept;

/// Four states the game picks with `Animator.play`: `locomotion`, a blend space over `speed` with
/// the strides synchronised by their footfalls; `jump` and `fall`, a hop on the spot blended to a
/// leap over the same `speed`; and `land`. Locomotion and the
/// landing go through foot placement, faded by the parameter `feet`.
[[nodiscard]] cy::Expected<cy::graph::pose::PoseProgram, cy::Error> compile_hero_program(
    cy::Allocator& allocator, const HeroMotion& motion) noexcept;

}  // namespace sample::tps

#endif  // CY_SAMPLE_THIRD_PERSON_HERO_MOTION_H
