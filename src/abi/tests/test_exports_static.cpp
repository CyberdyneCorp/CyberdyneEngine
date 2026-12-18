// SPDX-License-Identifier: MIT
// unit.abi_static — ABI 1.22. A behaviour's exported properties described, listed, read and written
// by name; and the shipping configuration: a module LINKED INTO THE EXECUTABLE, brought up from its
// entry function with no library opened and never reloaded.
//
// The module is src/abi/tests/module/behaviour.c built as a static archive
// (cy_abi_test_module_static); this executable names its `cy_module_entry` directly, which is what
// a shipping game that links its module's archive does.

#include <cy/abi/cy_abi.h>
#include <cy/abi/errors.h>
#include <cy/abi/host.h>
#include <cy/abi/module.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/test/test.h>

#include <cstddef>
#include <cstring>

extern "C" bool cy_module_entry(const CyInterface* iface, CyEngine engine, CyModuleInit* out_init);

namespace {

cy::Allocator& allocator() noexcept {
    return cy::system_allocator(cy::MemoryDomain::Scripting);
}

struct Linked {
    cy::abi::ModuleManifest manifest;
    cy::abi::Host host{allocator()};
    cy::abi::BehaviourRuntime runtime{allocator(), host};

    Linked() {
        manifest.name = "counter";
        manifest.entry_symbol = "cy_module_entry";
        manifest.min_abi_major = CY_ABI_MAJOR;
        manifest.min_abi_minor = 0;
        manifest.hot_reload = true;
    }

    void load() { CY_REQUIRE(runtime.load_static(manifest, &cy_module_entry).has_value()); }
};

CyVar integer(cy::i64 value) noexcept {
    CyVar var{};
    var.type = CY_VAR_I64;
    var.payload.as_i64 = value;
    return var;
}

cy::i64 read_health(cy::abi::BehaviourRuntime& runtime, cy::u32 slot) {
    cy::Expected<CyVar, cy::Error> value = runtime.get_export(slot, "health");
    CY_REQUIRE(value.has_value());
    CY_REQUIRE_EQ(value->type, static_cast<cy::u32>(CY_VAR_I64));
    return value->payload.as_i64;
}

// A vtable whose create and destroy do nothing, for registrations the engine must refuse.
CyInstance noop_create(CyEngine, CyEntity, void*) {
    static int instance = 0;
    return &instance;
}
void noop_destroy(CyInstance, void*) {}
int32_t noop_get(CyInstance, uint32_t, CyVar*, void*) {
    return CY_RESULT_OK;
}
int32_t noop_set(CyInstance, uint32_t, const CyVar*, void*) {
    return CY_RESULT_OK;
}

}  // namespace

CY_TEST_CASE(
    "a module linked into the executable registers at startup with no library, and is "
    "never reloaded") {
    Linked linked;
    linked.load();
    // Registration ran at the Scene init level, from the entry function this executable linked.
    CY_REQUIRE(linked.host.find_behaviour("Counter") != nullptr);
    CY_CHECK_EQ(linked.runtime.images(), 1U);

    cy::Expected<cy::u32, cy::Error> slot = linked.runtime.create("Counter", 1);
    CY_REQUIRE(slot.has_value());
    for (int tick = 0; tick < 5; ++tick) {
        linked.runtime.fixed_update(1.0F / 60.0F);
    }
    CY_CHECK_EQ(read_health(linked.runtime, *slot), 90);

    // Hot reload is absent, whatever the manifest declares: there is no second image.
    cy::Expected<cy::abi::ReloadReport, cy::Error> reload = linked.runtime.reload("anything.so");
    CY_REQUIRE_FALSE(reload.has_value());
    CY_CHECK_EQ(reload.error().code, cy::ErrorCode::PermissionDenied);
    CY_CHECK_EQ(linked.runtime.images(), 1U);
    CY_CHECK_EQ(read_health(linked.runtime, *slot), 90);

    // And a second load of anything is refused rather than stacked on the linked module.
    CY_CHECK_FALSE(linked.runtime.load_static(linked.manifest, &cy_module_entry).has_value());
}

CY_TEST_CASE(
    "a behaviour's exports are listed with their type and range, through the runtime and "
    "the interface table") {
    Linked linked;
    linked.load();

    cy::Expected<cy::Span<const CyExportDesc>, cy::Error> listed =
        linked.runtime.exports("Counter");
    CY_REQUIRE(listed.has_value());
    CY_REQUIRE_EQ(listed->size(), 1U);
    const CyExportDesc& health = (*listed)[0];
    CY_CHECK_EQ(std::strcmp(health.name, "health"), 0);
    CY_CHECK_EQ(health.type, static_cast<cy::u32>(CY_VAR_I64));
    CY_CHECK_NE(health.flags & CY_EXPORT_RANGE, 0U);
    CY_CHECK_EQ(health.range_min, 0.0);
    CY_CHECK_EQ(health.range_max, 200.0);

    // The same facts through the table an embedding editor holds.
    const CyInterface* iface = cy_get_interface(CY_ABI_MAJOR, CY_ABI_MINOR);
    CY_REQUIRE(iface != nullptr);
    CyBehaviourType type = iface->find_behaviour(&linked.host, "Counter");
    CY_REQUIRE(type != nullptr);
    CY_CHECK_EQ(iface->behaviour_export_count(type), 1U);
    CyExportDesc described{};
    described.struct_size = sizeof(CyExportDesc);
    CY_REQUIRE_EQ(iface->behaviour_export(type, 0, &described), CY_RESULT_OK);
    CY_CHECK_EQ(std::strcmp(described.name, "health"), 0);
    CY_CHECK_EQ(described.range_max, 200.0);
    CY_CHECK_EQ(iface->behaviour_export(type, 1, &described), CY_RESULT_OUT_OF_RANGE);
    CY_CHECK_EQ(iface->behaviour_export_count(nullptr), 0U);

    // A caller compiled against a shorter description gets only that prefix.
    CyExportDesc prefix{};
    prefix.struct_size = 8;
    prefix.range_max = -1.0;
    CY_REQUIRE_EQ(iface->behaviour_export(type, 0, &prefix), CY_RESULT_OK);
    CY_CHECK_EQ(prefix.type, static_cast<cy::u32>(CY_VAR_I64));
    CY_CHECK_EQ(prefix.range_max, -1.0);

    CY_CHECK_FALSE(linked.runtime.exports("NoSuchBehaviour").has_value());
}

