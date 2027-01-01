// The unified simulation world, the shared pool and its reservations, the global scheduler, the
// bounded readback and the budget under overload. M8.c tasks 2.3 through 2.6.
//
// INTEGRATION TIER. Every case here builds a world and cooks an effect — the taxonomy names both as
// what does not fit the unit tier's millisecond, and this milestone's brief names a particle system
// specifically.

#include "effects.h"

#include <cy/core/memory/system_allocator.h>
#include <cy/core/reflect/registry.h>
#include <cy/ecs/firewall.h>
#include <cy/test/quiet_host.h>
#include <cy/test/test.h>
#include <cy/vfx/authoring.h>
#include <cy/vfx/catalogue.h>
#include <cy/vfx/interfaces.h>
#include <cy/vfx/runtime.h>
#include <cy/vfx/scene_effects.h>
#include <cy/vfx/world.h>
#include <cy_reflect_generated_scene.h>

#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <utility>

using namespace cy;
using namespace cy::vfx;
using namespace cy::vfx_test;

namespace {

Allocator& allocator() noexcept {
    return system_allocator(MemoryDomain::Renderer);
}

/// A cooked plume, kept alive for as long as the world that plays it.
struct Cooked {
    explicit Cooked(u32 emitters = 1, u32 capacity = 256) noexcept
        : sink(allocator()), report(allocator()) {
        auto compiled = cook_plume(allocator(), sink, report, options, emitters, capacity);
        ok = compiled.has_value();
        if (ok) {
            system = Expected<CompiledSystem, Error>(std::move(compiled.value()));
        }
    }

    [[nodiscard]] const CompiledSystem& operator*() const noexcept { return system.value(); }

    graph::DiagnosticSink sink;
    CompileReport report;
    CompileOptions options;
    Expected<CompiledSystem, Error> system = fail(ErrorCode::Unavailable, "not cooked");
    bool ok = false;
};

/// This thread's own CPU time. Wall clock would measure the machine's other agents rather than this
/// step, which is the defect `cy/test/test.h` records about the taxonomy's budget and fixed there
/// for the same reason.
[[nodiscard]] u64 thread_cpu_ns() noexcept {
    return cy::test::thread_cpu_ns();
}

[[nodiscard]] WorldDescription small_world() noexcept {
    WorldDescription description;
    description.pool_bytes = 4ULL * 1024ULL * 1024ULL;
    description.max_instances = 512;
    return description;
}

}  // namespace

CY_TEST_CASE("two authored scene effects load independent exposed overrides into the engine") {
    constexpr std::string_view source = R"(cyworld 1
type 1 runtime "Transform"
  field 1 quat "rotation" ""
  field 2 vec3 "translation" ""
  field 3 vec3 "scale" ""
type 2 runtime "cy::vfx::Effect"
  field 4 text "asset" ""
  field 5 bool "enabled" ""
  field 6 float "system.intensity.float" ""
node 0 - "fx" "Quiet"
  component 1
    field 1 0 0 0 1
    field 2 1 2 3
    field 3 1 1 1
  component 2
    field 4 "effects/plume.cyvfxdoc"
    field 5 true
    field 6 0.25
node 1 - "fx" "Loud"
  component 1
    field 1 0 0 0 1
    field 2 4 5 6
    field 3 1 1 1
  component 2
    field 4 "effects/plume.cyvfxdoc"
    field 5 true
    field 6 1
)";
    scene::serialization::World scene(allocator());
    CY_REQUIRE(scene::serialization::read_world(source, "worlds/effects.cyworld", scene));
    reflect::TypeRegistry registry;
    CY_REQUIRE(reflect::register_scene_types(registry));
    scene::serialization::AuthoringSchema schema(allocator());
    CY_REQUIRE(scene::serialization::build_authoring_schema(registry, schema));
    CY_REQUIRE(scene::serialization::resolve_against(scene, schema));
    Cooked cooked;
    CY_REQUIRE(cooked.ok);
    SimulationWorld world(allocator());
    CY_REQUIRE(world.initialize(small_world()).has_value());
    SceneEffects bindings(allocator());
    const auto resolve = [](std::string_view asset,
                            void* context) noexcept -> Expected<const CompiledSystem*, Error> {
        if (asset != "effects/plume.cyvfxdoc") {
            return fail(ErrorCode::NotFound, "unknown VFX system asset");
        }
        return *static_cast<const CompiledSystem* const*>(context);
    };
    const CompiledSystem* system = &*cooked;
    const Status loaded = bindings.load(scene, world, resolve, static_cast<void*>(&system));
    if (!loaded) {
        std::fprintf(stderr, "scene binding refusal: %s\n", loaded.error().message);
    }
    CY_REQUIRE(loaded.has_value());
    CY_CHECK_EQ(bindings.size(), 2U);
    const EffectHandle quiet = bindings.find(scene.nodes()[0].identity);
    const EffectHandle loud = bindings.find(scene.nodes()[1].identity);
    CY_REQUIRE(quiet != kInvalidEffect);
    CY_REQUIRE(loud != kInvalidEffect);
    CY_CHECK_NE(quiet, loud);
    CY_CHECK_EQ(world.find(quiet)->position.x, 1.0F);
    CY_CHECK_EQ(world.find(loud)->position.x, 4.0F);
    StepReport report;
    for (u32 frame = 0; frame < 4; ++frame) {
        CY_REQUIRE(world.step(1.0F / 60.0F, report));
    }
    CY_REQUIRE(world.find(quiet) != nullptr);
    CY_REQUIRE(world.find(loud) != nullptr);
    CY_CHECK_EQ(world.find(loud)->live_particles, world.find(quiet)->live_particles * 4U);

    std::string unknown(source);
    const usize position = unknown.find("system.intensity.float");
    CY_REQUIRE(position != std::string::npos);
    unknown.replace(position, std::strlen("system.intensity.float"), "system.missing.float");
    scene::serialization::World invalid(allocator());
    CY_REQUIRE(scene::serialization::read_world(unknown, "worlds/effects.cyworld", invalid));
    CY_REQUIRE(scene::serialization::resolve_against(invalid, schema));
    CY_CHECK_FALSE(bindings.load(invalid, world, resolve, static_cast<void*>(&system)));
    CY_CHECK_EQ(bindings.size(), 0U);
}

