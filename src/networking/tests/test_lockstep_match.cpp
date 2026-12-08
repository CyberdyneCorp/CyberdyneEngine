// SPDX-License-Identifier: MIT
// ISSUE #82 — AN ONLINE LOCKSTEP MATCH, END TO END, OVER A TOY SIMULATION.
//
// Every case runs `LockstepMatch` over `SecureTransport` over the seeded simulated network: the
// lobby, the relay, the closed ticks, the turn delay, the hash rounds and the descent, drops,
// rejoins and the pause. The simulation is a toy — integer bodies that drift and bounce — because
// what is under test is the match, and a toy whose every field is known lets a case say exactly
// which field an injected divergence must be narrowed to. `src/game_backend/net_lockstep/tests/`
// runs the RTS's fixed-point battle through the same loop.

#include <cy/core/determinism/hash.h>
#include <cy/core/determinism/validator.h>

#include <cstdio>
#include <cstring>
#include <vector>

#include <cy/test/test.h>

#include "../tools/lockstep_harness.h"

using namespace cy::net_harness;
using cy::i64;
using cy::u32;
using cy::u64;
using cy::u8;
using cy::net::LockstepMatch;
using cy::net::MatchCommand;
using cy::net::MatchEnd;
using cy::net::MatchEvent;
using cy::net::MatchEventKind;
using cy::net::MatchPhase;
using cy::net::MatchSettings;
using cy::net::SlotKind;

namespace {

constexpr u32 kBodies = 12;

/// A command byte read as the signed velocity it carries.
[[nodiscard]] i64 signed_byte(u8 byte) noexcept {
    return byte < 128U ? static_cast<i64>(byte) : static_cast<i64>(byte) - 256;
}
constexpr i64 kBound = 4000;

/// Bodies on a square, each owned by a slot; a command sets one body's velocity.
class Drift final : public MatchSimulation {
public:
    explicit Drift(u32 peer) noexcept : peer_(peer) {
        for (u32 index = 0; index < kBodies; ++index) {
            bodies_[index] =
                Body{static_cast<i64>(index) * 300, static_cast<i64>(index) * 170, 0, 0};
        }
    }

    struct Body {
        i64 x = 0;
        i64 z = 0;
        i64 vx = 0;
        i64 vz = 0;
    };

    void apply(const MatchCommand& command) override {
        if (command.size != 3 || command.bytes[0] >= kBodies) {
            return;
        }
        Body& body = bodies_[command.bytes[0]];
        // The simulation's own rule: a slot moves only its bodies, every `slots_`-th.
        if (command.bytes[0] % slots_ != command.slot) {
            return;
        }
        body.vx = signed_byte(command.bytes[1]);
        body.vz = signed_byte(command.bytes[2]);
        ++applied_;
    }

    void event(const MatchEvent& event) override {
        if (event.kind == MatchEventKind::Drop) {
            ++drops_;
        }
    }

    void step(u64 tick) override {
        for (Body& body : bodies_) {
            body.x += body.vx;
            body.z += body.vz;
            if (body.x < 0 || body.x > kBound) {
                body.vx = -body.vx;
            }
            if (body.z < 0 || body.z > kBound) {
                body.vz = -body.vz;
            }
        }
        u64 fold = cy::determinism::fold_hash(digest_, tick);
        for (const Body& body : bodies_) {
            fold = cy::determinism::fold_hash(fold, static_cast<u64>(body.x));
            fold = cy::determinism::fold_hash(fold, static_cast<u64>(body.z));
            fold = cy::determinism::fold_hash(fold, static_cast<u64>(body.vx));
            fold = cy::determinism::fold_hash(fold, static_cast<u64>(body.vz));
        }
        digest_ = fold;
        ++ticks_;
    }

