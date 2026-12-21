// The objects behind CyEngine and CyWorld. Tasks 2.4 and 2.6.

#include <cy/abi/host.h>

#include <cy/abi/errors.h>
#include <cy/core/base/assert.h>
#include <cy/core/jobs/access.h>
#include <cy/core/memory/ownership.h>
#include <cy/ecs/world.h>

#include <cstring>

namespace cy::abi {

u32 var_type_storage_size(CyVarType type) noexcept {
    switch (type) {
        case CY_VAR_BOOL:
        case CY_VAR_I8:
        case CY_VAR_U8:
            return 1;
        case CY_VAR_I16:
        case CY_VAR_U16:
            return 2;
        case CY_VAR_F32:
        case CY_VAR_I32:
        case CY_VAR_U32:
            return 4;
        // Grouped rather than written one arm each: two arms with the same body are two chances for
        // one of them to be edited and the other forgotten.
        case CY_VAR_I64:
        case CY_VAR_U64:
        case CY_VAR_F64:
        case CY_VAR_VEC2:
        case CY_VAR_ENTITY:
        case CY_VAR_FIXED:
            return 8;
        case CY_VAR_VEC3:
            return 12;
        case CY_VAR_VEC4:
        case CY_VAR_QUAT:
            return 16;
        // Nil has no storage; a string and a byte block have no fixed width in a component, so a
        // field of one is a registration error rather than a value the engine would misread.
        case CY_VAR_NIL:
        case CY_VAR_STRING:
        case CY_VAR_BYTES:
            return 0;
    }
    return 0;
}

bool var_type_is_integer(CyVarType type) noexcept {
    switch (type) {
        case CY_VAR_I8:
        case CY_VAR_I16:
        case CY_VAR_I32:
        case CY_VAR_I64:
        case CY_VAR_U8:
        case CY_VAR_U16:
        case CY_VAR_U32:
        case CY_VAR_U64:
            return true;
        default:
            return false;
    }
}

bool var_type_is_signed(CyVarType type) noexcept {
    return type == CY_VAR_I8 || type == CY_VAR_I16 || type == CY_VAR_I32 || type == CY_VAR_I64;
}

}  // namespace cy::abi

using cy::abi::ComponentRecord;
using cy::abi::FieldRecord;

CyWorld_T::CyWorld_T(cy::Allocator& abi_allocator, cy::ecs::World& ecs_world) noexcept
    : world(ecs_world), components(abi_allocator), fields(abi_allocator) {}

const ComponentRecord* CyWorld_T::find(const char* name) const noexcept {
    if (name == nullptr) {
        return nullptr;
    }
    for (const ComponentRecord& record : components) {
        if (std::strcmp(record.name, name) == 0) {
            return &record;
        }
    }
    return nullptr;
}

const ComponentRecord* CyWorld_T::record(CyComponentTypeId id) const noexcept {
    for (const ComponentRecord& entry : components) {
        if (entry.id == id) {
            return &entry;
        }
    }
    return nullptr;
}

const FieldRecord* CyWorld_T::field(const ComponentRecord& component,
                                    cy::u32 index) const noexcept {
    if (index >= component.field_count) {
        return nullptr;
    }
    return &fields[component.field_first + index];
}

namespace {

/// One reflected field kind as a `CyVarType`, or CY_VAR_NIL for a kind this ABI cannot name.
///
/// `Enum` and `Flags` are integers whose width is the field's, so they are decided by the size
/// rather than by the kind — an enumeration with a `u8` underlying type is a `u8` in the chunk, and
/// describing it as anything else would read three bytes that belong to the next field.
CyVarType var_type_of(cy::reflect::FieldKind kind, cy::u32 size) noexcept {
    using cy::reflect::FieldKind;
    switch (kind) {
        case FieldKind::Bool:
            return CY_VAR_BOOL;
        case FieldKind::I8:
            return CY_VAR_I8;
        case FieldKind::I16:
            return CY_VAR_I16;
        case FieldKind::I32:
            return CY_VAR_I32;
        case FieldKind::I64:
            return CY_VAR_I64;
        case FieldKind::U8:
            return CY_VAR_U8;
        case FieldKind::U16:
            return CY_VAR_U16;
        case FieldKind::U32:
            return CY_VAR_U32;
        case FieldKind::U64:
            return CY_VAR_U64;
        case FieldKind::F32:
            return CY_VAR_F32;
        case FieldKind::F64:
            return CY_VAR_F64;
        case FieldKind::Enum:
        case FieldKind::Flags:
            switch (size) {
                case 1:
                    return CY_VAR_U8;
                case 2:
                    return CY_VAR_U16;
                case 4:
                    return CY_VAR_U32;
                case 8:
                    return CY_VAR_U64;
                default:
                    return CY_VAR_NIL;
            }
        case FieldKind::Unsupported:
            break;
    }
    return CY_VAR_NIL;
}

}  // namespace