CY_TEST_CASE("the editor's two-emitter VFX draft cooks, plays and publishes particles") {
    const std::string path =
        std::string(CY_SOURCE_DIR) +
        "/samples/05b-editor-window/project/effects/issue15_two_emitters.cyvfxdoc";
    std::ifstream input(path);
    CY_REQUIRE(input.good());
    std::string source;
    char byte = '\0';
    while (input.get(byte)) {
        source.push_back(byte);
    }
    CY_REQUIRE(input.eof());
    CY_REQUIRE(!source.empty());
    auto asset = read_authoring_document(source, allocator());
    CY_REQUIRE(asset.has_value());

    graph::NodeRegistry nodes(allocator());
    DataInterfaceRegistry interfaces(allocator());
    CY_REQUIRE(register_vfx_nodes(nodes).has_value());
    CY_REQUIRE(register_builtin_interfaces(interfaces).has_value());
    asset->resolve(nodes);
    graph::DiagnosticSink diagnostics(allocator());
    CompileReport cook(allocator());
    auto compiled = compile_system(*asset, nodes, interfaces, CompileOptions{}, diagnostics, cook);
    CY_REQUIRE(compiled.has_value());
    CY_REQUIRE_EQ(compiled->emitters().size(), 2U);

    SimulationWorld world(allocator());
    CY_REQUIRE(world.initialize(small_world()).has_value());
    EffectSpawn spawn;
    spawn.position = Vec3{0.0F, 0.0F, -5.0F};
    auto played = world.play(*compiled, spawn);
    if (!played) {
        std::fprintf(stderr, "sample play refused: %s\n", played.error().message);
    }
    CY_REQUIRE(played.has_value());
    StepReport stepped;
    for (u32 frame = 0; frame < 20; ++frame) {
        CY_REQUIRE(world.step(1.0F / 60.0F, stepped).has_value());
    }
    CY_CHECK_GT(stepped.live_particles, 0U);
    CY_CHECK_EQ(stepped.active_emitters, 2U);
    CY_CHECK_EQ(stepped.cpu_emitters, 2U);
    CY_CHECK_EQ(stepped.cpu_fallbacks, 1U);

    Array<rendering::particles::ParticleInstance> particles(allocator());
    PublishReport published;
    CY_REQUIRE(
        publish_sprites(world, Vec3{0.0F, 0.0F, 0.0F}, 128, particles, published).has_value());
    CY_CHECK_EQ(published.particles, stepped.live_particles);
    CY_CHECK_EQ(particles.size(), published.particles);
    CY_CHECK_EQ(published.emitters, 2U);
}

CY_TEST_CASE("VFX target availability reports device prerequisites without changing CPU intent") {
    const TargetAvailability no_device = target_availability(SimulationPath::GpuPreferred, nullptr);
    CY_CHECK(no_device.compile_available);
    CY_CHECK(!no_device.runtime_available);
    CY_CHECK_EQ(no_device.reason, FallbackReason::NoDeviceInThisWorld);

    DeviceCapability device;
    CY_CHECK(target_availability(SimulationPath::GpuPreferred, &device).runtime_available);
    device.compute = false;
    CY_CHECK_EQ(target_availability(SimulationPath::GpuPreferred, &device).reason,
                FallbackReason::DeviceLacksCompute);
    device.compute = true;
    device.indirect_dispatch = false;
    CY_CHECK_EQ(target_availability(SimulationPath::GpuPreferred, &device).reason,
                FallbackReason::DeviceLacksIndirectDispatch);
    device.gpu_path_enabled = false;
    CY_CHECK_EQ(target_availability(SimulationPath::GpuPreferred, &device).reason,
                FallbackReason::DisabledByHost);
    const TargetAvailability cpu = target_availability(SimulationPath::CpuRequired, nullptr);
    CY_CHECK(cpu.runtime_available);
    CY_CHECK_EQ(cpu.reason, FallbackReason::EffectRequiresCpu);
}

CY_TEST_CASE("reinitializing a VFX world discards its previous event and readback state") {
    SimulationWorld world(allocator());
    CY_REQUIRE(world.initialize(small_world()).has_value());
    EventChannelDecl channel;
    channel.name = Name::intern("old_channel");
    channel.max_events_per_frame = 2;
    CY_REQUIRE(world.events().declare(channel).has_value());
    EventRecord event;
    CY_REQUIRE(world.readback().publish(channel.name, {&event, 1}).has_value());
    CY_CHECK_EQ(world.events().reports().size(), 1U);
    CY_CHECK_EQ(world.readback().report().published, 1U);

    CY_REQUIRE(world.initialize(small_world()).has_value());
    CY_CHECK(world.events().reports().empty());
    CY_CHECK_EQ(world.readback().report().published, 0U);
    CY_REQUIRE(world.readback().begin_frame().has_value());
    CY_CHECK(world.readback().available(channel.name).empty());
}

CY_TEST_CASE("an effect plays, spawns, ages and dies, and the step report says so") {
    Cooked cooked;
    CY_REQUIRE(cooked.ok);
    SimulationWorld world(allocator());
    CY_REQUIRE(world.initialize(small_world()).has_value());

    EffectSpawn spawn;
    spawn.position = Vec3{0.0F, 0.0F, -4.0F};
    auto handle = world.play(*cooked, spawn);
    CY_REQUIRE(handle.has_value());

    StepReport report;
    u32 total_spawned = 0;
    for (u32 frame = 0; frame < 30U; ++frame) {
        CY_REQUIRE(world.step(1.0F / 60.0F, report).has_value());
        total_spawned += report.spawned;
    }
    // CUMULATIVE, because `StepReport` is one step's numbers and by frame 30 the block is full:
    // sixteen a step into a 256-particle block fills it in sixteen frames, and nothing has reached
    // its 1.6-second lifetime yet. A per-frame assertion here would be asserting that the pool
    // never fills, which is the opposite of what a bounded pool is for.
    CY_CHECK_GT(total_spawned, 0U);
    CY_CHECK_GT(report.live_particles, 0U);
    CY_CHECK_EQ(report.instances, 1U);
    std::fprintf(stderr, "after 30 frames: %u live, %u spawned this frame, %u killed\n",
                 report.live_particles, report.spawned, report.killed);

    // Stop and let it complete: spawning ceases and the population drains as lifetimes expire.
    CY_REQUIRE(world.stop(*handle, true).has_value());
    u32 drained = 0;
    for (u32 frame = 0; frame < 240U && drained == 0; ++frame) {
        CY_REQUIRE(world.step(1.0F / 60.0F, report).has_value());
        drained = report.live_particles == 0 ? 1U : 0U;
    }
    CY_CHECK_EQ(drained, 1U);
    CY_CHECK_EQ(report.spawned, 0U);
}

