// SPDX-License-Identifier: MIT
// ONLINE PLAY UNDER A BAD NETWORK: prediction and reconciliation, interpolation, lag compensation,
// and a match that replays. Issue #82.
//
// Every case runs a listen server and its clients on the seeded simulated network — 100 and 200 ms
// round trips, loss, jitter, reordering — each end with its own ECS world, physics world and
// character controllers, as each process of a real match has. The numbers each case bounds are
// what `docs/guides/online-play.md` quotes.

#include "netplay_fixture.h"

#include <cy/networking/predictor.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <vector>

using namespace cy::netplay_test;
using cy::f32;
using cy::f64;
using cy::u32;
using cy::u64;
using cy::Vec3;

namespace {

[[nodiscard]] cy::net::NetworkConditions bad_network(u32 round_trip_ms, u32 jitter_ms,
                                                     u32 loss_percent) noexcept {
    cy::net::NetworkConditions conditions;
    conditions.latency_ms = round_trip_ms / 2;
    conditions.jitter_ms = jitter_ms;
    conditions.loss_percent = loss_percent;
    conditions.reorder_percent = loss_percent;
    return conditions;
}

/// The walk the predicted player takes: into a wall and along it, jumping and crouching, so the
/// prediction meets every branch of the character step.
[[nodiscard]] NetInput walk(u64 tick) noexcept {
    NetInput input;
    const u64 phase = (tick / 90) % 4;
    const f32 speed = phase == 2 ? 7.0F : 4.0F;
    const f32 directions[4][2] = {{1.0F, 0.0F}, {0.0F, -1.0F}, {-1.0F, 0.0F}, {0.6F, 0.8F}};
    input.velocity_x = directions[phase][0] * speed;
    input.velocity_z = directions[phase][1] * speed;
    input.jump_speed = tick % 75 == 0 ? 5.0F : 0.0F;
    input.height = (tick / 40) % 5 == 3 ? 1.1F : 1.8F;
    return input;
}

/// Back and forth along x at four metres a second: what an observer draws.
[[nodiscard]] NetInput pace(u64 tick) noexcept {
    NetInput input;
    input.velocity_x = ((tick / 120) % 2 == 0) ? -4.0F : 4.0F;
    return input;
}

[[nodiscard]] Vec3 position_of(const cy::physics::CharacterController& controller) noexcept {
    return controller.state().transform.translation;
}

/// The server's position of `player` after each input it applied, by the input's sequence.
using Trace = std::map<u32, Vec3>;

void note_server(Match& match, u32 player, Trace& trace) {
    const Avatar* avatar = match.server_avatar(player);
    if (avatar != nullptr && avatar->sequence != 0) {
        trace[avatar->sequence] = Vec3{avatar->position[0], avatar->position[1],
                                       avatar->position[2]};
    }
}

}  // namespace