const ComponentRecord* CyWorld_T::record_or_import(CyComponentTypeId id) noexcept {
    if (const ComponentRecord* existing = record(id); existing != nullptr) {
        return existing;
    }
    if (!world.components().registered(id)) {
        return nullptr;
    }
    const cy::ecs::ComponentInfo& info = world.components().info(id);

    // The fields are appended first and the record afterwards, so a failure part-way through leaves
    // the arrays trimmed rather than half-describing a component. The same discipline as
    // `register_component` below, and for the same reason.
    const auto first = static_cast<cy::u32>(fields.size());
    cy::u32 described = 0;
    if (info.type != nullptr) {
        for (cy::u32 index = 0; index < info.type->field_count; ++index) {
            const cy::reflect::FieldInfo& field_info = info.type->fields[index];
            const CyVarType type = var_type_of(field_info.kind, field_info.size);
            // A field this ABI cannot name is SKIPPED rather than described wrongly. The count the
            // caller is given is the count it can address, which is what stops an inspector from
            // asking for a field index that means nothing.
            if (type == CY_VAR_NIL || cy::abi::var_type_storage_size(type) != field_info.size ||
                field_info.offset + field_info.size > info.size) {
                continue;
            }
            FieldRecord record_field;
            record_field.name = field_info.name;
            record_field.type = type;
            record_field.offset = field_info.offset;
            record_field.size = field_info.size;
            if (cy::Status pushed = fields.push_back(record_field); !pushed) {
                (void)fields.resize(first);
                return nullptr;
            }
            ++described;
        }
    }

    ComponentRecord imported;
    imported.id = id;
    imported.name = info.name;
    imported.size = info.size;
    imported.field_first = first;
    imported.field_count = described;
    if (cy::Status pushed = components.push_back(imported); !pushed) {
        (void)fields.resize(first);
        return nullptr;
    }
    return &components[components.size() - 1];
}

cy::Expected<CyComponentTypeId, cy::Error> CyWorld_T::register_component(
    const CyComponentTypeDesc& desc) noexcept {
    if (desc.name == nullptr || desc.name[0] == '\0') {
        return cy::fail(cy::ErrorCode::InvalidArgument, "a component type must be named");
    }
    if (desc.size == 0) {
        return cy::fail(cy::ErrorCode::InvalidArgument, "a component type has a non-zero size");
    }
    if (desc.alignment == 0 || (desc.alignment & (desc.alignment - 1)) != 0) {
        return cy::fail(cy::ErrorCode::InvalidArgument,
                        "a component type's alignment is a power of two");
    }

    // IDEMPOTENT BY NAME. A reloaded module registers its types again — that is step (f) of the
    // reload sequence — so a second registration of the same shape must hand back the same id
    // rather than fail. A registration that disagrees about the layout is a different type wearing
    // a used name, and that is refused.
    if (const ComponentRecord* existing = find(desc.name); existing != nullptr) {
        if (existing->size != desc.size) {
            return cy::fail(cy::ErrorCode::AlreadyExists,
                            "a component of that name is registered with a different size");
        }
        return existing->id;
    }

    // Fields are validated before anything is registered, so a rejected descriptor leaves the world
    // exactly as it was rather than half-registered.
    const auto first = static_cast<cy::u32>(fields.size());
    for (cy::u32 index = 0; index < desc.field_count; ++index) {
        const CyFieldDesc& field_desc = desc.fields[index];
        const auto type = static_cast<CyVarType>(field_desc.type);
        const cy::u32 width = cy::abi::var_type_storage_size(type);
        if (width == 0) {
            (void)fields.resize(first);
            return cy::fail(cy::ErrorCode::InvalidArgument,
                            "a component field has no fixed width in storage");
        }
        if (field_desc.size != width || field_desc.offset + width > desc.size) {
            (void)fields.resize(first);
            return cy::fail(cy::ErrorCode::InvalidArgument,
                            "a component field does not fit the component it belongs to");
        }
        FieldRecord record;
        record.name = (field_desc.name != nullptr) ? field_desc.name : "";
        record.type = type;
        record.offset = field_desc.offset;
        record.size = width;
        if (cy::Status pushed = fields.push_back(record); !pushed) {
            (void)fields.resize(first);
            return cy::make_unexpected(pushed.error());
        }
    }

    cy::Expected<cy::ecs::ComponentTypeId, cy::Error> registered =
        world.components().register_builtin(desc.name, desc.size, desc.alignment);
    if (!registered) {
        (void)fields.resize(first);
        return cy::make_unexpected(registered.error());
    }

    ComponentRecord record;
    record.id = registered.value();
    record.name = desc.name;
    record.size = desc.size;
    record.field_first = first;
    record.field_count = desc.field_count;
    if (cy::Status pushed = components.push_back(record); !pushed) {
        (void)fields.resize(first);
        return cy::make_unexpected(pushed.error());
    }
    return static_cast<CyComponentTypeId>(record.id);
}

