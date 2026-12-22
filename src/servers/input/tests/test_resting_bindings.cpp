// SPDX-License-Identifier: MIT
// The end-of-tick pass leaves resting bindings alone, and no trigger fires on a different tick.
//
// `InputUser::finish_tick` evaluates a binding at the tick's own timestamp only when that can
// change what the action reports. A binding that is steady with nothing to republish (no `Pressed`,
// no `Triggered`), and is the only binding of its action, is skipped: a hold that is not held, a
// tap that finished, a hold that completed. Before that rule such a binding was evaluated every
// tick because its trigger kind is time-based, although an unactuated `Hold`, `Tap` or `DoubleTap`
// reads the clock only from an event.
//
// Two kinds of case, and both are needed:
//
//   * LOCKSTEP. Two servers with the same population are fed the same events. The reference forces
//     a full pass every tick (`note_devices_changed()`), so every binding is fully evaluated, which
//     is the behaviour the skip must be indistinguishable from. Every action record of every user
//     is compared after every tick: flags, transition counts, value, phase, the winning binding and
//     the outcome. A skip that drops a hold waiting on the clock, a tap's release, an action with a
//     second binding, or a binding that still had a level to publish shows up as a mismatch on the
//     tick it happens.
//   * STATED TICKS. The lockstep compares two runs of one implementation, so a few cases also name
//     the tick a trigger must fire on, computed by hand from the timestamps, including the
//     boundaries the comparisons are written with (`>=` for a hold, `<=` for a tap).

#include "fixture.h"

#include <cstdio>
#include <cstring>
#include <iterator>
#include <string>
#include <vector>

using namespace cy::input_test;
using cy::f32;
using cy::u32;
using cy::u64;

namespace {

/// A 60 Hz tick, in nanoseconds. A tick's timestamp is `tick * kTick`.
constexpr Nanoseconds kTick = 16'666'667;
constexpr cy::f32 kDelta = 1.0F / 60.0F;

[[nodiscard]] Nanoseconds tick_time(u64 tick) noexcept {
    return static_cast<Nanoseconds>(tick) * kTick;
}

/// What a lockstep population binds. Each entry is one action, with the control and trigger of its
/// binding; `second` gives the action a second binding in the same context, so the skip's
/// only-binding rule is exercised in both directions.
struct ActionSpec {
    const char* name = "";
    TriggerKind trigger = TriggerKind::Down;
    f32 duration = 0.0F;
    Control control;
    Control second;
    TriggerKind second_trigger = TriggerKind::Down;
};

const ActionSpec kActions[] = {
    {"hold", TriggerKind::Hold, 0.3F, key_control(Key::H), {}, TriggerKind::Down},
    {"tap", TriggerKind::Tap, 0.2F, key_control(Key::T), {}, TriggerKind::Down},
    {"double_tap", TriggerKind::DoubleTap, 0.25F, key_control(Key::D), {}, TriggerKind::Down},
    {"pulse", TriggerKind::Pulse, 0.1F, key_control(Key::P), {}, TriggerKind::Down},
    {"pressed", TriggerKind::Pressed, 0.0F, key_control(Key::Q), {}, TriggerKind::Down},
    {"released", TriggerKind::Released, 0.0F, key_control(Key::R), {}, TriggerKind::Down},
    {"down", TriggerKind::Down, 0.0F, key_control(Key::S), {}, TriggerKind::Down},
    {"threshold",
     TriggerKind::Threshold,
     0.0F,
     gamepad_control(GamepadControl::RightTrigger),
     {},
     TriggerKind::Down},
    {"pad_hold",
     TriggerKind::Hold,
     0.25F,
     gamepad_control(GamepadControl::South),
     {},
     TriggerKind::Down},
    {"pad_tap",
     TriggerKind::Tap,
     0.15F,
     gamepad_control(GamepadControl::West),
     {},
     TriggerKind::Down},
    // Two bindings of one action: the hold on the pad and a level key beside it.
    {"hold_or_key", TriggerKind::Hold, 0.2F, gamepad_control(GamepadControl::East),
     key_control(Key::K), TriggerKind::Down},
    // Two time-based bindings of one action.
    {"tap_or_hold", TriggerKind::Tap, 0.2F, gamepad_control(GamepadControl::North),
     key_control(Key::J), TriggerKind::Hold},
};
constexpr u32 kActionCount = sizeof(kActions) / sizeof(kActions[0]);

/// The controls the random script moves, by device class. A device only ever reports its own
/// class's controls, as every backend does: the registry keeps a device's levels by control code,
/// so a key event on a pad would set the pad control with the same code.
const Control kScriptKeys[] = {
    key_control(Key::H), key_control(Key::T), key_control(Key::D), key_control(Key::P),
    key_control(Key::Q), key_control(Key::R), key_control(Key::S), key_control(Key::K),
    key_control(Key::J), key_control(Key::G),
};
const Control kScriptPadControls[] = {
    gamepad_control(GamepadControl::RightTrigger), gamepad_control(GamepadControl::South),
    gamepad_control(GamepadControl::West),         gamepad_control(GamepadControl::East),
    gamepad_control(GamepadControl::North),
};

[[nodiscard]] Binding binding_of(ActionId action, Control control, TriggerKind trigger,
                                 f32 duration) noexcept {
    Binding binding = simple(action, control, trigger);
    binding.trigger.duration_seconds = duration;
    if (trigger == TriggerKind::Threshold) {
        binding.trigger.threshold = 0.6F;
    }
    return binding;
}

/// One server with the lockstep population: every user holds the same context, user 0 has a
/// keyboard and a pad, and every other user two pads.
struct World {
    explicit World(u32 users) noexcept : server(allocator()), user_count(users) {}

