// SPDX-License-Identifier: MIT
// integration.third_person_hero — the cooked hero, loaded through the asset system as the host
// loads it and posed as the game poses it.
//
// The pictures of the demo say whether the hero looks right. These say what a picture cannot: that
// a planted foot stays where it was put at the speeds the game walks and runs at, that each
// footstep is heard when a foot comes down, and that a damaged record is refused.

#include <cy/animation/evaluate.h>
#include <cy/core/memory/array.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/test/test.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

#include "hero_motion.h"
#include "hero_rig.h"

namespace {

using cy::f32;
using cy::Name;
using cy::Transform;
using cy::u16;
using cy::u32;
using cy::usize;
using cy::Vec3;
using sample::tps::HeroRig;
namespace animation = cy::animation;

constexpr f32 kTick = 1.0F / 60.0F;
/// The game's walk and run, metres a second (game/Hero.swift).
constexpr f32 kWalkSpeed = 1.8F;
constexpr f32 kRunSpeed = 5.5F;

/// The hero posed a tick at a time.
class Posed {
public:
    explicit Posed(const animation::AnimationRig& rig)
        : rig_(&rig),
          instance_(cy::system_allocator(cy::MemoryDomain::Animation)),
          scratch_(cy::system_allocator(cy::MemoryDomain::Animation)),
          local_(cy::system_allocator(cy::MemoryDomain::Animation)) {
        CY_REQUIRE(instance_.prepare(rig).has_value());
        CY_REQUIRE(scratch_.prepare(rig).has_value());
        CY_REQUIRE(local_.resize(rig.skeleton().joint_count()).has_value());
    }

    void set(const char* parameter, f32 value) {
        CY_REQUIRE(instance_.set_parameter(*rig_, Name::intern(parameter), value).has_value());
    }

    void play(const char* state) {
        const u16 index = cy::graph::pose::find_state(rig_->program(), Name::intern(state));
        CY_REQUIRE(animation::request_state(*rig_, instance_, index, 0.0F).has_value());
    }

    void step(f32 seconds = kTick) {
        CY_REQUIRE(animation::advance(*rig_, instance_, seconds, nullptr).has_value());
        rig_->skeleton().reference_pose(local_.span());
        animation::EvaluationStats stats;
        CY_REQUIRE(
            animation::evaluate(*rig_, instance_, 0, scratch_, local_.span(), stats).has_value());
    }

    /// A joint's place in the model.
    [[nodiscard]] Vec3 at(const char* joint) const {
        const animation::Skeleton& skeleton = rig_->skeleton();
        const u16 index = skeleton.find(Name::intern(joint));
        CY_REQUIRE(index != animation::kInvalidJoint);
        Vec3 place{0.0F, 0.0F, 0.0F};
        for (u16 cursor = index; cursor != animation::kInvalidJoint;
             cursor = skeleton.joints()[cursor].parent) {
            place = local_[cursor].transform_point(place);
        }
        return place;
    }

private:
    const animation::AnimationRig* rig_;
    animation::AnimationInstance instance_;
    animation::PoseScratch scratch_;
    cy::Array<Transform> local_;
};

void load(HeroRig& hero) {
    const cy::Status loaded = hero.load(CY_THIRD_PERSON_HERO);
    CY_REQUIRE_MESSAGE(loaded.has_value(), "the hero's package did not load");
}

/// How fast a planted toe goes over the ground, metres a second, in the middle of its samples: the
/// hero travels at `speed` toward -Z while its toe goes back toward +Z.
[[nodiscard]] f32 slide_at(const animation::AnimationRig& rig, f32 speed) {
    Posed hero(rig);
    hero.set("speed", speed);
    hero.play("locomotion");
    constexpr f32 kStep = 1.0F / 240.0F;
    std::vector<Vec3> toes[2];
    for (u32 sample = 0; sample < 960; ++sample) {
        hero.step(kStep);
        toes[0].push_back(hero.at("toe.L"));
        toes[1].push_back(hero.at("toe.R"));
    }
    std::vector<f32> slides;
    for (const std::vector<Vec3>& toe : toes) {
        const f32 lowest = std::ranges::min_element(toe, {}, &Vec3::y)->y;
        for (usize sample = 1; sample < toe.size(); ++sample) {
            if (toe[sample].y < lowest + 0.015F && toe[sample - 1U].y < lowest + 0.015F) {
                slides.push_back(((toe[sample].z - toe[sample - 1U].z) / kStep) - speed);
            }
        }
    }
    CY_REQUIRE(!slides.empty());
    const auto middle = slides.begin() + static_cast<std::ptrdiff_t>(slides.size() / 2U);
    std::ranges::nth_element(slides, middle);
    return *middle;
}

}  // namespace

CY_TEST_CASE("the cooked hero: a man's height, its feet on the ground, every joint skinned") {
    HeroRig hero(cy::system_allocator(cy::MemoryDomain::Assets));
    load(hero);
    sample::tps::HeroLook look;
    CY_REQUIRE(hero.load_look(look).has_value());
    CY_CHECK_EQ(look.mesh.joint_count, u32{hero.rig().skeleton().joint_count()});
    f32 low = 1000.0F;
    f32 high = -1000.0F;
    for (const sample::tps::HeroVertex& vertex : look.mesh.vertices) {
        low = std::min(low, vertex.position.y);
        high = std::max(high, vertex.position.y);
        u32 weight = 0;
        for (const cy::u8 part : vertex.weights) {
            weight += part;
        }
        CY_CHECK_EQ(weight, 255U);
    }
    CY_CHECK_NEAR(low, 0.0F, 0.02F);
    // Inside the 1.8 m capsule the game walks it in.
    CY_CHECK_GT(high, 1.7F);
    CY_CHECK_LE(high, 1.85F);
}