    cy::Status build(cy::net::RecordedStateTree& tree) override {
        using cy::determinism::HashLevel;
        if (cy::Status begun = tree.begin(HashLevel::World, 0, "drift"); !begun) {
            return begun;
        }
        if (cy::Status begun = tree.begin(HashLevel::Subsystem, 1, "bodies"); !begun) {
            return begun;
        }
        for (u32 index = 0; index < kBodies; ++index) {
            const Body& body = bodies_[index];
            if (cy::Status begun = tree.begin(HashLevel::Entity, index, "body"); !begun) {
                return begun;
            }
            if (cy::Status begun = tree.begin(HashLevel::Component, 1, "motion"); !begun) {
                return begun;
            }
            for (const auto& [id, name, value] : {Leaf{1, "x", body.x}, Leaf{2, "z", body.z},
                                                  Leaf{3, "vx", body.vx}, Leaf{4, "vz", body.vz}}) {
                if (cy::Status leaf = tree.field(id, name, value); !leaf) {
                    return leaf;
                }
            }
            if (cy::Status closed = tree.end(); !closed) {
                return closed;
            }
            if (cy::Status closed = tree.end(); !closed) {
                return closed;
            }
        }
        if (cy::Status closed = tree.end(); !closed) {
            return closed;
        }
        return tree.end();
    }

    u64 digest() const override { return digest_; }

    /// A slot's player: every few ticks it turns one of its bodies, from the tick and its slot.
    void play(u64 next, LockstepMatch& match) override {
        if (!scripted || match.local_slot() == cy::net::kNoSlot) {
            return;
        }
        const u8 slot = match.local_slot();
        if (next % (7U + slot) != 0 || next == last_play_) {
            return;
        }
        last_play_ = next;
        const u64 draw = cy::determinism::fold_hash(next, slot + 11U);
        const auto body = static_cast<u8>((((draw % 3U) * slots_) + slot) % kBodies);
        // Velocities from -4 to 4, as the bytes of their two's complement.
        const u8 bytes[3] = {body, static_cast<u8>(((draw >> 8U) % 9U) + 252U),
                             static_cast<u8>(((draw >> 16U) % 9U) + 252U)};
        if (match.submit({bytes, 3}).has_value()) {
            ++submitted_;
        }
    }

    /// Perturb one field, as a defect in one peer's simulation would.
    void corrupt(u32 body, i64 dx) noexcept { bodies_[body].x += dx; }

    bool scripted = true;
    u32 slots_ = 2;
    u32 applied_ = 0;
    u32 submitted_ = 0;
    u32 drops_ = 0;
    u64 ticks_ = 0;

private:
    struct Leaf {
        u64 id;
        const char* name;
        i64 value;
    };

    u32 peer_;
    Body bodies_[kBodies];
    u64 digest_ = 0x0D21F7ULL;
    u64 last_play_ = ~0ULL;
};

/// The drifts the factory made, by peer: the harness owns them, a case reads them.
std::vector<Drift*>& made_drifts() {
    static std::vector<Drift*> made;
    return made;
}

std::unique_ptr<MatchSimulation> make_drift(u32 peer) {
    auto made = std::make_unique<Drift>(peer);
    if (made_drifts().size() <= peer) {
        made_drifts().resize(peer + 1U);
    }
    made_drifts()[peer] = made.get();
    return made;
}

Drift& drift(MatchNetwork& net, u32 peer) {
    (void)net;
    return *made_drifts()[peer];
}

[[nodiscard]] MatchSettings settings_for(u32 slots) noexcept {
    MatchSettings settings;
    settings.seed = 0x5EED;
    settings.content_hash = 0xC0FFEE;
    std::snprintf(settings.map, sizeof(settings.map), "%s", "drift");
    settings.slot_count = slots;
    for (u32 index = 0; index < slots; ++index) {
        settings.slots[index] = {index == 0 ? SlotKind::Human : SlotKind::Open,
                                 static_cast<u8>(1U + (index % 2U))};
    }
    return settings;
}

/// A match of `slots` people: the host and `slots - 1` clients, joined, readied and started.
void open_match(MatchNetwork& net, u32 slots, const MatchSettings& settings) {
    net.add_host(settings);
    for (u32 index = 1; index < slots; ++index) {
        net.add_client();
    }
    for (u32 index = 0; index < slots; ++index) {
        drift(net, index).slots_ = slots;
    }
    CY_REQUIRE(net.start());
    CY_REQUIRE(net.healthy());
}

/// The offline run: one simulation fed the host's command log, tick by tick, to `ticks`.
[[nodiscard]] u64 offline_digest(const LockstepMatch& host, u64 ticks, u32 slots) {
    Drift alone(99);
    alone.slots_ = slots;
    const cy::Span<const MatchCommand> log = host.log();
    cy::usize cursor = 0;
    for (u64 tick = 0; tick < ticks; ++tick) {
        for (; cursor < log.size() && log[cursor].tick == tick; ++cursor) {
            alone.apply(log[cursor]);
        }
        alone.step(tick);
    }
    return alone.digest();
}

}  // namespace

