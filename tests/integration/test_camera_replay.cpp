// SPDX-License-Identifier: MIT
// `integration.camera_replay` — `camera-system`'s "Networking and replay", the replay half.
//
// "Replays SHALL reconstruct cameras from recorded gameplay state, input, and camera mode events,
// and SHALL additionally support recording an authored camera track for directed replay
// presentation." Scenario: "WHEN a replay is played THEN cameras SHALL be reconstructed from
// recorded state and mode events, with an authored track available for directed playback."
//
// A small session: a runner moved by commands, and the camera's mode — which rig, which subject —
// changed by commands too, because a camera mode is gameplay's decision (`camera-system`: the
// camera is not authoritative, so a mode is the one camera fact a replay has to carry). Everything
// goes into a `replay::RecordLog` as command records; NO camera pose is recorded. Playback rebuilds
// the simulation and a fresh camera server from the log alone and must produce, tick for tick, the
// exact pose the live session showed. Then an authored `CameraDirection` track takes over for the
// ticks it covers — directed playback — and the reconstructed camera resumes where it ends.

#include <cy/core/memory/system_allocator.h>
#include <cy/replay/log.h>
#include <cy/replay/playback.h>
#include <cy/servers/camera/server.h>
#include <cy/test/test.h>

#include <cstring>
#include <vector>

using namespace cy;

namespace {

Allocator& memory() {
    return system_allocator(MemoryDomain::Engine);
}

constexpr u64 kTicks = 240;
constexpr gameplay::CommandTypeId kMove{1};
constexpr gameplay::CommandTypeId kCameraMode{2};

struct MovePayload {
    f32 velocity_x = 0.0F;
    f32 velocity_z = 0.0F;
};

struct CameraModePayload {
    u32 rig = 0;      // 0: behind; 1: overhead
    u32 subject = 0;  // 0: the runner; 1: the bystander
};

camera::RigNodeDesc node(const char* id, const char* input, camera::RigNodeKind kind) {
    camera::RigNodeDesc desc;
    desc.id = Name::intern(id);
    desc.input = input == nullptr ? Name{} : Name::intern(input);
    desc.kind = kind;
    return desc;
}

/// The simulation and the camera that presents it. The same class runs live and in playback; the
/// only difference is where the commands come from.
struct Session {
    Vec3 positions[2] = {Vec3{0.0F, 0.0F, 0.0F}, Vec3{30.0F, 0.0F, -10.0F}};
    Vec3 velocity{0.0F, 0.0F, 0.0F};
    camera::CameraServer cameras{memory()};
    camera::RigHandle rigs[2];
    CameraModePayload mode;

    Session() {
        CY_REQUIRE(static_cast<bool>(cameras.configure(camera::CameraServerConfig{})));
        CY_REQUIRE(static_cast<bool>(cameras.initialize()));
        for (u32 index = 0; index < 2; ++index) {
            camera::RigDefinition definition(memory());
            definition.name = Name::intern(index == 0 ? "behind" : "overhead");
            (void)definition.nodes.push_back(node("target", nullptr, camera::RigNodeKind::Target));
            camera::RigNodeDesc follow = node("follow", "target", camera::RigNodeKind::Follow);
            follow.follow.space = camera::FollowSpace::World;
            follow.follow.offset = index == 0 ? Vec3{0.0F, 2.0F, 6.0F} : Vec3{0.0F, 25.0F, 1.0F};
            follow.follow.position_half_life = 0.15F;
            (void)definition.nodes.push_back(follow);
            camera::RigNodeDesc look = node("look", "follow", camera::RigNodeKind::LookAt);
            look.look_at.rotation_half_life = 0.1F;
            (void)definition.nodes.push_back(look);
            (void)definition.nodes.push_back(node("output", "look", camera::RigNodeKind::Output));
            auto created = cameras.create_definition(definition);
            CY_REQUIRE(static_cast<bool>(created));
            auto made = cameras.create_rig(*created, camera::RigConfig{});
            CY_REQUIRE(static_cast<bool>(made));
            rigs[index] = *made;
            camera::TargetBinding binding;
            binding.kind = camera::TargetKind::Entity;
            binding.stable_id = 1;
            CY_REQUIRE(static_cast<bool>(cameras.set_target(rigs[index], binding)));
        }
    }

    void apply(const gameplay::Command& command) {
        if (command.type == kMove) {
            MovePayload move;
            CY_REQUIRE(command.read_payload(move));
            velocity = Vec3{move.velocity_x, 0.0F, move.velocity_z};
        } else if (command.type == kCameraMode) {
            CY_REQUIRE(command.read_payload(mode));
        }
    }

