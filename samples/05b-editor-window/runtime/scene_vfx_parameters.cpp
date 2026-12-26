// SPDX-License-Identifier: MIT
#include "scene_vfx_parameters.h"

#if defined(CY_EDITOR_WINDOW_HAS_VFX)

#    include <cy/abi/errors.h>
#    include <cy/abi/var.h>

#    include <string_view>

namespace cy::sample::editor_window {
namespace {

namespace ser = scene::serialization;

/// The vector `CyVar` type for a VFX parameter's type name; anything not vec2 or vec3 is vec4.
[[nodiscard]] u32 vector_var_type(std::string_view type) noexcept {
    if (type == "vec2") {
        return CY_VAR_VEC2;
    }
    return type == "vec3" ? CY_VAR_VEC3 : CY_VAR_VEC4;
}

/// How many float lanes a vector `CyVar` type carries.
[[nodiscard]] u32 vector_lane_count(u32 type) noexcept {
    switch (type) {
        case CY_VAR_VEC2:
            return 2U;
        case CY_VAR_VEC3:
            return 3U;
        default:
            return 4U;
    }
}

}  // namespace

u64 SceneVfxParameters::scene_node(CyEntity entity) const noexcept {
    if (play_ == nullptr || authored_ == nullptr || entity == CY_ENTITY_NULL) {
        return 0;
    }
    for (const ser::WorldNode& node : authored_->nodes()) {
        if (node.live && play_->entity_for(node.identity).bits() == entity) {
            return node.identity;
        }
    }
    return 0;
}

CyResult SceneVfxParameters::get(CyEntity entity, const char* emitter, const char* parameter,
                                 CyVar& out_value) noexcept {
    const u64 node = scene_node(entity);
    if (node == 0 || effects_ == nullptr) {
        return abi::report(CY_RESULT_NOT_FOUND, "Play entity has no scene VFX effect");
    }
    auto current = effects_->get_parameter(node, Name::intern(emitter), Name::intern(parameter));
    if (!current) {
        return abi::report(current.error());
    }
    out_value = abi::var_nil();
    const std::string_view type = current->type.text();
    if (type == "float") {
        out_value.type = CY_VAR_F32;
        out_value.payload.as_f32 = current->lanes[0];
    } else if (type == "int") {
        out_value.type = CY_VAR_I64;
        out_value.payload.as_i64 = static_cast<i64>(current->lanes[0]);
    } else if (type == "bool") {
        out_value.type = CY_VAR_BOOL;
        out_value.payload.as_bool = current->lanes[0] != 0.0F;
    } else {
        out_value.type = vector_var_type(type);
        for (u32 lane = 0; lane < current->count; ++lane) {
            out_value.payload.as_f32x4[lane] = current->lanes[lane];
        }
    }
    abi::clear_last_error();
    return CY_RESULT_OK;
}

CyResult SceneVfxParameters::set(CyEntity entity, const char* emitter, const char* parameter,
                                 const CyVar& value) noexcept {
    CyVar current{};
    if (const CyResult read = get(entity, emitter, parameter, current); read != CY_RESULT_OK) {
        return read;
    }
    if (value.type != current.type) {
        return abi::report(CY_RESULT_INVALID_ARGUMENT,
                           "VFX parameter value type differs from its declaration");
    }
    f32 lanes[4] = {};
    u32 count = 1;
    switch (value.type) {
        case CY_VAR_F32:
            lanes[0] = value.payload.as_f32;
            break;
        case CY_VAR_I64:
            if (value.payload.as_i64 < -16'777'216 || value.payload.as_i64 > 16'777'216) {
                return abi::report(CY_RESULT_OUT_OF_RANGE,
                                   "VFX integer exceeds the exact runtime parameter range");
            }
            lanes[0] = static_cast<f32>(value.payload.as_i64);
            break;
        case CY_VAR_BOOL:
            lanes[0] = value.payload.as_bool ? 1.0F : 0.0F;
            break;
        case CY_VAR_VEC2:
        case CY_VAR_VEC3:
        case CY_VAR_VEC4:
            count = vector_lane_count(value.type);
            for (u32 lane = 0; lane < count; ++lane) {
                lanes[lane] = value.payload.as_f32x4[lane];
            }
            break;
        default:
            return abi::report(CY_RESULT_INVALID_ARGUMENT, "unsupported VFX parameter value type");
    }
    const u64 node = scene_node(entity);
    return abi::unwrap(effects_->set_parameter(node, Name::intern(emitter), Name::intern(parameter),
                                               {lanes, count}));
}

}  // namespace cy::sample::editor_window

#endif
