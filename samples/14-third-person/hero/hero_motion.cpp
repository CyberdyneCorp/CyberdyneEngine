// SPDX-License-Identifier: MIT
// hero_motion.cpp — footfalls, stride speeds and the pose program. See hero_motion.h.

#include "hero_motion.h"

#include <cy/core/memory/array.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/graph/cybergraph.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <utility>
#include <vector>

namespace sample::tps {
namespace {

using cy::f32;
using cy::Name;
using cy::Status;
using cy::Transform;
using cy::u16;
using cy::u32;
using cy::usize;
using cy::Vec3;
namespace animation = cy::animation;
namespace graph = cy::graph;

/// How finely a clip is looked at, a second.
constexpr f32 kSamplesPerSecond = 240.0F;
/// A foot this close to the lowest it goes is on the ground, metres.
constexpr f32 kPlanted = 0.015F;
/// Metres a second from which a landing is all stride.
constexpr f32 kLandingInStride = 2.2F;
/// Where the jump on the spot sits in the space of jumps, and the leap: the speed the game gives an
/// airborne hero stops at its walk's. The library's jump holds the arms straight out, so at a
/// standstill part of the leap is already in it.
constexpr f32 kHopPlace = -4.0F;
constexpr f32 kLeapPlace = 1.8F;

/// One foot over one cycle.
struct FootTrack {
    /// The lower of heel and toe over where each rests, a sample at a time.
    std::vector<f32> height;
    /// The toe over where it rests, and how far back it is.
    std::vector<f32> toe_height;
    std::vector<f32> toe_back;
};

/// A joint's place in the model under a local pose.
[[nodiscard]] Vec3 place_of(const animation::Skeleton& skeleton, u16 joint,
                            cy::Span<const Transform> local) noexcept {
    Vec3 at{0.0F, 0.0F, 0.0F};
    for (u16 cursor = joint; cursor != animation::kInvalidJoint;
         cursor = skeleton.joints()[cursor].parent) {
        at = local[cursor].transform_point(at);
    }
    return at;
}

[[nodiscard]] Status track_feet(const animation::Skeleton& skeleton, const animation::Clip& clip,
                                u32 samples, FootTrack (&out)[2]) {
    cy::Array<Transform> local(cy::system_allocator(cy::MemoryDomain::Animation));
    if (Status sized = local.resize(skeleton.joint_count()); !sized) {
        return sized;
    }
    animation::ClipCursor cursor(cy::system_allocator(cy::MemoryDomain::Animation));
    animation::SampleStats stats;
    const auto mask = animation::JointMask::all(skeleton.joint_count());
    for (u32 sample = 0; sample < samples; ++sample) {
        skeleton.reference_pose(local.span());
        const f32 time = clip.duration() * static_cast<f32>(sample) / static_cast<f32>(samples);
        if (Status posed = clip.sample_unwrapped(time, mask, cursor, local.span(), stats); !posed) {
            return posed;
        }
        for (u32 side = 0; side < 2U; ++side) {
            const u16 foot = skeleton.find(Name::intern(kHeroLegs[side].foot));
            const u16 toe = skeleton.find(Name::intern(kHeroLegs[side].toe));
            if (foot == animation::kInvalidJoint || toe == animation::kInvalidJoint) {
                return cy::fail(cy::ErrorCode::NotFound, "the hero's rig has no foot of that name");
            }
            const Vec3 at = place_of(skeleton, toe, local.span());
            const f32 heel = place_of(skeleton, foot, local.span()).y -
                             skeleton.bind_model()[foot].translation.y;
            const f32 ball = at.y - skeleton.bind_model()[toe].translation.y;
            out[side].height.push_back(std::min(heel, ball));
            out[side].toe_height.push_back(ball);
            out[side].toe_back.push_back(at.z);
        }
    }
    return cy::ok();
}

[[nodiscard]] std::vector<bool> planted(const std::vector<f32>& height) {
    const f32 lowest = *std::ranges::min_element(height);
    std::vector<bool> down;
    down.reserve(height.size());
    for (const f32 at : height) {
        down.push_back(at < lowest + kPlanted);
    }
    return down;
}

/// The sample a foot comes down on, or the sample count for one that never does or never leaves.
/// The longest time in the air ends in the footfall; a shorter one is a heel rolling on to its toe.
[[nodiscard]] usize landing_of(const std::vector<bool>& down) {
    const usize count = down.size();
    usize landing = count;
    usize longest = 0;
    usize in_air = 0;
    for (usize step = 0; step < count * 2U; ++step) {
        if (!down[step % count]) {
            ++in_air;
            continue;
        }
        if (in_air > longest && in_air < count) {
            longest = in_air;
            landing = step % count;
        }
        in_air = 0;
    }
    return landing;
}

/// Metres a second the toe goes backwards while it is down: the middle of what it does from one
/// sample to the next, so the toe settling and peeling off at either end do not count.
[[nodiscard]] f32 ground_speed(const FootTrack& foot, f32 sample_seconds) {
    const std::vector<bool> down = planted(foot.toe_height);
    std::vector<f32> speeds;
    for (usize sample = 1; sample < down.size(); ++sample) {
        if (down[sample] && down[sample - 1U]) {
            speeds.push_back((foot.toe_back[sample] - foot.toe_back[sample - 1U]) / sample_seconds);
        }
    }
    if (speeds.empty()) {
        return 0.0F;
    }
    const auto middle = speeds.begin() + static_cast<std::ptrdiff_t>(speeds.size() / 2U);
    std::ranges::nth_element(speeds, middle);
    return *middle;
}

// --- The program --------------------------------------------------------------------------------

[[nodiscard]] graph::Literal literal_name(const char* value) noexcept {
    graph::Literal literal;
    literal.type = Name::intern("name");
    literal.text = Name::intern(value);
    return literal;
}

[[nodiscard]] graph::Literal literal_number(f32 value) noexcept {
    graph::Literal literal;
    literal.type = Name::intern("float");
    literal.value = graph::Immediate::scalar(value);
    return literal;
}

[[nodiscard]] graph::Literal literal_bool(bool value) noexcept {
    graph::Literal literal;
    literal.type = Name::intern("bool");
    literal.value.mask = value ? 1U : 0U;
    return literal;
}

[[nodiscard]] graph::Literal literal_vec2(f32 x, f32 y) noexcept {
    graph::Literal literal;
    literal.type = Name::intern("vec2");
    literal.value.x = x;
    literal.value.y = y;
    return literal;
}

[[nodiscard]] graph::Literal literal_vec3(Vec3 value) noexcept {
    graph::Literal literal;
    literal.type = Name::intern("vec3");
    literal.value.x = value.x;
    literal.value.y = value.y;
    literal.value.z = value.z;
    return literal;
}

/// Authors a pose graph one node at a time, keeping the first failure.
class Authoring {
public:
    Authoring(graph::Graph& graph) noexcept : graph_(&graph) {}

