// SPDX-License-Identifier: MIT
// A compiled system written, read back and simulated beside the one it was written from.

#include "collision_effects.h"

#include <cy/core/memory/system_allocator.h>
#include <cy/test/test.h>
#include <cy/vfx/runtime.h>
#include <cy/vfx/stored.h>

#include <cstring>
#include <string_view>
#include <utility>

using namespace cy;
using namespace cy::vfx;
using namespace cy::vfx_test;

namespace {

Allocator& allocator() noexcept {
    return system_allocator(MemoryDomain::Renderer);
}

[[nodiscard]] CompiledSystem plume() {
    graph::DiagnosticSink sink(allocator());
    CompileReport report(allocator());
    auto cooked = cook_plume(allocator(), sink, report, CompileOptions{}, 2, 256);
    CY_REQUIRE(cooked.has_value());
    return std::move(*cooked);
}

/// Two emitters that collide, raise events and spawn from them: every kind of kernel state.
[[nodiscard]] CompiledSystem sparks() {
    DropScenario scenario;
    scenario.raise_impacts = true;
    scenario.sparks = true;
    graph::DiagnosticSink sink(allocator());
    CompileReport report(allocator());
    auto cooked = cook_drop(allocator(), scenario, sink, report);
    CY_REQUIRE(cooked.has_value());
    return std::move(*cooked);
}

[[nodiscard]] Array<u8> stored(const CompiledSystem& system) {
    Array<u8> bytes(allocator());
    CY_REQUIRE(write_stored_system(system, bytes).has_value());
    return bytes;
}

using Sprites = Array<rendering::particles::ParticleInstance>;

/// What a second of `system` draws, a step at a time.
[[nodiscard]] Sprites played(const CompiledSystem& system) {
    WorldDescription description;
    description.pool_bytes = 4ULL * 1024ULL * 1024ULL;
    description.max_instances = 8;
    SimulationWorld world(allocator());
    CY_REQUIRE(world.initialize(description).has_value());
    CY_REQUIRE(world.play(system, EffectSpawn{}).has_value());
    Sprites all(allocator());
    for (u32 step = 0; step < 60; ++step) {
        StepReport report;
        CY_REQUIRE(world.step(1.0F / 60.0F, report).has_value());
        Sprites now(allocator());
        PublishReport published;
        CY_REQUIRE(publish_sprites(world, Vec3{}, 4096, now, published).has_value());
        CY_REQUIRE(all.append(now.span()).has_value());
    }
    return all;
}

void check_same_play(const CompiledSystem& system) {
    const Array<u8> bytes = stored(system);
    const auto read = read_stored_system(bytes.span(), allocator());
    CY_REQUIRE(read.has_value());
    const Sprites authored = played(system);
    const Sprites carried = played(*read);
    CY_REQUIRE(!authored.empty());
    CY_REQUIRE_EQ(carried.size(), authored.size());
    CY_CHECK_EQ(std::memcmp(carried.data(), authored.data(), authored.size() * sizeof(authored[0])),
                0);
    // And it is written as it was read.
    const Array<u8> again = stored(*read);
    CY_REQUIRE_EQ(again.size(), bytes.size());
    CY_CHECK_EQ(std::memcmp(again.data(), bytes.data(), bytes.size()), 0);
}

}  // namespace

CY_TEST_CASE("a stored effect simulates exactly as the one it was written from") {
    check_same_play(plume());
    check_same_play(sparks());
}

CY_TEST_CASE("a stored effect carries no generated source") {
    const Array<u8> bytes = stored(plume());
    const auto read = read_stored_system(bytes.span(), allocator());
    CY_REQUIRE(read.has_value());
    for (const CompiledEmitter& emitter : read->emitters()) {
        CY_CHECK(emitter.sources().empty());
    }
    const std::string_view text(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    CY_CHECK_EQ(text.find("cyVfxKernel"), std::string_view::npos);
}

CY_TEST_CASE("a stored effect that is damaged, cut short or of another version is refused") {
    const Array<u8> good = stored(sparks());
    // Every byte counts: the header is checked and the rest is hashed.
    for (usize at = 0; at < good.size(); at += 97) {
        Array<u8> bytes(allocator());
        CY_REQUIRE(bytes.append(good.span()).has_value());
        bytes[at] ^= 0x10U;
        CY_CHECK_FALSE(read_stored_system(bytes.span(), allocator()).has_value());
    }
    for (const usize size : {usize{0}, usize{3}, usize{20}, good.size() - 1}) {
        CY_CHECK_FALSE(read_stored_system({good.data(), size}, allocator()).has_value());
    }
    Array<u8> other(allocator());
    CY_REQUIRE(other.append(good.span()).has_value());
    ++other[4];
    const auto refused = read_stored_system(other.span(), allocator());
    CY_REQUIRE_FALSE(refused.has_value());
    CY_CHECK(refused.error().code == ErrorCode::Unsupported);
}