CyEngine_T::CyEngine_T(cy::Allocator& abi_allocator) noexcept
    : allocator(abi_allocator), behaviours(abi_allocator), systems(abi_allocator) {}

namespace {

void release_system(cy::Allocator& allocator, cy::abi::SystemRecord* record) noexcept {
    record->~SystemRecord();
    allocator.deallocate(static_cast<void*>(record), sizeof(cy::abi::SystemRecord),
                         alignof(cy::abi::SystemRecord));
}

}  // namespace

CyEngine_T::~CyEngine_T() {
    for (cy::abi::BehaviourRecord* record : behaviours) {
        record->~CyBehaviourType_T();
        allocator.deallocate(static_cast<void*>(record), sizeof(cy::abi::BehaviourRecord),
                             alignof(cy::abi::BehaviourRecord));
    }
    for (cy::abi::SystemRecord* record : systems) {
        release_system(allocator, record);
    }
}

void CyEngine_T::abandon_generation() noexcept {
    cy::usize kept = 0;
    // Compacting in place: every record that survives is moved down to `kept`, which is never ahead
    // of the read position, so the array is rewritten from the front while it is being walked.
    for (CyBehaviourType_T* record : behaviours) {
        if (record->generation != generation) {
            behaviours[kept] = record;
            ++kept;
            continue;
        }
        record->~CyBehaviourType_T();
        allocator.deallocate(static_cast<void*>(record), sizeof(CyBehaviourType_T),
                             alignof(CyBehaviourType_T));
    }
    // Shrinking cannot fail: `resize` only reallocates when it grows.
    (void)behaviours.resize(kept);

    // The abandoned generation's systems go with it, so a refused reload leaves the previous
    // generation's registrations as the ones every scheduled system resolves to.
    kept = 0;
    for (cy::abi::SystemRecord* record : systems) {
        if (record->generation != generation) {
            systems[kept] = record;
            ++kept;
            continue;
        }
        release_system(allocator, record);
    }
    (void)systems.resize(kept);
    refused_systems = 0;
    if (generation > 0) {
        --generation;
    }
}

namespace {

/// Copy a module's export descriptions into the record and point the record's vtable at the copy.
/// A description is copied by the prefix both sides agree on, as the vtable is, and refused when
/// it is unnamed, untyped or carries a range that is not one.
cy::Status adopt_exports(cy::abi::BehaviourRecord& record) noexcept {
    CyBehaviourVTable& vtable = record.vtable;
    record.exports.clear();
    const cy::u32 count = vtable.export_count;
    const CyExportDesc* source = vtable.exports;
    vtable.exports = nullptr;
    if (count == 0) {
        return cy::ok();
    }
    if (source == nullptr || vtable.get_export == nullptr || vtable.set_export == nullptr) {
        vtable.export_count = 0;
        return cy::fail(cy::ErrorCode::InvalidArgument,
                        "a behaviour that declares exports passes them with get_export and "
                        "set_export");
    }
    if (cy::Status reserved = record.exports.resize(count); !reserved) {
        vtable.export_count = 0;
        return reserved;
    }
    for (cy::u32 index = 0; index < count; ++index) {
        const CyExportDesc& given = source[index];
        CyExportDesc& kept = record.exports[index];
        kept = CyExportDesc{};
        const auto copied = given.struct_size < sizeof(CyExportDesc)
                                ? static_cast<cy::usize>(given.struct_size)
                                : sizeof(CyExportDesc);
        std::memcpy(static_cast<void*>(&kept), static_cast<const void*>(&given), copied);
        kept.struct_size = sizeof(CyExportDesc);
        const bool ranged = (kept.flags & CY_EXPORT_RANGE) != 0U;
        if (kept.name == nullptr || kept.name[0] == '\0' || kept.type == CY_VAR_NIL ||
            (ranged && !(kept.range_min <= kept.range_max))) {
            record.exports.clear();
            vtable.export_count = 0;
            return cy::fail(cy::ErrorCode::InvalidArgument,
                            "an export description needs a name, a type and an ordered range");
        }
    }
    vtable.exports = record.exports.data();
    return cy::ok();
}

}  // namespace

