// SPDX-License-Identifier: MIT
// `integration.camera_scale` — `camera-system`'s "Camera performance", measured.
//
// "A main gameplay rig SHALL evaluate in well under 0.1 ms on target hardware, with zero
// allocations per frame. The system SHALL support at minimum 4 simultaneous player cameras and
// dozens of auxiliary views (captures, portals, minimaps) without disproportionate cost."
//
// So: four split-screen players, each on a full third-person rig — target, orbit, shoulder offset,
// look-at, collision — and thirty-two auxiliary cameras (a minimap overhead, security cameras,
// reflection captures) each on a follow-and-look rig, every one turned into a render view every
// frame, collision queries batched and answered, an impulse live. Three hundred frames after a warm
// up, and three claims:
//
//   * ZERO ALLOCATIONS PER FRAME, through the server's allocator (a `TrackingAllocator`) and
//   through
//     the global heap (this binary counts `operator new`);
//   * THE MAIN RIG UNDER 0.1 MS: the median evaluation of each player's rig, in an optimised build,
//     relaxed only by the harness's sanitizer allowance;
//   * NO DISPROPORTIONATE COST: the median of a whole frame — 36 cameras and 36 views — under 36
//     main-rig budgets, i.e. no camera costs more because there are many of them.

#include <cy/core/memory/system_allocator.h>
#include <cy/core/memory/tracking_allocator.h>
#include <cy/servers/camera/server.h>
#include <cy/servers/camera/view.h>
#include <cy/test/test.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <vector>

namespace {

std::atomic<unsigned long long> g_heap_allocations{0};

}  // namespace

void* operator new(std::size_t size) {
    g_heap_allocations.fetch_add(1, std::memory_order_relaxed);
    void* memory = std::malloc(size == 0 ? 1 : size);
    if (memory == nullptr) {
        std::abort();
    }
    return memory;
}
void* operator new[](std::size_t size) {
    return ::operator new(size);
}
void operator delete(void* memory) noexcept {
    std::free(memory);
}
void operator delete[](void* memory) noexcept {
    std::free(memory);
}
void operator delete(void* memory, std::size_t /*size*/) noexcept {
    std::free(memory);
}
void operator delete[](void* memory, std::size_t /*size*/) noexcept {
    std::free(memory);
}
// The nothrow forms are replaced too. Left to the runtime, they allocate through its own
// operator new while the plain operator delete[] above frees with std::free: the engine's
// `new (std::nothrow) T[n]` (the handle generation tables) then pairs a sanitizer's operator new[]
// with free, which AddressSanitizer reports as an alloc-dealloc mismatch.
void* operator new(std::size_t size, const std::nothrow_t& /*tag*/) noexcept {
    return ::operator new(size);
}
void* operator new[](std::size_t size, const std::nothrow_t& /*tag*/) noexcept {
    return ::operator new(size);
}
void operator delete(void* memory, const std::nothrow_t& /*tag*/) noexcept {
    std::free(memory);
}
void operator delete[](void* memory, const std::nothrow_t& /*tag*/) noexcept {
    std::free(memory);
}

