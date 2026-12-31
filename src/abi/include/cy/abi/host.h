// cy/abi/host.h — what is behind `CyEngine` and `CyWorld`. Tasks 2.4, 2.5, 2.6.
//
// The ABI hands out opaque pointers. This header is where they stop being opaque, and the two
// structs below are *defined in the global namespace* rather than in `cy::abi` on purpose: the C
// header declares `struct CyEngine_T*`, so making the opaque tag be the C++ class means the handle
// conversion is a pointer of the right type all the way down, instead of a `reinterpret_cast` that
// no compiler can check and no reader can verify. `cy::abi::Host` and `cy::abi::World` are aliases
// for engine code, so nothing inside the engine has to spell a trailing underscore-T.
//
// --- WHAT THE HOST OWNS -------------------------------------------------------------------------
//
//   * the allocator every ABI allocation comes from, and the live count of heap-backed `CyVar`s
//     that `native-abi`'s "development builds SHALL detect leaks of returned values" asks for;
//   * the behaviour type registry, and the **generation** each registration belongs to;
//   * optionally, a bound world.
//
// It owns no ECS storage, no scene and no renderer: it is the object the ABI's `CyEngine` handle
// addresses, and everything it reaches, it reaches through a pointer the embedder gave it.
//
// --- WHY BEHAVIOUR RECORDS ARE INDIVIDUALLY ALLOCATED --------------------------------------------
//
// `CyBehaviourType` is a pointer a module keeps. If the records lived in a growable array, then
// registering the eleventh behaviour would reallocate and every handle the module already holds
// would dangle — silently, because the memory is still mapped and still looks like a record. So
// each record is its own allocation and the array holds pointers: registration is rarer than a
// frame and the indirection costs nothing that matters.
//
// --- WHY A WORLD CARRIES AN EPOCH ---------------------------------------------------------------
//
// `native-abi` forbids a raw pointer into chunk storage from outliving a structural change, and
// requires that use past that point be detected. The world binding therefore counts structural
// changes, `CyBorrow` carries the count it was taken at, and `borrow_valid` compares. It is a
// comparison rather than an assertion, so it holds in Profile and Shipping too — `CY_ASSERT` is
// compiled out of both, and a rule that only holds in two configurations is not a rule.

#pragma once

#include <cy/abi/cy_abi.h>
#include <cy/abi/game/services.h>
#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/determinism/profile.h>
#include <cy/core/memory/allocator.h>
#include <cy/core/memory/array.h>
#include <cy/ecs/component.h>
#include <cy/ecs/entity.h>

#include <atomic>

namespace cy::ecs {
class World;
}  // namespace cy::ecs

namespace cy::abi {

/// Transport-neutral implementation behind the stable editor-service ABI and live protocol.
class EditorServiceBackend {
public:
    virtual ~EditorServiceBackend() = default;
    [[nodiscard]] virtual CyResult open(CyServiceSession* out_session) noexcept = 0;
    virtual void close(CyServiceSession session) noexcept = 0;
    [[nodiscard]] virtual CyResult submit(CyServiceSession session,
                                          const CyServiceRequest& request) noexcept = 0;
    [[nodiscard]] virtual CyResult cancel(CyServiceSession session,
                                          cy::u64 request_id) noexcept = 0;
    [[nodiscard]] virtual CyResult poll(CyServiceSession session, CyServiceEvent& out_event,
                                        bool& out_has_event) noexcept = 0;
};

/// Optional live scene-effect binding supplied by the runtime that owns VFX simulation.
class VfxEffectBackend {
public:
    virtual ~VfxEffectBackend() = default;
    [[nodiscard]] virtual CyResult set(CyEntity entity, const char* emitter, const char* parameter,
                                       const CyVar& value) noexcept = 0;
    [[nodiscard]] virtual CyResult get(CyEntity entity, const char* emitter, const char* parameter,
                                       CyVar& out_value) noexcept = 0;
};

/// One reflected field of a module-registered component, as the engine kept it.
///
/// `name` is borrowed. The C header states the rule at the descriptor — a name must outlive the
/// registration — and under the reload model that is free: a retired module image is never
/// unloaded, so its string literals stay mapped for the process lifetime.
struct FieldRecord {
    const char* name = "";
    CyVarType type = CY_VAR_NIL;
    u32 offset = 0;
    u32 size = 0;
};

/// A component type a module registered, and where its fields are in the world's flat field array.
///
/// The fields are held in one array shared by every component rather than one array per component,
/// because `cy::Array<cy::Array<T>>` would need the inner array to be trivially relocatable and it
/// is not. A (first, count) pair into a flat array is the same information with no such condition.
struct ComponentRecord {
    ecs::ComponentTypeId id = 0;
    const char* name = "";
    u32 size = 0;
    u32 field_first = 0;
    u32 field_count = 0;
};

/// One system a module registered through ABI 1.5's `register_system`, and the generation of the
/// image that registered it.
///
/// Individually allocated for the reason behaviour records are: `ScriptSystems` resolves a name to
/// one of these on every run, and the array of records grows. `name` is borrowed for the life of
/// the process — a retired image is never unloaded — and the access list is copied, because the
/// caller's array is borrowed for the call only.
struct SystemRecord {
    explicit SystemRecord(Allocator& allocator) noexcept : access(allocator) {}