// --- The lobby
// ------------------------------------------------------------------------------------

CY_TEST_CASE(
    "lockstep match: a lobby fills, readies and starts every peer with the same settings") {
    MatchNetwork net(41, make_drift);
    net.add_host(settings_for(2));
    net.add_client();
    for (u32 elapsed = 0; elapsed < 2000 && !net.all_in_lobby(); elapsed += 17) {
        net.frame();
    }
    LockstepMatch& host = *net.peer(0).match;
    LockstepMatch& client = *net.peer(1).match;
    CY_REQUIRE_EQ(client.phase(), MatchPhase::Lobby);
    CY_CHECK_EQ(client.local_slot(), 1U);
    CY_CHECK_NE(client.rejoin_token(), 0U);
    CY_CHECK_FALSE(host.can_start());  // the client is not ready
    CY_CHECK_FALSE(host.start().has_value());
    CY_REQUIRE(client.set_ready(true).has_value());
    for (u32 elapsed = 0; elapsed < 1000 && !host.can_start(); elapsed += 17) {
        net.frame();
    }
    CY_REQUIRE(host.can_start());
    CY_REQUIRE(host.start().has_value());
    for (u32 elapsed = 0; elapsed < 1000 && client.phase() != MatchPhase::Running; elapsed += 17) {
        net.frame();
    }
    CY_REQUIRE_EQ(client.phase(), MatchPhase::Running);
    // Both seats are in the frame record from the first tick: nobody is late before anybody could
    // have sent anything.
    CY_CHECK_EQ(host.frames().participant_count(), 2U);
    CY_CHECK_EQ(host.frames().late_decisions(), 0U);
    CY_CHECK_EQ(client.settings().seed, 0x5EEDU);
    CY_CHECK_EQ(std::strcmp(client.settings().map, "drift"), 0);
    CY_CHECK_EQ(client.slot(1).kind, SlotKind::Human);
    CY_CHECK_EQ(std::strcmp(client.slot(0).name, "host"), 0);
    CY_CHECK_EQ(std::strcmp(host.slot(1).name, "client"), 0);
    CY_CHECK_EQ(client.input_delay(), host.input_delay());
}

CY_TEST_CASE("lockstep match: a full lobby, another build and a running match refuse by name") {
    MatchNetwork net(42, make_drift);
    net.add_host(settings_for(2));
    net.add_client();
    cy::net::MatchConfig other = MatchNetwork::config("other");
    other.scope.build_id = 0xBAD;
    net.add_client(0, other);
    net.add_client();
    for (u32 elapsed = 0; elapsed < 2000; elapsed += 17) {
        net.frame();
    }
    // Which of the two compatible clients the host heard first is the network's; one has the slot
    // and the other is refused.
    const bool first = net.peer(1).match->phase() == MatchPhase::Lobby;
    CY_CHECK_EQ(net.peer(first ? 1 : 3).match->phase(), MatchPhase::Lobby);
    CY_CHECK_EQ(net.peer(first ? 3 : 1).match->end_reason(), MatchEnd::Full);
    CY_CHECK_EQ(net.peer(2).match->end_reason(), MatchEnd::Incompatible);
}

