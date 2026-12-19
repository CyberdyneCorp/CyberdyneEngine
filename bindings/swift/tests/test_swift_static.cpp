// SPDX-License-Identifier: MIT
// integration.swift_static — THE SHIPPING BUILD. A Swift game's behaviours as a static archive
// (fixtures/exports/ through `cy_swift_module.py --static-archive`), linked into this executable,
// brought up at startup from the `cy_module_entry` the archive defines: no library is opened, no
// path is searched, and the module is never reloaded. `swift-scripting`'s "Build and packaging".
//
// The same fixture as a shared library is what the editor's Play loads
// (integration.editor_window_behaviour_exports), so this is one game in its two shapes.

#include <cy/abi/cy_abi.h>
#include <cy/abi/host.h>
#include <cy/abi/module.h>
#include <cy/abi/var.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/ecs/world.h>
#include <cy/test/test.h>

#include <cstring>
#include <string_view>

// Defined by the archive's `@GameModule` — the symbol a shipping executable references directly.
extern "C" bool cy_module_entry(const CyInterface* iface, CyEngine engine, CyModuleInit* out_init);
extern "C" void cy_module_shutdown(void);

namespace {

cy::Allocator& allocator() noexcept {
    return cy::system_allocator(cy::MemoryDomain::Scripting);
}

struct Linked {
    cy::abi::ModuleManifest manifest;
    cy::ecs::World world{allocator()};
    cy::abi::World binding{allocator(), world};
    cy::abi::Host host{allocator()};
    cy::abi::BehaviourRuntime runtime{allocator(), host};

    Linked() {
        manifest.name = "exports";
        manifest.entry_symbol = "cy_module_entry";
        manifest.min_abi_major = CY_ABI_MAJOR;
        manifest.min_abi_minor = 0;
        manifest.hot_reload = true;
        CY_REQUIRE(world.initialize().has_value());
        host.bind_world(&binding);
    }
};

CyVar value_of(cy::abi::BehaviourRuntime& runtime, cy::u32 slot, const char* name) {
    cy::Expected<CyVar, cy::Error> read = runtime.get_export(slot, name);
    CY_REQUIRE(read.has_value());
    return *read;
}

}  // namespace

CY_TEST_CASE(
    "a Swift game linked as a static archive registers at startup with no library "
    "opened, and runs") {
    Linked linked;
    CY_REQUIRE(linked.runtime.load_static(linked.manifest, &cy_module_entry, &cy_module_shutdown)
                   .has_value());
    CY_REQUIRE(linked.host.find_behaviour("Jumper") != nullptr);

    // The exports the @Behaviour declared, described across the ABI from the linked image.
    cy::Expected<cy::Span<const CyExportDesc>, cy::Error> listed = linked.runtime.exports("Jumper");
    CY_REQUIRE(listed.has_value());
    CY_REQUIRE_EQ(listed->size(), 4U);
    CY_CHECK_EQ(std::string_view((*listed)[0].name), "jumpVelocity");
    CY_CHECK_EQ((*listed)[0].type, static_cast<cy::u32>(CY_VAR_F32));
    CY_CHECK_EQ((*listed)[0].range_max, 20.0);
    CY_CHECK_EQ(std::string_view((*listed)[1].name), "lives");
    CY_CHECK_EQ((*listed)[1].type, static_cast<cy::u32>(CY_VAR_I64));

    cy::Expected<cy::u32, cy::Error> slot = linked.runtime.create("Jumper", 1);
    CY_REQUIRE(slot.has_value());
    CyVar velocity{};
    velocity.type = CY_VAR_F64;
    velocity.payload.as_f64 = 12.5;
    CY_REQUIRE(linked.runtime.set_export(*slot, "jumpVelocity", velocity).has_value());
    for (int tick = 0; tick < 3; ++tick) {
        linked.runtime.fixed_update(1.0F / 60.0F);
    }
    CY_CHECK_EQ(value_of(linked.runtime, *slot, "jumpVelocity").payload.as_f32, 12.5F);
    CY_CHECK_EQ(value_of(linked.runtime, *slot, "bounces").payload.as_i64, 3);

    // A string comes back owned by the caller.
    CyVar title = value_of(linked.runtime, *slot, "title");
    CY_CHECK_EQ(title.type, static_cast<cy::u32>(CY_VAR_STRING));
    CY_CHECK_EQ(std::string_view(static_cast<const char*>(cy::abi::var_data(title)),
                                 static_cast<std::size_t>(title.length)),
                "rookie");
    cy::abi::release_var(&title);

    // There is no second image to go to.
    cy::Expected<cy::abi::ReloadReport, cy::Error> reload =
        linked.runtime.reload("libCyGame_g1.so");
    CY_REQUIRE_FALSE(reload.has_value());
    CY_CHECK_EQ(reload.error().code, cy::ErrorCode::PermissionDenied);
    CY_CHECK_EQ(value_of(linked.runtime, *slot, "bounces").payload.as_i64, 3);
}
