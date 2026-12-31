// SPDX-License-Identifier: MIT
// `DistantPoses`: a crowd that is drawn between two poses beside the same crowd posed in every
// tick. A part of `integration.game_backend_animation`.
#include <cy/game_backend/distant_poses.h>

#include <cy/core/jobs/job_system.h>
#include <cy/test/test.h>

#include "locomotion_fixture.h"

#include <algorithm>
#include <cstdio>
#include <memory>
#include <vector>

namespace {
using namespace cy;
using namespace cy::animation;
using namespace cy::animation::testing;
using cy::game_backend::DistantPoses;
using cy::game_backend::PoseViewer;
using cy::graph::pose::LocomotionState;

constexpr f32 kTick = 1.0F / 60.0F;
constexpr f32 kTall = 2.0F;
constexpr u32 kCrowd = 40;

/// An animation system over a world of its own, with a crowd that walks.
struct Crowd {
    explicit Crowd(u32 count = kCrowd, LodTier tier = LodTier::Full) : world(allocator()) {
        CY_REQUIRE(rig.build().has_value());
        animator = register_animator(world);
        CY_REQUIRE(animator.has_value());
        system = std::make_unique<AnimationSystem>(allocator(), world, *animator);
        const auto added = system->add_rig(rig.rig);
        CY_REQUIRE(added.has_value());
        Animator settings;
        settings.rig = *added;
        settings.tier = tier;
        for (u32 index = 0; index < count; ++index) {
            const auto made = world.create({&*animator, 1});
            CY_REQUIRE(made.has_value());
            CY_REQUIRE(world.set(*made, *animator, settings).has_value());
            entities.push_back(*made);
        }
        CY_REQUIRE(system->sync().has_value());
        for (const ecs::Entity entity : entities) {
            ask(entity, LocomotionState::Walk);
        }
        tick();
    }
    void ask(ecs::Entity entity, LocomotionState state) const {
        CY_REQUIRE(request_state(state, [&](Name name, f32 value) noexcept {
                       return system->set_parameter(entity, name, value);
                   }).has_value());
    }
    void set_tier(ecs::Entity entity, LodTier tier) {
        Animator* const settings = world.get_mut<Animator>(entity, *animator);
        CY_REQUIRE(settings != nullptr);
        settings->tier = tier;
        CY_REQUIRE(system->sync().has_value());
    }
    void tick(jobs::JobSystem* jobs = nullptr) const {
        CY_REQUIRE(system->run(1, kTick, jobs).has_value());
    }
    [[nodiscard]] Span<const Mat4> exact(ecs::Entity entity) const {
        return system->poses().current(system->pose_of(entity));
    }

    LocomotionRig rig{allocator()};
    ecs::World world;
    Expected<ecs::ComponentTypeId, Error> animator = ecs::ComponentTypeId{};
    std::unique_ptr<AnimationSystem> system;
    std::vector<ecs::Entity> entities;
};

/// A picture of 1080 rows, in which a character is so many pixels tall.
PoseViewer seeing(f32 pixels) {
    constexpr f32 kPixelsPerRadian = 1300.0F;
    return {Vec3{0.0F, 0.0F, (kTall * kPixelsPerRadian / pixels) + kTall}, kPixelsPerRadian};
}

/// The crowd as it is drawn, beside its twin that is posed in every tick.
struct Pair {
    explicit Pair(u32 count = kCrowd, LodTier tier = LodTier::Full)
        : drawn(count, tier), twin(count, tier), poses(allocator()) {}

    void look(f32 pixels, jobs::JobSystem* jobs = nullptr) {
        std::vector<DistantPoses::Drawn> there;
        there.reserve(drawn.entities.size());
        for (const ecs::Entity entity : drawn.entities) {
            there.push_back({entity, kTall, Vec3{}});
        }
        CY_REQUIRE(
            poses.update(*drawn.system, seeing(pixels), {there.data(), there.size()}, kTick, jobs)
                .has_value());
    }
    void step(f32 pixels, jobs::JobSystem* jobs = nullptr) {
        drawn.tick(jobs);
        twin.tick();
        look(pixels, jobs);
    }
    [[nodiscard]] Span<const Mat4> shown(usize index) const {
        const Span<const Mat4> between = poses.pose_of(drawn.entities[index]);
        return between.empty() ? drawn.exact(drawn.entities[index]) : between;
    }
    [[nodiscard]] bool same_as_twin(usize index) const {
        const Span<const Mat4> a = shown(index);
        const Span<const Mat4> b = twin.exact(twin.entities[index]);
        return a.size() == b.size() && same_bits(a.data(), b.data(), a.size() * sizeof(Mat4));
    }
    /// What hangs half a metre from the hand, which swings the farthest, from the root: the
    /// fixture's root travels, and is put back where its clip begins again.
    [[nodiscard]] Vec3 hand(Span<const Mat4> pose) const {
        const Span<const Transform> rest = drawn.rig.skeleton.bind_model();
        const Vec3 held = rest[kFinger].translation + Vec3{0.0F, -0.5F, 0.0F};
        return transform_point(pose[kFinger], held) - transform_point(pose[0], rest[0].translation);
    }
    [[nodiscard]] Vec3 hand(usize index) const { return hand(shown(index)); }
    [[nodiscard]] Vec3 true_hand(usize index) const {
        return hand(twin.exact(twin.entities[index]));
    }