CY_TEST_CASE("an exposed parameter is set on one instance and the other instance does not move") {
    // `vfx-system`'s asset model, second scenario, in as many words: "WHEN a system declares an
    // `Intensity` float parameter THEN it SHALL be settable per effect instance from gameplay and
    // from the editor, and readable by every stage graph in the system."
    //
    // BOTH HALVES ARE THE CASE, and the second is the one a shared parameter block would fail:
    // `EffectInstance::parameter_base` exists so that one effect's Intensity is not every effect's,
    // and until this case nothing in this tree called `SimulationWorld::set_parameter` at all — a
    // `set_parameter` that wrote nothing, or that wrote into every instance's words, was green.
    //
    // The plume's `intensity` is exposed and scales the spawn stage's rate (sixteen a step), so the
    // parameter is READ BY A STAGE GRAPH rather than merely stored: the population is the readout.
    Cooked cooked;
    CY_REQUIRE(cooked.ok);
    SimulationWorld world(allocator());
    CY_REQUIRE(world.initialize(small_world()).has_value());

    EffectSpawn spawn;
    auto loud = world.play(*cooked, spawn);
    auto quiet = world.play(*cooked, spawn);
    CY_REQUIRE(loud.has_value());
    CY_REQUIRE(quiet.has_value());

    const f32 quarter[] = {0.25F};
    CY_REQUIRE(world.set_parameter(*quiet, Name::intern("intensity"), Span<const f32>(quarter, 1U))
                   .has_value());

    StepReport report;
    for (u32 frame = 0; frame < 4U; ++frame) {
        CY_REQUIRE(world.step(1.0F / 60.0F, report).has_value());
    }

    const EffectInstance* loud_instance = world.find(*loud);
    const EffectInstance* quiet_instance = world.find(*quiet);
    CY_REQUIRE(loud_instance != nullptr);
    CY_REQUIRE(quiet_instance != nullptr);
    std::fprintf(stderr, "intensity 1.0 -> %u live, intensity 0.25 -> %u live\n",
                 loud_instance->live_particles, quiet_instance->live_particles);
    // THE SET ONE MOVED: a quarter of the spawn rate is fewer particles.
    CY_CHECK_LT(quiet_instance->live_particles, loud_instance->live_particles);
    // AND IT IS A SCALE RATHER THAN A SWITCH — a `set_parameter` that zeroed the words instead of
    // writing them would also make this instance smaller than the other one.
    CY_CHECK_GT(quiet_instance->live_particles, 0U);
    // THE OTHER ONE DID NOT: the instance nobody set still spawns at the authored rate, which is
    // what "per effect instance" means and what one shared block would break. Expressed as the
    // ratio the parameter names — a quarter — so the assertion is the arithmetic rather than a
    // spawn rate copied out of `effects.cpp`.
    CY_CHECK_EQ(loud_instance->live_particles, quiet_instance->live_particles * 4U);

    // A name this system does not declare is refused rather than written at some other offset.
    CY_CHECK_FALSE(
        world.set_parameter(*quiet, Name::intern("nonesuch"), Span<const f32>(quarter, 1U)));
}

CY_TEST_CASE("particles move: the update kernel's arithmetic is visible in the stored attributes") {
    Cooked cooked;
    CY_REQUIRE(cooked.ok);
    SimulationWorld world(allocator());
    CY_REQUIRE(world.initialize(small_world()).has_value());
    EffectSpawn spawn;
    auto handle = world.play(*cooked, spawn);
    CY_REQUIRE(handle.has_value());

    StepReport report;
    CY_REQUIRE(world.step(1.0F / 60.0F, report).has_value());
    const EffectInstance* instance = world.find(*handle);
    CY_REQUIRE(instance != nullptr);

    // The fused initialise draws an upward speed in [2.6, 6.2] and IMMEDIATELY advances it by
    // gravity for one sub-step, so the first frame's velocity is the draw minus 9.81/60 rather than
    // the draw itself. That offset is the fusion happening: unfused, the update would run over the
    // live set on the NEXT step and the first frame's velocity would be the draw exactly.
    const f32 velocity_y = world.read_attribute(*instance, 0, 0, Name::intern("velocity"), 1);
    CY_CHECK_GT(velocity_y, 2.6F - (9.81F / 60.0F) - 0.001F);
    CY_CHECK_LT(velocity_y, 6.2F - (9.81F / 60.0F) + 0.001F);
    // The draw is deterministic, so the offset is checkable exactly: the same particle's velocity
    // one sub-step later is another 9.81/60 lower.
    StepReport again;
    CY_REQUIRE(world.step(1.0F / 60.0F, again).has_value());
    const f32 later = world.read_attribute(*instance, 0, 0, Name::intern("velocity"), 1);
    CY_CHECK_NEAR(later, velocity_y - (9.81F / 60.0F), 0.001F);

    for (u32 frame = 0; frame < 20U; ++frame) {
        CY_REQUIRE(world.step(1.0F / 60.0F, report).has_value());
    }
    const f32 age = world.read_attribute(*instance, 0, 0, Name::intern("age"), 0);
    CY_CHECK_GT(age, 0.0F);
    // `size` fades from 0.22 towards 0.02 over the lifetime, so it is strictly below its initial
    // value once the particle has aged.
    const f32 size = world.read_attribute(*instance, 0, 0, Name::intern("size"), 0);
    CY_CHECK_LT(size, 0.22F);
    CY_CHECK_GT(size, 0.0F);
}

CY_TEST_CASE("a quantised attribute comes back quantised out of the simulation") {
    // The layout is not a report: `color` was declared at a tolerance of 1/255 and the compiler
    // chose eight bits, so what the simulation stores and what it reads back differ by less than a
    // step and are not the authored float.
    Cooked cooked;
    CY_REQUIRE(cooked.ok);
    SimulationWorld world(allocator());
    CY_REQUIRE(world.initialize(small_world()).has_value());
    EffectSpawn spawn;
    auto handle = world.play(*cooked, spawn);
    CY_REQUIRE(handle.has_value());
    StepReport report;
    CY_REQUIRE(world.step(1.0F / 60.0F, report).has_value());
    const EffectInstance* instance = world.find(*handle);
    CY_REQUIRE(instance != nullptr);

    const f32 green = world.read_attribute(*instance, 0, 0, Name::intern("color"), 1);
    CY_CHECK_NE(green, 0.42F);
    CY_CHECK_NEAR(green, 0.42F, 1.0F / 255.0F);
}

CY_TEST_CASE("many instances of one effect are merged into few dispatches") {
    // `vfx-system`: "WHEN 400 instances of the same explosion effect are active THEN they SHALL be
    // simulated by a SMALL NUMBER of merged dispatches, not 400 separate ones."
    Cooked cooked(1, 32);
    CY_REQUIRE(cooked.ok);
    SimulationWorld world(allocator());
    WorldDescription description = small_world();
    description.pool_bytes = 16ULL * 1024ULL * 1024ULL;
    CY_REQUIRE(world.initialize(description).has_value());

    for (u32 which = 0; which < 400U; ++which) {
        EffectSpawn spawn;
        spawn.position = Vec3{static_cast<f32>(which % 20U), 0.0F, static_cast<f32>(which) / 20.0F};
        CY_REQUIRE(world.play(*cooked, spawn).has_value());
    }
    StepReport report;
    CY_REQUIRE(world.step(1.0F / 60.0F, report).has_value());
    std::fprintf(stderr, "400 instances: %u dispatches unmerged, %u merged\n",
                 report.dispatches_unmerged, report.dispatches_merged);
    CY_CHECK_GE(report.dispatches_unmerged, 400U);
    // Three kernels — spawn, the fused initialise, and update — one group each, however many
    // instances share them.
    CY_CHECK_LE(report.dispatches_merged, 8U);
    CY_CHECK_GT(report.dispatches_merged, 0U);
}