    void node(graph::NodeKey key, const char* type) noexcept {
        keep(graph_->add_node(key, Name::intern(type)));
    }
    void property(graph::NodeKey key, const char* name, const graph::Literal& value) noexcept {
        keep(graph_->set_property(key, Name::intern(name), value));
    }
    void connect(graph::NodeKey from, graph::NodeKey to, const char* pin) noexcept {
        keep(graph_->connect(from, Name::intern("pose"), to, Name::intern(pin)));
    }
    /// A clip node playing `which` on a clock of its own.
    void clip(graph::NodeKey key, HeroClip which, f32 duration) noexcept {
        char clock[32];
        (void)std::snprintf(clock, sizeof(clock), "clock_%s", hero_clip_name(which));
        node(key, "pose.clip");
        property(key, "clip", literal_name(hero_clip_name(which)));
        property(key, "duration", literal_number(duration));
        property(key, "loop", literal_bool(which <= kJog || which == kFall));
        property(key, "time_parameter", literal_name(clock));
    }
    /// Foot placement on both legs over pose `input`, faded by `feet`, into `state`.
    void feet(graph::NodeKey key, graph::NodeKey input, f32 ankle_height) noexcept {
        node(key, "pose.foot_ik");
        const HeroLeg& left = kHeroLegs[0];
        const HeroLeg& right = kHeroLegs[1];
        const std::pair<const char*, const char*> joints[] = {
            {"pelvis", kHeroHips},   {"hip_l", left.thigh},        {"knee_l", left.shin},
            {"ankle_l", left.foot},  {"hip_r", right.thigh},       {"knee_r", right.shin},
            {"ankle_r", right.foot}, {"weight_parameter", "feet"},
        };
        for (const auto& [name, value] : joints) {
            property(key, name, literal_name(value));
        }
        property(key, "ankle_height", literal_number(ankle_height));
        // The hips go down at most a riser and a bit: on a stair a walk's trailing foot can be
        // three treads below, and a hero that crouched to reach it would climb squatting.
        property(key, "max_pelvis_drop", literal_number(0.2F));
        property(key, "pole", literal_vec3(Vec3{0.0F, 0.0F, -1.0F}));
        property(key, "smoothing", literal_number(0.06F));
        connect(input, key, "a");
    }
    /// A jump on the spot and one from a stride, over `speed`.
    void airborne(graph::NodeKey key, graph::NodeKey hop, graph::NodeKey leap) noexcept {
        node(key, "pose.blend1d");
        property(key, "x_parameter", literal_name("speed"));
        connect(hop, key, "s0");
        property(key, "s0", literal_vec2(kHopPlace, 0.0F));
        connect(leap, key, "s1");
        property(key, "s1", literal_vec2(kLeapPlace, 0.0F));
    }
    void state(graph::NodeKey key, const char* name, graph::NodeKey input) noexcept {
        node(key, "pose.state");
        property(key, "name", literal_name(name));
        connect(input, key, "pose");
    }

