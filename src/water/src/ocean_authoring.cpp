// SPDX-License-Identifier: MIT
#include <cy/water/ocean_authoring.h>

#include <cy/scene/serialization/worldfile.h>

#include <cmath>
#include <string_view>

namespace cy::water {
namespace ser = scene::serialization;

WaterOptics OceanMaterial::optics() const noexcept {
    WaterOptics result = clear_sea_optics();
    result.absorption = result.absorption * (absorption_scale / clarity);
    result.scattering = result.scattering * (scattering_scale / clarity);
    return result;
}

namespace {

/// The one Ocean component in the document and its type, or null when there is none.
struct OceanActor {
    const ser::WorldComponent* component = nullptr;
    const ser::WorldTypeDecl* type = nullptr;
};

Expected<OceanActor, Error> find_ocean(const ser::World& world) noexcept {
    OceanActor found;
    for (const auto& node : world.nodes().span()) {
        if (!node.live) {
            continue;
        }
        for (const auto& component : node.components()) {
            const auto* declaration = world.type(component.file_type);
            if (declaration == nullptr || world.text(declaration->name) != "Ocean") {
                continue;
            }
            if (found.component != nullptr) {
                return fail(ErrorCode::InvalidArgument, "water: only one Ocean per world");
            }
            found = {&component, declaration};
        }
    }
    return found;
}

/// Reads one actor's fields by name. An absent field keeps the caller's default; a present field
/// of the wrong kind or outside its range is refused.
class OceanFields {
public:
    OceanFields(const ser::World& world, OceanActor actor) noexcept
        : world_(world), actor_(actor) {}

    [[nodiscard]] bool boolean(std::string_view name, bool& value) const noexcept {
        const auto* field = find(name);
        if (field == nullptr) {
            return true;
        }
        if (field->kind != ser::WorldValueKind::Bool) {
            return false;
        }
        value = field->integer != 0;
        return true;
    }

    [[nodiscard]] bool number(std::string_view name, f32& value, f32 min, f32 max) const noexcept {
        const auto* field = find(name);
        if (field == nullptr) {
            return true;
        }
        const f32 read = field->lanes[0];
        if (field->kind != ser::WorldValueKind::Float || !std::isfinite(read) || read < min ||
            read > max) {
            return false;
        }
        value = read;
        return true;
    }

private:
    [[nodiscard]] const ser::WorldValue* find(std::string_view name) const noexcept {
        for (const auto& field : actor_.type->fields()) {
            if (world_.text(field.name) == name) {
                const auto* value = actor_.component->find(field.file_field);
                return value != nullptr ? &value->value : nullptr;
            }
        }
        return nullptr;
    }

    const ser::World& world_;
    OceanActor actor_;
};

/// Every setting but `enabled`, over the defaults already in `result`.
bool read_settings(const OceanFields& fields, OceanAuthoring& result) noexcept {
    f32 level = 0.0F;
    auto& waves = result.params;
    auto& material = result.material;
    const bool valid =
        fields.boolean("weather_driven", result.weather_driven) &&
        fields.number("sea_level_metres", level, -10000.0F, 10000.0F) &&
        fields.number("wind_speed_mps", waves.wind_speed_mps, 0.1F, 50.0F) &&
        fields.number("wind_direction_degrees", waves.wind_direction_degrees, 0.0F, 360.0F) &&
        fields.number("fetch_km", waves.fetch_km, 0.01F, 20000.0F) &&
        fields.number("choppiness", waves.choppiness, 0.0F, 1.0F) &&
        fields.number("swell_height_metres", waves.swell_height_metres, 0.0F, 15.0F) &&
        fields.number("swell_period_seconds", waves.swell_period_seconds, 1.0F, 30.0F) &&
        fields.number("swell_direction_degrees", waves.swell_direction_degrees, 0.0F, 360.0F) &&
        fields.number("visual_ripples", result.visual_ripples, 0.0F, 1.0F) &&
        fields.number("absorption_scale", material.absorption_scale, 0.0F, 8.0F) &&
        fields.number("scattering_scale", material.scattering_scale, 0.0F, 8.0F) &&
        fields.number("clarity", material.clarity, 0.125F, 8.0F) &&
        fields.number("roughness_bias", material.roughness_bias, -0.4F, 0.6F) &&
        fields.number("caustic_strength", material.caustic_strength, 0.0F, 2.0F);
    waves.sea_level = static_cast<f64>(level);
    return valid;
}

}  // namespace

Expected<std::optional<OceanAuthoring>, Error> read_ocean_authoring(
    const ser::World& world) noexcept {
    const auto actor = find_ocean(world);
    if (!actor) {
        return make_unexpected(actor.error());
    }
    if (actor->component == nullptr) {
        return std::optional<OceanAuthoring>{};
    }
    const OceanFields fields(world, *actor);
    bool enabled = true;
    if (!fields.boolean("enabled", enabled)) {
        return fail(ErrorCode::InvalidArgument, "water: Ocean.enabled must be a Boolean");
    }
    if (!enabled) {
        return std::optional<OceanAuthoring>{};
    }
    OceanAuthoring result;
    result.params.wind_speed_mps = 9.5F;
    result.params.wind_direction_degrees = 20.0F;
    result.params.fetch_km = 240.0F;
    result.params.choppiness = 0.6F;
    if (!read_settings(fields, result)) {
        return fail(ErrorCode::InvalidArgument,
                    "water: an Ocean setting has invalid type or range");
    }
    return std::optional<OceanAuthoring>{result};
}

}  // namespace cy::water