CY_TEST_CASE("the reservation protects Critical from a decorative effect that wants everything") {
    // `vfx-system`: "WHEN decorative effects request more particles than remain THEN the
    // reservation for Critical effects SHALL remain available, and the decorative request SHALL be
    // reduced."
    ParticlePool pool(allocator());
    const f32 reserved[kImportanceCount] = {0.30F, 0.20F, 0.10F, 0.0F};
    CY_REQUIRE(pool.initialize(1000000, reserved).has_value());

    const u64 critical_reservation = pool.report().reserved_bytes[0];
    CY_REQUIRE(critical_reservation > 0U);

    // A decorative effect asks for the whole pool, one byte a particle.
    auto decorative = pool.acquire(ImportanceClass::Decorative, 1000000, 1);
    CY_REQUIRE(decorative.has_value());
    CY_CHECK_LT(decorative->particles, 1000000U);
    CY_CHECK_GT(pool.report().shortfall_particles, 0U);
    CY_CHECK_EQ(pool.report().reduced_requests, 1U);

    // And Critical can still have every byte of its reservation.
    auto critical =
        pool.acquire(ImportanceClass::Critical, static_cast<u32>(critical_reservation), 1);
    CY_REQUIRE(critical.has_value());
    CY_CHECK_EQ(critical->particles, static_cast<u32>(critical_reservation));
    std::fprintf(stderr, "decorative got %u of 1000000; critical then got its full %llu\n",
                 decorative->particles, static_cast<unsigned long long>(critical_reservation));
}

CY_TEST_CASE("pool exhaustion reduces a request rather than failing the frame") {
    ParticlePool pool(allocator());
    const f32 none[kImportanceCount] = {0.0F, 0.0F, 0.0F, 0.0F};
    CY_REQUIRE(pool.initialize(4096, none).has_value());
    auto first = pool.acquire(ImportanceClass::Ambient, 4096, 1);
    CY_REQUIRE(first.has_value());
    CY_CHECK_EQ(first->particles, 4096U);
    // The pool is empty. A second request is granted zero particles and reports the shortfall — it
    // is NOT an error, because "rather than overwriting live particles or FAILING THE FRAME".
    auto second = pool.acquire(ImportanceClass::Ambient, 100, 1);
    CY_REQUIRE(second.has_value());
    CY_CHECK_EQ(second->particles, 0U);
    CY_CHECK_EQ(pool.report().shortfall_particles, 100U);
    // And a release makes the room available again.
    pool.release(*first);
    auto third = pool.acquire(ImportanceClass::Ambient, 100, 1);
    CY_REQUIRE(third.has_value());
    CY_CHECK_EQ(third->particles, 100U);
}

CY_TEST_CASE("decoupled simulation frequency: a low-rate effect steps less often than the frame") {
    Cooked cooked;
    CY_REQUIRE(cooked.ok);
    SimulationWorld world(allocator());
    CY_REQUIRE(world.initialize(small_world()).has_value());

    EffectSpawn fast;
    fast.simulation_hz = 60.0F;
    CY_REQUIRE(world.play(*cooked, fast).has_value());

    StepReport at_sixty;
    for (u32 frame = 0; frame < 60U; ++frame) {
        CY_REQUIRE(world.step(1.0F / 120.0F, at_sixty).has_value());
    }

    SimulationWorld slow_world(allocator());
    CY_REQUIRE(slow_world.initialize(small_world()).has_value());
    EffectSpawn slow;
    // `vfx-system`'s own scenario: 8 Hz simulation while rendering runs far faster.
    slow.simulation_hz = 8.0F;
    CY_REQUIRE(slow_world.play(*cooked, slow).has_value());
    u32 slow_substeps = 0;
    StepReport report;
    for (u32 frame = 0; frame < 60U; ++frame) {
        CY_REQUIRE(slow_world.step(1.0F / 120.0F, report).has_value());
        slow_substeps += report.substeps;
    }
    std::fprintf(stderr, "60 frames at 120 FPS: an 8 Hz effect ran %u sub-steps\n", slow_substeps);
    CY_CHECK_LT(slow_substeps, 10U);
    CY_CHECK_GT(slow_substeps, 0U);
    // And the interpolation factor the renderer would use is inside one step.
    const EffectInstance& instance = slow_world.instances()[0];
    CY_CHECK_GE(instance.interpolation_alpha, 0.0F);
    CY_CHECK_LE(instance.interpolation_alpha, 1.0F);
}

CY_TEST_CASE("every emitter reports which path it ran on, and a fallback is a number") {
    Cooked cooked;
    CY_REQUIRE(cooked.ok);
    SimulationWorld world(allocator());
    CY_REQUIRE(world.initialize(small_world()).has_value());
    EffectSpawn spawn;
    CY_REQUIRE(world.play(*cooked, spawn).has_value());
    StepReport report;
    CY_REQUIRE(world.step(1.0F / 60.0F, report).has_value());
    CY_CHECK_EQ(report.gpu_emitters + report.cpu_emitters, report.active_emitters);
    // On this build the compute dispatch does not exist, so every GPU-preferred emitter is a
    // COUNTED fallback rather than a silent one. When the dispatch lands, this number goes to zero
    // and the case still passes — it asserts the accounting, not the outcome.
    if (!device_dispatch_available()) {
        CY_CHECK_EQ(report.cpu_fallbacks, report.cpu_emitters);
        CY_CHECK_GT(report.cpu_fallbacks, 0U);
    }
    std::fprintf(stderr, "paths: %u gpu, %u cpu, %u of them fallbacks\n", report.gpu_emitters,
                 report.cpu_emitters, report.cpu_fallbacks);
}

// --- The budget under a synthetic overload
// ---------------------------------------------------------

CY_TEST_CASE("the controller holds a target under overload and Critical survives") {
    // `vfx-system`: "WHEN a synthetic scene demands far more VFX than the budget allows THEN the
    // controller SHALL converge to the target and Critical effects SHALL remain at their minimum
    // quality."
    SimulationWorld world(allocator());
    CY_REQUIRE(world.initialize(small_world()).has_value());
    world.budget().set_allocation(2.0F);

    // A synthetic cost model: the frame's VFX time is proportional to what the levers permit. The
    // controller never sees the model, only its output — which is the requirement.
    // The model's floor is 8.0 * the smallest spawn scale = 1.2 ms, which is BELOW the allocation —
    // so convergence is reachable and the assertion below is about the controller rather than about
    // the model. A model whose floor is above the allocation is the other case, and what it
    // produces is `at_reserved_minimum`, which `unit.vfx_values` checks.
    f32 measured = 8.0F;
    for (u32 frame = 0; frame < 240U; ++frame) {
        world.budget().measure(measured);
        world.budget().update(1.0F / 60.0F);
        const BudgetLevers levers = world.budget().levers(ImportanceClass::Decorative);
        measured = 8.0F * levers.spawn_scale;
    }
    std::fprintf(stderr, "overload converged to %.2f ms against a 2.00 ms allocation\n",
                 static_cast<double>(measured));
    CY_CHECK_LE(measured, 2.0F * 1.1F);
    CY_CHECK_GT(world.budget().state().quality[static_cast<u32>(ImportanceClass::Critical)], 0.0F);
}