    Crowd drawn;
    Crowd twin;
    DistantPoses poses;
};

/// What the hands do over `ticks`: the longest and the shortest step of one, and the farthest it is
/// from where it should be.
struct Swing {
    f32 longest = 0.0F;
    f32 longest_true = 0.0F;
    f32 off = 0.0F;
    u32 stood_still = 0;
};
Swing swing(Pair& pair, u32 ticks, f32 pixels, f32 last_pixels, jobs::JobSystem* jobs = nullptr) {
    Swing out;
    const usize count = pair.drawn.entities.size();
    std::vector<Vec3> before(count);
    std::vector<Vec3> true_before(count);
    for (usize index = 0; index < count; ++index) {
        before[index] = pair.hand(index);
        true_before[index] = pair.true_hand(index);
    }
    for (u32 tick = 0; tick < ticks; ++tick) {
        const f32 along = static_cast<f32>(tick + 1U) / static_cast<f32>(ticks);
        pair.step(pixels + ((last_pixels - pixels) * along), jobs);
        for (usize index = 0; index < count; ++index) {
            const f32 step = length(pair.hand(index) - before[index]);
            const f32 true_step = length(pair.true_hand(index) - true_before[index]);
            out.longest = std::max(out.longest, step);
            out.longest_true = std::max(out.longest_true, true_step);
            out.stood_still += true_step > 0.002F && step < 0.2F * true_step ? 1U : 0U;
            out.off = std::max(out.off, length(pair.hand(index) - pair.true_hand(index)));
            before[index] = pair.hand(index);
            true_before[index] = pair.true_hand(index);
        }
    }
    return out;
}

}  // namespace

CY_TEST_CASE("a character is posed as often as its size in the picture asks for") {
    CY_CHECK_EQ(game_backend::ticks_a_pose(400.0F, 1), 1U);
    CY_CHECK_EQ(game_backend::ticks_a_pose(60.0F, 1), 2U);
    CY_CHECK_EQ(game_backend::ticks_a_pose(25.0F, 1), 4U);
    CY_CHECK_EQ(game_backend::ticks_a_pose(5.0F, 1), 8U);
    // One that stands at a threshold keeps what it has.
    CY_CHECK_EQ(game_backend::ticks_a_pose(DistantPoses::kEveryTick - 1.0F, 1), 1U);
    CY_CHECK_EQ(game_backend::ticks_a_pose(DistantPoses::kEveryTick - 1.0F, 2), 2U);
    CY_CHECK_EQ(game_backend::ticks_a_pose(DistantPoses::kEveryTick, 2), 1U);
}

CY_TEST_CASE("a near crowd is drawn as it is posed, bit for bit") {
    Pair pair(8);
    for (u32 tick = 0; tick < 20; ++tick) {
        pair.step(300.0F);
        for (usize index = 0; index < pair.drawn.entities.size(); ++index) {
            CY_REQUIRE(pair.same_as_twin(index));
        }
    }
    CY_CHECK_EQ(pair.poses.distant(), 0U);
}

CY_TEST_CASE("a distant crowd moves in every tick, near where it should be, for less work") {
    for (const f32 pixels : {60.0F, 25.0F}) {
        Pair pair;
        pair.look(pixels);
        const u32 every = game_backend::ticks_a_pose(pixels, 1);
        for (u32 tick = 0; tick < 12; ++tick) {
            pair.step(pixels);
        }
        CY_CHECK_EQ(pair.poses.distant(), kCrowd);
        const u64 before = pair.drawn.system->stats().foreseen_total;
        const u64 exact_before = pair.drawn.system->stats().evaluated_total;
        const Swing seen = swing(pair, 64, pixels, pixels);
        const u64 worked = pair.drawn.system->stats().foreseen_total - before;
        std::printf(
            "at %.0f px: %llu poses for 64 ticks of %u, %.4f m off at most, steps of %.4f "
            "m for %.4f\n",
            static_cast<double>(pixels), static_cast<unsigned long long>(worked), kCrowd,
            static_cast<double>(seen.off), static_cast<double>(seen.longest),
            static_cast<double>(seen.longest_true));
        CY_CHECK_EQ(worked, u64{64} * kCrowd / every);
        CY_CHECK_EQ(pair.drawn.system->stats().evaluated_total, exact_before);
        // Nor is a worker woken for the poses that are put off.
        CY_CHECK_EQ(pair.drawn.system->stats().slices, 0U);
        // Half a pixel.
        CY_CHECK_LT(seen.off * pixels / kTall, 0.5F);
        CY_CHECK_LT(seen.longest, seen.longest_true * 1.25F);
        CY_CHECK_EQ(seen.stood_still, 0U);
    }
}

