// SPDX-License-Identifier: MIT
// CLIENT PREDICTION JOINED TO RECONCILIATION, AND THE INPUT CLOCK. Issue #82, online play.
//
// The model here is a toy kinematic body — an acceleration per input, integrated — so each case is
// about the predictor's bookkeeping and nothing else: what is kept, what a match costs (nothing),
// what a correction replays, and what an acknowledgement it cannot place does. The predictor over
// a real character controller, under a real simulated network, is src/game_backend/netplay's.

#include "fixture.h"

#include <cy/networking/predictor.h>

#include <cmath>
#include <cstring>

using namespace cy::net_test;
using cy::f64;
using cy::i64;
using cy::u32;
using cy::u64;

namespace {

/// One axis of a body: where it is and how fast it goes, in micrometres.
struct Body {
    i64 position = 0;
    i64 velocity = 0;
};

struct Push {
    i64 acceleration = 0;
};

struct Toy {
    Body live;
    u32 steps = 0;

    static void step(void* user, const void* input) noexcept {
        auto* self = static_cast<Toy*>(user);
        Push push;
        std::memcpy(&push, input, sizeof(push));
        self->live.velocity += push.acceleration;
        self->live.position += self->live.velocity;
        ++self->steps;
    }
    static void capture(void* user, void* state) noexcept {
        std::memcpy(state, &static_cast<Toy*>(user)->live, sizeof(Body));
    }
    static void restore(void* user, const void* state) noexcept {
        std::memcpy(&static_cast<Toy*>(user)->live, state, sizeof(Body));
    }
    static u64 error(void* /*user*/, const void* a, const void* b) noexcept {
        Body left;
        Body right;
        std::memcpy(&left, a, sizeof(Body));
        std::memcpy(&right, b, sizeof(Body));
        const i64 d = left.position - right.position;
        return static_cast<u64>(d * d);
    }

    [[nodiscard]] PredictionModel model() noexcept {
        PredictionModel out;
        out.user = this;
        out.step = &Toy::step;
        out.capture = &Toy::capture;
        out.restore = &Toy::restore;
        out.error = &Toy::error;
        return out;
    }
};

/// The server's copy: the same step, applied to the inputs as they arrive.
[[nodiscard]] Body serve(Body body, const Push& push) noexcept {
    body.velocity += push.acceleration;
    body.position += body.velocity;
    return body;
}

/// Issue one input of `acceleration`.
[[nodiscard]] cy::Expected<u64, cy::Error> push(ClientPredictor& predictor,
                                                i64 acceleration) noexcept {
    const Push input{acceleration};
    return predictor.predict(&input);
}

}  // namespace

CY_TEST_CASE("predictor: a prediction the server agrees with costs no replay") {
    Toy toy;
    ClientPredictor predictor(allocator(), toy.model(), sizeof(Push), sizeof(Body));
    Body server;
    for (u32 index = 1; index <= 10; ++index) {
        const Push input{static_cast<i64>(index)};
        const auto sequence = predictor.predict(&input);
        CY_REQUIRE(sequence.has_value());
        CY_CHECK_EQ(*sequence, u64{index});
        server = serve(server, input);
    }
    CY_CHECK_EQ(toy.steps, 10U);
    // The server has applied the first six; its state after the sixth is the prediction's.
    Body sixth;
    for (u32 index = 1; index <= 6; ++index) {
        sixth = serve(sixth, Push{static_cast<i64>(index)});
    }
    const ReconcileOutcome outcome = predictor.reconcile(6, &sixth);
    CY_CHECK(outcome.verdict == ReconciliationVerdict::Matched);
    CY_CHECK_EQ(outcome.replayed, 0U);
    CY_CHECK_EQ(toy.steps, 10U);
    CY_CHECK_EQ(predictor.pending(), 4U);
    CY_CHECK_EQ(predictor.acknowledged(), u64{6});
    CY_CHECK_EQ(toy.live.position, server.position);
}