CY_TEST_CASE(
    "cost is bounded by configuration: four times the population, the same per-unit cost") {
    // The measurement this milestone's brief asks for, in the shape M8.b used for agents and
    // effects: a per-unit cost at four times the population. What is asserted is that the cost is
    // LINEAR in the population — bounded by configuration rather than by the frame.
    struct Population {
        explicit Population(u32 capacity) noexcept : cooked(1, capacity), world(allocator()) {}
        Cooked cooked;
        SimulationWorld world;
        StepReport report;
        f64 fastest_ns_per_particle = 0.0;
        u32 live = 0;
    };
    Population small(256);
    Population large(1024);
    Population* const populations[2] = {&small, &large};
    for (Population* population : populations) {
        CY_REQUIRE(population->cooked.ok);
        WorldDescription description = small_world();
        description.pool_bytes = 16ULL * 1024ULL * 1024ULL;
        CY_REQUIRE(population->world.initialize(description).has_value());
        EffectSpawn spawn;
        CY_REQUIRE(population->world.play(*population->cooked, spawn).has_value());
        // Fill the block first: what is measured is the steady state, not the ramp. The plume
        // spawns sixteen a step and lives up to 1.45 s, so it settles after 87 steps; this warmed
        // up for 40 until the macOS failures below, when the larger block was still filling.
        for (u32 frame = 0; frame < 120U; ++frame) {
            CY_REQUIRE(population->world.step(1.0F / 60.0F, population->report).has_value());
        }
        CY_REQUIRE(population->report.live_particles > 0U);
    }

    // THE COST OF ONE PARTICLE-STEP, AS THE FASTEST OF FIVE WINDOWS EACH, AND THE WINDOWS
    // ALTERNATE. Three things the hosted macOS runner taught this case, which failed it twice on
    // PR #139 at 2.05 and 2.28 times the smaller population's cost:
    //  - the divisor is the particles each step actually simulated, summed over the window. It was
    //    the live count once, before the window, taken while the larger block was still filling,
    //    so its windows simulated half as many again as they were charged for;
    //  - thread CPU time on a shared virtual machine still counts the cycles a noisy neighbour's
    //    cache traffic costs this thread, and noise only ever adds, so the minimum is the step's
    //    own cost;
    //  - measuring all of one population's windows and then all of the other's let one burst of
    //    that noise land on a single side; alternating puts every burst across both.
    // The bound below is unchanged.
    for (u32 window = 0; window < 5U; ++window) {
        for (Population* population : populations) {
            u64 stepped = 0;
            const u64 before = thread_cpu_ns();
            for (u32 frame = 0; frame < 30U; ++frame) {
                CY_REQUIRE(population->world.step(1.0F / 60.0F, population->report).has_value());
                stepped += population->report.live_particles;
            }
            const u64 spent = thread_cpu_ns() - before;
            CY_REQUIRE(stepped > 0U);
            const f64 per_particle = static_cast<f64>(spent) / static_cast<f64>(stepped);
            if (window == 0U || per_particle < population->fastest_ns_per_particle) {
                population->fastest_ns_per_particle = per_particle;
            }
            population->live = population->report.live_particles;
        }
    }
    const f64 per_particle[2] = {small.fastest_ns_per_particle, large.fastest_ns_per_particle};
    std::fprintf(stderr, "population 256: %u live, %.1f ns a particle a step\n", small.live,
                 per_particle[0]);
    std::fprintf(stderr, "population 1024: %u live, %.1f ns a particle a step\n", large.live,
                 per_particle[1]);
    // Four times the population at no worse than twice the per-unit cost. A quadratic step would
    // land at four times and fail this.
    CY_CHECK_LT(per_particle[1], per_particle[0] * 2.0);
}

CY_TEST_CASE("the controller's levers reach the simulation, and the population is what moves") {
    // MUTATION E OF THIS MILESTONE'S ADVERSARIAL PASS lives here rather than only in `render.vfx`:
    // ignoring `levers_for` in `simulate_instance` left every device assertion about counts green
    // and only the PICTURE went flat. A machine with no GPU must still catch it, so the same claim
    // is a number here.
    const auto populate = [](bool overloaded) noexcept {
        Cooked cooked(1, 256);
        if (!cooked.ok) {
            return 0U;
        }
        SimulationWorld world(allocator());
        if (!world.initialize(small_world())) {
            return 0U;
        }
        EffectSpawn spawn;
        if (!world.play(*cooked, spawn).has_value()) {
            return 0U;
        }
        world.budget().set_allocation(2.0F);
        world.budget().measure(overloaded ? 9.0F : 0.4F);
        // Let the controller reach its floor first: adjustment walks the ranks at a bounded rate,
        // and a plume declared `Important` is the third class it reaches.
        for (u32 frame = 0; frame < 200U; ++frame) {
            world.budget().update(1.0F / 60.0F);
        }
        StepReport report;
        for (u32 frame = 0; frame < 60U; ++frame) {
            world.budget().update(1.0F / 60.0F);
            if (!world.step(1.0F / 60.0F, report)) {
                return 0U;
            }
        }
        return report.live_particles;
    };

    const u32 full = populate(false);
    const u32 degraded = populate(true);
    std::fprintf(stderr, "levers: %u live at the allocation, %u under a 4.5x overload\n", full,
                 degraded);
    CY_CHECK_GT(full, 0U);
    CY_CHECK_GT(degraded, 0U);
    // Bounded by configuration rather than by the frame: reduced, and still alive.
    CY_CHECK_LT(degraded, full);
}

CY_TEST_CASE("an authored graph raises events, and the channel's declared bound holds") {
    // The end-to-end half of `vfx-system`'s event requirement: `unit.vfx_values` proves the ROUTER
    // drops by rank and truncates a chain, and this proves a compiled kernel can put anything on a
    // channel at all. A bound nothing ever reaches is a bound nobody has tested.
    Cooked cooked(1, 256);
    CY_REQUIRE(cooked.ok);
    const VfxKernel* update = (*cooked).emitters()[0].kernel_for(Stage::Update);
    CY_REQUIRE(update != nullptr);
    CY_REQUIRE_EQ(update->events().size(), 1U);
    CY_CHECK_EQ(update->events()[0].channel, Name::intern("collision"));

    SimulationWorld world(allocator());
    CY_REQUIRE(world.initialize(small_world()).has_value());
    EffectSpawn spawn;
    CY_REQUIRE(world.play(*cooked, spawn).has_value());

    StepReport report;
    for (u32 frame = 0; frame < 40U; ++frame) {
        CY_REQUIRE(world.step(1.0F / 60.0F, report).has_value());
    }
    // PLAYING THE SYSTEM DECLARED ITS CHANNELS. A compiled system carries them with both of their
    // bounds; a caller that had to declare them by hand is a caller that forgets one.
    const ChannelReport* channel = world.events().report(Name::intern("collision"));
    CY_REQUIRE(channel != nullptr);
    std::fprintf(stderr, "collision channel: %u raised, %u delivered, %u dropped at a cap of %u\n",
                 channel->raised, channel->delivered, channel->dropped,
                 channel->max_events_per_frame);
    CY_CHECK_GT(channel->raised, 0U);
    // THE BOUND HOLDS. More raises than the channel's declared maximum, and exactly the maximum
    // survives — the rest are counted, which is "report the overflow rather than compounding".
    CY_CHECK_LE(world.events().consume(Name::intern("collision")).size(),
                channel->max_events_per_frame);
    CY_CHECK_EQ(channel->delivered + channel->dropped + channel->truncated, channel->raised);
}