    void start() {
        InputServerConfig config;
        config.users = user_count;
        config.event_capacity = 1024;
        CY_REQUIRE(server.configure(config).has_value());
        CY_REQUIRE(server.initialize().has_value());
        for (u32 index = 0; index < kActionCount; ++index) {
            ActionDeclaration declaration;
            declaration.name = cy::Name::intern(kActions[index].name);
            declaration.stable_id = ActionStableId{index + 1U};
            declaration.type = ActionValueType::Digital;
            auto declared = server.actions().declare(declaration);
            CY_REQUIRE(declared.has_value());
            actions.push_back(*declared);
        }
        CY_REQUIRE(server.finalize_declarations().has_value());
        MappingContext context(allocator());
        for (u32 index = 0; index < kActionCount; ++index) {
            const ActionSpec& spec = kActions[index];
            CY_REQUIRE(
                context.add(binding_of(actions[index], spec.control, spec.trigger, spec.duration))
                    .has_value());
            if (spec.second.is_valid()) {
                CY_REQUIRE(context
                               .add(binding_of(actions[index], spec.second, spec.second_trigger,
                                               spec.duration))
                               .has_value());
            }
        }
        auto registered = server.register_context(std::move(context));
        CY_REQUIRE(registered.has_value());
        for (u32 user = 0; user < user_count; ++user) {
            CY_REQUIRE(server.user(user).push_context(*registered, 0).has_value());
            const DeviceKind first = user == 0 ? DeviceKind::Keyboard : DeviceKind::Gamepad;
            devices.push_back(connect(first, user, 0));
            devices.push_back(connect(DeviceKind::Gamepad, user, 1));
        }
    }

    DeviceId connect(DeviceKind kind, u32 user, u32 slot) {
        DeviceDescription description;
        description.kind = kind;
        char hardware[32] = {};
        (void)std::snprintf(hardware, sizeof(hardware), "device-%u-%u", user, slot);
        description.hardware_id = cy::Name::intern(hardware);
        auto connected = server.devices().connect(description, 0);
        CY_REQUIRE(connected.has_value());
        CY_REQUIRE(server.assign(*connected, user, 0).has_value());
        return *connected;
    }

    void submit(u32 device, Control control, f32 value, Nanoseconds at) {
        DeviceEvent event;
        event.timestamp = at;
        event.device = devices[device];
        event.control = control;
        event.value = value;
        server.submit(event);
    }

    /// Device 0 is user 0's keyboard; every other device is a pad.
    [[nodiscard]] static bool is_keyboard(u32 device) noexcept { return device == 0; }

