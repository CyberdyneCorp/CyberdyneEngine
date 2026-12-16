// SPDX-License-Identifier: MIT
#include <cy/water/ocean_authoring.h>

#include <cy/scene/serialization/worldfile.h>

#include <cmath>

namespace cy::water {
namespace ser = scene::serialization;

WaterOptics OceanMaterial::optics() const noexcept {
    WaterOptics result = clear_sea_optics();
    result.absorption = result.absorption * (absorption_scale / clarity);
    result.scattering = result.scattering * (scattering_scale / clarity);
    return result;
}

Expected<std::optional<OceanAuthoring>, Error> read_ocean_authoring(
    const ser::World& world) noexcept {
    const ser::WorldComponent* ocean = nullptr;
    const ser::WorldTypeDecl* type = nullptr;
    for (const auto& node : world.nodes().span()) {
        if (!node.live) {
            continue;
        }
        for (const auto& component : node.components()) {
            const auto* declaration = world.type(component.file_type);
            if (declaration == nullptr || world.text(declaration->name) != "Ocean") {
                continue;
            }
            if (ocean != nullptr) {
                return fail(ErrorCode::InvalidArgument, "water: only one Ocean per world");
            }
            ocean = &component;
            type = declaration;
        }
    }
    if (ocean == nullptr) {
        return std::optional<OceanAuthoring>{};
    }

    OceanAuthoring result;
    result.params.wind_speed_mps = 9.5F;
    result.params.wind_direction_degrees = 20.0F;
    result.params.fetch_km = 240.0F;
    result.params.choppiness = 0.6F;
    const auto find = [&](std::string_view name) -> const ser::WorldValue* {
        for (const auto& field : type->fields()) {
            if (world.text(field.name) == name) {
                const auto* value = ocean->find(field.file_field);
                return value != nullptr ? &value->value : nullptr;
            }
        }
        return nullptr;
    };
    const auto boolean = [&](std::string_view name, bool& value) {
        const auto* field = find(name);
        if (field == nullptr) {
            return true;
        }
        if (field->kind != ser::WorldValueKind::Bool) {
            return false;
        }
        value = field->integer != 0;
        return true;
    };
    const auto number = [&](std::string_view name, f32& value, f32 min, f32 max) {
        const auto* field = find(name);
        if (field == nullptr) {
            return true;
        }
        if (field->kind != ser::WorldValueKind::Float || !std::isfinite(field->lanes[0]) ||
            field->lanes[0] < min || field->lanes[0] > max) {
            return false;
        }
        value = field->lanes[0];
        return true;
    };
    bool enabled = true;
    if (!boolean("enabled", enabled)) {
        return fail(ErrorCode::InvalidArgument, "water: Ocean.enabled must be a Boolean");
    }
    if (!enabled) {
        return std::optional<OceanAuthoring>{};
    }
    f32 level = 0.0F;
    if (!boolean("weather_driven", result.weather_driven) ||
        !number("sea_level_metres", level, -10000.0F, 10000.0F) ||
        !number("wind_speed_mps", result.params.wind_speed_mps, 0.1F, 50.0F) ||
        !number("wind_direction_degrees", result.params.wind_direction_degrees, 0.0F, 360.0F) ||
        !number("fetch_km", result.params.fetch_km, 0.01F, 20000.0F) ||
        !number("choppiness", result.params.choppiness, 0.0F, 1.0F) ||
        !number("visual_ripples", result.visual_ripples, 0.0F, 1.0F) ||
        !number("absorption_scale", result.material.absorption_scale, 0.0F, 8.0F) ||
        !number("scattering_scale", result.material.scattering_scale, 0.0F, 8.0F) ||
        !number("clarity", result.material.clarity, 0.125F, 8.0F) ||
        !number("roughness_bias", result.material.roughness_bias, -0.4F, 0.6F) ||
        !number("caustic_strength", result.material.caustic_strength, 0.0F, 2.0F)) {
        return fail(ErrorCode::InvalidArgument,
                    "water: an Ocean setting has invalid type or range");
    }
    result.params.sea_level = static_cast<f64>(level);
    return std::optional<OceanAuthoring>{result};
}

}  // namespace cy::water