// --- The bounded readback path, and the firewall scope
// ----------------------------------------------

namespace {

struct SinkState {
    u32 calls = 0;
    u32 events = 0;
};

/// What the firewall scope case observes. A file-scope value rather than a capture, because
/// `ReadbackSink` is a plain function pointer and a capturing lambda cannot become one.
cy::ecs::WriteOrigin observed_origin = cy::ecs::WriteOrigin::Simulation;

void observe_origin(Name /*channel*/, Span<const EventRecord> /*events*/, void* /*user*/) noexcept {
    observed_origin = cy::ecs::current_write_origin();
}

void count_events(Name /*channel*/, Span<const EventRecord> events, void* user) noexcept {
    auto* state = static_cast<SinkState*>(user);
    ++state->calls;
    state->events += static_cast<u32>(events.size());
}

}  // namespace

CY_TEST_CASE("readback has at least one frame of latency and never waits for one") {
    ReadbackQueue queue(allocator());
    queue.set_budget(4096);
    EventRecord events[4] = {};
    const Name channel = Name::intern("collision");

    // Nothing has been published: the reader proceeds with nothing rather than blocking, and the
    // stale read is counted.
    SinkState state;
    CY_REQUIRE(queue.deliver(&count_events, &state).has_value());
    CY_CHECK_EQ(state.events, 0U);
    CY_CHECK_EQ(queue.report().stale_reads, 1U);

    CY_REQUIRE(queue.publish(channel, Span<const EventRecord>(events, 4)).has_value());
    // Published this frame is NOT deliverable this frame.
    CY_REQUIRE(queue.deliver(&count_events, &state).has_value());
    CY_CHECK_EQ(state.events, 0U);

    CY_REQUIRE(queue.begin_frame().has_value());
    CY_REQUIRE(queue.deliver(&count_events, &state).has_value());
    CY_CHECK_EQ(state.events, 4U);
    CY_CHECK_EQ(queue.report().latency_frames, 1U);
}

CY_TEST_CASE("readback over its byte budget is deferred and reported, never truncated") {
    ReadbackQueue queue(allocator());
    // Room for exactly two records.
    queue.set_budget(sizeof(EventRecord) * 2);
    Array<EventRecord> events(allocator());
    CY_REQUIRE(events.resize(10).has_value());
    for (usize index = 0; index < events.size(); ++index) {
        events[index].source = static_cast<u32>(index);
    }
    CY_REQUIRE(queue.publish(Name::intern("collision"), events.span()).has_value());
    CY_REQUIRE(queue.begin_frame().has_value());

    SinkState state;
    CY_REQUIRE(queue.deliver(&count_events, &state).has_value());
    CY_CHECK_EQ(state.events, 2U);
    CY_CHECK_EQ(queue.report().deferred, 8U);
    CY_CHECK_EQ(queue.report().bytes_delivered, sizeof(EventRecord) * 2);

    // The eight that did not fit are still there next frame — not dropped.
    u32 total = state.events;
    for (u32 frame = 0; frame < 8U; ++frame) {
        CY_REQUIRE(queue.begin_frame().has_value());
        SinkState round;
        CY_REQUIRE(queue.deliver(&count_events, &round).has_value());
        total += round.events;
    }
    CY_CHECK_EQ(total, 10U);
}

CY_TEST_CASE("the readback delivery runs inside a VFX write scope") {
    // `vfx-system` requires development builds to "detect and report attempts to write replicated
    // or physics-owned components from VFX-driven code paths", and M8.c section 1 built the
    // enforcement point. VFX's half is to DECLARE its origin, and this is the check that it does:
    // the sink observes the thread-local origin the ECS firewall reads.
    ReadbackQueue queue(allocator());
    queue.set_budget(4096);
    EventRecord event{};
    CY_REQUIRE(
        queue.publish(Name::intern("collision"), Span<const EventRecord>(&event, 1)).has_value());
    CY_REQUIRE(queue.begin_frame().has_value());

    observed_origin = cy::ecs::WriteOrigin::Simulation;
    CY_REQUIRE(queue.deliver(&observe_origin, nullptr).has_value());
    CY_CHECK_EQ(observed_origin, cy::ecs::WriteOrigin::Vfx);
    // And the scope closes: the origin outside the delivery is the simulation's again.
    CY_CHECK_EQ(cy::ecs::current_write_origin(), cy::ecs::WriteOrigin::Simulation);
}

// --- Publication to the renderer ---------------------------------------------------------------

CY_TEST_CASE("the world publishes camera-relative sprite records, and the ring bound is counted") {
    Cooked cooked;
    CY_REQUIRE(cooked.ok);
    SimulationWorld world(allocator());
    CY_REQUIRE(world.initialize(small_world()).has_value());
    EffectSpawn spawn;
    spawn.position = Vec3{2.0F, 0.0F, -6.0F};
    CY_REQUIRE(world.play(*cooked, spawn).has_value());
    StepReport report;
    for (u32 frame = 0; frame < 40U; ++frame) {
        CY_REQUIRE(world.step(1.0F / 60.0F, report).has_value());
    }

    Array<rendering::particles::ParticleInstance> records(allocator());
    PublishReport published;
    CY_REQUIRE(
        publish_sprites(world, Vec3{0.0F, 0.0F, 0.0F}, 4096, records, published).has_value());
    CY_CHECK_GT(published.particles, 0U);
    CY_CHECK_EQ(published.dropped, 0U);
    CY_CHECK_EQ(records.size(), published.particles);
    // Camera-relative: the effect is at z = -6 and the camera at the origin, so every record's z is
    // near -6 rather than near zero.
    CY_CHECK_LT(records[0].position[2], -3.0F);
    CY_CHECK_GT(records[0].size, 0.0F);

    // A ring that cannot hold the world drops the tail and COUNTS it.
    Array<rendering::particles::ParticleInstance> small(allocator());
    PublishReport bounded;
    CY_REQUIRE(publish_sprites(world, Vec3{0.0F, 0.0F, 0.0F}, 8, small, bounded).has_value());
    CY_CHECK_EQ(bounded.particles, 8U);
    CY_CHECK_EQ(bounded.dropped, published.particles - 8U);
    std::fprintf(stderr, "published %u sprites; an 8-record ring dropped %u\n", published.particles,
                 bounded.dropped);
}