    InputServer server;
    u32 user_count;
    std::vector<ActionId> actions;
    /// Two per user: `devices[user * 2]` is the keyboard for user 0 and a pad for the others.
    std::vector<DeviceId> devices;
};

/// The skipping server and its full-pass reference, driven together.
struct Lockstep {
    explicit Lockstep(u32 users) : candidate(users), reference(users) {
        candidate.start();
        reference.start();
    }

    void submit(u32 device, Control control, f32 value, Nanoseconds at) {
        candidate.submit(device, control, value, at);
        reference.submit(device, control, value, at);
    }

    /// Resolve one tick on both and compare every action record. Returns the mismatches.
    u32 resolve(u64 tick) {
        for (u32 user = 0; user < reference.user_count; ++user) {
            reference.server.user(user).note_devices_changed();
        }
        candidate.server.resolve_tick(tick, tick_time(tick), kDelta);
        reference.server.resolve_tick(tick, tick_time(tick), kDelta);
        u32 mismatches = 0;
        for (u32 user = 0; user < candidate.user_count; ++user) {
            for (u32 index = 0; index < kActionCount; ++index) {
                mismatches += compare(tick, user, index) ? 0U : 1U;
                record(user, index);
            }
        }
        return mismatches;
    }

    /// Fold the skipping server's whole record for one action into `digest`, every field the
    /// comparison reads and those it reads only for one-binding actions alike.
    void record(u32 user, u32 index) noexcept {
        const ActionId action = candidate.actions[index];
        const InputUser& got = candidate.server.user(user);
        const ActionState& state = got.action_state(action);
        const auto bits = [](f32 value) {
            u32 out = 0;
            std::memcpy(&out, &value, sizeof(out));
            return out;
        };
        const u64 fields[] = {state.flags,
                              state.press_count,
                              state.release_count,
                              static_cast<u64>(state.phase),
                              state.binding,
                              state.context_slot,
                              static_cast<u64>(got.outcome(action)),
                              bits(state.value.axis.x),
                              bits(state.value.axis.y)};
        for (const u64 field : fields) {
            digest = (digest ^ field) * 0x100000001B3ULL;
        }
    }

    [[nodiscard]] bool compare(u64 tick, u32 user, u32 index) {
        const ActionId action = candidate.actions[index];
        const InputUser& got = candidate.server.user(user);
        const InputUser& want = reference.server.user(user);
        const ActionState& a = got.action_state(action);
        const ActionState& b = want.action_state(action);
        // What a trigger reports, for every action.
        bool same = a.flags == b.flags && a.press_count == b.press_count &&
                    a.release_count == b.release_count && a.value.axis.x == b.value.axis.x &&
                    a.value.axis.y == b.value.axis.y;
        // And the whole record for an action with one binding, the only kind the skip applies to.
        // With two, which binding's phase and outcome the record ends with depends on which of
        // them the end-of-tick pass visits, and level triggers at rest were skipped long before
        // this rule: those fields differ from a full pass already, and the skip leaves such an
        // action alone.
        if (!kActions[index].second.is_valid()) {
            same = same && a.phase == b.phase && a.binding == b.binding &&
                   a.context_slot == b.context_slot && got.outcome(action) == want.outcome(action);
        }
        if (!same && first_mismatch.empty()) {
            char line[256] = {};
            (void)std::snprintf(
                line, sizeof(line),
                "tick %llu user %u action %s: flags %u/%u phase %u/%u binding %u/%u "
                "outcome %u/%u (skipping/full pass)",
                static_cast<unsigned long long>(tick), user, kActions[index].name, a.flags, b.flags,
                static_cast<u32>(a.phase), static_cast<u32>(b.phase), a.binding, b.binding,
                static_cast<u32>(got.outcome(action)), static_cast<u32>(want.outcome(action)));
            first_mismatch = line;
        }
        return same;
    }