    /// One tick of simulation and one camera evaluation.
    Transform step(u64 tick) {
        positions[0] = positions[0] + velocity * (1.0F / 60.0F);
        camera::TargetSample sample;
        sample.stable_id = 1;
        sample.valid = true;
        sample.transform.translation = positions[mode.subject & 1U];
        camera::EvaluationContext context;
        context.tick = tick;
        context.simulation = true;
        context.delta_seconds = 1.0F / 60.0F;
        context.targets = Span<const camera::TargetSample>(&sample, 1);
        const camera::RigHandle rig = rigs[mode.rig & 1U];
        CY_REQUIRE(static_cast<bool>(cameras.evaluate(rig, context)));
        return cameras.evaluated(rig)->pose;
    }
};

/// What the live session commanded, tick by tick: the runner turns twice, and the camera goes
/// overhead at 80 and spectates the bystander at 160.
bool command_at(u64 tick, gameplay::Command& out) {
    out = gameplay::Command{};
    out.tick = tick;
    if (tick == 0 || tick == 60 || tick == 120) {
        out.type = kMove;
        return out.set_payload(MovePayload{tick == 60 ? -3.0F : 4.0F, tick == 120 ? 2.0F : 0.0F});
    }
    if (tick == 80 || tick == 160) {
        out.type = kCameraMode;
        return out.set_payload(CameraModePayload{1U, tick == 160 ? 1U : 0U});
    }
    return false;
}

/// Exactly equal, component by component: a replay that is close is a replay that diverged.
bool same(const Transform& a, const Transform& b) {
    return a.translation.x == b.translation.x && a.translation.y == b.translation.y &&
           a.translation.z == b.translation.z && a.rotation.x == b.rotation.x &&
           a.rotation.y == b.rotation.y && a.rotation.z == b.rotation.z &&
           a.rotation.w == b.rotation.w;
}

}  // namespace

CY_TEST_CASE(
    "camera replay: the camera is rebuilt from recorded state and mode events alone, and "
    "an authored track directs it") {
    // LIVE: play, and record commands — never a camera pose.
    replay::RecordLog log(memory(), replay::CompatibilityManifest{});
    std::vector<Transform> shown;
    {
        Session live;
        for (u64 tick = 0; tick < kTicks; ++tick) {
            replay::LogRecord record;
            if (command_at(tick, record.command)) {
                record.kind = replay::RecordKind::Command;
                record.tick = tick;
                CY_REQUIRE(log.append(record).has_value());
                live.apply(record.command);
            }
            shown.push_back(live.step(tick));
        }
    }
    CY_REQUIRE(log.size() == 5U);
    for (u32 index = 0; index < log.size(); ++index) {
        CY_CHECK(log.at(index).kind == replay::RecordKind::Command);
    }

    // DIRECTED PRESENTATION: an authored camera track over ticks 100 to 139, a pose in its payload.
    // Separate from the log, as `replay-and-rollback` requires.
    replay::PresentationTrackSet tracks(memory());
    auto director = tracks.add(replay::PresentationTrackKind::CameraDirection, "director");
    CY_REQUIRE(director.has_value());
    Transform authored = Transform::identity();
    authored.translation = Vec3{-12.0F, 8.0F, 40.0F};
    replay::PresentationSample cue;
    cue.tick = 100;
    cue.payload_size = static_cast<u16>(sizeof(Transform));
    std::memcpy(cue.payload, &authored, sizeof(Transform));
    CY_REQUIRE((*director)->append(cue).has_value());
    replay::PresentationSample release;
    release.tick = 140;  // an empty sample: the director lets go
    CY_REQUIRE((*director)->append(release).has_value());

    // PLAYBACK, twice: reconstructed only, and directed.
    for (const bool directed : {false, true}) {
        Session playback;
        u32 next = 0;
        u32 mismatches = 0;
        u32 directed_frames = 0;
        for (u64 tick = 0; tick < kTicks; ++tick) {
            while (next < log.size() && log.at(next).tick == tick) {
                playback.apply(log.at(next).command);
                ++next;
            }
            Transform pose = playback.step(tick);
            replay::PresentationSample sample;
            if (directed && tracks.camera_override(tick, sample) &&
                sample.payload_size == sizeof(Transform)) {
                std::memcpy(&pose, sample.payload, sizeof(Transform));
                ++directed_frames;
                CY_CHECK(same(pose, authored));
                continue;
            }
            mismatches += same(pose, shown[tick]) ? 0U : 1U;
        }
        // Every frame the director did not take is the live session's frame, bit for bit — which
        // includes the ticks after the director let go, because reconstruction kept running
        // beneath it rather than resuming from the authored pose.
        CY_CHECK_EQ(mismatches, 0U);
        CY_CHECK_EQ(directed_frames, directed ? 40U : 0U);
    }

    // And the reconstruction really did follow the mode events: overhead from 80, on the
    // bystander from 160.
    CY_CHECK_GT(shown[100].translation.y, 20.0F);
    CY_CHECK_LT(shown[70].translation.y, 3.0F);
    CY_CHECK_NEAR(shown[kTicks - 1].translation.x, 30.0F, 0.5F);
}
