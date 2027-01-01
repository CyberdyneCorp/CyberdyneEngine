// SPDX-License-Identifier: MIT
// See authored_fog.h.

#include "authored_fog.h"

#include <cy/core/math/scalar.h>
#include <cy/rendering/assembly/frame_assembly.h>
#include <cy/scene/serialization/component_reader.h>

#include <algorithm>
#include <cmath>
#include <new>
#include <string>
#include <string_view>

namespace cy::sample::editor_window {
namespace {

namespace fog = cy::rendering::fog;
namespace ser = cy::scene::serialization;
using rendering::QualityLevel;
using ser::ComponentReader;

constexpr std::string_view kFogType = "VolumetricFog";
constexpr std::string_view kVolumeType = "FogVolume";
/// The densest fog that can be asked for: one sees half a metre.
constexpr f32 kLeastVisibility = 0.5F;
constexpr f32 kFarthestFog = 20000.0F;

/// The number a component gives, held to a range, or `fallback` where it gives none that is one.
[[nodiscard]] f32 number(const ComponentReader& from, std::string_view name, f32 fallback, f32 low,
                         f32 high) noexcept {
    const f32 value = from.real(name, fallback);
    return std::isfinite(value) ? math::clamp(value, low, high) : fallback;
}

/// `name`.r, .g and .b.
[[nodiscard]] Vec3 colour(const ComponentReader& from, const std::string& name, f32 fallback,
                          f32 high) {
    return Vec3{number(from, name + ".r", fallback, 0.0F, high),
                number(from, name + ".g", fallback, 0.0F, high),
                number(from, name + ".b", fallback, 0.0F, high)};
}

[[nodiscard]] f32 extinction_of(const ComponentReader& from, f32 fallback) noexcept {
    return fog::extinction_for_visibility(
        number(from, "visibility_metres", fallback, kLeastVisibility, 1.0e6F));
}

[[nodiscard]] QualityLevel quality_named(std::string_view name) noexcept {
    if (name == "low") {
        return QualityLevel::Low;
    }
    if (name == "high") {
        return QualityLevel::High;
    }
    return name == "ultra" ? QualityLevel::Ultra : QualityLevel::Medium;
}

[[nodiscard]] fog::FogVolumeShape shape_named(std::string_view name) noexcept {
    if (name == "sphere") {
        return fog::FogVolumeShape::Sphere;
    }
    if (name == "cylinder") {
        return fog::FogVolumeShape::Cylinder;
    }
    return name == "cone" ? fog::FogVolumeShape::Cone : fog::FogVolumeShape::Box;
}

/// The number the file gives the type `name`, or zero, which it gives none.
[[nodiscard]] u64 type_number(const ser::World& world, std::string_view name) noexcept {
    for (const ser::WorldTypeDecl& type : world.types()) {
        if (world.text(type.name) == name) {
            return type.file_type;
        }
    }
    return 0;
}

[[nodiscard]] bool carries(const ser::WorldNode& node, u64 type) noexcept {
    return type != 0 && std::ranges::any_of(node.components(), [type](const auto& component) {
               return component.file_type == type;
           });
}

/// The banks a component asks for. `scale` is what they are wide where it does not say.
[[nodiscard]] fog::FogNoise read_noise(const ComponentReader& from, f32 scale) noexcept {
    fog::FogNoise noise;
    noise.strength = number(from, "noise_strength", 0.0F, 0.0F, 1.0F);
    noise.scale = number(from, "noise_scale_metres", scale, 0.25F, 1000.0F);
    return noise;
}

[[nodiscard]] f32 read_noise_speed(const ComponentReader& from) noexcept {
    return number(from, "noise_speed", 1.0F, -20.0F, 20.0F);
}

void read_height(const ComponentReader& from, AuthoredFogSettings& out) {
    out.quality = quality_named(from.text("quality"));
    out.max_distance = number(from, "max_distance_metres", 500.0F, 1.0F, kFarthestFog);
    out.height.extinction = extinction_of(from, 400.0F);
    out.height.base_height = number(from, "base_height_metres", 0.0F, -kFarthestFog, kFarthestFog);
    out.height.scale_height = number(from, "falloff_height_metres", 40.0F, 0.1F, kFarthestFog);
    out.height.albedo = colour(from, "albedo", 0.95F, 1.0F);
    out.height.anisotropy = number(from, "anisotropy", 0.2F, -0.95F, 0.95F);
    out.height.noise = read_noise(from, 12.0F);
    out.noise_speed = read_noise_speed(from);
}

[[nodiscard]] fog::FogVolume read_volume(const ComponentReader& from) {
    fog::FogVolume volume;
    volume.shape = shape_named(from.text("shape"));
    volume.extinction = extinction_of(from, 20.0F);
    volume.edge = number(from, "edge_metres", 1.0F, 0.0F, kFarthestFog);
    volume.albedo = colour(from, "albedo", 0.95F, 1.0F);
    volume.emission = colour(from, "emission", 0.0F, 1.0e6F);
    volume.anisotropy = number(from, "anisotropy", 0.2F, -0.95F, 0.95F);
    volume.noise = read_noise(from, 3.0F);
    return volume;
}

/// The radius of a sphere about `volume.centre` that holds the volume.
[[nodiscard]] f32 reach_of(const fog::FogVolume& volume) noexcept {
    switch (volume.shape) {
        case fog::FogVolumeShape::Box:
            return length(volume.size);
        case fog::FogVolumeShape::Sphere:
            return volume.size.x;
        case fog::FogVolumeShape::Cylinder:
        case fog::FogVolumeShape::Cone:
            break;
    }
    return std::sqrt((volume.size.x * volume.size.x) + (volume.size.y * volume.size.y));
}

/// The finest level of `wanted` or below whose texture the device can make.
[[nodiscard]] QualityLevel level_for(QualityLevel wanted, const rhi::Device& device) noexcept {
    const u32 most = device.capabilities().limits().max_texture_dimension_2d;
    u32 level = static_cast<u32>(wanted);
    while (level > static_cast<u32>(QualityLevel::Low) && most != 0 &&
           fog::fog_texture_extent(
               fog::fog_settings_for(static_cast<QualityLevel>(level), 1.0F).volume)
                   .height > most) {
        --level;
    }
    return static_cast<QualityLevel>(level);
}

}  // namespace

void AuthoredFogSettings::append_to(std::vector<f32>& out) const {
    const auto medium = [&out](f32 extinction, Vec3 albedo, f32 anisotropy) {
        out.insert(out.end(), {extinction, albedo.x, albedo.y, albedo.z, anisotropy});
    };
    out.insert(out.end(),
               {static_cast<f32>(quality), max_distance, height.base_height, height.scale_height});
    const auto banks = [&out](const fog::FogNoise& noise, f32 speed) {
        out.insert(out.end(), {noise.strength, noise.scale, speed});
    };
    medium(height.extinction, height.albedo, height.anisotropy);
    banks(height.noise, noise_speed);
    for (const AuthoredFogVolume& authored : volumes) {
        const fog::FogVolume& volume = authored.volume;
        medium(volume.extinction, volume.albedo, volume.anisotropy);
        banks(volume.noise, authored.noise_speed);
        out.insert(out.end(),
                   {static_cast<f32>(volume.shape), volume.edge, volume.centre.x, volume.centre.y,
                    volume.centre.z, volume.size.x, volume.size.y, volume.size.z, volume.rotation.x,
                    volume.rotation.y, volume.rotation.z, volume.rotation.w, volume.emission.x,
                    volume.emission.y, volume.emission.z});
    }
}

void drift_fog(AuthoredFogSettings& settings, f64 seconds, const WorldWind& wind) noexcept {
    const auto carry = [seconds, &wind](fog::FogNoise& noise, f32 speed) {
        noise.drift = wind.usual() ? fog::fog_noise_drift(kWorldWind * speed, seconds, noise.scale)
                                   : wind.carried(speed, static_cast<f64>(fog::kFogNoisePeriod) *
                                                             static_cast<f64>(noise.scale));
    };
    carry(settings.height.noise, settings.noise_speed);
    for (AuthoredFogVolume& authored : settings.volumes) {
        carry(authored.volume.noise, authored.noise_speed);
    }
}

void fog_volume_at(const Transform& stands, fog::FogVolume& shape) noexcept {
    const Vec3 half{math::max(std::fabs(stands.scale.x) * 0.5F, 1.0e-3F),
                    math::max(std::fabs(stands.scale.y) * 0.5F, 1.0e-3F),
                    math::max(std::fabs(stands.scale.z) * 0.5F, 1.0e-3F)};
    shape.centre = stands.translation;
    shape.rotation = normalize(stands.rotation);
    shape.size = half;
    if (shape.shape == fog::FogVolumeShape::Cone) {
        shape.centre = shape.centre - (shape.rotation * Vec3{0.0F, half.y, 0.0F});
        shape.size.y = half.y * 2.0F;
    }
}

void outline_fog_volume(const fog::FogVolume& volume, std::vector<Vec3>& out) {
    const auto at = [&volume](Vec3 local) { return volume.centre + (volume.rotation * local); };
    const auto line = [&out, &at](Vec3 from, Vec3 to) {
        out.push_back(at(from));
        out.push_back(at(to));
    };
    // A circle of radius `volume.size.x` in the plane of two of the volume's own axes.
    const auto circle = [&line, radius = volume.size.x](Vec3 centre, Vec3 across, Vec3 along) {
        constexpr u32 kSides = 24;
        Vec3 last = centre + (across * radius);
        for (u32 side = 1; side <= kSides; ++side) {
            const f32 angle = 6.2831853F * static_cast<f32>(side) / static_cast<f32>(kSides);
            const Vec3 next = centre + (across * (radius * std::cos(angle))) +
                              (along * (radius * std::sin(angle)));
            line(last, next);
            last = next;
        }
    };
    constexpr Vec3 kX{1.0F, 0.0F, 0.0F};
    constexpr Vec3 kY{0.0F, 1.0F, 0.0F};
    constexpr Vec3 kZ{0.0F, 0.0F, 1.0F};
    const Vec3 up = kY * volume.size.y;
    switch (volume.shape) {
        case fog::FogVolumeShape::Box:
            for (u32 edge = 0; edge < 4; ++edge) {
                const f32 a = (edge & 1U) != 0U ? 1.0F : -1.0F;
                const f32 b = (edge & 2U) != 0U ? 1.0F : -1.0F;
                const Vec3 s = volume.size;
                line({-s.x, a * s.y, b * s.z}, {s.x, a * s.y, b * s.z});
                line({a * s.x, -s.y, b * s.z}, {a * s.x, s.y, b * s.z});
                line({a * s.x, b * s.y, -s.z}, {a * s.x, b * s.y, s.z});
            }
            break;
        case fog::FogVolumeShape::Sphere:
            circle({}, kX, kY);
            circle({}, kY, kZ);
            circle({}, kZ, kX);
            break;
        case fog::FogVolumeShape::Cylinder:
            circle(up, kX, kZ);
            circle(-up, kX, kZ);
            for (const Vec3 side : {kX, -kX, kZ, -kZ}) {
                line((side * volume.size.x) - up, (side * volume.size.x) + up);
            }
            break;
        case fog::FogVolumeShape::Cone:
            circle({}, kX, kZ);
            for (const Vec3 side : {kX, -kX, kZ, -kZ}) {
                line(side * volume.size.x, up);
            }
            break;
    }
}

AuthoredFogSettings read_fog(const ser::World& world) {
    AuthoredFogSettings settings;
    const u64 fog_type = type_number(world, kFogType);
    const u64 volume_type = type_number(world, kVolumeType);
    if (fog_type == 0 && volume_type == 0) {
        return settings;
    }
    bool found = false;
    for (const ser::WorldNode& node : world.nodes()) {
        if (!node.shown()) {
            continue;
        }
        if (!found && carries(node, fog_type)) {
            const ComponentReader from(world, node, kFogType);
            if (!from.flag("enabled", true)) {
                return AuthoredFogSettings{};
            }
            found = true;
            read_height(from, settings);
        }
        if (carries(node, volume_type)) {
            const ComponentReader from(world, node, kVolumeType);
            if (from.flag("enabled", true)) {
                AuthoredFogVolume volume{node.identity, read_volume(from), read_noise_speed(from)};
                Transform stands;
                (void)ser::world_transform_of(world, node, stands);
                fog_volume_at(stands, volume.volume);
                settings.volumes.push_back(volume);
            }
        }
    }
    return settings;
}

u32 choose_fog_volumes(const AuthoredFogSettings& settings, Vec3 eye, Vec3 forward,
                       fog::FogMedium& out) {
    struct Seen {
        f32 distance;
        const AuthoredFogVolume* volume;
    };
    std::vector<Seen> seen;
    for (const AuthoredFogVolume& authored : settings.volumes) {
        const Vec3 away = authored.volume.centre - eye;
        const f32 reach = reach_of(authored.volume);
        const f32 ahead = dot(away, forward);
        if (ahead > -reach && ahead < settings.max_distance + reach) {
            seen.push_back({length(away) - reach, &authored});
        }
    }
    std::ranges::sort(seen, [](const Seen& a, const Seen& b) {
        return a.distance != b.distance ? a.distance < b.distance
                                        : a.volume->identity < b.volume->identity;
    });
    out.volume_count = math::min(static_cast<u32>(seen.size()), fog::kMaxFogVolumes);
    for (u32 index = 0; index < out.volume_count; ++index) {
        out.volumes[index] = seen[index].volume->volume;
    }
    return static_cast<u32>(seen.size()) - out.volume_count;
}

Status AuthoredFog::update(const ser::World& world, f64 seconds, const WorldWind& wind,
                           rhi::Format color, rendering::TemporalFramework& temporal) noexcept {
    settings_ = read_fog(world);
    drift_fog(settings_, seconds, wind);
    left_out_ = 0;
    active_ = settings_.present() && fog::FogPass::supported(*device_);
    if (!active_) {
        return ok();
    }
    if (Status made = make_pass(temporal); !made) {
        active_ = false;
        return made;
    }
    pass_->set_far_plane(settings_.max_distance);
    if (backdrop_ == nullptr) {
        auto backdrop = std::make_unique<fog::FogBackdrop>();
        if (Status made = backdrop->create(*device_, color, rhi::Format::D32Sfloat); !made) {
            active_ = false;
            return made;
        }
        backdrop_ = std::move(backdrop);
    }
    return ok();
}

Status AuthoredFog::make_pass(rendering::TemporalFramework& temporal) noexcept {
    const QualityLevel level = level_for(settings_.quality, *device_);
    if (pass_ != nullptr && made_for_ == level) {
        return ok();
    }
    fog::FogPassDescription description;
    description.settings = fog::fog_settings_for(level, settings_.max_distance);
    if (!consumer_.valid()) {
        // Not one that needs the projection jittered: its samples are the volume's own.
        auto registered = temporal.register_consumer("volumetric fog", false);
        if (!registered) {
            return make_unexpected(registered.error());
        }
        consumer_ = *registered;
    }
    description.temporal = &temporal;
    description.consumer = consumer_;
    auto pass = std::make_unique<fog::FogPass>();
    if (Status made = pass->create(*allocator_, *device_, description); !made) {
        return made;
    }
    pass_ = std::move(pass);
    made_for_ = level;
    return ok();
}

Status AuthoredFog::attach(rendering::RenderGraph& graph, const fog::FogView& view,
                           const fog::FogLight& light, const fog::FogShadow& shadow,
                           rendering::ResourceId shadow_map, rendering::ResourceId lamp_shadows,
                           const rendering::assembly::FrameAssembly& assembly,
                           rendering::ResourceId& target,
                           rendering::FrameStageDeclaration& stage) noexcept {
    fog::FogMedium medium;
    medium.height = settings_.height;
    left_out_ = choose_fog_volumes(settings_, view.world_offset + view.eye, view.forward, medium);
    pass_->set_medium(medium);
    frame_ = fog::FogFrame{};
    frame_.view = view;
    frame_.light = light;
    frame_.shadow = shadow;
    frame_.shadow_resource = shadow_map;
    frame_.lamp_shadows = lamp_shadows;
    if (Status set = pass_->set_frame(frame_); !set) {
        return set;
    }
    assembly_ = &assembly;
    target_ = pass_->import_target(graph);
    target = target_;
    stage = pass_->stage();
    return ok();
}

Status AuthoredFog::light_by(const AuthoredGi* gi) noexcept {
    if (gi == nullptr || !active_) {
        bounced_.clear();
        return ok();
    }
    // A player who gets to see more of a world is lit by more of it, and the grid lies over that.
    if (bounced_.empty() || gi_system_ != gi->system || gi_generation_ != gi->generation ||
        !gi_bounds_.contains(gi->bounds)) {
        gi_system_ = gi->system;
        gi_generation_ = gi->generation;
        gi_frame_ = gi->frame;
        gi_bounds_ = gi->bounds;
        return bounced_.build(*gi->system, gi->bounds, {});
    }
    // A frame drawn again is of the same moment.
    if (gi_frame_ != gi->frame) {
        gi_frame_ = gi->frame;
        bounced_.update(*gi->system);
    }
    return ok();
}

Status AuthoredFog::relight(const fog::FogLight& light, const fog::FogLampBuffers& lamps) noexcept {
    frame_.light = light;
    frame_.lamp_buffers = lamps;
    fog::FogIndirect grid;
    if (!bounced_.empty()) {
        grid.origin = bounced_.origin();
        grid.spacing = bounced_.spacing();
        for (u32 axis = 0; axis < 3; ++axis) {
            grid.dimensions[axis] = bounced_.dimension(axis);
        }
        grid.radiance = bounced_.light(light.ambient_radiance);
        frame_.light.indirect = &grid;
    }
    const Status set = pass_->set_frame(frame_);
    // The lamps are the caller's and the grid is this call's, and neither is read after this.
    frame_.light.lamps = nullptr;
    frame_.light.indirect = nullptr;
    return set;
}

void AuthoredFog::cover(rendering::FramePassCallback& sky) noexcept {
    sky_ = sky;
    sky_reads_.assign(sky.reads.begin(), sky.reads.end());
    sky_reads_.push_back({target_, rhi::Access::FragmentSampledRead});
    sky.record = &AuthoredFog::record_backdrop;
    sky.user = this;
    sky.reads = {sky_reads_.data(), sky_reads_.size()};
}

void AuthoredFog::record_backdrop(const rendering::PassContext& context, void* user) noexcept {
    const auto& self = *static_cast<const AuthoredFog*>(user);
    if (self.sky_.record != nullptr) {
        self.sky_.record(context, self.sky_.user);
    }
    const auto& resources = self.assembly_->resources();
    // A picture whose sky has no fog in front of it is still a picture: nothing here stops a frame.
    (void)self.backdrop_->record(
        *context.commands, {context.executor->view(resources.color),
                            context.executor->view(resources.depth), self.pass_->target_view(),
                            self.assembly_->render_width(), self.assembly_->render_height()});
}

}  // namespace cy::sample::editor_window