    World candidate;
    World reference;
    std::string first_mismatch;
    /// FNV-1a over every action record of every user after every tick.
    u64 digest = 0xCBF29CE484222325ULL;
};

/// A small deterministic generator, so a failing script is the same script on every run.
struct Script {
    u64 state = 0x9E3779B97F4A7C15ULL;
    u32 next(u32 bound) noexcept {
        state ^= state << 13U;
        state ^= state >> 7U;
        state ^= state << 17U;
        return static_cast<u32>(state % bound);
    }
};

/// The settings that force a full pass, changed in the middle of the script on both servers alike:
/// user 1's focus leaves gameplay for a second, and user 0 plays a second with hold-to-toggle.
void settings_change(Lockstep& lockstep, u64 tick) {
    for (World* world : {&lockstep.candidate, &lockstep.reference}) {
        if (tick == 500 || tick == 560) {
            world->server.user(1).set_focus(tick == 500 ? FocusLayer::Interface
                                                        : FocusLayer::Gameplay);
        }
        if (tick == 700 || tick == 760) {
            AccessibilitySettings settings;
            settings.hold_to_toggle = tick == 700;
            world->server.user(0).set_accessibility(settings);
        }
    }
}

/// `lockstep.digest` after the lockstep script, recorded from the implementation that evaluated
/// every time-based binding at the end of every tick (main at 4414b241).
constexpr u64 kRecordedLockstepDigest = 0xD0F71BF807C72956ULL;
/// The same, after the rebinding script.
constexpr u64 kRecordedRebindingDigest = 0x13D328C7CD289CE6ULL;

}  // namespace

CY_TEST_CASE("input: resting bindings skipped at the end of the tick change nothing, in lockstep") {
    // Three users, two devices each, every trigger kind, and actions with one and two bindings,
    // driven for 1200 ticks by a seeded script: bursts of presses and releases, stretches of quiet
    // longer than any duration, events on the tick boundary itself, and controls held across many
    // ticks.
    Lockstep lockstep(3);
    Script script;
    u32 mismatches = 0;
    constexpr u64 kTicks = 1200;
    for (u64 tick = 1; tick <= kTicks; ++tick) {
        // A quiet stretch every so often: forty ticks is two thirds of a second, longer than every
        // duration in the population, so every hold completes and every tap expires inside one.
        const bool quiet = (tick / 40U) % 3U == 2U;
        const u32 events = quiet ? 0U : script.next(4);
        for (u32 index = 0; index < events; ++index) {
            const u32 device = script.next(static_cast<u32>(lockstep.candidate.devices.size()));
            const Control control =
                lockstep.candidate.is_keyboard(device)
                    ? kScriptKeys[script.next(std::size(kScriptKeys))]
                    : kScriptPadControls[script.next(std::size(kScriptPadControls))];
            const f32 value = control == gamepad_control(GamepadControl::RightTrigger)
                                  ? static_cast<f32>(script.next(5)) / 4.0F
                                  : static_cast<f32>(script.next(2));
            // One event in four lands exactly on the previous tick's timestamp, the rest inside
            // the window.
            const Nanoseconds offset =
                script.next(4) == 0 ? 0 : 1 + static_cast<Nanoseconds>(script.next(16'000'000));
            lockstep.submit(device, control, value, tick_time(tick - 1) + offset);
        }
        settings_change(lockstep, tick);
        mismatches += lockstep.resolve(tick);
    }
    CY_TEST_INFO(lockstep.first_mismatch);
    CY_CHECK_EQ(mismatches, 0U);
    // The same script on the implementation before the skip, recorded: every field of every record
    // of every tick, including the two-binding actions' phase and outcome the comparison above
    // leaves out. A change to what any action reports changes this number.
    std::fprintf(stderr, "input resting: lockstep digest 0x%016llX\n",
                 static_cast<unsigned long long>(lockstep.digest));
    CY_CHECK_EQ(lockstep.digest, kRecordedLockstepDigest);
}

