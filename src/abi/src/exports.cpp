// SPDX-License-Identifier: MIT
// ABI 1.22: a behaviour's exported properties, read and written by name through the vtable of the
// generation that created the instance. See `CyExportDesc` in cy/abi/cy_abi.h.

#include <cy/abi/errors.h>
#include <cy/abi/module.h>

#include <cmath>
#include <cstring>

namespace cy::abi {
namespace {

[[nodiscard]] bool is_integer(u32 type) noexcept {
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

[[nodiscard]] bool is_real(u32 type) noexcept {
    return type == CY_VAR_F32 || type == CY_VAR_F64;
}

/// `value` as the declared type, where nothing is lost: the payload of every integer tag is the
/// widened value in `as_i64` (the header's rule), so any integer width becomes the declared one;
/// f32 and f64 convert to each other. Anything else of another tag is refused.
[[nodiscard]] Expected<CyVar, Error> convert(const CyExportDesc& desc,
                                             const CyVar& value) noexcept {
    if (value.type == desc.type) {
        return value;
    }
    CyVar converted = value;
    converted.type = desc.type;
    if (is_integer(value.type) && is_integer(desc.type)) {
        return converted;
    }
    if (is_real(value.type) && is_real(desc.type)) {
        if (desc.type == CY_VAR_F32) {
            converted.payload.as_f32 = static_cast<f32>(value.payload.as_f64);
        } else {
            converted.payload.as_f64 = static_cast<f64>(value.payload.as_f32);
        }
        return converted;
    }
    return fail(ErrorCode::InvalidArgument,
                "the value is of another kind than the export declares");
}

/// The numeric value a range is checked against, or false for a type a range does not apply to.
[[nodiscard]] bool numeric(const CyVar& value, f64& out) noexcept {
    if (is_integer(value.type)) {
        out = static_cast<f64>(value.payload.as_i64);
        return true;
    }
    if (value.type == CY_VAR_F32) {
        out = static_cast<f64>(value.payload.as_f32);
        return true;
    }
    if (value.type == CY_VAR_F64) {
        out = value.payload.as_f64;
        return true;
    }
    return false;
}

[[nodiscard]] Status within_range(const CyExportDesc& desc, const CyVar& value) noexcept {
    if ((desc.flags & CY_EXPORT_RANGE) == 0U) {
        return ok();
    }
    f64 number = 0.0;
    if (!numeric(value, number)) {
        return ok();
    }
    if (std::isnan(number) || number < desc.range_min || number > desc.range_max) {
        return fail(ErrorCode::OutOfRange, "the value is outside the export's declared range");
    }
    return ok();
}

[[nodiscard]] Status from_result(i32 result, const char* what) noexcept {
    if (result == CY_RESULT_OK) {
        return ok();
    }
    const char* detail = last_error_message();
    return fail(
        result == CY_RESULT_INVALID_ARGUMENT ? ErrorCode::InvalidArgument : ErrorCode::Internal,
        detail[0] != '\0' ? detail : what);
}

}  // namespace

Expected<Span<const CyExportDesc>, Error> BehaviourRuntime::exports(
    const char* type_name) noexcept {
    const CyBehaviourType_T* record = host_.find_behaviour(type_name);
    if (record == nullptr) {
        return fail(ErrorCode::NotFound, "no behaviour of that name in the current generation");
    }
    return Span<const CyExportDesc>(record->exports.data(), record->exports.size());
}

namespace {

/// The live instance in `slot` and the index of its export `name`.
struct ExportTarget {
    const BehaviourInstance* live = nullptr;
    u32 index = 0;
};

[[nodiscard]] Expected<ExportTarget, Error> find_export(const BehaviourInstance* live,
                                                        const char* name) noexcept {
    if (live == nullptr || live->instance == nullptr) {
        return fail(ErrorCode::NotFound, "no live instance in that slot");
    }
    if (name == nullptr) {
        return fail(ErrorCode::InvalidArgument, "an export is named");
    }
    const Array<CyExportDesc>& exports = live->record->exports;
    for (u32 index = 0; index < exports.size(); ++index) {
        if (std::strcmp(exports[index].name, name) == 0) {
            return ExportTarget{live, index};
        }
    }
    return fail(ErrorCode::NotFound, "the behaviour declares no export of that name");
}

}  // namespace

Expected<CyVar, Error> BehaviourRuntime::get_export(u32 slot, const char* name) const noexcept {
    Expected<ExportTarget, Error> target = find_export(instance(slot), name);
    if (!target) {
        return make_unexpected(target.error());
    }
    const CyBehaviourVTable& vtable = target->live->record->vtable;
    CyVar value{};
    if (Status read = from_result(
            vtable.get_export(target->live->instance, target->index, &value, vtable.user_data),
            "the module could not read the export");
        !read) {
        return make_unexpected(read.error());
    }
    return value;
}

// Not `const`, though the runtime's own members are untouched: it writes the instance's state.
// NOLINTNEXTLINE(readability-make-member-function-const)
Status BehaviourRuntime::set_export(u32 slot, const char* name, const CyVar& value) noexcept {
    Expected<ExportTarget, Error> target = find_export(instance(slot), name);
    if (!target) {
        return make_unexpected(target.error());
    }
    const BehaviourRecord& record = *target->live->record;
    const CyExportDesc& desc = record.exports[target->index];
    Expected<CyVar, Error> converted = convert(desc, value);
    if (!converted) {
        return make_unexpected(converted.error());
    }
    if (Status allowed = within_range(desc, *converted); !allowed) {
        return allowed;
    }
    return from_result(record.vtable.set_export(target->live->instance, target->index,
                                                &converted.value(), record.vtable.user_data),
                       "the module refused the export's value");
}

}  // namespace cy::abi