CY_TEST_CASE("netplay: the predicted player is where the server puts it, at 100 and 200 ms") {
    for (const u32 round_trip : {100U, 200U}) {
        CY_TEST_INFO("round trip ", round_trip, " ms");
        Match match(1, bad_network(round_trip, round_trip / 10, 5));
        match.start();
        match.connect();
        const u32 player = match.session(1).local_player();
        CY_REQUIRE_EQ(player, 2U);

        // What the client predicted for each input the moment it issued it, and the server's state
        // after the same input.
        Trace predicted;
        Trace server;
        for (u32 step = 0; step < 900; ++step) {
            match.step([&](u32 end, u64 tick, NetInput& input) {
                if (end != 1) {
                    return false;
                }
                input = walk(tick);
                return true;
            });
            const NetplaySession& client = match.session(1);
            const auto* controller = match.character(1, match.end(1).local);
            CY_REQUIRE(controller != nullptr);
            predicted[static_cast<u32>(client.stats().newest_input)] = position_of(*controller);
            note_server(match, player, server);
        }
        // Let the last inputs arrive and be acknowledged.
        for (u32 step = 0; step < 90; ++step) {
            match.step({});
            note_server(match, player, server);
        }

        // EVERY INPUT the server applied, compared with the prediction made when it was issued.
        u32 compared = 0;
        f64 worst = 0.0;
        for (const auto& [sequence, at] : server) {
            const auto found = predicted.find(sequence);
            if (found == predicted.end()) {
                continue;
            }
            ++compared;
            worst = std::max(worst, static_cast<f64>(cy::length(found->second - at)));
        }
        const cy::net::PredictorReport report = match.session(1).stats().prediction;
        std::printf("netplay prediction rtt=%u compared=%u worst_m=%.9f matched=%llu corrected=%llu "
                    "replayed=%llu late=%llu missed=%llu\n",
                    round_trip, compared, worst, static_cast<unsigned long long>(report.matched),
                    static_cast<unsigned long long>(report.corrected),
                    static_cast<unsigned long long>(report.replayed),
                    static_cast<unsigned long long>(match.server().stats().inputs_late),
                    static_cast<unsigned long long>(match.server().stats().inputs_missed));
        CY_CHECK_GE(compared, 800U);
        // The same step from the same state: the prediction IS the server, to a micrometre.
        CY_CHECK_LE(worst, 1e-6);
        // The only corrections: inputs the server never had, every copy of them lost. The client
        // predicted each and the server, rightly, did not apply what it never heard.
        CY_CHECK_LE(report.corrected, match.server().stats().inputs_missed);
        CY_CHECK_GE(report.matched, cy::u64{100});
    }
}