cy::Expected<cy::abi::BehaviourRecord*, cy::Error> CyEngine_T::register_behaviour(
    const char* name, const CyBehaviourVTable& vtable) noexcept {
    if (name == nullptr || name[0] == '\0') {
        return cy::fail(cy::ErrorCode::InvalidArgument, "a behaviour type must be named");
    }
    if (vtable.struct_size == 0 || vtable.create == nullptr || vtable.destroy == nullptr) {
        return cy::fail(cy::ErrorCode::InvalidArgument,
                        "a behaviour vtable declares its size and at least create and destroy");
    }

    // COPY ONLY THE PREFIX BOTH SIDES AGREE ON. The module may have been compiled against a longer
    // vtable than this engine knows — that is what append-only growth means from the other
    // direction — and reading past what this build declares would read a field the engine has no
    // name for. Measured in the spike, in both directions.
    const auto copied = static_cast<cy::usize>(vtable.struct_size) < sizeof(CyBehaviourVTable)
                            ? static_cast<cy::usize>(vtable.struct_size)
                            : sizeof(CyBehaviourVTable);

    if (cy::abi::BehaviourRecord* existing = find_behaviour(name); existing != nullptr) {
        // The same generation registering the same name again: the module changed its mind before
        // any instance exists. Replacing the vtable is correct and re-registering is not an error.
        existing->vtable = CyBehaviourVTable{};
        std::memcpy(static_cast<void*>(&existing->vtable), static_cast<const void*>(&vtable),
                    copied);
        existing->vtable.struct_size = static_cast<cy::u32>(copied);
        if (cy::Status adopted = adopt_exports(*existing); !adopted) {
            return cy::make_unexpected(adopted.error());
        }
        return existing;
    }

    cy::Expected<cy::UniquePtr<cy::abi::BehaviourRecord>, cy::Error> allocated =
        cy::make_unique<cy::abi::BehaviourRecord>(allocator, allocator);
    if (!allocated) {
        return cy::make_unexpected(allocated.error());
    }
    cy::abi::BehaviourRecord& fresh = *allocated.value();
    std::memcpy(static_cast<void*>(&fresh.vtable), static_cast<const void*>(&vtable), copied);
    fresh.vtable.struct_size = static_cast<cy::u32>(copied);
    if (cy::Status adopted = adopt_exports(fresh); !adopted) {
        return cy::make_unexpected(adopted.error());
    }
    if (cy::Status reserved = behaviours.reserve(behaviours.size() + 1); !reserved) {
        return cy::make_unexpected(reserved.error());
    }

    cy::abi::BehaviourRecord* record = allocated.value().release();
    record->name = name;
    record->generation = generation;
    // The reserve above already succeeded, so this cannot fail; ignoring it here rather than
    // branching keeps the record's ownership in one place.
    (void)behaviours.push_back(record);
    return record;
}

cy::abi::BehaviourRecord* CyEngine_T::find_behaviour(const char* name) noexcept {
    if (name == nullptr) {
        return nullptr;
    }
    for (cy::abi::BehaviourRecord* record : behaviours) {
        if (record->generation == generation && std::strcmp(record->name, name) == 0) {
            return record;
        }
    }
    return nullptr;
}

// --- ABI 1.5: scheduled systems
// --------------------------------------------------------------------

namespace cy::abi {

bool SystemRecord::same_declaration(CyStage other_stage,
                                    Span<const CySystemAccess> other) const noexcept {
    if (other_stage != stage || other.size() != access.size()) {
        return false;
    }
    // Order-insensitive: a module that lists the same terms in another order declared the same
    // thing. Components are unique within one list (checked at registration), so counting matches
    // is equality.
    for (const CySystemAccess& wanted : other) {
        bool found = false;
        for (const CySystemAccess& have : access) {
            found = found || (have.component == wanted.component && have.mode == wanted.mode);
        }
        if (!found) {
            return false;
        }
    }
    return true;
}

}  // namespace cy::abi