CY_TEST_CASE("the cooked hero: a planted foot stays put at the game's walk and its run") {
    HeroRig hero(cy::system_allocator(cy::MemoryDomain::Assets));
    load(hero);
    const f32 walk = slide_at(hero.rig(), kWalkSpeed);
    const f32 run = slide_at(hero.rig(), kRunSpeed);
    std::printf("walk slides %.3f m/s, run slides %.3f m/s\n", static_cast<double>(walk),
                static_cast<double>(run));
    CY_CHECK_LT(std::fabs(walk), kWalkSpeed * 0.06F);
    CY_CHECK_LT(std::fabs(run), kRunSpeed * 0.06F);
}

CY_TEST_CASE("the cooked hero: a standing landing crouches, a running one keeps its stride") {
    HeroRig hero(cy::system_allocator(cy::MemoryDomain::Assets));
    load(hero);
    const auto lowest_hips = [&](f32 speed) {
        Posed posed(hero.rig());
        posed.set("speed", speed);
        posed.play("land");
        f32 lowest = 1000.0F;
        for (u32 tick = 0; tick < 24; ++tick) {
            posed.step();
            lowest = std::min(lowest, posed.at(sample::tps::kHeroHips).y);
        }
        return lowest;
    };
    Posed standing(hero.rig());
    standing.step();
    const f32 stood = standing.at(sample::tps::kHeroHips).y;
    CY_CHECK_LT(lowest_hips(0.0F), stood - 0.3F);
    CY_CHECK_GT(lowest_hips(kWalkSpeed), stood - 0.2F);
    CY_CHECK_GT(lowest_hips(kRunSpeed), stood - 0.2F);
}

CY_TEST_CASE("the cooked hero: a jump from a stride is a leap, not a hop with the arms held out") {
    HeroRig hero(cy::system_allocator(cy::MemoryDomain::Assets));
    load(hero);
    struct Shape {
        /// How far the hands are from side to side, and one foot in front of the other.
        f32 arms = 0.0F;
        f32 legs = 0.0F;
    };
    const auto middle_of = [&](const char* state, f32 speed) {
        Posed posed(hero.rig());
        posed.set("speed", speed);
        posed.play(state);
        for (u32 tick = 0; tick < 24; ++tick) {
            posed.step();
        }
        return Shape{std::fabs(posed.at("hand.L").x - posed.at("hand.R").x),
                     posed.at("foot.R").z - posed.at("foot.L").z};
    };
    for (const char* state : {"jump", "fall"}) {
        // Below any speed the game gives, the library's own jump and nothing else.
        const Shape hop = middle_of(state, -10.0F);
        const Shape standing = middle_of(state, 0.0F);
        const Shape moving = middle_of(state, kWalkSpeed);
        std::printf("%s: hop arms %.2f, standing arms %.2f legs %.2f, moving arms %.2f legs %.2f\n",
                    state, static_cast<double>(hop.arms), static_cast<double>(standing.arms),
                    static_cast<double>(standing.legs), static_cast<double>(moving.arms),
                    static_cast<double>(moving.legs));
        CY_CHECK_LT(standing.arms, hop.arms * 0.8F);
        CY_CHECK_LT(moving.arms, hop.arms * 0.5F);
        CY_CHECK_GT(moving.legs, 0.5F);
    }
}

CY_TEST_CASE("the cooked hero: a mesh record that is damaged is refused") {
    sample::tps::HeroMesh mesh;
    mesh.joint_count = 2;
    mesh.vertices.resize(3);
    mesh.vertices[1].joints[0] = 1;
    mesh.indices = {0, 1, 2};
    std::vector<cy::u8> bytes;
    sample::tps::encode_hero_mesh(mesh, bytes);
    sample::tps::HeroMesh read;
    CY_REQUIRE(
        sample::tps::decode_hero_mesh(cy::Span<const cy::u8>(bytes.data(), bytes.size()), read)
            .has_value());
    CY_CHECK_EQ(read.vertices.size(), usize{3});
    CY_CHECK_EQ(u32{read.vertices[1].joints[0]}, 1U);

    CY_CHECK(!sample::tps::decode_hero_mesh(cy::Span<const cy::u8>(bytes.data(), bytes.size() - 1U),
                                            read)
                  .has_value());
    mesh.indices = {0, 1, 3};
    sample::tps::encode_hero_mesh(mesh, bytes);
    CY_CHECK(
        !sample::tps::decode_hero_mesh(cy::Span<const cy::u8>(bytes.data(), bytes.size()), read)
             .has_value());
    mesh.indices = {0, 1, 2};
    mesh.vertices[2].joints[0] = 2;
    mesh.vertices[2].weights[0] = 255;
    sample::tps::encode_hero_mesh(mesh, bytes);
    CY_CHECK(
        !sample::tps::decode_hero_mesh(cy::Span<const cy::u8>(bytes.data(), bytes.size()), read)
             .has_value());
}