CY_TEST_CASE("netplay: a correction the server makes is reconciled and the client converges") {
    for (const u32 round_trip : {100U, 200U}) {
        CY_TEST_INFO("round trip ", round_trip, " ms");
        Match match(1, bad_network(round_trip, round_trip / 10, 5));
        match.start();
        match.connect();
        const u32 player = match.session(1).local_player();
        Trace predicted;
        Trace server;
        u64 frozen_at = 0;
        u64 teleported_at = 0;
        f64 largest_correction = 0.0;
        f64 worst_drawn_step = 0.0;
        Vec3 last_drawn{0.0F, 0.0F, 0.0F};
        const Vec3 elsewhere{-8.0F, 0.0F, -8.0F};
        for (u32 step = 0; step < 900; ++step) {
            // THE SERVER INTERVENES twice: it holds the player still for a second — its inputs
            // still applied, moving nothing — and later moves it across the arena. The client
            // predicted neither.
            match.step(
                [&](u32 end, u64 tick, NetInput& input) {
                    if (end != 1) {
                        return false;
                    }
                    input = walk(tick);
                    return true;
                },
                [&](Match& m) {
                    if (step == 200) {
                        frozen_at = m.tick();
                        CY_REQUIRE(m.server().control_player(player, nullptr, false).has_value());
                    } else if (step == 260) {
                        CY_REQUIRE(m.server().control_player(player, nullptr, true).has_value());
                    } else if (step == 500) {
                        teleported_at = m.tick();
                        CY_REQUIRE(m.server().control_player(player, &elsewhere, true).has_value());
                    }
                });
            const auto* controller = match.character(1, match.end(1).local);
            CY_REQUIRE(controller != nullptr);
            predicted[static_cast<u32>(match.session(1).stats().newest_input)] =
                position_of(*controller);
            note_server(match, player, server);
            // WHAT IS DRAWN of the local player after a correction blends: it starts where the
            // prediction was and is never more than a frame's blend away from the last frame.
            // The feet, not the capsule's centre, which a crouch moves by itself.
            const Vec3 drawn = position_of(*controller) + match.session(1).local_correction() -
                               Vec3{0.0F, controller->description().height * 0.5F, 0.0F};
            largest_correction = std::max(
                largest_correction,
                static_cast<f64>(cy::length(match.session(1).local_correction())));
            // Through the hold and its release, well before the teleport, which is a snap by design.
            if (step > 150 && step < 450) {
                worst_drawn_step = std::max(worst_drawn_step,
                                            static_cast<f64>(cy::length(drawn - last_drawn)));
            }
            last_drawn = drawn;
        }
        for (u32 step = 0; step < 90; ++step) {
            match.step({});
            note_server(match, player, server);
        }
        const cy::net::PredictorReport report = match.session(1).stats().prediction;
        CY_CHECK_GE(report.corrected, cy::u64{2});
        // The correction was drawn as a blend, and is gone once blended.
        CY_CHECK_GT(largest_correction, 0.05);
        CY_CHECK_LE(cy::length(match.session(1).local_correction()), 1e-6F);
        // Unblended, the release of the hold would move the drawn player by everything it walked
        // unheard — a round trip at walking pace and more — in one frame.
        CY_CHECK_LE(worst_drawn_step, 0.25);
        (void)frozen_at;
        (void)teleported_at;

        // AFTER RECONCILIATION: the last two hundred inputs — issued well after both
        // interventions were heard — were predicted exactly where the server put them.
        const u32 newest = predicted.rbegin()->first;
        f64 worst_after = 0.0;
        u32 compared = 0;
        for (const auto& [sequence, at] : server) {
            const auto found = predicted.find(sequence);
            if (sequence + 200 < newest || found == predicted.end()) {
                continue;
            }
            ++compared;
            worst_after = std::max(worst_after, static_cast<f64>(cy::length(found->second - at)));
        }
        // And the client's character now: where the server has it after the same last input.
        const auto* controller = match.character(1, match.end(1).local);
        const f64 final_error =
            static_cast<f64>(cy::length(position_of(*controller) - server.rbegin()->second));
        std::printf("netplay reconciliation rtt=%u corrected=%llu replayed=%llu largest_um2=%llu "
                    "worst_after_m=%.9f final_m=%.9f largest_blend_m=%.3f worst_drawn_step_m=%.3f\n",
                    round_trip, static_cast<unsigned long long>(report.corrected),
                    static_cast<unsigned long long>(report.replayed),
                    static_cast<unsigned long long>(report.largest_error), worst_after,
                    final_error, largest_correction, worst_drawn_step);
        CY_CHECK_GE(compared, 150U);
        CY_CHECK_LE(worst_after, 1e-6);
        CY_CHECK_LE(final_error, 1e-6);
    }
}

