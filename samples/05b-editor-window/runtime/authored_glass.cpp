// SPDX-License-Identifier: MIT
// See-through imported models in the authored frame: which draws they are, what they reflect and
// what their pass reads. The drawing is `cy::rendering::model::ModelSurface`'s.
//
// NOTHING OF THIS RUNS until a material that is loaded asks to be seen through.

#include <algorithm>
#include <vector>

#include "authored_frame.h"

namespace cy::sample::editor_window {

namespace model = cy::rendering::model;

namespace {

/// How much of the light from above comes back from the ground below.
constexpr f32 kGroundShare = 0.25F;

}  // namespace

void AuthoredFrame::see_through_surfaces(std::vector<rendering::DrawSurface>& surfaces) const {
    const usize count = surfaces.size();
    for (usize index = 0; index < count; ++index) {
        const u32 material = surfaces[index].material;
        if (model_surface_.see_through(material) == model::SeeThrough::None) {
            continue;
        }
        if (model_surface_.casts_when_opaque(material)) {
            rendering::DrawSurface caster = surfaces[index];
            caster.set_flags |= render::kInstanceShadowOnly;
            surfaces.push_back(caster);
        }
        surfaces[index].blend = render::BlendMode::Translucent;
    }
}

bool AuthoredFrame::seen_through(const std::vector<u32>& materials) const noexcept {
    return model_surface_.sees_through() && !materials.empty() &&
           std::ranges::all_of(materials, [this](u32 material) {
               return model_surface_.see_through(material) != model::SeeThrough::None;
           });
}

void AuthoredFrame::attach_glass(rendering::assembly::FrameSinks& sinks) noexcept {
    if (!model_surface_.sees_through()) {
        return;
    }
    // It is lit by all that the opaque pass is.
    rendering::FramePassCallback& pass =
        sinks.passes[static_cast<usize>(rendering::FramePassKind::Transparent)];
    pass.reads = sinks.passes[static_cast<usize>(rendering::FramePassKind::Opaque)].reads;
    if (!glass_timer_.created()) {
        glass_timer_.create(*device_, "editor see-through timestamps", 2, 0);
    }
    if (glass_timer_.created() && pass.record != nullptr) {
        glass_timer_.advance();
        glass_pass_ = pass;
        pass.record = &AuthoredFrame::record_glass;
        pass.user = this;
    }
}

void AuthoredFrame::record_glass(const rendering::PassContext& context, void* user) noexcept {
    auto& frame = *static_cast<AuthoredFrame*>(user);
    frame.glass_timer_.reset(*context.commands);
    frame.glass_timer_.stamp(*context.commands, 0);
    frame.glass_pass_.record(context, frame.glass_pass_.user);
    frame.glass_timer_.stamp(*context.commands, 1);
    frame.glass_timer_.complete();
}

f64 AuthoredFrame::glass_device_ms() const noexcept {
    u64 stamps[2] = {};
    const bool timed =
        glass_timer_.created() && glass_timer_.read(Span<u64>(stamps)) && stamps[1] >= stamps[0];
    return timed ? static_cast<f64>(stamps[1] - stamps[0]) / 1.0e6 : 0.0;
}

void AuthoredFrame::surround_glass(bool editor_lighting) noexcept {
    if (!model_surface_.sees_through()) {
        return;
    }
    // The sky in the picture where there is one, and otherwise the light that the surfaces get.
    const Vec3 ambient = ambient_radiance(editor_lighting);
    model::Surroundings about{ambient, ambient, ambient * kGroundShare};
    if (drawn_sky_ != Vec3{}) {
        about.zenith = drawn_zenith_;
        about.horizon = drawn_horizon_;
        about.ground = drawn_sky_ * kGroundShare;
    }
    model_surface_.surround(about);
}

}  // namespace cy::sample::editor_window