    [[nodiscard]] const Status& status() const noexcept { return status_; }

private:
    void keep(const Status& step) noexcept {
        if (status_ && !step) {
            status_ = step;
        }
    }

    graph::Graph* graph_;
    Status status_ = cy::ok();
};

[[nodiscard]] Status author_states(const HeroMotion& motion, graph::Graph& authored) noexcept {
    Authoring author(authored);
    // LOCOMOTION: idle, walk and jog on a synchronised one-dimensional space over `speed`.
    constexpr graph::NodeKey kSpace = 100;
    author.node(kSpace, "pose.blend1d");
    author.property(kSpace, "x_parameter", literal_name("speed"));
    author.property(kSpace, "sync", literal_bool(true));
    const std::pair<HeroClip, f32> samples[] = {
        {kIdle, 0.0F}, {kWalk, motion.walk_speed}, {kJog, motion.jog_speed}};
    for (u32 sample = 0; sample < std::size(samples); ++sample) {
        const auto [clip, speed] = samples[sample];
        char pin[8];
        (void)std::snprintf(pin, sizeof(pin), "s%u", sample);
        const graph::NodeKey node = 101U + sample;
        author.clip(node, clip, motion.durations[clip]);
        author.connect(node, kSpace, pin);
        author.property(kSpace, pin, literal_vec2(speed, 0.0F));
    }
    author.feet(110, kSpace, motion.ankle_height);
    // Ascending state keys, so locomotion — the lowest — is the entry state.
    author.state(10, "locomotion", 110);
    author.clip(200, kJump, motion.durations[kJump]);
    author.clip(201, kLeap, motion.durations[kLeap]);
    author.airborne(202, 200, 201);
    author.state(20, "jump", 202);
    author.clip(210, kFall, motion.durations[kFall]);
    author.clip(211, kReach, motion.durations[kReach]);
    author.airborne(212, 210, 211);
    author.state(30, "fall", 212);
    // A LANDING ON THE MOVE stays in its stride: a crouch held over ground still going by would
    // skid on both feet. Standing, the whole crouch; at a walk, a dip of it.
    author.clip(220, kLand, motion.durations[kLand]);
    author.node(222, "pose.blend1d");
    author.property(222, "x_parameter", literal_name("speed"));
    author.connect(220, 222, "s0");
    author.property(222, "s0", literal_vec2(0.0F, 0.0F));
    author.connect(kSpace, 222, "s1");
    author.property(222, "s1", literal_vec2(kLandingInStride, 0.0F));
    author.feet(221, 222, motion.ankle_height);
    author.state(40, "land", 221);
    return author.status();
}

}  // namespace

const char* hero_clip_name(HeroClip clip) noexcept {
    constexpr const char* kNames[kHeroClips] = {"hero_idle", "hero_walk", "hero_jog",
                                                "hero_jump", "hero_fall", "hero_land",
                                                "hero_leap", "hero_reach"};
    return kNames[clip];
}

Status measure_stride(const animation::Skeleton& skeleton, const animation::Clip& clip,
                      Stride& out) {
    const auto samples = static_cast<u32>(std::lround(clip.duration() * kSamplesPerSecond));
    if (samples < 2U) {
        return cy::fail(cy::ErrorCode::InvalidArgument, "a stride lasts longer than that");
    }
    FootTrack feet[2];
    if (Status tracked = track_feet(skeleton, clip, samples, feet); !tracked) {
        return tracked;
    }
    const f32 sample_seconds = clip.duration() / static_cast<f32>(samples);
    out.speed = 0.0F;
    for (u32 side = 0; side < 2U; ++side) {
        const usize landing = landing_of(planted(feet[side].height));
        if (landing >= samples) {
            return cy::fail(cy::ErrorCode::InvalidArgument,
                            "a stride plants each foot and lifts it again");
        }
        out.lands[side] = static_cast<f32>(landing) * sample_seconds;
        out.speed += ground_speed(feet[side], sample_seconds) * 0.5F;
    }
    return cy::ok();
}

cy::Expected<graph::pose::PoseProgram, cy::Error> compile_hero_program(
    cy::Allocator& allocator, const HeroMotion& motion) noexcept {
    graph::NodeRegistry registry(allocator);
    if (Status registered = graph::pose::register_pose_nodes(registry); !registered) {
        return cy::make_unexpected(registered.error());
    }
    graph::Graph authored(allocator, Name::intern("hero"));
    if (Status made = author_states(motion, authored); !made) {
        return cy::make_unexpected(made.error());
    }
    authored.resolve(registry);
    graph::DiagnosticSink sink(allocator);
    cy::Expected<graph::pose::PoseProgram, cy::Error> program =
        graph::pose::compile_pose(authored, registry, motion.joints, sink);
    if (program && sink.errors() != 0) {
        return cy::fail(cy::ErrorCode::InvalidArgument, "the hero's pose graph did not compile");
    }
    return program;
}

}  // namespace sample::tps