CY_TEST_CASE("predictor: a correction restores the server's state and replays what followed") {
    Toy toy;
    ClientPredictor predictor(allocator(), toy.model(), sizeof(Push), sizeof(Body));
    for (u32 index = 0; index < 8; ++index) {
        CY_REQUIRE(push(predictor, 100).has_value());
    }
    // The server says the body was elsewhere after input 3 — a wall, another player, a push the
    // client could not know about.
    Body truth;
    truth.position = 12'345;
    truth.velocity = 0;
    const ReconcileOutcome outcome = predictor.reconcile(3, &truth);
    CY_CHECK(outcome.verdict == ReconciliationVerdict::Correct);
    CY_CHECK_EQ(outcome.replayed, 5U);
    CY_CHECK_GT(outcome.error, u64{0});
    // Five more pushes of 100 from the server's state: exactly where the server will put it.
    Body expected = truth;
    for (u32 index = 0; index < 5; ++index) {
        expected = serve(expected, Push{100});
    }
    CY_CHECK_EQ(toy.live.position, expected.position);
    CY_CHECK_EQ(toy.live.velocity, expected.velocity);
    // The replay rewrote what is kept, so the next acknowledgement, which agrees, matches.
    Body fourth = serve(truth, Push{100});
    CY_CHECK(predictor.reconcile(4, &fourth).verdict == ReconciliationVerdict::Matched);
    CY_CHECK_EQ(predictor.report().corrected, u64{1});
    CY_CHECK_EQ(predictor.report().matched, u64{1});
}

CY_TEST_CASE("predictor: a tolerance absorbs a difference below it") {
    Toy toy;
    ReconciliationPolicy policy;
    policy.tolerance = 100;  // ten micrometres, squared
    ClientPredictor predictor(allocator(), toy.model(), sizeof(Push), sizeof(Body), policy);
    CY_REQUIRE(push(predictor, 50).has_value());
    Body near_enough;
    near_enough.position = 50 + 9;
    near_enough.velocity = 50;
    CY_CHECK(predictor.reconcile(1, &near_enough).verdict == ReconciliationVerdict::Matched);
}

CY_TEST_CASE("predictor: a stale acknowledgement moves nothing") {
    Toy toy;
    ClientPredictor predictor(allocator(), toy.model(), sizeof(Push), sizeof(Body));
    for (u32 index = 0; index < 4; ++index) {
        CY_REQUIRE(push(predictor, 10).has_value());
    }
    Body third;
    for (u32 index = 0; index < 3; ++index) {
        third = serve(third, Push{10});
    }
    CY_CHECK(predictor.reconcile(3, &third).verdict == ReconciliationVerdict::Matched);
    // A reordered snapshot that carries input 2: applying it would move the body back in time.
    Body old;
    old.position = -999;
    CY_CHECK(predictor.reconcile(2, &old).verdict == ReconciliationVerdict::NotPredicted);
    CY_CHECK_EQ(predictor.report().stale, u64{1});
    CY_CHECK_NE(toy.live.position, i64{-999});
}

CY_TEST_CASE("predictor: the window bounds how far ahead a client may guess") {
    Toy toy;
    ReconciliationPolicy policy;
    policy.window_ticks = 4;
    ClientPredictor predictor(allocator(), toy.model(), sizeof(Push), sizeof(Body), policy);
    for (u32 index = 0; index < 4; ++index) {
        CY_REQUIRE(push(predictor, 1).has_value());
    }
    CY_CHECK_FALSE(push(predictor, 1).has_value());
    Body first = serve(Body{}, Push{1});
    CY_CHECK(predictor.reconcile(1, &first).verdict == ReconciliationVerdict::Matched);
    CY_CHECK(push(predictor, 1).has_value());
}

CY_TEST_CASE("predictor: after a reset the server's next state is taken whole") {
    Toy toy;
    ClientPredictor predictor(allocator(), toy.model(), sizeof(Push), sizeof(Body));
    for (u32 index = 0; index < 3; ++index) {
        CY_REQUIRE(push(predictor, 7).has_value());
    }
    // A respawn: what was predicted before it means nothing now.
    predictor.reset();
    CY_CHECK_EQ(predictor.pending(), 0U);
    CY_REQUIRE(push(predictor, 1).has_value());  // sequence 4
    CY_REQUIRE(push(predictor, 1).has_value());  // sequence 5
    // The server's state after an input issued before the reset: nothing kept to compare, so the
    // state is restored and the two kept inputs replayed over it.
    Body spawned;
    spawned.position = 1'000'000;
    const ReconcileOutcome outcome = predictor.reconcile(3, &spawned);
    CY_CHECK(outcome.verdict == ReconciliationVerdict::NotPredicted);
    Body fourth = serve(spawned, Push{1});
    const ReconcileOutcome next = predictor.reconcile(4, &fourth);
    CY_CHECK(next.verdict != ReconciliationVerdict::Resynchronise);
    CY_CHECK_EQ(toy.live.position, serve(fourth, Push{1}).position);
}

