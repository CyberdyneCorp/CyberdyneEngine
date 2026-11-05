// SPDX-License-Identifier: MIT
// INTERPOLATION OF REMOTE ENTITIES, THE SERVER'S CLOCK, AND THE REWIND A SHOT TAKES. Issue #82.
//
// The cases about the blend and the bracket are the client's half of lag compensation; the cases
// about `ProxyHistory::rewind_between` and `raycast_proxies` are the server's. The two halves meet
// in one statement — `blend_proxy`, integers both ends — which is what makes "the shot hit on my
// screen" and "the server says it hit" the same sentence.

#include "fixture.h"

#include <cy/networking/interpolation.h>
#include <cy/networking/prediction.h>

#include <cmath>

using namespace cy::net_test;
using cy::f32;
using cy::f64;
using cy::i64;
using cy::u32;
using cy::u64;

CY_TEST_CASE("server clock: an early snapshot pulls the estimate forward, a late one barely back") {
    ServerClock clock(/*tick_us=*/10'000);
    CY_CHECK_FALSE(clock.synchronised());
    clock.observe(100, 1'000'000);  // tick 100 heard at 1 s
    CY_CHECK_NEAR(clock.heard_tick(1'000'000), 100.0, 1e-9);
    CY_CHECK_NEAR(clock.heard_tick(1'050'000), 105.0, 1e-9);
    // Tick 110 arrives 40 ms late (at 1.14 s rather than 1.10 s): jitter, not the server slowing.
    clock.observe(110, 1'140'000);
    CY_CHECK_GT(clock.heard_tick(1'140'000), 113.0);
    // Tick 120 arrives 30 ms early relative to the estimate: taken a quarter at a time, and never
    // more than a tenth of a tick in one go, so nothing drawn from the clock jumps.
    const f64 before = clock.heard_tick(1'170'000);
    clock.observe(120, 1'170'000);
    CY_CHECK_GT(clock.heard_tick(1'170'000), before);
    CY_CHECK_LE(clock.heard_tick(1'170'000) - before, 0.1 + 1e-9);
    // Many early snapshots in a row converge on the freshest offset.
    for (u64 tick = 121; tick < 200; ++tick) {
        clock.observe(tick, 1'170'000 + ((tick - 120) * 10'000));
    }
    CY_CHECK_NEAR(clock.heard_tick(1'170'000 + (79 * 10'000)), 199.0, 0.05);
}

CY_TEST_CASE("interpolation: a moment between two frames blends them") {
    SnapshotInterpolator interpolator(allocator(), 2, /*angle_mask=*/0b10);
    const NetworkId id = NetworkId::make(1, 1);
    CY_REQUIRE(interpolator.begin_frame(10).has_value());
    const f32 at10[2] = {0.0F, 3.0F};
    CY_REQUIRE(interpolator.add(id, at10).has_value());
    CY_REQUIRE(interpolator.begin_frame(12).has_value());
    const f32 at12[2] = {4.0F, -3.0F};  // the angle wraps through pi, not through zero
    CY_REQUIRE(interpolator.add(id, at12).has_value());

    const InterpolationView view = interpolator.view_at(11.0);
    CY_REQUIRE(view.valid);
    CY_CHECK_EQ(view.from_tick, u64{10});
    CY_CHECK_EQ(view.to_tick, u64{12});
    CY_CHECK_EQ(view.alpha_q16, 32768U);
    CY_CHECK_FALSE(view.extrapolated);
    f32 out[2] = {};
    CY_REQUIRE(interpolator.sample(view, id, out));
    CY_CHECK_NEAR(out[0], 2.0F, 1e-6F);
    // Half way from 3 to -3 the short way round is pi, not zero.
    CY_CHECK_NEAR(std::fabs(out[1]), 3.14159F, 1e-3F);
    // A stale frame is refused rather than written into the past.
    CY_CHECK_FALSE(interpolator.begin_frame(11).has_value());
}

CY_TEST_CASE("interpolation: past the newest frame it carries forward for a bounded time") {
    InterpolationConfig config;
    config.max_extrapolation_ticks = 2.0;
    SnapshotInterpolator interpolator(allocator(), 1, 0, config);
    const NetworkId id = NetworkId::make(1, 7);
    for (u64 tick = 2; tick <= 6; tick += 2) {
        CY_REQUIRE(interpolator.begin_frame(tick).has_value());
        const f32 x = static_cast<f32>(tick);
        CY_REQUIRE(interpolator.add(id, &x).has_value());
    }
    f32 out = 0.0F;
    const InterpolationView view = interpolator.view_at(7.0);
    CY_CHECK(view.extrapolated);
    CY_REQUIRE(interpolator.sample(view, id, &out));
    CY_CHECK_NEAR(out, 7.0F, 1e-5F);
    // Twenty ticks past: held at the bound, two ticks past the newest.
    CY_REQUIRE(interpolator.sample(interpolator.view_at(26.0), id, &out));
    CY_CHECK_NEAR(out, 8.0F, 1e-5F);
    // Before anything received: held at the oldest.
    CY_REQUIRE(interpolator.sample(interpolator.view_at(1.0), id, &out));
    CY_CHECK_NEAR(out, 2.0F, 1e-6F);
}

CY_TEST_CASE("interpolation: capacity drops the oldest frame and keeps the rest intact") {
    InterpolationConfig config;
    config.capacity = 4;
    SnapshotInterpolator interpolator(allocator(), 1, 0, config);
    const NetworkId a = NetworkId::make(1, 1);
    const NetworkId b = NetworkId::make(1, 2);
    for (u64 tick = 1; tick <= 10; ++tick) {
        CY_REQUIRE(interpolator.begin_frame(tick).has_value());
        const f32 x = static_cast<f32>(tick);
        const f32 y = static_cast<f32>(tick) * 10.0F;
        CY_REQUIRE(interpolator.add(a, &x).has_value());
        if (tick % 2 == 0) {
            CY_REQUIRE(interpolator.add(b, &y).has_value());
        }
    }
    CY_CHECK_EQ(interpolator.frames(), 4U);
    CY_CHECK_EQ(interpolator.oldest_tick(), u64{7});
    for (u64 tick = 7; tick <= 10; ++tick) {
        const f32* x = interpolator.channels_at(tick, a);
        CY_REQUIRE(x != nullptr);
        CY_CHECK_EQ(*x, static_cast<f32>(tick));
        const f32* y = interpolator.channels_at(tick, b);
        CY_CHECK_EQ(y != nullptr, tick % 2 == 0);
    }
}

CY_TEST_CASE("proxies: a ray meets an upright capsule on its side and on its caps") {
    const NetworkId id = NetworkId::make(1, 3);
    // A capsule at x = 10 m, its segment from y = 0.6 to 1.2 m, radius 0.3 m — in micrometres.
    CollisionProxy capsule{id, 10'000'000, 900'000, 0, 300'000, 300'000};
    ProxyRay ray;
    ray.origin[0] = 0.0;
    ray.origin[1] = 900'000.0;
    ray.direction[0] = 1.0;
    ray.direction[2] = 0.0;
    ray.max_distance = 100'000'000.0;
    ProxyHit hit = raycast_proxies(cy::Span<const CollisionProxy>(&capsule, 1), ray);
    CY_REQUIRE(hit.hit);
    CY_CHECK(hit.id == id);
    CY_CHECK_NEAR(hit.distance, 9'700'000.0, 1.0);
    // Above the segment but within the top cap's sphere.
    ray.origin[1] = 1'350'000.0;
    hit = raycast_proxies(cy::Span<const CollisionProxy>(&capsule, 1), ray);
    CY_REQUIRE(hit.hit);
    CY_CHECK_GT(hit.distance, 9'700'000.0);
    // Over the head.
    ray.origin[1] = 1'600'000.0;
    CY_CHECK_FALSE(raycast_proxies(cy::Span<const CollisionProxy>(&capsule, 1), ray).hit);
    // Short of it.
    ray.origin[1] = 900'000.0;
    ray.max_distance = 9'000'000.0;
    CY_CHECK_FALSE(raycast_proxies(cy::Span<const CollisionProxy>(&capsule, 1), ray).hit);
    // The shooter's own proxy is ignored.
    ray.max_distance = 100'000'000.0;
    CY_CHECK_FALSE(raycast_proxies(cy::Span<const CollisionProxy>(&capsule, 1), ray, id).hit);
}

CY_TEST_CASE("proxies: the nearest of several is the one hit") {
    const CollisionProxy proxies[3] = {
        {NetworkId::make(1, 1), 30'000'000, 0, 0, 400'000, 0},
        {NetworkId::make(1, 2), 10'000'000, 0, 0, 400'000, 0},
        {NetworkId::make(1, 3), 20'000'000, 0, 0, 400'000, 0},
    };
    ProxyRay ray;
    ray.direction[0] = 1.0;
    ray.direction[2] = 0.0;
    ray.max_distance = 1e9;
    const ProxyHit hit = raycast_proxies(cy::Span<const CollisionProxy>(proxies, 3), ray);
    CY_REQUIRE(hit.hit);
    CY_CHECK(hit.id == NetworkId::make(1, 2));
    CY_CHECK_EQ(hit.index, 1U);
}

CY_TEST_CASE("proxy history: a tick with more proxies than before keeps the earlier ticks intact") {
    // REGRESSION. `record()` addressed a slot as `slot * proxies.size()` — the CURRENT tick's
    // count — so when a player joined and a tick carried three proxies after ticks of two, the
    // three were written over the blocks of the ticks before, and a rewind to one of those ticks
    // returned another tick's proxies under its own number.
    ProxyHistory history(allocator(), /*window_ticks=*/8);
    const NetworkId a = NetworkId::make(1, 1);
    const NetworkId b = NetworkId::make(1, 2);
    const NetworkId c = NetworkId::make(1, 3);
    for (u64 tick = 1; tick <= 4; ++tick) {
        const auto x = static_cast<i64>(tick);
        const CollisionProxy two[2] = {{a, x, 0, 0, 1, 0}, {b, 0, x, 0, 1, 0}};
        CY_REQUIRE(history.record(tick, cy::Span<const CollisionProxy>(two, 2)).has_value());
    }
    const CollisionProxy three[3] = {
        {a, 50, 0, 0, 1, 0}, {b, 0, 50, 0, 1, 0}, {c, 0, 0, 50, 1, 0}};
    CY_REQUIRE(history.record(5, cy::Span<const CollisionProxy>(three, 3)).has_value());
    // And back to two: a player left.
    const CollisionProxy two_again[2] = {{a, 60, 0, 0, 1, 0}, {b, 0, 60, 0, 1, 0}};
    CY_REQUIRE(history.record(6, cy::Span<const CollisionProxy>(two_again, 2)).has_value());

    for (u64 tick = 1; tick <= 4; ++tick) {
        cy::Array<CollisionProxy> rewound(allocator());
        CY_REQUIRE(history.rewind(tick, 6, /*peer_latency_ticks=*/8, rewound) ==
                   RewindRefusal::None);
        CY_REQUIRE_EQ(rewound.size(), cy::usize{2});
        CY_CHECK(rewound[0].id == a);
        CY_CHECK_EQ(rewound[0].x, static_cast<i64>(tick));
        CY_CHECK(rewound[1].id == b);
        CY_CHECK_EQ(rewound[1].y, static_cast<i64>(tick));
    }
    cy::Array<CollisionProxy> fifth(allocator());
    CY_REQUIRE(history.rewind(5, 6, 8, fifth) == RewindRefusal::None);
    CY_REQUIRE_EQ(fifth.size(), cy::usize{3});
    CY_CHECK_EQ(fifth[2].z, i64{50});
}

CY_TEST_CASE("proxy history: a rewind between two ticks blends exactly as the client drew it") {
    ProxyHistory history(allocator(), 32);
    const NetworkId moving = NetworkId::make(1, 1);
    const NetworkId arrived = NetworkId::make(1, 2);
    const CollisionProxy at10[1] = {{moving, 1'000'000, 0, 0, 300'000, 600'000}};
    const CollisionProxy at12[2] = {{moving, 3'000'000, 0, 0, 300'000, 600'000},
                                    {arrived, 0, 0, 5'000'000, 300'000, 600'000}};
    CY_REQUIRE(history.record(10, cy::Span<const CollisionProxy>(at10, 1)).has_value());
    CY_REQUIRE(history.record(12, cy::Span<const CollisionProxy>(at12, 2)).has_value());

    cy::Array<CollisionProxy> drawn(allocator());
    CY_REQUIRE(history.rewind_between(10, 12, /*alpha_q16=*/16384, /*now_tick=*/14,
                                      /*peer_latency_ticks=*/6, drawn) == RewindRefusal::None);
    CY_REQUIRE_EQ(drawn.size(), cy::usize{1});
    // A quarter of the way: the same integer the client's `blend_proxy` gives.
    CY_CHECK_EQ(drawn[0].x, i64{1'500'000});
    CY_CHECK_EQ(drawn[0].x, blend_proxy(at10[0], at12[0], 16384).x);
    // Bounded like any rewind.
    drawn.clear();
    CY_CHECK(history.rewind_between(10, 12, 0, 14, 1, drawn) ==
             RewindRefusal::ImplausibleForLatency);
    CY_CHECK(history.rewind_between(10, 12, 0, 60, 100, drawn) == RewindRefusal::OutsideWindow);
    CY_CHECK(history.rewind_between(10, 16, 0, 14, 6, drawn) == RewindRefusal::InTheFuture);
}