CY_TEST_CASE("netplay: a remote player is drawn without a snap, at 100 and 200 ms") {
    for (const u32 round_trip : {100U, 200U}) {
        CY_TEST_INFO("round trip ", round_trip, " ms");
        // A pacer (client 1) and an observer (client 2), 20 ms of jitter and 5 % loss each way.
        Match match(2, bad_network(round_trip, 20, 5));
        match.start();
        match.connect();
        const u32 pacer = match.session(1).local_player();
        std::vector<Vec3> drawn;
        f64 worst_lag = 0.0;
        for (u32 step = 0; step < 900; ++step) {
            match.step([&](u32 end, u64 tick, NetInput& input) {
                if (end != 1) {
                    return false;
                }
                input = pace(tick);
                return true;
            });
            cy::Array<DrawnAvatar> seen(allocator());
            CY_REQUIRE(match.session(2).drawn(seen).has_value());
            for (const DrawnAvatar& avatar : seen) {
                if (avatar.player == pacer) {
                    drawn.push_back(avatar.position);
                    const Avatar* truth = match.server_avatar(pacer);
                    if (step > 120 && truth != nullptr) {
                        worst_lag = std::max(
                            worst_lag,
                            std::fabs(static_cast<f64>(truth->position[0] - avatar.position.x)));
                    }
                }
            }
        }
        CY_REQUIRE(drawn.size() >= std::size_t{800});
        // Four metres a second is 6.7 cm a frame. A SNAP is a frame that moves the player more
        // than twice that: a snapshot drawn as it arrived moves it two frames' worth every other
        // frame and nothing between, and a hole in the stream several frames' worth at once. What
        // the blend leaves is the server's own motion: a tick in which the server applied two of
        // the player's inputs, catching up after its client sent two for one tick, is a frame and
        // a half — counted as `steps_over_1_25`, and bounded by the snap.
        const f64 per_frame = 4.0 / 60.0;
        f64 largest = 0.0;
        u32 snaps = 0;
        u32 brisk = 0;
        for (std::size_t index = 120; index < drawn.size(); ++index) {
            const f64 moved = static_cast<f64>(cy::length(drawn[index] - drawn[index - 1]));
            largest = std::max(largest, moved);
            snaps += moved > per_frame * 2.0 ? 1U : 0U;
            brisk += moved > per_frame * 1.25 ? 1U : 0U;
        }
        std::printf("netplay interpolation rtt=%u frames=%zu largest_step_m=%.4f per_frame_m=%.4f "
                    "snaps=%u steps_over_1_25=%u extrapolated=%llu behind_server_m=%.3f\n",
                    round_trip, drawn.size(), largest, per_frame, snaps, brisk,
                    static_cast<unsigned long long>(match.session(2).stats().extrapolated_frames),
                    worst_lag);
        CY_CHECK_EQ(snaps, 0U);
        CY_CHECK_LE(largest, per_frame * 2.0);
        CY_CHECK_LE(brisk, 12U);
    }
}

namespace {

/// A shot the shooter's screen said hit, and what the server said of the same input.
struct ShotPair {
    u32 sequence = 0;
    ShotResult client;
    bool server_seen = false;
    ShotResult server;
};

/// The shooter aims at the target's drawn chest every tick and fires every twelfth.
struct Duel {
    u32 shooter_end = 1;
    u32 target_player = 0;
    std::map<u32, ShotPair> shots;
    bool fired = false;

    [[nodiscard]] bool aim(Match& match, u64 tick, NetInput& input) {
        NetplaySession& session = match.session(shooter_end);
        cy::Array<DrawnAvatar> seen(allocator());
        if (!session.drawn(seen)) {
            return false;
        }
        const auto* own = match.character(shooter_end, match.end(shooter_end).local);
        if (own == nullptr) {
            return false;
        }
        const Vec3 eye = position_of(*own) + Vec3{0.0F, 0.75F, 0.0F};
        for (const DrawnAvatar& avatar : seen) {
            if (avatar.player == target_player) {
                aim_at(eye, avatar.position + Vec3{0.0F, 0.3F, 0.0F}, input);
            }
        }
        input.buttons = tick % 12 == 0 ? buttons::kFire : 0U;
        fired = input.buttons != 0U;
        return true;
    }

    /// After the shooter submitted: its own screen's verdict on a shot it just fired.
    void judge_client(Match& match) {
        if (!fired) {
            return;
        }
        fired = false;
        NetplaySession& session = match.session(shooter_end);
        cy::physics::QueryFilter filter;
        filter.filter.layer = static_cast<cy::u8>(kPlayerLayer);
        filter.filter.mask = 1U << kArenaLayer;
        const auto result = session.hitscan(session.local_player(), 100.0F, filter);
        if (result && result->kind == ShotResult::Kind::Player) {
            const auto sequence = static_cast<u32>(session.stats().newest_input);
            ShotPair& pair = shots[sequence];
            pair.sequence = sequence;
            pair.client = *result;
        }
    }