namespace {

/// Everything about a `CySystemDesc` that can be checked without the host's registry.
cy::Status check_system_desc(const CySystemDesc& desc, const CyWorld_T* world) noexcept {
    if (desc.name == nullptr || desc.name[0] == '\0' || desc.run == nullptr) {
        return cy::fail(cy::ErrorCode::InvalidArgument, "a system needs a name and a run function");
    }
    if (desc.stage > static_cast<uint32_t>(CY_STAGE_RENDER)) {
        return cy::fail(cy::ErrorCode::InvalidArgument, "the system names no CyStage");
    }
    if (desc.access_count > cy::jobs::AccessSet::kMaxEntries) {
        return cy::fail(cy::ErrorCode::InvalidArgument,
                        "a system declares more access terms than the scheduler holds (32)");
    }
    if (desc.access_count > 0 && desc.access == nullptr) {
        return cy::fail(cy::ErrorCode::InvalidArgument, "access is null with a non-zero count");
    }
    if (world == nullptr) {
        return cy::fail(cy::ErrorCode::Unavailable,
                        "no world is bound, so a system's components cannot be resolved");
    }
    for (cy::u32 index = 0; index < desc.access_count; ++index) {
        const CySystemAccess& term = desc.access[index];
        if (term.mode > static_cast<uint32_t>(CY_ACCESS_EXCLUDE)) {
            return cy::fail(cy::ErrorCode::InvalidArgument, "an access term names no CyAccessMode");
        }
        if (!world->world.components().registered(term.component)) {
            return cy::fail(cy::ErrorCode::InvalidArgument,
                            "an access term names a component the bound world does not have");
        }
        for (cy::u32 earlier = 0; earlier < index; ++earlier) {
            if (desc.access[earlier].component == term.component) {
                return cy::fail(cy::ErrorCode::InvalidArgument,
                                "a component is declared twice in one system's access");
            }
        }
    }
    return cy::ok();
}

}  // namespace

cy::Status CyEngine_T::register_system(const CySystemDesc& desc) noexcept {
    if (cy::Status checked = check_system_desc(desc, world); !checked) {
        return checked;
    }
    const cy::Span<const CySystemAccess> access(desc.access, desc.access_count);
    const auto stage = static_cast<CyStage>(desc.stage);

    // This generation's registration of the name, which is replaced, and the most recent earlier
    // one, which a reload must not contradict — checked on every registration in this generation,
    // not only the first, or a second registration could move what the first kept in place.
    cy::abi::SystemRecord* record = nullptr;
    const cy::abi::SystemRecord* earlier = nullptr;
    for (cy::abi::SystemRecord* candidate : systems) {
        if (std::strcmp(candidate->name, desc.name) != 0) {
            continue;
        }
        if (candidate->generation == generation) {
            record = candidate;
        } else if (earlier == nullptr || candidate->generation > earlier->generation) {
            earlier = candidate;
        }
    }
    if (earlier != nullptr && !earlier->same_declaration(stage, access)) {
        ++refused_systems;
        return cy::fail(cy::ErrorCode::Unsupported,
                        "a reload changed a scheduled system's stage or access; a running schedule "
                        "cannot re-order it, so the reload is refused");
    }

    if (record == nullptr) {
        cy::Expected<cy::UniquePtr<cy::abi::SystemRecord>, cy::Error> allocated =
            cy::make_unique<cy::abi::SystemRecord>(allocator, allocator);
        if (!allocated) {
            return cy::make_unexpected(allocated.error());
        }
        if (cy::Status reserved = systems.reserve(systems.size() + 1); !reserved) {
            return reserved;
        }
        record = allocated.value().release();
        (void)systems.push_back(record);
    }
    record->access.clear();
    if (cy::Status copied = record->access.append(access); !copied) {
        return copied;
    }
    record->name = desc.name;
    record->stage = stage;
    record->run = desc.run;
    record->user_data = desc.user_data;
    record->generation = generation;
    return cy::ok();
}

const cy::abi::SystemRecord* CyEngine_T::find_system(const char* name) const noexcept {
    if (name == nullptr) {
        return nullptr;
    }
    for (const cy::abi::SystemRecord* record : systems) {
        if (record->generation == generation && std::strcmp(record->name, name) == 0) {
            return record;
        }
    }
    return nullptr;
}