CY_TEST_CASE("nothing is published of an effect whose owner is left out") {
    // REGRESSION. The smoke of a unit in the fog of war was drawn where the unit was not.
    Cooked cooked;
    CY_REQUIRE(cooked.ok);
    SimulationWorld both(allocator());
    SimulationWorld seen(allocator());
    CY_REQUIRE(both.initialize(small_world()).has_value());
    CY_REQUIRE(seen.initialize(small_world()).has_value());
    EffectSpawn mine;
    mine.position = Vec3{2.0F, 0.0F, -6.0F};
    mine.owner = 7;
    EffectSpawn theirs;
    theirs.position = Vec3{-2.0F, 0.0F, -6.0F};
    theirs.owner = 9;
    for (SimulationWorld* world : {&both, &seen}) {
        CY_REQUIRE(world->play(*cooked, mine).has_value());
    }
    CY_REQUIRE(both.play(*cooked, theirs).has_value());
    StepReport report;
    for (u32 frame = 0; frame < 40U; ++frame) {
        CY_REQUIRE(both.step(1.0F / 60.0F, report).has_value());
        CY_REQUIRE(seen.step(1.0F / 60.0F, report).has_value());
    }
    const auto published = [](const SimulationWorld& world, Span<const u64> without) {
        Array<rendering::particles::ParticleInstance> records(allocator());
        PublishReport told;
        CY_REQUIRE(publish_sprites(world, Vec3{}, 4096, records, told, without).has_value());
        CY_CHECK_EQ(told.particles, records.size());
        CY_CHECK_EQ(told.dropped, 0U);
        return told.particles;
    };
    const u64 hidden[] = {3, 9};
    const u32 one = published(seen, {});
    CY_CHECK_GT(one, 0U);
    CY_CHECK_EQ(published(both, {}), 2U * one);
    CY_CHECK_EQ(published(both, {hidden, 2}), one);
    // An effect that is no node's is nobody's to hide.
    CY_CHECK_EQ(published(both, {hidden, 1}), 2U * one);
}

CY_TEST_CASE("mesh particles are published as instance rows with no entity anywhere") {
    // `vfx-system`: mesh particles "SHALL NOT require ECS entities, per-particle CPU submission, or
    // CPU readback". The plume declares no `mesh` attribute, so it publishes no mesh rows — which
    // is the honest answer and is what makes the emitter's own layout the thing that decides.
    Cooked cooked;
    CY_REQUIRE(cooked.ok);
    SimulationWorld world(allocator());
    CY_REQUIRE(world.initialize(small_world()).has_value());
    EffectSpawn spawn;
    CY_REQUIRE(world.play(*cooked, spawn).has_value());
    StepReport report;
    CY_REQUIRE(world.step(1.0F / 60.0F, report).has_value());

    Array<MeshParticleInstance> rows(allocator());
    PublishReport published;
    CY_REQUIRE(
        publish_mesh_instances(world, Vec3{0.0F, 0.0F, 0.0F}, 1024, rows, published).has_value());
    CY_CHECK_EQ(published.emitters, 0U);
    CY_CHECK_EQ(rows.size(), 0U);
}

CY_TEST_CASE("teardown with a full world, and again while every instance is still spawning") {
    // Rule 4 of this milestone's brief, and the shape M4's `render.frames` suite argues for: a
    // teardown that only ever runs on an empty world is a teardown nobody has tested.
    Cooked cooked(2, 128);
    CY_REQUIRE(cooked.ok);
    for (u32 attempt = 0; attempt < 3U; ++attempt) {
        auto* world = new SimulationWorld(allocator());
        WorldDescription description = small_world();
        description.pool_bytes = 8ULL * 1024ULL * 1024ULL;
        CY_REQUIRE(world->initialize(description).has_value());
        for (u32 which = 0; which < 40U; ++which) {
            EffectSpawn spawn;
            spawn.release_on_completion = which % 2U == 0U;
            CY_REQUIRE(world->play(*cooked, spawn).has_value());
        }
        StepReport report;
        for (u32 frame = 0; frame < 10U + attempt; ++frame) {
            CY_REQUIRE(world->step(1.0F / 60.0F, report).has_value());
        }
        CY_CHECK_GT(report.live_particles, 0U);
        // Deleted mid-flight, with every instance still spawning and the pool fully committed.
        delete world;
    }
}

CY_TEST_CASE("a fire-and-forget effect releases itself and its pool block comes back") {
    Cooked cooked(1, 64);
    CY_REQUIRE(cooked.ok);
    SimulationWorld world(allocator());
    CY_REQUIRE(world.initialize(small_world()).has_value());

    EffectSpawn spawn;
    spawn.release_on_completion = true;
    auto handle = world.play(*cooked, spawn);
    CY_REQUIRE(handle.has_value());
    CY_REQUIRE(world.stop(*handle, true).has_value());

    StepReport report;
    for (u32 frame = 0; frame < 300U; ++frame) {
        CY_REQUIRE(world.step(1.0F / 60.0F, report).has_value());
        if (world.find(*handle) == nullptr) {
            break;
        }
    }
    CY_CHECK(world.find(*handle) == nullptr);
    CY_CHECK_EQ(world.pool().report().used_bytes, 0U);
}

CY_TEST_CASE("a fire-and-forget burst with a spawn duration releases itself without a stop") {
    // A muzzle burst a game plays and forgets: nothing holds its handle, so nothing can stop it.
    // Without a spawn duration it spawns for ever and is never released; with one it spawns for
    // its seconds, lets its particles die, and gives its block back.
    Cooked cooked(1, 64);
    CY_REQUIRE(cooked.ok);
    SimulationWorld world(allocator());
    CY_REQUIRE(world.initialize(small_world()).has_value());

    EffectSpawn burst;
    burst.release_on_completion = true;
    burst.spawn_seconds = 0.05F;
    auto handle = world.play(*cooked, burst);
    CY_REQUIRE(handle.has_value());
    EffectSpawn forever;
    forever.release_on_completion = true;
    auto endless = world.play(*cooked, forever);
    CY_REQUIRE(endless.has_value());

    StepReport report;
    u32 spawned = 0;
    for (u32 frame = 0; frame < 300U; ++frame) {
        CY_REQUIRE(world.step(1.0F / 60.0F, report).has_value());
        spawned += report.spawned;
    }
    CY_CHECK_GT(spawned, 0U);
    CY_CHECK(world.find(*handle) == nullptr);
    // The control: the same effect played with no duration is still spawning.
    const EffectInstance* still = world.find(*endless);
    CY_REQUIRE(still != nullptr);
    CY_CHECK(still->spawning);
    CY_CHECK_GT(still->live_particles, 0U);
}