    /// The server's game, before its tick: every fire its last tick applied, lag-compensated.
    void judge_server(Match& match, u32 shooter_player) {
        NetInput applied;
        if (!match.server().applied_input(shooter_player, applied) ||
            (applied.buttons & buttons::kFire) == 0U) {
            return;
        }
        cy::physics::QueryFilter filter;
        filter.filter.layer = static_cast<cy::u8>(kPlayerLayer);
        filter.filter.mask = 1U << kArenaLayer;
        const auto result = match.server().hitscan(shooter_player, 100.0F, filter);
        const auto found = shots.find(applied.sequence);
        if (result && found != shots.end()) {
            found->second.server_seen = true;
            found->second.server = *result;
        }
    }
};

void run_duel(Match& match, Duel& duel, u32 steps) {
    const u32 shooter_player = match.session(duel.shooter_end).local_player();
    for (u32 step = 0; step < steps; ++step) {
        match.step(
            [&](u32 end, u64 tick, NetInput& input) {
                if (end == duel.shooter_end) {
                    return duel.aim(match, tick, input);
                }
                if (end == 2) {
                    input = pace(tick);  // the target strafes
                    return true;
                }
                return false;
            },
            [&](Match& m) { duel.judge_server(m, shooter_player); });
        duel.judge_client(match);
    }
}

}  // namespace

CY_TEST_CASE("netplay: a shot that hits on the shooter's screen hits on the server") {
    for (const u32 round_trip : {100U, 200U}) {
        CY_TEST_INFO("round trip ", round_trip, " ms");
        Match match(2, bad_network(round_trip, 20, 5));
        match.start();
        match.connect();
        Duel duel;
        duel.target_player = match.session(2).local_player();
        run_duel(match, duel, 900);
        for (u32 step = 0; step < 60; ++step) {
            match.step({}, [&](Match& m) {
                duel.judge_server(m, match.session(1).local_player());
            });
        }
        u32 hits = 0;
        u32 agreed = 0;
        f64 worst = 0.0;
        for (const auto& [sequence, pair] : duel.shots) {
            if (!pair.server_seen) {
                continue;
            }
            ++hits;
            const bool same = pair.server.kind == ShotResult::Kind::Player &&
                              pair.server.player == pair.client.player;
            agreed += same ? 1U : 0U;
            if (same) {
                worst = std::max(
                    worst, std::fabs(static_cast<f64>(pair.server.distance - pair.client.distance)));
            }
        }
        std::printf("netplay lag-compensation rtt=%u client_hits=%zu judged=%u agreed=%u "
                    "worst_distance_m=%.9f refused=%llu\n",
                    round_trip, duel.shots.size(), hits, agreed, worst,
                    static_cast<unsigned long long>(match.server().stats().shots_refused));
        CY_CHECK_GE(hits, 40U);
        CY_CHECK_EQ(agreed, hits);
        CY_CHECK_LE(worst, 1e-6);
    }
}

CY_TEST_CASE("netplay: a view older than the rewind window hits nobody") {
    NetplayConfig config = match_config();
    config.rewind_window_ticks = 4;  // shorter than any client's view at 200 ms
    Match match(2, bad_network(200, 0, 0), 7, config);
    match.start();
    match.connect();
    Duel duel;
    duel.target_player = match.session(2).local_player();
    run_duel(match, duel, 300);
    for (u32 step = 0; step < 60; ++step) {
        match.step({}, [&](Match& m) { duel.judge_server(m, match.session(1).local_player()); });
    }
    u32 judged = 0;
    for (const auto& [sequence, pair] : duel.shots) {
        if (pair.server_seen) {
            ++judged;
            CY_CHECK(pair.server.refused);
            CY_CHECK(pair.server.kind != ShotResult::Kind::Player);
        }
    }
    CY_CHECK_GE(judged, 10U);
    CY_CHECK_GE(match.server().stats().shots_refused, cy::u64{10});
}