    const char* name = "";
    CyStage stage = CY_STAGE_SIMULATION;
    Array<CySystemAccess> access;
    void (*run)(CyEngine engine, CyWorld world, void* user_data) = nullptr;
    void* user_data = nullptr;
    u32 generation = 0;

    /// True when `other` declares the same stage and the same access, in any order. What a reload
    /// is checked by: a scheduled system cannot be re-ordered in a running schedule.
    [[nodiscard]] bool same_declaration(CyStage other_stage,
                                        Span<const CySystemAccess> other) const noexcept;
};

}  // namespace cy::abi

/// The object `CyBehaviourType` addresses: a behaviour type registration, and the generation of the
/// module image that made it.
///
/// The vtable is a **copy of the prefix both sides agree on**: the engine memcpy's
/// `min(vtable->struct_size, sizeof(CyBehaviourVTable))` bytes over a zeroed struct, so a module
/// compiled against a longer vtable than this engine knows loses only the entries this engine could
/// not have called, and a module compiled against a shorter one leaves the rest null.
///
/// ABI 1.22: the export descriptions are COPIED into `exports`, because the module may build them
/// on its stack, and `vtable.exports` is pointed at that copy. A description of a size other than
/// this build's is copied by prefix, like the vtable. Names stay borrowed (the rule the header
/// states), which the reload model makes free: a retired image is never unloaded.
struct CyBehaviourType_T {
    explicit CyBehaviourType_T(cy::Allocator& allocator) noexcept : exports(allocator) {}

    const char* name = "";
    CyBehaviourVTable vtable{};
    cy::u32 generation = 0;
    cy::Array<CyExportDesc> exports;
};

/// The object `CyWorld` addresses: an ECS world, the module-registered types in it, and the
/// structural epoch borrowed pointers are checked against.
struct CyWorld_T {
    CyWorld_T(cy::Allocator& abi_allocator, cy::ecs::World& ecs_world) noexcept;

    CyWorld_T(const CyWorld_T&) = delete;
    CyWorld_T& operator=(const CyWorld_T&) = delete;
    CyWorld_T(CyWorld_T&&) = delete;
    CyWorld_T& operator=(CyWorld_T&&) = delete;
    ~CyWorld_T() = default;

    /// Register a component type described by a module, or return the id an equal earlier
    /// registration got. Idempotent by name, because a reloaded module registers its types again
    /// and a second registration must not be an error — see cy/abi/module.h.
    [[nodiscard]] cy::Expected<CyComponentTypeId, cy::Error> register_component(
        const CyComponentTypeDesc& desc) noexcept;

    [[nodiscard]] const cy::abi::ComponentRecord* find(const char* name) const noexcept;
    [[nodiscard]] const cy::abi::ComponentRecord* record(CyComponentTypeId id) const noexcept;