CY_TEST_CASE("a crowd that set off together is not posed in the same tick") {
    Pair pair;
    pair.look(25.0F);
    for (u32 tick = 0; tick < 12; ++tick) {
        pair.step(25.0F);
    }
    for (u32 tick = 0; tick < 8; ++tick) {
        const u64 before = pair.drawn.system->stats().foreseen_total;
        pair.step(25.0F);
        CY_CHECK_EQ(pair.drawn.system->stats().foreseen_total - before, u64{kCrowd} / 4U);
    }
}

CY_TEST_CASE("one that the camera comes up to does not jump, and is exact when it is near") {
    Pair pair(8);
    pair.look(20.0F);
    for (u32 tick = 0; tick < 10; ++tick) {
        pair.step(20.0F);
    }
    // Under four metres a tick, which is a camera that moves and not another picture.
    const Swing seen = swing(pair, 90, 20.0F, 200.0F);
    CY_CHECK_LT(seen.longest, seen.longest_true * 1.5F);
    CY_CHECK_EQ(pair.poses.distant(), 0U);
    for (usize index = 0; index < pair.drawn.entities.size(); ++index) {
        CY_CHECK(pair.same_as_twin(index));
    }
    // A cut to a near view shows the exact pose at once.
    pair.step(20.0F);
    pair.step(20.0F);
    CY_CHECK_EQ(pair.poses.distant(), 8U);
    pair.step(300.0F);
    CY_CHECK_EQ(pair.poses.distant(), 0U);
    CY_CHECK(pair.same_as_twin(0));
}

CY_TEST_CASE("one that a lens brings near in one tick is brought to its exact pose by degrees") {
    Pair pair(8);
    pair.look(6.0F);
    for (u32 tick = 0; tick < 24; ++tick) {
        pair.step(6.0F);
    }
    const auto through_lens = [&pair] {
        pair.drawn.tick();
        pair.twin.tick();
        PoseViewer viewer = seeing(6.0F);
        viewer.pixels_per_radian *= 40.0F;
        std::vector<DistantPoses::Drawn> there;
        there.reserve(pair.drawn.entities.size());
        for (const ecs::Entity entity : pair.drawn.entities) {
            there.push_back({entity, kTall, Vec3{}});
        }
        CY_REQUIRE(
            pair.poses
                .update(*pair.drawn.system, viewer, {there.data(), there.size()}, kTick, nullptr)
                .has_value());
    };
    // How far each is from where it should be shrinks from what it was, and is not gone at once.
    f32 off = 0.0F;
    for (usize index = 0; index < 8U; ++index) {
        off = std::max(off, length(pair.hand(index) - pair.true_hand(index)));
    }
    through_lens();
    f32 left = 0.0F;
    for (usize index = 0; index < 8U; ++index) {
        left = std::max(left, length(pair.hand(index) - pair.true_hand(index)));
    }
    CY_CHECK_GT(left, 0.3F * off);
    for (u32 tick = 0; tick < DistantPoses::kReturnTicks; ++tick) {
        through_lens();
    }
    CY_CHECK_EQ(pair.poses.distant(), 0U);
    CY_CHECK(pair.same_as_twin(0));
}

// Simulation, saves and replays read poses: a weapon in a hand, a digest. What the camera sees must
// not be in them.
CY_TEST_CASE("a game that asks for a distant character's pose is given the exact one") {
    Pair pair(4);
    pair.look(20.0F);
    for (u32 tick = 0; tick < 40; ++tick) {
        pair.step(20.0F);
        const usize index = tick % 4U;
        const ecs::Entity asked = pair.drawn.entities[index];
        const ecs::Entity twin = pair.twin.entities[index];
        if (tick % 7U == 3U) {
            // It is told to do something else first, which does not change what it was.
            pair.drawn.ask(asked, LocomotionState::Run);
            pair.twin.ask(twin, LocomotionState::Run);
        } else if (tick % 7U == 5U) {
            // A parameter that the pose itself is made from: the last tick's keeps what it had.
            const Name clock = graph::pose::locomotion_clock(LocomotionState::Walk);
            CY_REQUIRE(pair.drawn.system->set_parameter(asked, clock, 0.4F).has_value());
            CY_REQUIRE(pair.twin.system->set_parameter(twin, clock, 0.4F).has_value());
        }
        CY_REQUIRE(pair.drawn.system->settle(asked).has_value());
        const Span<const Mat4> mine = pair.drawn.exact(asked);
        const Span<const Mat4> its = pair.twin.exact(twin);
        CY_REQUIRE_EQ(mine.size(), its.size());
        CY_CHECK(same_bits(mine.data(), its.data(), mine.size() * sizeof(Mat4)));
        CY_CHECK_EQ(pair.drawn.system->events().events().size(),
                    pair.twin.system->events().events().size());
    }
}