CY_TEST_CASE(
    "input: a rebinding in the middle of a hold behaves the same with resting bindings "
    "skipped") {
    // A rebinding rebuilds the user's table and starts every binding's state afresh. Before and
    // after it, the skip has to agree with the full pass: the hold the player was in the middle of,
    // the key that now drives it, and the old key that no longer does.
    Lockstep lockstep(2);
    u32 mismatches = 0;
    u64 tick = 1;
    const auto run = [&](u64 until) {
        for (; tick <= until; ++tick) {
            mismatches += lockstep.resolve(tick);
        }
    };
    lockstep.submit(0, key_control(Key::H), 1.0F, tick_time(0) + 1);
    run(5);
    for (World* world : {&lockstep.candidate, &lockstep.reference}) {
        BindingOverride rebind;
        rebind.action = ActionStableId{1};  // "hold"
        rebind.scheme = SchemeKind::KeyboardMouse;
        rebind.slot = 0;
        rebind.control = key_control(Key::G);
        CY_REQUIRE(world->server.user(0).profile().set(rebind).has_value());
        world->server.user(0).invalidate();
    }
    run(10);
    // The old key is still down and no longer bound; the new one is pressed and held past the
    // duration, then released, then the old key is released after a quiet stretch.
    lockstep.submit(0, key_control(Key::G), 1.0F, tick_time(10) + 5);
    run(40);
    lockstep.submit(0, key_control(Key::G), 0.0F, tick_time(40));
    run(60);
    lockstep.submit(0, key_control(Key::H), 0.0F, tick_time(60) + 3);
    run(80);
    CY_TEST_INFO(lockstep.first_mismatch);
    CY_CHECK_EQ(mismatches, 0U);
    std::fprintf(stderr, "input resting: rebinding digest 0x%016llX\n",
                 static_cast<unsigned long long>(lockstep.digest));
    CY_CHECK_EQ(lockstep.digest, kRecordedRebindingDigest);
}

CY_TEST_CASE(
    "input: a hold fires on the tick its duration elapses, after a rest and on the "
    "boundary") {
    // Hold of 0.3 s. The first press lands exactly on tick 1's timestamp and nothing else happens,
    // so the hold reaches its duration at tick_time(1) + 0.3 s = 316.666667 ms: tick 18 (300.000006
    // ms) is short of it and tick 19 (316.666673 ms) is the first to reach it. The release then
    // leaves the binding at rest for a long stretch the end-of-tick pass skips, and a second hold
    // must fire on its own tick in just the same way.
    World world(1);
    world.start();
    const ActionId hold = world.actions[0];
    const auto triggered_at = [&](u64 from, u64 to) {
        for (u64 tick = from; tick <= to; ++tick) {
            world.server.resolve_tick(tick, tick_time(tick), kDelta);
            if (world.server.user(0).action_state(hold).triggered()) {
                return tick;
            }
        }
        return u64{0};
    };
    world.submit(0, key_control(Key::H), 1.0F, tick_time(1));
    CY_CHECK_EQ(triggered_at(1, 40), 19U);
    world.submit(0, key_control(Key::H), 0.0F, tick_time(40) + 1);
    world.server.resolve_tick(41, tick_time(41), kDelta);
    CY_CHECK(world.server.user(0).action_state(hold).just_released());
    // A long rest, every tick of which skips the binding, then the same hold again, pressed exactly
    // 0.3 s before a tick: `>=` fires it on that tick, not the next.
    for (u64 tick = 42; tick < 300; ++tick) {
        world.server.resolve_tick(tick, tick_time(tick), kDelta);
        CY_REQUIRE_FALSE(world.server.user(0).action_state(hold).triggered());
    }
    const auto duration = static_cast<Nanoseconds>(0.3F * 1e9F);
    world.submit(0, key_control(Key::H), 1.0F, tick_time(320) - duration);
    CY_CHECK_EQ(triggered_at(300, 400), 320U);
}

CY_TEST_CASE(
    "input: a tap fires on its release up to its duration and cancels one nanosecond "
    "after, however long it rested") {
    World world(1);
    world.start();
    const ActionId tap = world.actions[1];
    const auto duration = static_cast<Nanoseconds>(0.2F * 1e9F);
    const auto rest = [&](u64 from, u64 to) {
        for (u64 tick = from; tick <= to; ++tick) {
            world.server.resolve_tick(tick, tick_time(tick), kDelta);
            CY_REQUIRE_FALSE(world.server.user(0).action_state(tap).triggered());
        }
    };
    // Released exactly at the duration: `<=`, so it fires, on the tick the release lands in.
    world.submit(0, key_control(Key::T), 1.0F, tick_time(10) + 7);
    rest(11, 12);
    world.submit(0, key_control(Key::T), 0.0F, tick_time(10) + 7 + duration);
    world.server.resolve_tick(23, tick_time(23), kDelta);
    CY_CHECK(world.server.user(0).action_state(tap).triggered());
    CY_CHECK_EQ(world.server.user(0).action_state(tap).phase, TriggerPhase::Triggered);
    // A finished tap rests, skipped, for five seconds; the next tap, one nanosecond too long,
    // cancels on its own release tick and does not fire.
    rest(24, 330);
    world.submit(0, key_control(Key::T), 1.0F, tick_time(330) + 1);
    rest(331, 340);
    world.submit(0, key_control(Key::T), 0.0F, tick_time(330) + 2 + duration);
    world.server.resolve_tick(343, tick_time(343), kDelta);
    const ActionState& state = world.server.user(0).action_state(tap);
    CY_CHECK_FALSE(state.triggered());
    CY_CHECK(has_flag(state.flags, ActionFlag::Cancelled));
    CY_CHECK_EQ(state.phase, TriggerPhase::Cancelled);
}