namespace {

using namespace cy;
using namespace cy::camera;

constexpr u32 kPlayers = 4;
constexpr u32 kAuxiliary = 32;
constexpr u32 kWarmFrames = 30;
constexpr u32 kMeasuredFrames = 300;
constexpr double kMainRigBudgetUs = 100.0;

RigNodeDesc node(const char* id, const char* input, RigNodeKind kind) {
    RigNodeDesc desc;
    desc.id = Name::intern(id);
    desc.input = input == nullptr ? Name{} : Name::intern(input);
    desc.kind = kind;
    return desc;
}

RigDefinition third_person_rig(Allocator& memory) {
    RigDefinition definition(memory);
    definition.name = Name::intern("third-person");
    RigNodeDesc target = node("target", nullptr, RigNodeKind::Target);
    target.target.anchor_offset = Vec3{0.0F, 1.6F, 0.0F};
    (void)definition.nodes.push_back(target);
    RigNodeDesc orbit = node("orbit", "target", RigNodeKind::Orbit);
    orbit.orbit.near_distance = 2.5F;
    orbit.orbit.far_distance = 6.0F;
    (void)definition.nodes.push_back(orbit);
    RigNodeDesc shoulder = node("shoulder", "orbit", RigNodeKind::Offset);
    shoulder.offset.offset = Vec3{0.6F, 0.2F, 0.0F};
    (void)definition.nodes.push_back(shoulder);
    (void)definition.nodes.push_back(node("look", "shoulder", RigNodeKind::LookAt));
    (void)definition.nodes.push_back(node("collide", "look", RigNodeKind::Collision));
    RigNodeDesc noise = node("noise", "collide", RigNodeKind::Noise);
    noise.noise.position_scale = 0.05F;
    (void)definition.nodes.push_back(noise);
    (void)definition.nodes.push_back(node("output", "noise", RigNodeKind::Output));
    return definition;
}

RigDefinition auxiliary_rig(Allocator& memory) {
    RigDefinition definition(memory);
    definition.name = Name::intern("auxiliary");
    (void)definition.nodes.push_back(node("target", nullptr, RigNodeKind::Target));
    RigNodeDesc follow = node("follow", "target", RigNodeKind::Follow);
    follow.follow.space = FollowSpace::World;
    follow.follow.offset = Vec3{0.0F, 30.0F, 10.0F};
    (void)definition.nodes.push_back(follow);
    (void)definition.nodes.push_back(node("look", "follow", RigNodeKind::LookAt));
    (void)definition.nodes.push_back(node("output", "look", RigNodeKind::Output));
    return definition;
}

struct Session {
    TrackingAllocator tracker{system_allocator(MemoryDomain::Engine), MemoryDomain::Engine,
                              "camera-scale"};
    CameraServer server{tracker};
    RigHandle players[kPlayers];
    RigHandle auxiliary[kAuxiliary];
    TargetSample targets[kPlayers + kAuxiliary];
    CameraQueryResult answers[64];
    u64 frame = 0;

    void start() {
        CameraServerConfig config;
        config.rig_capacity = 64;
        CY_REQUIRE(static_cast<bool>(server.configure(config)));
        CY_REQUIRE(static_cast<bool>(server.initialize()));
        const auto main_definition = server.create_definition(third_person_rig(tracker));
        const auto aux_definition = server.create_definition(auxiliary_rig(tracker));
        CY_REQUIRE(static_cast<bool>(main_definition));
        CY_REQUIRE(static_cast<bool>(aux_definition));
        for (u32 index = 0; index < kPlayers + kAuxiliary; ++index) {
            const bool main = index < kPlayers;
            const auto made =
                server.create_rig(main ? *main_definition : *aux_definition, RigConfig{});
            CY_REQUIRE(static_cast<bool>(made));
            (main ? players[index] : auxiliary[index - kPlayers]) = *made;
            TargetBinding binding;
            binding.kind = TargetKind::Entity;
            binding.stable_id = index + 1U;
            CY_REQUIRE(static_cast<bool>(server.set_target(*made, binding)));
            targets[index].stable_id = index + 1U;
            targets[index].valid = true;
        }
        CameraImpulse rumble;
        rumble.source = Name::intern("rumble");
        rumble.strength = 0.5F;
        rumble.radius = 1000.0F;
        rumble.duration_seconds = 1000.0F;
        CY_REQUIRE(static_cast<bool>(server.emit_impulse(rumble)));
    }

    /// One frame of every camera. Returns the slowest player rig's evaluation, in microseconds.
    double step(double& frame_us) {
        ++frame;
        for (u32 index = 0; index < kPlayers + kAuxiliary; ++index) {
            const f32 t = (static_cast<f32>(frame) * 0.02F) + static_cast<f32>(index);
            targets[index].transform.translation = Vec3{t, 0.0F, static_cast<f32>(index) * 3.0F};
        }
        EvaluationContext context;
        context.delta_seconds = 1.0F / 60.0F;
        context.aspect = 16.0F / 9.0F;
        context.targets = Span<const TargetSample>(targets, kPlayers + kAuxiliary);
        const auto frame_started = std::chrono::steady_clock::now();
        server.begin_frame();
        double slowest = 0.0;
        for (RigHandle player : players) {
            CameraIntent intent;
            intent.look = Vec2{0.01F, 0.0F};
            CY_REQUIRE(static_cast<bool>(server.apply_intent(player, intent)));
            const auto started = std::chrono::steady_clock::now();
            CY_REQUIRE(static_cast<bool>(server.evaluate(player, context)));
            const auto elapsed = std::chrono::steady_clock::now() - started;
            slowest = std::max(slowest, std::chrono::duration<double, std::micro>(elapsed).count());
        }
        for (RigHandle aux : auxiliary) {
            CY_REQUIRE(static_cast<bool>(server.evaluate(aux, context)));
        }
        produce_views();
        answer_queries();
        frame_us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() -
                                                             frame_started)
                       .count();
        return slowest;
    }