namespace {

/// A two-client match, played headless start to finish: both clients walk, one shoots the other,
/// the server's game scores it in the replicated `Fighter` and tells everyone with an event.
struct MatchRecord {
    std::vector<u64> digests;
    u64 log = 0;
    f32 kills = 0.0F;
    u64 events = 0;
};

[[nodiscard]] MatchRecord play_match(u64 seed) {
    Match match(2, bad_network(200, 20, 5), seed);
    match.start();
    match.connect();
    MatchRecord record;
    Duel duel;
    duel.target_player = match.session(2).local_player();
    const u32 shooter = match.session(1).local_player();
    for (u32 step = 0; step < 600; ++step) {
        match.step(
            [&](u32 end, u64 tick, NetInput& input) {
                if (end == 1) {
                    return duel.aim(match, tick, input);
                }
                if (end == 2) {
                    input = pace(tick);
                    return true;
                }
                return false;
            },
            [&](Match& m) {
                NetInput applied;
                cy::physics::QueryFilter filter;
                filter.filter.layer = static_cast<cy::u8>(kPlayerLayer);
                filter.filter.mask = 1U << kArenaLayer;
                if (!m.server().applied_input(shooter, applied) ||
                    (applied.buttons & buttons::kFire) == 0U) {
                    return;
                }
                const auto shot = m.server().hitscan(shooter, 100.0F, filter);
                if (!shot || shot->kind != ShotResult::Kind::Player) {
                    return;
                }
                End& server = m.end(0);
                const NetPlayer* victim = m.server().player(shot->player);
                const NetPlayer* killer = m.server().player(shooter);
                for (const NetPlayer* who : {victim, killer}) {
                    if (!server.world.has(who->entity, server.fighter_component)) {
                        Fighter fresh;
                        CY_REQUIRE(server.world.add(who->entity, server.fighter_component, &fresh)
                                       .has_value());
                    }
                }
                auto* hurt = static_cast<Fighter*>(
                    server.world.get_mut(victim->entity, server.fighter_component));
                hurt->health -= 25.0F;
                if (hurt->health <= 0.0F) {
                    hurt->health = 100.0F;
                    hurt->deaths += 1.0F;
                    static_cast<Fighter*>(
                        server.world.get_mut(killer->entity, server.fighter_component))
                        ->kills += 1.0F;
                    const f32 values[kEventValues] = {static_cast<f32>(shooter),
                                                      static_cast<f32>(shot->player)};
                    CY_REQUIRE(m.server().send_event(1, 0, values).has_value());
                }
            });
        record.digests.push_back(match.server().digest());
    }
    for (u32 step = 0; step < 60; ++step) {
        match.step({});
    }
    record.log = match.server().input_log()->hash();
    // What a client heard: the killer's score on its replica of the killer, and the events.
    End& observer = match.end(2);
    const NetPlayer* killer = match.session(2).player(shooter);
    CY_REQUIRE(killer != nullptr);
    const auto* score =
        static_cast<const Fighter*>(observer.world.get(killer->entity, observer.fighter_component));
    record.kills = score == nullptr ? 0.0F : score->kills;
    record.events = match.session(2).newest_event();
    // The client's replica of everything replicated agrees with the server once the world rests.
    CY_CHECK_EQ(cy::net::replicated_digest(observer.world, match.session(2).schemas()),
                match.server().digest());
    return record;
}

}  // namespace

CY_TEST_CASE("netplay: a two-client headless match gives the same server digest every run") {
    const MatchRecord first = play_match(11);
    const MatchRecord second = play_match(11);
    std::printf("netplay determinism ticks=%zu log=%016llx kills=%.0f events=%llu\n",
                first.digests.size(), static_cast<unsigned long long>(first.log),
                static_cast<f64>(first.kills),
                static_cast<unsigned long long>(first.events));
    CY_REQUIRE_EQ(first.digests.size(), second.digests.size());
    for (std::size_t tick = 0; tick < first.digests.size(); ++tick) {
        CY_REQUIRE_MESSAGE(first.digests[tick] == second.digests[tick], "diverged at tick ", tick);
    }
    CY_CHECK_EQ(first.log, second.log);
    // The match did something: kills scored, replicated, and announced.
    CY_CHECK_GE(first.kills, 1.0F);
    CY_CHECK_EQ(first.kills, second.kills);
    CY_CHECK_GE(first.events, cy::u64{1});
}

