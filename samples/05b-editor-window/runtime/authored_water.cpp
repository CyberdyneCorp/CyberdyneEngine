// SPDX-License-Identifier: MIT
// The lakes and rivers in the authored frame: when they are read, chosen and drawn, and what sky
// they show. The drawing is `WaterBodies`'.

#include "authored_frame.h"
#include "ocean_preview.h"
#include "under_water_pass.h"
#include "water_bodies.h"

#include <cy/scene/serialization/component_reader.h>
#include <cy/water/shading.h>

#include <algorithm>
#include <utility>

namespace cy::sample::editor_window {
namespace {

/// How much of the light from above comes back from the ground below.
constexpr f32 kGroundShare = 0.25F;

/// Whether the world's Ocean says that one can look under it. A world from before one could does
/// not, and is drawn as it was.
[[nodiscard]] bool sees_under_ocean(const scene::serialization::World& world) noexcept {
    return std::ranges::any_of(world.nodes().span(), [&world](const auto& node) {
        return node.live && scene::serialization::ComponentReader(world, node, "Ocean")
                                .flag("underwater_view", false);
    });
}

/// Give `params` other water than they were made of.
void fill_with(world::WaterParams& params, const water::WaterOptics& optics) noexcept {
    const auto put = [](f32(&out)[4], Vec3 of) {
        out[0] = of.x;
        out[1] = of.y;
        out[2] = of.z;
    };
    put(params.extinction, optics.absorption + optics.scattering);
    put(params.in_scatter, water::water_in_scatter(optics, 1.0e6F));
}

}  // namespace

void AuthoredFrame::read_waters(const scene::serialization::World& world, f64 seconds) {
    if (waters_ == nullptr) {
        if (read_lakes(world).empty() && read_rivers(world).empty()) {
            return;
        }
        waters_ = std::make_unique<WaterBodies>(*device_);
    }
    std::optional<f32> sea_level;
    if (ocean_enabled_) {
        sea_level = static_cast<f32>(ocean_->actor.params.sea_level);
    }
    waters_->read(world, world_wind_.settings(), sea_level, seconds);
    std::vector<f32> said;
    waters_->append_to(said);
    if (!said.empty()) {
        sign_object(said.data(), said.size() * sizeof(f32));
    }
}

Status AuthoredFrame::enter_water(const scene::serialization::World& world,
                                  const first_light::Camera& camera, f32 fov_y_radians) noexcept {
    in_water_.reset();
    if (waters_ == nullptr && !ocean_enabled_) {
        return ok();
    }
    const Vec3 eye{static_cast<f32>(camera.position[0]), static_cast<f32>(camera.position[1]),
                   static_cast<f32>(camera.position[2])};
    const Glass glass = glass_of(look_at(Vec3{}, camera.forward, camera.up), fov_y_radians,
                                 static_cast<f32>(width_) / static_cast<f32>(height_),
                                 camera.near_plane > 0.0F ? camera.near_plane : 0.1F);
    // How much of what is seen is in lakes and rivers, and not in the ocean under them.
    f32 inland = 0.0F;
    if (waters_ != nullptr) {
        if (auto around = water_around(waters_->bodies(), eye, glass)) {
            in_water_ = InWater{.body = around->body,
                                .surface = around->surface,
                                .beyond = around->surface,
                                .about = std::move(around->about),
                                .wholly = around->sunk == Sunk::Wholly,
                                .optics = around->optics,
                                .mixed = around->mixed,
                                .glass = glass};
            inland = around->share;
        }
    }
    if (!ocean_enabled_ || !sees_under_ocean(world)) {
        return ok();
    }
    const SurfaceThere level{
        .height = static_cast<f32>(ocean_->actor.params.sea_level - camera.position[1])};
    const water::WaterOptics sea = ocean_->actor.material.optics();
    water::WaterOptics optics = sea;
    if (in_water_) {
        InWater& in = *in_water_;
        inland = in.surface.height <= level.height ? 0.0F : inland;
        optics = inland > 0.0F ? mix_waters(sea, in.optics, inland) : sea;
        if (inland >= kMostlyThere) {
            if (inland < 1.0F && level.height > 0.0F) {
                in.optics = optics;
                in.mixed = true;
            }
            return ok();
        }
    }
    // Its waves are made with the frame. Until then: the most that they can be.
    const auto waves = ocean_->highest_wave();
    if (!waves) {
        return make_unexpected(waves.error());
    }
    const SurfaceThere highest{.height = level.height + *waves};
    const SurfaceThere lowest{.height = level.height - *waves};
    if (how_sunk(highest, glass) != Sunk::Not) {
        in_water_.emplace();
        in_water_->ocean = true;
        in_water_->surface = level;
        in_water_->beyond = level;
        in_water_->wholly = how_sunk(lowest, glass) == Sunk::Wholly;
        in_water_->optics = optics;
        in_water_->mixed = inland > 0.0F;
        in_water_->glass = glass;
    }
    return ok();
}

Status AuthoredFrame::attach_waters(const Frustum& frustum, Vec3 eye,
                                    rendering::assembly::FrameSinks& sinks) noexcept {
    if (waters_ != nullptr) {
        if (Status chosen = waters_->choose(frustum, eye, assembly_.description()); !chosen) {
            return chosen;
        }
        if (waters_->drawn()) {
            waters_->attach(sinks);
        }
    }
    if (!in_water_) {
        return ok();
    }
    if (under_water_ == nullptr) {
        under_water_ = std::make_unique<UnderWater>(*device_);
    }
    return under_water_->attach(sinks, in_water_->wholly, ocean_enabled_ ? ocean_.get() : nullptr,
                                assembly_.description());
}

void AuthoredFrame::surround_waters(rendering::ResourceId fog,
                                    rendering::ResourceId shadow_map) noexcept {
    if (waters_ != nullptr) {
        waters_->see_through(fog);
        waters_->shade_by(fog_shadow(), shadow_map);
    }
    if (in_water_) {
        under_water_->see_through(fog);
        under_water_->shade_by(fog_shadow(), shadow_map);
    }
}

Status AuthoredFrame::prepare_waters(const rendering::pipeline::FrameUpload& data, Vec3 forward,
                                     bool editor_lighting) noexcept {
    const bool drawn = waters_ != nullptr && waters_->drawn();
    if (!drawn && !in_water_) {
        return ok();
    }
    // The sky in the picture where there is one, and otherwise the light that the surfaces get.
    const Vec3 ambient = ambient_radiance(editor_lighting);
    ReflectedSky sky{ambient, ambient, ambient * kGroundShare};
    if (drawn_sky_ != Vec3{}) {
        sky = {drawn_zenith_, drawn_horizon_, drawn_sky_ * kGroundShare};
    } else if (ocean_enabled_) {
        sky.zenith = assembly_.sky().sample(Vec3{0.0F, 1.0F, 0.0F});
        sky.horizon = assembly_.sky().sample(normalize(Vec3{forward.x, 0.04F, forward.z}));
        sky.ground = (sky.zenith + sky.horizon) * (0.5F * kGroundShare);
    }
    if (drawn) {
        if (Status prepared = waters_->prepare(data, sky, lights_.span(), field_camera_);
            !prepared) {
            return prepared;
        }
    }
    return in_water_ ? prepare_under_water(*in_water_, data, sky) : ok();
}

Status AuthoredFrame::prepare_under_water(InWater& in, const rendering::pipeline::FrameUpload& data,
                                          const ReflectedSky& sky) noexcept {
    UnderWater::Water water;
    water.optics = in.optics;
    water.surface = in.surface;
    water.inland = !in.ocean;
    const world::WaterView view = water_view(data, field_camera_, assembly_.render_width(),
                                             assembly_.render_height(), water.push);
    light_water(water.push, data, lights_.span());
    if (in.ocean) {
        SurfaceNear about = ocean_->surface_about_eye(reach_of(in.glass));
        const Sunk sunk = how_sunk(about, in.glass);
        if (sunk == Sunk::Not) {
            under_water_->stay_dry();
            in_water_.reset();  // `in` with it.
            return ok();
        }
        water.surface = about.there.value_or(in.surface);
        in.surface = water.surface;
        // Its waves may have been enough to rise over all of the picture, and then no more is drawn
        // of it from above.
        in.wholly = sunk == Sunk::Wholly;
        ocean_->covered = in.wholly;
        in.about = std::move(about.corners);
        water.params = ocean_->drawn_with();
        if (in.mixed) {
            fill_with(water.params, in.optics);
        }
        reflect_sky(water.params, sky);
        water.mesh = ocean_->mesh();
        water.wholly = in.wholly;
        return under_water_->prepare(water, in.about);
    }
    const WaterBody& body = waters_->bodies()[in.body];
    const auto params = waters_->parameters(body, view, sky);
    if (!params) {
        return make_unexpected(params.error());
    }
    const auto mesh = under_water_->put_mesh(
        body, Vec3{static_cast<f32>(field_camera_.x), static_cast<f32>(field_camera_.y),
                   static_cast<f32>(field_camera_.z)});
    if (!mesh) {
        return make_unexpected(mesh.error());
    }
    water.params = *params;
    if (in.mixed) {
        fill_with(water.params, in.optics);
    }
    water.mesh = *mesh;
    water.wholly = in.wholly;
    return under_water_->prepare(water, in.about);
}

Status AuthoredFrame::waters_recorded() const noexcept {
    if (waters_ != nullptr && !waters_->recorded) {
        return waters_->recorded;
    }
    return under_water_ != nullptr ? under_water_->recorded : ok();
}

}  // namespace cy::sample::editor_window