CY_TEST_CASE("input: a quiet tick evaluates no resting hold, tap or double tap") {
    // What the skip is for. A user whose holds, taps and double taps have all been pressed and
    // released, and then left alone, is evaluated not at all on a quiet tick — the same count a
    // population of level triggers has always had. The action records still say why nothing
    // happened.
    World world(1);
    world.start();
    u64 tick = 1;
    const auto tap = [&](u32 device, Control control) {
        world.submit(device, control, 1.0F, tick_time(tick) + 1);
        world.server.resolve_tick(tick, tick_time(tick), kDelta);
        ++tick;
        world.submit(device, control, 0.0F, tick_time(tick) + 1);
        world.server.resolve_tick(tick, tick_time(tick), kDelta);
        ++tick;
    };
    for (const Control control : kScriptKeys) {
        tap(0, control);
    }
    for (const Control control : kScriptPadControls) {
        tap(1, control);
    }
    // Long enough for every hold to have been abandoned, every tap to have finished and every
    // level trigger to have settled from Completed to Idle.
    for (const u64 settled = tick + 60; tick < settled; ++tick) {
        world.server.resolve_tick(tick, tick_time(tick), kDelta);
    }
    const u64 before = world.server.user(0).bindings_evaluated();
    for (const u64 quiet = tick + 30; tick < quiet; ++tick) {
        world.server.resolve_tick(tick, tick_time(tick), kDelta);
    }
    // What is left is four bindings a tick: the pulse, which reads the clock, and the three
    // time-based bindings of the two actions with two bindings each, which the skip leaves alone.
    // Every other time-based binding — two holds, two taps and the double tap — rests.
    const u64 evaluated = world.server.user(0).bindings_evaluated() - before;
    CY_CHECK_EQ(evaluated, 30U * 4U);
    CY_CHECK_EQ(world.server.user(0).outcome(world.actions[0]), ActionOutcome::BelowThreshold);
    CY_CHECK_EQ(world.server.user(0).outcome(world.actions[1]), ActionOutcome::BelowThreshold);
}

CY_TEST_CASE("input: while the inspector traces, a resting binding is still evaluated and traced") {
    // The inspector wants every stage of every binding on the tick it is opened, which is usually a
    // tick where nothing happened. Tracing turns the skip off, so a finished tap that would rest
    // still leaves its binding, its phase and its outcome in the trace.
    World world(1);
    world.start();
    const ActionId tap = world.actions[1];
    CY_REQUIRE(world.server.user(0).trace().enable(world.server.actions().count(), 64).has_value());
    world.submit(0, key_control(Key::T), 1.0F, tick_time(1) + 1);
    world.server.resolve_tick(1, tick_time(1), kDelta);
    world.submit(0, key_control(Key::T), 0.0F, tick_time(2) + 1);
    world.server.resolve_tick(2, tick_time(2), kDelta);
    for (u64 tick = 3; tick < 10; ++tick) {
        world.server.resolve_tick(tick, tick_time(tick), kDelta);
    }
    const ActionTrace* trace = world.server.user(0).trace().action(tap);
    CY_REQUIRE(trace != nullptr);
    CY_CHECK_EQ(trace->binding, world.server.user(0).action_state(tap).binding);
    CY_CHECK_EQ(trace->phase, TriggerPhase::Triggered);
    CY_CHECK_EQ(trace->outcome, ActionOutcome::BelowThreshold);
}