    void produce_views() {
        u32 key = 0;
        const auto view_of = [&](RigHandle rig, render::ViewPurpose purpose) {
            RenderViewRequest request;
            request.purpose = purpose;
            request.view_key = key++;
            request.viewport.width = purpose == render::ViewPurpose::Primary ? 960U : 256U;
            request.viewport.height = purpose == render::ViewPurpose::Primary ? 540U : 256U;
            render::ViewDescription view;
            CY_REQUIRE(static_cast<bool>(produce_view(*server.evaluated(rig), request, view)));
        };
        for (RigHandle player : players) {
            view_of(player, render::ViewPurpose::Primary);
        }
        for (RigHandle aux : auxiliary) {
            view_of(aux, render::ViewPurpose::SceneCapture);
        }
    }

    /// The physics side of the batch: every query answered clear, in one submission.
    void answer_queries() {
        const Span<const CameraQuery> asked = server.queries();
        const usize count = std::min<usize>(asked.size(), 64U);
        for (usize index = 0; index < count; ++index) {
            answers[index] = CameraQueryResult{};
            answers[index].kind = asked[index].kind;
            answers[index].rig_bits = asked[index].rig_bits;
        }
        CY_REQUIRE(static_cast<bool>(
            server.submit_query_results(Span<const CameraQueryResult>(answers, count))));
    }
};

}  // namespace

CY_TEST_CASE(
    "camera scale: four players and thirty-two views a frame, no allocation, main rig "
    "well under a tenth of a millisecond") {
    Session session;
    session.start();
    double frame_us = 0.0;
    for (u32 warm = 0; warm < kWarmFrames; ++warm) {
        (void)session.step(frame_us);
    }
    CY_REQUIRE(session.server.queries().size() > 0U);

    std::vector<double> rig_us;
    std::vector<double> frames_us;
    rig_us.reserve(kMeasuredFrames);
    frames_us.reserve(kMeasuredFrames);
    const u64 tracked_before = session.tracker.total_allocations();
    const unsigned long long heap_before = g_heap_allocations.load(std::memory_order_relaxed);
    for (u32 measured = 0; measured < kMeasuredFrames; ++measured) {
        const double slowest = session.step(frame_us);
        rig_us.push_back(slowest);
        frames_us.push_back(frame_us);
    }
    const u64 tracked = session.tracker.total_allocations() - tracked_before;
    const unsigned long long heap =
        g_heap_allocations.load(std::memory_order_relaxed) - heap_before;
    CY_CHECK_EQ(tracked, 0U);
    CY_CHECK_EQ(heap, 0ULL);

    std::ranges::sort(rig_us);
    std::ranges::sort(frames_us);
    const double rig_median = rig_us[rig_us.size() / 2U];
    const double frame_median = frames_us[frames_us.size() / 2U];
    std::fprintf(stderr,
                 "camera scale: %u player rigs + %u auxiliary, %u views a frame: main rig median "
                 "%.2f us (worst %.2f), whole frame median %.1f us\n",
                 kPlayers, kAuxiliary, kPlayers + kAuxiliary, rig_median, rig_us.back(),
                 frame_median);
#if !defined(CY_UNOPTIMISED)
    CY_CHECK_LT(rig_median, kMainRigBudgetUs * test::kSanitizedAllowance);
    CY_CHECK_LT(frame_median,
                kMainRigBudgetUs * (kPlayers + kAuxiliary) * test::kSanitizedAllowance);
#endif
}