    /// The record for `id`, IMPORTING IT FROM THE ENGINE'S OWN REGISTRY when this binding has not
    /// seen it before. M5 task 1.2.
    ///
    /// WHY AN IMPORT AND NOT A SECOND LOOKUP PATH. Every entry of the table that reads or writes a
    /// field goes through `record()` and `field()`. A component the ENGINE registered — a scene's
    /// `LocalTransform`, a game's reflected component — had no record here at all, so the editor
    /// could enumerate nothing and read nothing: the ABI could only see what a module had described
    /// to it. Importing turns the engine's `reflect::TypeInfo` into the same `ComponentRecord` and
    /// `FieldRecord`s a module registration produces, once, on first use, and every entry then
    /// works on it unchanged. The alternative — teaching thirteen thunks about a second kind of
    /// component — is thirteen chances to teach twelve of them.
    ///
    /// Returns null when there is no such component, and a record with `field_count == 0` when the
    /// component has no reflection metadata to import (`Parent`, `Children`, a tag). That is not an
    /// error: it is what "the engine knows this type is here and cannot describe its insides" looks
    /// like, and `world_component_info` reports it as a describable field count of zero.
    ///
    /// NOT `const`, because importing appends. A caller that must not mutate uses `record()`.
    [[nodiscard]] const cy::abi::ComponentRecord* record_or_import(CyComponentTypeId id) noexcept;
    [[nodiscard]] const cy::abi::FieldRecord* field(const cy::abi::ComponentRecord& component,
                                                    cy::u32 index) const noexcept;

    /// Note that a structural change happened. Every entry that adds, removes, creates or destroys
    /// calls it, which is what makes a stale `CyBorrow` detectable rather than merely unlucky.
    void bump_epoch() noexcept { ++epoch; }
    /// The same for an entity that the module makes, destroys or hangs elsewhere by itself, and not
    /// through `spawn`: `play_state_save` cannot keep such a world.
    void reshape() noexcept {
        bump_epoch();
        reshaped = true;
    }

    /// Whether a float write to a CY_VAR_FIXED field is refused with PERMISSION_DENIED (ABI 1.8,
    /// openspec/changes/add-deterministic-math task 8.2): true when this world's session runs under
    /// `CrossPlatform` or `Lockstep`. The embedder sets it from the profile its session declares —
    /// `set_determinism_profile` — before any module writes to the world.
    [[nodiscard]] bool fixed_fields_locked() const noexcept {
        return profile >= cy::determinism::DeterminismProfile::CrossPlatform;
    }
    void set_determinism_profile(cy::determinism::DeterminismProfile declared) noexcept {
        profile = declared;
    }

    cy::ecs::World& world;
    bool reshaped = false;  ///< Ever: see `reshape`.
    cy::u64 epoch = 1;      ///< Never zero, so a default-constructed CyBorrow is never valid.
    /// The determinism profile of the session this world belongs to. `SamePlatform` until the
    /// embedder says otherwise, which is the profile every world had before 1.8.
    cy::determinism::DeterminismProfile profile = cy::determinism::DeterminismProfile::SamePlatform;
    cy::Array<cy::abi::ComponentRecord> components;
    cy::Array<cy::abi::FieldRecord> fields;
};

/// The object `CyEngine` addresses.
struct CyEngine_T {
    explicit CyEngine_T(cy::Allocator& abi_allocator) noexcept;

    CyEngine_T(const CyEngine_T&) = delete;
    CyEngine_T& operator=(const CyEngine_T&) = delete;
    CyEngine_T(CyEngine_T&&) = delete;
    CyEngine_T& operator=(CyEngine_T&&) = delete;
    ~CyEngine_T();

    /// Bind the world modules see through `engine_world`. The binding is owned by the caller and
    /// must outlive the host; the host holds a pointer and never a copy, because there is exactly
    /// one world and two views of it would be two worlds.
    void bind_world(CyWorld_T* binding) noexcept { world = binding; }
    void bind_editor_service(cy::abi::EditorServiceBackend* service) noexcept {
        editor_service = service;
    }

    void bind_vfx_effects(cy::abi::VfxEffectBackend* effects) noexcept { vfx_effects = effects; }

    /// Register a behaviour type in the current generation. Re-registering a name that belongs to
    /// the current generation replaces the vtable; re-registering one from a *retired* generation
    /// appends a new record, so the old generation's instances keep resolving to the code that
    /// created them.
    [[nodiscard]] cy::Expected<CyBehaviourType_T*, cy::Error> register_behaviour(
        const char* name, const CyBehaviourVTable& vtable) noexcept;