// A game may give a character a rate of its own, and then the pose of a tick is that of an earlier
// one. A run with no picture has to read the same.
CY_TEST_CASE("one that a game poses at a rate of its own is read and drawn as without a picture") {
    for (const LodTier tier : {LodTier::Simplified, LodTier::Cached, LodTier::Baked}) {
        Pair pair(4, tier);
        CY_TEST_INFO(lod_tier_name(tier));
        for (u32 tick = 0; tick < 60; ++tick) {
            pair.step(20.0F);
            for (usize index = 0; index < 4U; ++index) {
                CY_CHECK(pair.same_as_twin(index));
            }
            CY_REQUIRE(pair.drawn.system->settle(pair.drawn.entities[0]).has_value());
            CY_CHECK(pair.same_as_twin(0));
        }
        CY_CHECK_EQ(pair.poses.distant(), 0U);
    }
}

CY_TEST_CASE("a distant one whose tier changes keeps the pose that it had until then") {
    for (const LodTier tier : {LodTier::Simplified, LodTier::Cached, LodTier::Baked}) {
        Pair pair(1);
        CY_TEST_INFO(lod_tier_name(tier));
        const ecs::Entity asked = pair.drawn.entities[0];
        const ecs::Entity twin = pair.twin.entities[0];
        const auto exact = [&] {
            CY_REQUIRE(pair.drawn.system->settle(asked).has_value());
            const Span<const Mat4> mine = pair.drawn.exact(asked);
            const Span<const Mat4> its = pair.twin.exact(twin);
            return mine.size() == its.size() &&
                   same_bits(mine.data(), its.data(), mine.size() * sizeof(Mat4));
        };
        for (u32 tick = 0; tick < 11; ++tick) {
            pair.step(20.0F);
        }
        pair.drawn.set_tier(asked, tier);
        pair.twin.set_tier(twin, tier);
        CY_CHECK(exact());
        for (u32 tick = 0; tick < 20; ++tick) {
            pair.step(20.0F);
            CY_CHECK(exact());
        }
        CY_CHECK_EQ(pair.poses.distant(), 0U);
        CY_CHECK(pair.same_as_twin(0));
        // And back: it is left to its size in the picture again.
        pair.drawn.set_tier(asked, LodTier::Full);
        pair.twin.set_tier(twin, LodTier::Full);
        for (u32 tick = 0; tick < 10; ++tick) {
            pair.step(20.0F);
            CY_CHECK(exact());
        }
        CY_CHECK_EQ(pair.poses.distant(), 1U);
    }
}

CY_TEST_CASE("one that is not drawn is not posed, and is exact when it comes back") {
    Pair pair(8);
    pair.look(300.0F);
    CY_REQUIRE(
        pair.poses.update(*pair.drawn.system, seeing(300.0F), {}, kTick, nullptr).has_value());
    const u64 before = pair.drawn.system->stats().evaluated_total;
    for (u32 tick = 0; tick < 5; ++tick) {
        pair.drawn.tick();
        pair.twin.tick();
    }
    CY_CHECK_EQ(pair.drawn.system->stats().evaluated_total, before);
    pair.look(300.0F);
    for (usize index = 0; index < pair.drawn.entities.size(); ++index) {
        CY_CHECK(pair.same_as_twin(index));
    }
}

CY_TEST_CASE("the workers draw the crowd that one thread does") {
    jobs::JobSystem jobs;
    CY_REQUIRE(jobs.start(jobs::JobSystemConfig{}).has_value());
    Pair alone;
    Pair together;
    alone.look(60.0F);
    together.look(60.0F, &jobs);
    for (u32 tick = 0; tick < 20; ++tick) {
        alone.step(60.0F);
        together.step(60.0F, &jobs);
        for (usize index = 0; index < kCrowd; ++index) {
            const Span<const Mat4> a = alone.shown(index);
            const Span<const Mat4> b = together.shown(index);
            CY_REQUIRE(same_bits(a.data(), b.data(), a.size() * sizeof(Mat4)));
        }
    }
    jobs.shutdown();
}