CY_TEST_CASE("netplay: a client whose replicated components differ is refused by name") {
    Match match(1, bad_network(50, 0, 0));
    // The client describes `Fighter` without the field the server replicates to owners.
    match.start([](u32 index) { return fighter_type(index == 0); });
    for (u32 step = 0; step < 300 && match.session(1).phase() != NetPhase::Refused; ++step) {
        match.step({});
    }
    CY_CHECK(match.session(1).phase() == NetPhase::Refused);
    CY_CHECK(match.session(1).refusal().compatibility ==
             cy::net::JoinRefusal::SchemaSetMismatch);
    CY_CHECK_EQ(match.server().players().size(), cy::usize{1});
}

CY_TEST_CASE("netplay: events go to the server, and from it to one player or to all") {
    Match match(2, bad_network(100, 10, 5));
    match.start();
    match.connect();
    const f32 hello[kEventValues] = {1.0F, 2.0F, 3.0F};
    CY_REQUIRE(match.session(1).send_event(7, 0, hello).has_value());
    const f32 to_two[kEventValues] = {9.0F};
    const u32 second = match.session(2).local_player();
    CY_REQUIRE(match.server().send_event(8, second, to_two).has_value());
    const f32 everyone[kEventValues] = {4.0F};
    CY_REQUIRE(match.server().send_event(9, 0, everyone).has_value());
    for (u32 step = 0; step < 120; ++step) {
        match.step({});
    }
    cy::Array<NetEvent> heard(allocator());
    CY_REQUIRE(match.server().events(1, heard).has_value());
    // The server heard the client's, and its own broadcast.
    bool from_client = false;
    for (const NetEvent& event : heard) {
        from_client = from_client || (event.type == 7 && event.from == match.session(1).local_player() &&
                                      event.values[2] == 3.0F);
    }
    CY_CHECK(from_client);
    heard.clear();
    CY_REQUIRE(match.session(1).events(1, heard).has_value());
    CY_REQUIRE_EQ(heard.size(), cy::usize{1});  // the broadcast only, not the one for player 3
    CY_CHECK_EQ(heard[0].type, 9U);
    heard.clear();
    CY_REQUIRE(match.session(2).events(1, heard).has_value());
    CY_REQUIRE_EQ(heard.size(), cy::usize{2});
    CY_CHECK_EQ(heard[0].type, 8U);  // in the order the server sent them
    CY_CHECK_EQ(heard[1].type, 9U);
    CY_CHECK_EQ(heard[0].values[0], 9.0F);
}

