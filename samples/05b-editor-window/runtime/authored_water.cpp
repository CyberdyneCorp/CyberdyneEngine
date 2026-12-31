// SPDX-License-Identifier: MIT
// The lakes and rivers in the authored frame: when they are read, chosen and drawn, and what sky
// they show. The drawing is `WaterBodies`'.

#include "authored_frame.h"
#include "ocean_preview.h"
#include "water_bodies.h"

namespace cy::sample::editor_window {
namespace {

/// How much of the light from above comes back from the ground below.
constexpr f32 kGroundShare = 0.25F;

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

Status AuthoredFrame::attach_waters(const Frustum& frustum, Vec3 eye,
                                    rendering::assembly::FrameSinks& sinks) noexcept {
    if (waters_ == nullptr) {
        return ok();
    }
    if (Status chosen = waters_->choose(frustum, eye, assembly_.description()); !chosen) {
        return chosen;
    }
    if (waters_->drawn()) {
        waters_->attach(sinks);
    }
    return ok();
}

Status AuthoredFrame::prepare_waters(const rendering::pipeline::FrameUpload& data, Vec3 forward,
                                     bool editor_lighting) noexcept {
    if (waters_ == nullptr || !waters_->drawn()) {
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
    return waters_->prepare(data, sky, lights_.span(), field_camera_);
}

}  // namespace cy::sample::editor_window