// --- In step
// --------------------------------------------------------------------------------------

namespace {

void in_step_at_150(u32 slots, u64 seed) {
    MatchNetwork net(seed, make_drift);
    net.network().set_conditions(round_trip_150());
    open_match(net, slots, settings_for(slots));
    constexpr u64 kTicks = 3600;  // a minute of match
    net.stop_at = kTicks;
    const u64 started_us = net.now_us();
    net.run_until(kTicks, 120'000);
    CY_REQUIRE(net.all_reached(kTicks));
    CY_REQUIRE(net.healthy());
    // The match ran at its tick rate: a minute of ticks took a minute, give or take the start's
    // delay, not less because a peer at the delay thought itself behind.
    const double seconds = static_cast<double>(net.now_us() - started_us) / 1e6;
    CY_CHECK_GE(seconds, 59.5);
    CY_CHECK_LE(seconds, 62.0);
    const u64 digest = net.peer(0).simulation->digest();
    cy::usize submitted = 0;
    for (u32 index = 0; index < slots; ++index) {
        CY_CHECK_EQ(net.peer(index).simulation->digest(), digest);
        CY_CHECK_GT(drift(net, index).submitted_, 100U);
        CY_CHECK_EQ(net.peer(index).match->counters().messages_malformed, 0U);
        submitted += drift(net, index).submitted_;
    }
    // Every command any peer submitted ran — none refused for its tick, nobody dropped — except
    // those still on their way when the peers stopped, at most a delay's worth of thoughts each.
    CY_CHECK_EQ(net.peer(0).match->counters().commands_refused, 0U);
    CY_CHECK_EQ(net.peer(0).match->counters().drops, 0U);
    CY_CHECK_LE(net.peer(0).match->log().size(), submitted);
    CY_CHECK_GE(net.peer(0).match->log().size() + (static_cast<cy::usize>(4) * slots), submitted);
    CY_CHECK_EQ(offline_digest(*net.peer(0).match, kTicks, slots), digest);
    CY_CHECK_FALSE(net.peer(0).match->desync().detected);
    CY_CHECK_GT(net.peer(0).match->counters().hashes_compared, 100U);
    // The delay followed the round trip. The transport measures 150 ms plus the jitter and the
    // frame it waited in — 170 to 185 ms — and the delay is that plus twice the measured jitter in
    // ticks, both send intervals (4) and the margin (2): 18 to 23, inside the 45-tick bound.
    CY_TEST_INFO("input delay ", net.peer(0).match->input_delay(), " round trip ",
                 net.peer(0).match->round_trip_ms());
    CY_CHECK_GE(net.peer(0).match->input_delay(), 17U);
    CY_CHECK_LE(net.peer(0).match->input_delay(), 24U);
    // A command waits the delay, as every peer's does.
    const double latency = net.peer(1).match->mean_command_latency_ticks();
    CY_CHECK_GE(latency, 15.0);
    CY_CHECK_LE(latency, 26.0);
    CY_CHECK_GE(net.peer(0).match->counters().delay_changes, 1U);
}

}  // namespace

CY_TEST_CASE("lockstep match: two peers at 150 ms with loss stay in step for a minute") {
    in_step_at_150(2, 43);
}

CY_TEST_CASE("lockstep match: four peers at 150 ms with loss stay in step for a minute") {
    in_step_at_150(4, 44);
}

// --- The descent
// ----------------------------------------------------------------------------------

CY_TEST_CASE("lockstep match: an injected divergence is detected and narrowed to its field") {
    MatchNetwork net(45, make_drift);
    net.network().set_conditions(round_trip_150());
    open_match(net, 3, settings_for(3));
    net.run_until(600, 60'000);
    CY_REQUIRE(net.all_reached(600));
    // Body 5's x, on peer 2 only: what one machine's defect would do.
    const u8 corrupted = net.peer(2).match->local_slot();
    drift(net, 2).corrupt(5, 3);
    net.run_until(900, 60'000);
    const cy::net::DesyncReport& report = net.peer(0).match->desync();
    CY_REQUIRE(report.detected);
    CY_REQUIRE(report.narrowed);
    CY_CHECK_EQ(report.slot, corrupted);  // the minority of three
    CY_CHECK_EQ(report.against, 0U);
    CY_CHECK_EQ(report.field.entity, 5U);
    CY_CHECK_EQ(report.field.component, 1U);
    CY_CHECK_EQ(report.field.field, 1U);
    CY_CHECK_EQ(std::strcmp(report.field_name, "x"), 0);
    CY_CHECK_EQ(std::strcmp(report.component_name, "motion"), 0);
    CY_CHECK(report.has_values);
    CY_CHECK_NE(report.diverged_value, report.agreed_value);
    CY_CHECK_LE(report.probes, cy::determinism::kHashDepth);
    // Every peer was told, and holds the same report.
    for (u32 index = 1; index < 3; ++index) {
        const cy::net::DesyncReport& told = net.peer(index).match->desync();
        CY_CHECK(told.detected);
        CY_CHECK_EQ(told.tick, report.tick);
        CY_CHECK_EQ(told.field.entity, 5U);
        CY_CHECK_EQ(std::strcmp(told.field_name, "x"), 0);
        CY_CHECK_EQ(told.diverged_value, report.diverged_value);
    }
    char line[256];
    CY_CHECK_GT(cy::net::format_desync(line, sizeof(line), report), 0U);
}

CY_TEST_CASE("lockstep match: when the host is the one that diverged, the majority says so") {
    MatchNetwork net(53, make_drift);
    open_match(net, 3, settings_for(3));
    net.run_until(300, 30'000);
    drift(net, 0).corrupt(2, -5);
    net.run_until(600, 30'000);
    const cy::net::DesyncReport& report = net.peer(0).match->desync();
    CY_REQUIRE(report.detected);
    CY_REQUIRE(report.narrowed);
    // Both clients agree with each other and not with the host: the host is the minority.
    CY_CHECK_EQ(report.slot, 0U);
    CY_CHECK_NE(report.against, 0U);
    CY_CHECK_EQ(report.field.entity, 2U);
    CY_CHECK_EQ(std::strcmp(report.field_name, "x"), 0);
    CY_CHECK_EQ(report.agreed_value - report.diverged_value, 5);
}

CY_TEST_CASE("lockstep match: a host that leaves leaves its clients every tick it closed") {
    MatchNetwork net(54, make_drift);
    open_match(net, 2, settings_for(2));
    net.run_until(600, 30'000);
    LockstepMatch& client = *net.peer(1).match;
    net.peer(0).match->leave();
    net.peer(0).silent = true;
    for (u32 elapsed = 0; elapsed < 7000; elapsed += 17) {
        net.frame();
    }
    CY_CHECK_EQ(client.phase(), MatchPhase::Ended);
    CY_CHECK_EQ(client.end_reason(), MatchEnd::HostLost);
    // The ticks the host closed before it went are the client's to run, and it ran them.
    CY_CHECK_EQ(net.peer(1).next, client.frontier());
    CY_CHECK_GE(net.peer(1).next, net.peer(0).next);
    // What the link moved is still known after the link is gone.
    CY_CHECK_GT(client.bytes_in(), 1000U);
    CY_CHECK_GT(client.bytes_out(), 1000U);
}

CY_TEST_CASE("lockstep match: the descent over the wire names what localise() names") {
    // Two trees in one process, the second with one field changed; the probe's answers walked by
    // `probe_compare` must stop where `determinism::localise()` does.
    cy::net::RecordedStateTree left(allocator());
    cy::net::RecordedStateTree right(allocator());
    Drift a(0);
    Drift b(1);
    b.corrupt(9, 1);
    CY_REQUIRE(a.build(left).has_value());
    CY_REQUIRE(b.build(right).has_value());
    cy::determinism::FieldDivergence local;
    cy::determinism::localise(left.tree(), right.tree(), local);
    CY_REQUIRE(local.diverged);

    cy::net::ProbePath path;
    cy::Array<cy::net::ProbeChild> children(allocator());
    cy::net::ProbeDecision decision;
    u32 steps = 0;
    for (; steps < cy::determinism::kHashDepth; ++steps) {
        CY_REQUIRE(cy::net::probe_children(right, path, children).has_value());
        decision = cy::net::probe_compare(left, path, children.span());
        if (decision.step != cy::net::ProbeStep::Descend) {
            break;
        }
        path = decision.next;
    }
    CY_REQUIRE_EQ(decision.step, cy::net::ProbeStep::Leaf);
    CY_REQUIRE(decision.has_values);
    // The leaf's path is the localised one below the root.
    CY_REQUIRE_EQ(decision.next.depth + 1U, local.depth);
    for (u32 index = 0; index < decision.next.depth; ++index) {
        CY_CHECK_EQ(decision.next.levels[index], local.path.levels[index + 1U]);
        CY_CHECK_EQ(decision.next.ids[index], local.path.ids[index + 1U]);
    }
    CY_CHECK_EQ(decision.local_hash, local.left);
    CY_CHECK_EQ(decision.remote_hash, local.right);
    CY_CHECK_EQ(decision.remote_value - decision.local_value, 1);
}

// --- Drops and returns
// ----------------------------------------------------------------------------

CY_TEST_CASE("lockstep match: a silent peer stalls the others for no more than the drop bound") {
    MatchNetwork net(46, make_drift);
    net.network().set_conditions(round_trip_150());
    MatchSettings settings = settings_for(3);
    settings.drop_after_ms = 1500;
    open_match(net, 3, settings);
    net.run_until(900, 60'000);
    CY_REQUIRE(net.all_reached(900));
    const u8 lost = net.peer(2).match->local_slot();
    net.peer(2).silent = true;  // the process died: no goodbye
    net.watch_gaps();
    net.stop_at = 2400;
    net.run_until(2400, 60'000);
    CY_REQUIRE(net.peer(0).next >= 2400);
    CY_REQUIRE(net.peer(1).next >= 2400);
    // The bound: the drop deadline, plus what the drop's frame takes to cross and the catch-up.
    for (u32 index = 0; index < 2; ++index) {
        CY_CHECK_LE(net.peer(index).longest_gap_us, (1500U + 400U) * 1000U);
        CY_CHECK_GE(net.peer(index).longest_gap_us, 1000U * 1000U);
        CY_CHECK_EQ(drift(net, index).drops_, 1U);
    }
    CY_CHECK_EQ(net.peer(0).match->counters().drops, 1U);
    CY_CHECK(net.peer(0).match->slot(lost).dropped);
    CY_CHECK_EQ(net.peer(0).match->frames().late_decisions(), 1U);
    CY_CHECK_EQ(net.peer(0).match->frames().participant_count(), 2U);
    CY_CHECK_EQ(net.peer(0).simulation->digest(), net.peer(1).simulation->digest());
    CY_CHECK_EQ(offline_digest(*net.peer(0).match, net.peer(0).next, 3),
                net.peer(0).simulation->digest());
}

CY_TEST_CASE("lockstep match: a dropped player rejoins, re-simulates and plays on in step") {
    MatchNetwork net(47, make_drift);
    net.network().set_conditions(round_trip_150());
    open_match(net, 2, settings_for(2));
    net.run_until(600, 60'000);
    const u64 token = net.peer(1).match->rejoin_token();
    net.peer(1).silent = true;
    net.run_until(1500, 60'000);
    CY_REQUIRE(net.peer(0).match->slot(1).dropped);
    const u32 back = net.add_client(token);
    drift(net, back).slots_ = 2;
    net.run_until(4000, 120'000);
    LockstepMatch& host = *net.peer(0).match;
    LockstepMatch& returned = *net.peer(back).match;
    CY_REQUIRE_EQ(returned.phase(), MatchPhase::Running);
    CY_CHECK_EQ(returned.local_slot(), 1U);
    CY_CHECK_EQ(host.counters().rejoins, 1U);
    CY_CHECK_FALSE(host.slot(1).dropped);
    net.stop_at = 4200;
    net.run_until(4200, 60'000);
    CY_REQUIRE(net.peer(back).next >= 4200);
    CY_CHECK_EQ(net.peer(back).simulation->digest(), net.peer(0).simulation->digest());
    // It plays again after its return: the host applied its commands.
    CY_CHECK_GT(drift(net, back).submitted_, 20U);
    CY_CHECK_FALSE(host.desync().detected);
}

CY_TEST_CASE("lockstep match: under the AI policy the host plays a dropped slot") {
    MatchNetwork net(48, make_drift);
    MatchSettings settings = settings_for(2);
    settings.drop_policy = cy::net::DropPolicy::Ai;
    open_match(net, 2, settings);
    net.run_until(300, 30'000);
    net.peer(1).silent = true;
    net.run_until(1200, 30'000);
    LockstepMatch& host = *net.peer(0).match;
    CY_REQUIRE(host.slot(1).dropped);
    CY_CHECK(host.slot(1).ai);
    const u8 bytes[3] = {1, 2, 2};  // body 1 is slot 1's
    CY_REQUIRE(host.submit_as(1, {bytes, 3}).has_value());
    CY_CHECK_FALSE(host.submit_as(0, {bytes, 3}).has_value());
    const cy::usize before = host.log().size();
    net.run_until(1300, 30'000);
    bool found = false;
    for (cy::usize index = before; index < host.log().size(); ++index) {
        found = found || host.log()[index].slot == 1U;
    }
    CY_CHECK(found);
}

// --- The pause and the delay
// ----------------------------------------------------------------------

CY_TEST_CASE("lockstep match: a pause stops every peer at one tick and a resume goes on") {
    MatchNetwork net(49, make_drift);
    net.network().set_conditions(round_trip_150());
    open_match(net, 2, settings_for(2));
    net.run_until(300, 30'000);
    CY_REQUIRE(net.peer(1).match->request_pause(true).has_value());
    for (u32 elapsed = 0; elapsed < 3000; elapsed += 17) {
        net.frame();
    }
    const u64 host_at = net.peer(0).next;
    CY_CHECK_EQ(net.peer(1).next, host_at);
    CY_CHECK_EQ(net.peer(0).match->phase(), MatchPhase::Paused);
    CY_CHECK_EQ(net.peer(1).match->phase(), MatchPhase::Paused);
    CY_CHECK_EQ(net.peer(0).match->paused_by(), 1U);
    for (u32 elapsed = 0; elapsed < 1000; elapsed += 17) {
        net.frame();
    }
    CY_CHECK_EQ(net.peer(0).next, host_at);  // still held
    CY_REQUIRE(net.peer(0).match->request_pause(false).has_value());
    net.stop_at = host_at + 600;
    net.run_until(host_at + 600, 30'000);
    CY_CHECK_EQ(net.peer(0).match->phase(), MatchPhase::Running);
    CY_CHECK_EQ(net.peer(0).simulation->digest(), net.peer(1).simulation->digest());
}

CY_TEST_CASE("lockstep match: the turn delay follows a round trip that grows and shrinks") {
    MatchNetwork net(50, make_drift);
    open_match(net, 2, settings_for(2));
    net.run_until(300, 30'000);
    const u32 fast = net.peer(0).match->input_delay();
    CY_CHECK_LE(fast, 8U);
    cy::net::NetworkConditions slow;
    slow.latency_ms = 150;  // 300 ms round trip
    net.network().set_conditions(slow);
    net.run_until(1500, 60'000);
    const u32 slowed = net.peer(0).match->input_delay();
    CY_CHECK_GE(slowed, 22U);
    net.network().set_conditions(cy::net::NetworkConditions{});
    net.run_until(3000, 60'000);
    CY_CHECK_LE(net.peer(0).match->input_delay(), fast + 2U);
    CY_CHECK_EQ(net.peer(1).match->input_delay(), net.peer(0).match->input_delay());
    net.stop_at = 3200;
    net.run_until(3200, 60'000);
    CY_CHECK_EQ(net.peer(0).simulation->digest(), net.peer(1).simulation->digest());
    // The issue tick never went back: every command ran at the tick it was issued for, which the
    // offline run reproduces.
    CY_CHECK_EQ(offline_digest(*net.peer(0).match, 3200, 2), net.peer(0).simulation->digest());
}

// --- Refusals
// -------------------------------------------------------------------------------------

namespace {

/// The application's rule: slot 1 may move only odd bodies.
bool odd_only(void* user, u8 slot, cy::Span<const u8> command) noexcept {
    (void)user;
    return slot != 1U || (command.size() == 3 && command[0] % 2U == 1U);
}

}  // namespace

CY_TEST_CASE("lockstep match: the host's filter refuses a command for another slot's units") {
    MatchNetwork net(51, make_drift);
    cy::net::MatchConfig config = MatchNetwork::config("host");
    config.filter = odd_only;
    net.add_host(settings_for(2), config);
    net.add_client();
    drift(net, 0).scripted = false;
    drift(net, 1).scripted = false;
    CY_REQUIRE(net.start());
    net.run_until(60, 10'000);
    const u8 foreign[3] = {2, 1, 1};
    const u8 own[3] = {3, 1, 1};
    CY_REQUIRE(net.peer(1).match->submit({foreign, 3}).has_value());
    CY_REQUIRE(net.peer(1).match->submit({own, 3}).has_value());
    net.run_until(200, 10'000);
    CY_CHECK_EQ(net.peer(0).match->counters().commands_refused, 1U);
    CY_CHECK_EQ(net.peer(0).match->log().size(), 1U);
    CY_CHECK_EQ(net.peer(0).match->log()[0].bytes[0], 3U);
}

CY_TEST_CASE("lockstep match: malformed messages are counted and change nothing") {
    MatchNetwork net(52, make_drift);
    open_match(net, 2, settings_for(2));
    net.run_until(120, 10'000);
    LockstepMatch& host = *net.peer(0).match;
    cy::net::SecureTransport& client = net.peer(1).endpoint->transport;
    // A truncated turn, a truncated hash, an unknown type; a turn declaring a tick a day away,
    // which would let one client fill the host's queue; a hash for a tick that is no exchange,
    // which could only evict real rounds.
    const u8 backwards[] = {3, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    const u8 truncated[] = {4, 1, 2, 3};
    const u8 unknown[] = {99};
    const u8 far[] = {3, 0, 0, 0, 0, 0, 0x10, 0, 0,  // through: 2^52
                      0, 0, 0, 0, 0, 0, 0, 0,        // frames acknowledged: 0
                      0, 0, 0, 0,                    // events acknowledged: 0
                      0, 0};                         // no commands
    const u8 stray_hash[] = {4, 7, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8};
    const cy::net::PeerId server = net.peer(1).match->host_peer();
    for (const cy::Span<const u8> bytes :
         {cy::Span<const u8>{backwards}, cy::Span<const u8>{truncated},
          cy::Span<const u8>{unknown}, cy::Span<const u8>{far}, cy::Span<const u8>{stray_hash}}) {
        CY_REQUIRE(client
                       .send(server, cy::net::match_channel::kControl,
                             cy::net::DeliveryMode::ReliableOrdered, bytes)
                       .has_value());
    }
    const cy::usize log_before = host.log().size();
    net.stop_at = 400;
    net.run_until(400, 10'000);
    CY_CHECK_EQ(host.counters().messages_malformed, 5U);
    CY_CHECK_GE(host.log().size(), log_before);
    CY_CHECK_EQ(net.peer(0).simulation->digest(), net.peer(1).simulation->digest());
}