CY_TEST_CASE("netplay: eight players, and what a tick and a player cost") {
    // Seven clients and the host, all moving every tick, at 100 ms with 20 ms of jitter and 5 %
    // loss: the bandwidth each client receives and sends, and the server's tick.
    Match match(7, bad_network(100, 20, 5));
    match.start();
    match.connect();
    CY_REQUIRE_EQ(match.server().players().size(), cy::usize{8});
    const auto mover = [](u32 end, u64 tick, NetInput& input) {
        input = ((tick / 60) + end) % 2 == 0 ? pace(tick) : walk(tick + end * 37);
        return true;
    };
    const u64 bytes_down_before = match.session(1).stats().bytes_in;
    const u64 bytes_up_before = match.session(1).stats().bytes_out;
    const u32 seconds = 10;
    match.server_tick_us().clear();
    for (u32 step = 0; step < seconds * kTickRate; ++step) {
        match.step(mover);
    }
    std::vector<f64> ticks = match.server_tick_us();
    std::sort(ticks.begin(), ticks.end());
    f64 total = 0.0;
    for (const f64 us : ticks) {
        total += us;
    }
    std::printf("netplay eight players server_tick_us mean=%.1f p50=%.1f p95=%.1f max=%.1f\n",
                total / static_cast<f64>(ticks.size()), ticks[ticks.size() / 2],
                ticks[(ticks.size() * 95) / 100], ticks.back());
    const NetStats client = match.session(1).stats();
    const f64 down = static_cast<f64>(client.bytes_in - bytes_down_before) / seconds;
    const f64 up = static_cast<f64>(client.bytes_out - bytes_up_before) / seconds;
    std::printf("netplay eight players down_bytes_per_s=%.0f up_bytes_per_s=%.0f snapshots=%llu\n",
                down, up, static_cast<unsigned long long>(client.snapshots));
    // Seven avatars moving every tick at 30 snapshots a second, and sixty redundant inputs a
    // second up: under the budget a residential link has, by a wide margin.
    CY_CHECK_LE(down, 40'000.0);
    CY_CHECK_LE(up, 40'000.0);
    CY_CHECK_GE(client.snapshots, cy::u64{250});
}

CY_TEST_CASE("netplay: a jump claimed in the air is not taken") {
    // A client that asks to jump every step: the server takes the jump from the ground only, so
    // the player hops — and its own prediction, the same step, agrees — rather than climbing.
    Match match(1, bad_network(100, 10, 0));
    match.start();
    match.connect();
    const u32 player = match.session(1).local_player();
    f32 highest = 0.0F;
    for (u32 step = 0; step < 240; ++step) {
        match.step([](u32 end, u64 /*tick*/, NetInput& input) {
            input.jump_speed = 5.0F;
            return end == 1;
        });
        const Avatar* avatar = match.server_avatar(player);
        CY_REQUIRE(avatar != nullptr);
        highest = std::max(highest, avatar->position[1] - (avatar->height * 0.5F));
    }
    // One jump at 5 m/s peaks at 5^2 / (2 g), 1.27 m.
    CY_CHECK_GT(highest, 1.0F);
    CY_CHECK_LE(highest, 1.35F);
    CY_CHECK_LE(match.session(1).stats().prediction.corrected,
                match.server().stats().inputs_missed);
}

CY_TEST_CASE("netplay: inputs that arrive bunched still move a player one step a tick") {
    // A latency spike: the round trip goes from 100 to 400 ms in one step. The inputs already in
    // flight, labelled for the old round trip, arrive late and together. The server applies them
    // from a queue, one a tick — two while it catches up — so on the server, and so on everyone's
    // screen, the player never moves more than two steps in one tick.
    Match match(1, bad_network(100, 10, 0));
    match.start();
    match.connect();
    const u32 pacer = match.session(1).local_player();
    f64 largest = 0.0;
    u32 doubled = 0;
    Vec3 last{0.0F, 0.0F, 0.0F};
    for (u32 step = 0; step < 600; ++step) {
        if (step == 300) {
            match.set_conditions(bad_network(400, 10, 0));
        }
        match.step([](u32 end, u64 tick, NetInput& input) {
            input = pace(tick);
            return end == 1;
        });
        const Avatar* avatar = match.server_avatar(pacer);
        CY_REQUIRE(avatar != nullptr);
        const Vec3 at{avatar->position[0], avatar->position[1], avatar->position[2]};
        if (step > 120) {
            const f64 moved = static_cast<f64>(cy::length(at - last));
            largest = std::max(largest, moved);
            doubled += moved > (4.0 / 60.0) * 1.5 ? 1U : 0U;
        }
        last = at;
    }
    const f64 per_tick = 4.0 / 60.0;
    std::printf("netplay bunched inputs largest_server_step_m=%.4f per_tick_m=%.4f "
                "double_steps=%u late=%llu\n",
                largest, per_tick, doubled,
                static_cast<unsigned long long>(match.server().stats().inputs_late));
    CY_CHECK_LE(largest, (per_tick * 2.0) + 1e-4);
}