CY_TEST_CASE("predictor: an acknowledgement for an input never issued resynchronises") {
    Toy toy;
    ClientPredictor predictor(allocator(), toy.model(), sizeof(Push), sizeof(Body));
    CY_REQUIRE(push(predictor, 1).has_value());
    Body ahead;
    ahead.position = 42;
    const ReconcileOutcome outcome = predictor.reconcile(9, &ahead);
    CY_CHECK(outcome.verdict == ReconciliationVerdict::Resynchronise);
    CY_CHECK_EQ(toy.live.position, i64{42});
    CY_CHECK_EQ(predictor.pending(), 0U);
    const auto next = push(predictor, 1);
    CY_REQUIRE(next.has_value());
    CY_CHECK_EQ(*next, u64{10});
}

CY_TEST_CASE("command clock: inputs lead the heard tick by a round trip and a margin") {
    CommandClock clock(/*margin_ticks=*/2);
    // Heard tick 100, a round trip of 12 ticks (200 ms at 60 Hz): the first label is 114.
    CY_CHECK_EQ(clock.next(100.0, 12.0), u64{114});
    // One input a tick while the heard tick advances one a tick: one label a tick.
    u64 previous = clock.last();
    for (u32 tick = 1; tick <= 30; ++tick) {
        const u64 label = clock.next(100.0 + tick, 12.0);
        CY_CHECK_EQ(label, previous + 1);
        previous = label;
    }
    CY_CHECK_LE(std::fabs(clock.drift()), 1.0);
}

CY_TEST_CASE("command clock: a lengthening round trip is caught up and a shortening one held") {
    CommandClock clock(2);
    (void)clock.next(10.0, 6.0);
    u64 previous = clock.last();
    // The round trip grows by twelve ticks: the labels speed up, one extra a tick, and never jump.
    for (u32 tick = 1; tick <= 40; ++tick) {
        const u64 label = clock.next(10.0 + tick, 18.0);
        CY_CHECK_GE(label, previous + 1);
        CY_CHECK_LE(label, previous + 2);
        previous = label;
    }
    CY_CHECK_LE(std::fabs(clock.drift()), 4.0);
    // Then it shrinks: the label holds — never goes backwards, which the server refuses as forged.
    for (u32 tick = 41; tick <= 80; ++tick) {
        const u64 label = clock.next(10.0 + tick, 4.0);
        CY_CHECK_GE(label, previous);
        CY_CHECK_LE(label, previous + 1);
        previous = label;
    }
    CY_CHECK_LE(std::fabs(clock.drift()), 4.0);
}

CY_TEST_CASE(
    "predictor: a forced reconciliation takes the server's state even for an acknowledged input") {
    // A teleport in a tick that applied none of this client's inputs: the snapshot names an input
    // already acknowledged. Unforced it is stale; forced — the server moved the body — it is taken,
    // and the kept inputs replayed from where the server put it.
    Toy toy;
    ClientPredictor predictor(allocator(), toy.model(), sizeof(Push), sizeof(Body));
    for (u32 index = 0; index < 4; ++index) {
        CY_REQUIRE(push(predictor, 10).has_value());
    }
    Body second;
    second = serve(serve(second, Push{10}), Push{10});
    CY_CHECK(predictor.reconcile(2, &second).verdict == ReconciliationVerdict::Matched);
    Body teleported;
    teleported.position = 5'000'000;
    CY_CHECK(predictor.reconcile(2, &teleported).verdict == ReconciliationVerdict::NotPredicted);
    const ReconcileOutcome forced = predictor.reconcile(2, &teleported, /*force=*/true);
    CY_CHECK(forced.verdict == ReconciliationVerdict::Correct);
    CY_CHECK_EQ(forced.replayed, 2U);
    CY_CHECK_EQ(toy.live.position, serve(serve(teleported, Push{10}), Push{10}).position);
}