CY_TEST_CASE("a retired slot is reused only by its own system, never one that would overrun it") {
    // REGRESSION (found by samples/13-rts-api's battle, openspec/changes/add-rts-combat-and-
    // minimap). A retired instance's slot was handed to ANY system with the same number of
    // emitters. The slot's alive flags were sized for the first system's emitter capacities when
    // the slot was made, and are never grown, so a larger system played into it read and wrote
    // flags past its own range — the next slot's — and a system with more parameters wrote its
    // words over the next instance's. Here: a small burst retires, a large effect is played, and
    // its flags must not be the flags of the large effect still playing beside it; and the small
    // slot still serves a system it fits.
    Cooked small(1, 8);
    Cooked large(1, 256);
    CY_REQUIRE(small.ok);
    CY_REQUIRE(large.ok);
    SimulationWorld world(allocator());
    CY_REQUIRE(world.initialize(small_world()).has_value());

    EffectSpawn burst;
    burst.release_on_completion = true;
    burst.spawn_seconds = 0.02F;
    auto retiring = world.play(*small, burst);
    CY_REQUIRE(retiring.has_value());
    EffectSpawn held;
    auto beside = world.play(*large, held);
    CY_REQUIRE(beside.has_value());
    StepReport report;
    for (u32 frame = 0; frame < 300U && world.find(*retiring) != nullptr; ++frame) {
        CY_REQUIRE(world.step(1.0F / 60.0F, report).has_value());
    }
    CY_REQUIRE(world.find(*retiring) == nullptr);

    auto fresh = world.play(*large, held);
    CY_REQUIRE(fresh.has_value());
    const EffectInstance* played = world.find(*fresh);
    const EffectInstance* other = world.find(*beside);
    CY_REQUIRE(played != nullptr);
    CY_REQUIRE(other != nullptr);
    const Span<const u8> mine = std::as_const(world).alive_flags(played->first_block);
    const Span<const u8> theirs = std::as_const(world).alive_flags(other->first_block);
    // Each instance has its full capacity of flags, and no flag is both instances'.
    CY_CHECK_EQ(mine.size(), theirs.size());
    const u8* mine_end = mine.data() + mine.size();
    const u8* theirs_end = theirs.data() + theirs.size();
    CY_CHECK((mine_end <= theirs.data() || theirs_end <= mine.data()));
    // And the retired slot still serves a system it fits: played again, the small burst takes it
    // rather than growing the world.
    auto again = world.play(*small, burst);
    CY_REQUIRE(again.has_value());
    CY_CHECK_EQ(world.instances().size(), 3U);
}

CY_TEST_CASE("a spawn duration shorter than a sub-step still spawns once") {
    // A 10 Hz instance at 60 frames a second simulates on one frame in six: a duration of one
    // frame must not end the spawn before the first sub-step has run.
    Cooked cooked(1, 64);
    CY_REQUIRE(cooked.ok);
    SimulationWorld world(allocator());
    CY_REQUIRE(world.initialize(small_world()).has_value());
    EffectSpawn burst;
    burst.release_on_completion = true;
    burst.spawn_seconds = 1.0F / 60.0F;
    burst.simulation_hz = 10.0F;
    auto handle = world.play(*cooked, burst);
    CY_REQUIRE(handle.has_value());
    StepReport report;
    u32 spawned = 0;
    for (u32 frame = 0; frame < 8U; ++frame) {
        CY_REQUIRE(world.step(1.0F / 60.0F, report).has_value());
        spawned += report.spawned;
    }
    CY_CHECK_GT(spawned, 0U);
    const EffectInstance* instance = world.find(*handle);
    CY_REQUIRE(instance != nullptr);
    CY_CHECK_FALSE(instance->spawning);
}

CY_TEST_CASE("a scalar attribute or parameter scales every component of a vector on the CPU path") {
    // REGRESSION. The CPU executor read a one-component attribute or parameter into lane zero of
    // its four-float register and left lanes one to three at zero, while every elementwise op reads
    // all four — so `velocity * scale` scaled x and zeroed y and z. Slang broadcasts a scalar, so
    // the GPU path was right and the two disagreed; a scalar constant broadcast already, which is
    // why the plume (whose scalars are all constants and inputs) never showed it. Collision's
    // `velocity * (1 - collided)` gate is what found it.
    graph::DiagnosticSink sink(allocator());
    CompileReport report(allocator());
    NodeRegistry registry(allocator());
    DataInterfaceRegistry interfaces(allocator());
    CY_REQUIRE(prepare(registry, interfaces).has_value());
    VfxSystemAsset asset(allocator(), Name::intern("scaled"));
    ParameterDecl boost;
    boost.name = Name::intern("boost");
    boost.type = Name::intern("float");
    boost.value[0] = 3.0F;
    CY_REQUIRE(asset.declare_parameter(boost).has_value());
    Emitter emitter(allocator(), Name::intern("scaled"));
    emitter.set_capacity(4);
    static constexpr const char* kAttributes[][2] = {{"velocity", "float3"}, {"scale", "float"}};
    for (const auto& row : kAttributes) {
        AttributeDecl decl;
        decl.name = Name::intern(row[0]);
        decl.type = Name::intern(row[1]);
        decl.minimum = -100.0F;
        decl.maximum = 100.0F;
        CY_REQUIRE(emitter.declare_attribute(decl).has_value());
    }
    StageBuilder spawn(allocator(), "spawn");
    spawn.spawn_count(spawn.constant(1.0F));
    CY_REQUIRE(emitter.set_stage(Stage::Spawn, spawn.take()).has_value());
    StageBuilder initialise(allocator(), "initialise");
    initialise.write("velocity", initialise.constant(1.0F, 1.0F, 1.0F, 0.0F, "float3"));
    initialise.write("scale", initialise.constant(2.0F));
    CY_REQUIRE(emitter.set_stage(Stage::Initialise, initialise.take()).has_value());
    StageBuilder update(allocator(), "update");
    const NodeKey scaled =
        update.binary("vfx.mul", update.attribute("velocity"), update.attribute("scale"));
    update.write("velocity", update.binary("vfx.mul", scaled, update.parameter("boost")));
    update.write("scale", update.attribute("scale"));
    CY_REQUIRE(update.ok());
    CY_REQUIRE(emitter.set_stage(Stage::Update, update.take()).has_value());
    CY_REQUIRE(asset.add_emitter(std::move(emitter)).has_value());
    asset.resolve(registry);
    CompileOptions unfused;
    unfused.fuse_stages = false;
    auto system = compile_system(asset, registry, interfaces, unfused, sink, report);
    CY_REQUIRE(system.has_value());

    SimulationWorld world(allocator());
    CY_REQUIRE(world.initialize(small_world()).has_value());
    EffectSpawn play;
    play.simulation_hz = 60.0F;
    CY_REQUIRE(world.play(*system, play).has_value());
    StepReport step;
    CY_REQUIRE(world.step(1.0F / 60.0F, step).has_value());  // spawned
    CY_REQUIRE(world.step(1.0F / 60.0F, step).has_value());  // updated once
    const EffectInstance& instance = world.instances()[0];
    const Name velocity = Name::intern("velocity");
    for (u32 component = 0; component < 3; ++component) {
        CY_CHECK_EQ(world.read_attribute(instance, 0, 0, velocity, component), 6.0F);
    }
}
