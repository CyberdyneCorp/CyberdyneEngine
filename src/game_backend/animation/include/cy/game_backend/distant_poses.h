// SPDX-License-Identifier: MIT
#pragma once
// The poses that a picture is drawn from: those of the distant characters are worked out a few
// ticks ahead and blended in between.
//
// A character that is small in the picture does not need a pose for every tick. Its next one is
// worked out for two, four or eight ticks from now, from the state its animation is in, and until
// then the picture shows a mix of the one before and that: it moves in every tick, along a straight
// line between two poses. A character that is `kEveryTick` pixels tall is posed in every tick, as
// all of them are where nobody says from where the picture is seen.
//
// THE GAME SEES NONE OF THIS. States, clocks, root motion and events advance in every tick, and a
// game that asks for a joint of a distant character is given the exact one
// (`animation::AnimationSystem::settle`). Only `pose_of` differs. A character that a game gave a
// tier of its own, evaluated at a lower rate or never, is drawn as it is posed, however small.
//
// NOT ALL AT ONCE: the first interval of each is a different length, so that a crowd that marched
// off together is spread over the ticks. AND NO POP: one that comes near is brought from the pose
// it was drawn in to its exact one over `kReturnTicks`; one that goes away begins from its exact
// one. A picture from elsewhere altogether shows every near character exactly at once.

#include <cy/animation/animation_system.h>
#include <cy/core/base/expected.h>
#include <cy/core/math/matrix.h>
#include <cy/core/math/vec.h>
#include <cy/core/memory/hash_map.h>

#include <vector>

namespace cy::jobs {
class JobSystem;
}

namespace cy::game_backend {

/// From where the picture is seen.
struct PoseViewer {
    Vec3 eye{0.0F, 0.0F, 0.0F};
    /// Of the finished picture: half its height over the tangent of half its field of view.
    f32 pixels_per_radian = 0.0F;
};

/// How often a character is posed: once in this many ticks. `pixels` is how tall it is in the
/// picture and `current` what it was at, 1 for one posed in every tick.
///
/// Between two poses a limb goes straight where it should swing. For a step of two a second that
/// is at most a fiftieth of the swing over two ticks, an eleventh over four and a third over eight:
/// under a pixel at these heights, a limb's swing being a quarter of the height.
[[nodiscard]] u32 ticks_a_pose(f32 pixels, u32 current) noexcept;

class DistantPoses {
public:
    /// The least height in pixels of a character that is posed in every tick.
    static constexpr f32 kEveryTick = 96.0F;
    static constexpr f32 kEverySecond = 44.0F;
    static constexpr f32 kEveryFourth = 12.0F;
    static constexpr u32 kReturnTicks = 6;
    /// A camera that went farther than this since the last picture shows another one. Metres.
    static constexpr f32 kElsewhere = 4.0F;

    /// A character that is in the picture: how far it reaches, about its height, in metres.
    struct Drawn {
        ecs::Entity entity;
        f32 reach = 0.0F;
        Vec3 position;
    };

    explicit DistantPoses(Allocator& allocator) noexcept : entries_of_(allocator) {}

    /// Before the picture is drawn, after its ticks: work out what `drawn` is posed as. `seconds`
    /// is the length of a tick. Characters that are left out are not posed until a game asks for
    /// one or they are drawn.
    [[nodiscard]] Status update(animation::AnimationSystem& system, const PoseViewer& viewer,
                                Span<const Drawn> drawn, f32 seconds,
                                jobs::JobSystem* workers) noexcept;
    void clear() noexcept;

    /// What the entity is drawn as, or nothing: then it is its pose in the pose world.
    [[nodiscard]] Span<const Mat4> pose_of(ecs::Entity entity) const noexcept;
    /// Those that are drawn between two poses.
    [[nodiscard]] u32 distant() const noexcept { return static_cast<u32>(entries_.size()); }

private:
    /// One that is drawn between two poses: `from` at the tick `start`, `to` at `start + ticks`.
    /// One that comes near has no `to`: it goes towards its exact pose.
    struct Entry {
        ecs::Entity entity;
        std::vector<Mat4> from;
        std::vector<Mat4> to;
        std::vector<Mat4> drawn;
        u64 start = 0;
        u32 ticks = 0;
        u32 every = 1;
        bool returning = false;
        bool seen = false;
    };

    [[nodiscard]] Entry* entry_of(ecs::Entity entity) noexcept;
    [[nodiscard]] Expected<Entry*, Error> begin(ecs::Entity entity) noexcept;
    void forget(usize index) noexcept;
    void forget_unseen() noexcept;
    [[nodiscard]] Status choose(animation::AnimationSystem& system, const Drawn& drawn,
                                const PoseViewer& viewer, bool elsewhere) noexcept;
    /// Begin the next interval of an entry whose last is over.
    void renew(Entry& entry, f32 seconds) noexcept;
    void blend(Entry& entry, const animation::AnimationSystem& system) const noexcept;

    std::vector<Entry> entries_;
    HashMap<u64, u32> entries_of_;
    std::vector<animation::AnimationSystem::Foreseen> wanted_;
    PoseViewer viewer_;
    u64 now_ = 0;
    u64 drawn_at_ = 0;
    u32 turn_ = 0;
    bool looked_ = false;
};

}  // namespace cy::game_backend