    /// The record of that name in the current generation, or null. A retired generation's record is
    /// deliberately not findable by name: an instance reaches its own vtable through the handle it
    /// was created with, never through a lookup.
    [[nodiscard]] CyBehaviourType_T* find_behaviour(const char* name) noexcept;

    /// Retire the current generation and open the next. Called by the loader before the next
    /// image's entry point runs; see cy/abi/module.h for the whole sequence.
    void open_generation() noexcept {
        ++generation;
        refused_systems = 0;
    }

    /// Undo `open_generation`, discarding every registration the generation being abandoned made.
    ///
    /// This is what makes a refused reload leave nothing behind. The new image's entry point may
    /// have registered several types before it decided it could not continue, and those records
    /// would otherwise sit in the array forever — invisible, because lookup filters on the current
    /// generation, but never freed. Retiring a generation that has live instances is a programmer
    /// error and the loader never does it: it abandons only a generation it has not yet moved any
    /// instance into.
    void abandon_generation() noexcept;

    /// Register a system in the current generation (ABI 1.5). Re-registering a name in the same
    /// generation replaces it. In a later generation the stage and the access must equal the most
    /// recent earlier registration's, or it is refused with `Unsupported` and `refused_systems` is
    /// counted — which is what makes the reload that carried it refuse too. See `register_system`
    /// in cy_abi.h.
    [[nodiscard]] cy::Status register_system(const CySystemDesc& desc) noexcept;

    /// The system of that name in the current generation, or null. Read on every run of a scheduled
    /// script system, possibly from a job worker; the array is only written at a frame boundary.
    [[nodiscard]] const cy::abi::SystemRecord* find_system(const char* name) const noexcept;

    cy::Allocator& allocator;
    CyWorld_T* world = nullptr;
    cy::abi::EditorServiceBackend* editor_service = nullptr;
    /// ABI 1.3's game services and the clock their phase rules read. Bound by the embedder, one
    /// field at a time; a backend left null makes its entries answer UNAVAILABLE. See
    /// cy/abi/game/services.h.
    cy::abi::game::GameServices game;
    cy::abi::VfxEffectBackend* vfx_effects = nullptr;
    cy::Array<CyBehaviourType_T*> behaviours;
    /// ABI 1.5's registered systems, every generation's. See `cy::abi::ScriptSystems`.
    cy::Array<cy::abi::SystemRecord*> systems;
    /// Registrations the current generation made that changed an earlier generation's declaration,
    /// and were therefore refused. Non-zero refuses the reload that opened the generation.
    cy::u32 refused_systems = 0;
    cy::u32 generation = 0;
    /// Heap-backed `CyVar` payloads currently alive. Atomic because a value may be released on a
    /// job worker, and counted in every configuration so that a leak assertion is evidence rather
    /// than a development-only courtesy.
    std::atomic<cy::u64> live_vars{0};
};

namespace cy::abi {

using Host = ::CyEngine_T;
using World = ::CyWorld_T;
using BehaviourRecord = ::CyBehaviourType_T;

/// The flat entity id the ABI carries, and back. `cy::ecs::Entity` packs index low and generation
/// high, which is exactly what `bits()` and `from_bits()` do — stated here so that no other file in
/// the ABI open-codes the shift.
[[nodiscard]] inline CyEntity to_abi(ecs::Entity entity) noexcept {
    return static_cast<CyEntity>(entity.bits());
}
[[nodiscard]] inline ecs::Entity from_abi(CyEntity entity) noexcept {
    return ecs::Entity::from_bits(static_cast<u64>(entity));
}

/// The byte width of a `CyVarType` when it is stored inside a component. Zero for the types that
/// have no fixed width in storage — nil, string and bytes — which is what makes a field of one of
/// those a registration error rather than a silent misread.
[[nodiscard]] u32 var_type_storage_size(CyVarType type) noexcept;

/// True for the eight integer kinds. They share one payload slot (`as_i64`) and differ only in
/// storage width and signedness, so nearly everything that handles one handles all eight — which is
/// exactly why the predicate exists rather than eight case labels at each site.
[[nodiscard]] bool var_type_is_integer(CyVarType type) noexcept;

/// True for the four signed integer kinds. Decides sign extension on the way out of storage and the
/// range check on the way in.
[[nodiscard]] bool var_type_is_signed(CyVarType type) noexcept;

}  // namespace cy::abi