CY_TEST_CASE(
    "an override is written per instance, converted where nothing is lost, and refused "
    "outside its range or of another kind") {
    Linked linked;
    linked.load();
    cy::Expected<cy::u32, cy::Error> first = linked.runtime.create("Counter", 1);
    cy::Expected<cy::u32, cy::Error> second = linked.runtime.create("Counter", 2);
    CY_REQUIRE(first.has_value());
    CY_REQUIRE(second.has_value());

    CY_REQUIRE(linked.runtime.set_export(*first, "health", integer(150)).has_value());
    CY_CHECK_EQ(read_health(linked.runtime, *first), 150);
    CY_CHECK_EQ(read_health(linked.runtime, *second), 95);  // per instance

    // Any integer width is the declared integer: the payload is the widened value.
    CyVar narrow = integer(7);
    narrow.type = CY_VAR_U8;
    CY_REQUIRE(linked.runtime.set_export(*second, "health", narrow).has_value());
    CY_CHECK_EQ(read_health(linked.runtime, *second), 7);

    // The range is the engine's to enforce, before the module is called.
    cy::Status above = linked.runtime.set_export(*first, "health", integer(201));
    CY_REQUIRE_FALSE(above.has_value());
    CY_CHECK_EQ(above.error().code, cy::ErrorCode::OutOfRange);
    CY_CHECK_FALSE(linked.runtime.set_export(*first, "health", integer(-1)).has_value());
    CY_CHECK_EQ(read_health(linked.runtime, *first), 150);

    CyVar text{};
    text.type = CY_VAR_F32;
    text.payload.as_f32 = 3.0F;
    cy::Status kind = linked.runtime.set_export(*first, "health", text);
    CY_REQUIRE_FALSE(kind.has_value());
    CY_CHECK_EQ(kind.error().code, cy::ErrorCode::InvalidArgument);

    CY_CHECK_EQ(linked.runtime.set_export(*first, "armour", integer(1)).error().code,
                cy::ErrorCode::NotFound);
    CY_CHECK_EQ(linked.runtime.get_export(99, "health").error().code, cy::ErrorCode::NotFound);
}

CY_TEST_CASE("export descriptions are copied at registration, and a malformed one is refused") {
    cy::abi::Host host{allocator()};
    const CyInterface* iface = cy_get_interface(CY_ABI_MAJOR, CY_ABI_MINOR);
    CY_REQUIRE(iface != nullptr);

    CyExportDesc stack[1] = {};
    stack[0].struct_size = sizeof(CyExportDesc);
    stack[0].type = CY_VAR_F32;
    stack[0].flags = CY_EXPORT_RANGE;
    stack[0].range_min = 0.0;
    stack[0].range_max = 20.0;
    stack[0].name = "jumpVelocity";

    CyBehaviourVTable vtable{};
    vtable.struct_size = sizeof(vtable);
    vtable.create = &noop_create;
    vtable.destroy = &noop_destroy;
    vtable.export_count = 1;
    vtable.exports = stack;
    vtable.get_export = &noop_get;
    vtable.set_export = &noop_set;
    CyBehaviourType kept = iface->register_behaviour(&host, "Jumper", &vtable);
    CY_REQUIRE(kept != nullptr);
    // The caller's array is gone after the call; the engine kept its own copy.
    stack[0].range_max = -5.0;
    stack[0].name = "overwritten";
    CyExportDesc read{};
    read.struct_size = sizeof(read);
    CY_REQUIRE_EQ(iface->behaviour_export(kept, 0, &read), CY_RESULT_OK);
    CY_CHECK_EQ(read.range_max, 20.0);
    CY_CHECK_EQ(std::strcmp(read.name, "jumpVelocity"), 0);

    // Reversed range, unnamed, or declared exports without the two entries: refused.
    stack[0].name = "jumpVelocity";
    stack[0].range_min = 30.0;
    stack[0].range_max = 20.0;
    CY_CHECK(iface->register_behaviour(&host, "Reversed", &vtable) == nullptr);
    stack[0].range_min = 0.0;
    stack[0].name = "";
    CY_CHECK(iface->register_behaviour(&host, "Unnamed", &vtable) == nullptr);
    stack[0].name = "jumpVelocity";
    vtable.set_export = nullptr;
    CY_CHECK(iface->register_behaviour(&host, "Unwritable", &vtable) == nullptr);

    // A module compiled before 1.22 has a shorter vtable: no exports, nothing to refuse.
    CyBehaviourVTable older = vtable;
    older.struct_size = static_cast<uint32_t>(offsetof(CyBehaviourVTable, export_count));
    CyBehaviourType legacy = iface->register_behaviour(&host, "Legacy", &older);
    CY_REQUIRE(legacy != nullptr);
    CY_CHECK_EQ(iface->behaviour_export_count(legacy), 0U);
}
