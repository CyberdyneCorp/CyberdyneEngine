// SPDX-License-Identifier: MIT
// See authored_lens.h.

#include "authored_lens.h"

#include "authored_fields.h"

#include <algorithm>
#include <cmath>
#include <new>

namespace cy::sample::effects {
namespace {

using rendering::depth_of_field::DepthOfFieldPass;
using rendering::depth_of_field::DofSettings;
using rendering::depth_of_field::DofView;
using rendering::motion_blur::MotionBlurPass;
using rendering::motion_blur::MotionBlurSettings;
using rendering::motion_blur::MotionBlurView;

constexpr FieldRange kDistances{0.1F, 10000.0F};
constexpr FieldRange kBlurs{0.0F, 3.0F};
/// The largest blur over that of what is infinitely far: what is nearer than the focus grows
/// without a bound. It is what the gather costs.
constexpr f32 kNearest = 1.5F;
/// A gather's samples lie at most so many texels apart.
constexpr u32 kRings = 12;
/// The longest streak, as a radius in pixels of a picture of 1080 lines.
constexpr u32 kStreak = 24;
constexpr u32 kStreakLines = 1080;

[[nodiscard]] Mat4 stands_at(Vec3 place) noexcept {
    Mat4 out = Mat4::identity();
    out.at(0, 3) = place.x;
    out.at(1, 3) = place.y;
    out.at(2, 3) = place.z;
    return out;
}

}  // namespace

const WorldNode* camera_node(const World& world, u64 identity) noexcept {
    for (const WorldNode& node : world.nodes()) {
        const ComponentReader from(world, node, "Camera");
        if (node.live && from.present() && from.flag("enabled", true) &&
            (identity == 0 || identity == node.identity)) {
            return &node;
        }
    }
    return nullptr;
}

AuthoredLensSettings read_lens(const World& world, std::optional<u64> camera) {
    AuthoredLensSettings out;
    if (!camera || (!declares(world, "DepthOfField") && !declares(world, "MotionBlur"))) {
        return out;
    }
    const WorldNode* const node = camera_node(world, *camera);
    if (node == nullptr) {
        return out;
    }
    if (const ComponentReader from(world, *node, "DepthOfField"); from.present()) {
        out.focus.distance = number(from, "focus_distance", out.focus.distance, kDistances);
        out.focus.blur = number(from, "blur", out.focus.blur, kBlurs);
        out.focus.authored = from.flag("enabled", true) && out.focus.blur > 0.0F;
    }
    if (const ComponentReader from(world, *node, "MotionBlur"); from.present()) {
        out.motion.amount = number(from, "amount", out.motion.amount, FieldRange{});
        out.motion.camera = number(from, "camera", out.motion.camera, FieldRange{});
        out.motion.authored = from.flag("enabled", true) && out.motion.amount > 0.0F;
    }
    return out;
}

DofSettings AuthoredFocusSettings::lens() const noexcept {
    DofSettings out;
    out.max_rings = kRings;
    out.max_radius_fraction = blur * 0.01F * kNearest;
    // Any lens will do that can focus there, scaled to give this blur.
    out.lens.focal_length_mm = 24.0F;
    out.lens.focus_distance = distance;
    const f32 focal = out.lens.focal_length_mm * 0.001F;
    const f32 sensor = out.lens.sensor_height_mm * 0.001F;
    // A diameter over the sensor's height, for infinity.
    const f32 physical = focal / out.lens.aperture * (focal / (distance - focal)) / sensor;
    out.lens.artistic_scale = blur * 0.01F * 2.0F / physical;
    return out;
}

MotionBlurSettings AuthoredMotionSettings::shutter(u32 height) const noexcept {
    MotionBlurSettings out;
    out.shutter_angle_degrees = 360.0F * amount;
    out.camera_scale = camera;
    out.max_radius_pixels = std::max(kStreak * height / kStreakLines, 1U);
    return out;
}

Status AuthoredLens::prepare(EffectExtent output, bool motion_vectors) noexcept {
    if (!(extent_ == output)) {
        focus_pass_.reset();
        motion_pass_.reset();
        extent_ = output;
    }
    focuses_ = settings_.focus.authored && DepthOfFieldPass::supported(*device_);
    if (focuses_ && focus_pass_ == nullptr) {
        std::unique_ptr<DepthOfFieldPass> made(new (std::nothrow) DepthOfFieldPass());
        if (made == nullptr) {
            return fail(ErrorCode::OutOfMemory, "cannot allocate a camera's depth of field");
        }
        if (Status ready = made->create(*device_, {output.width, output.height}); !ready) {
            return ready;
        }
        focus_pass_ = std::move(made);
    }
    blurs_ = settings_.motion.authored && motion_vectors && MotionBlurPass::supported(*device_);
    if (blurs_ && motion_pass_ == nullptr) {
        std::unique_ptr<MotionBlurPass> made(new (std::nothrow) MotionBlurPass());
        if (made == nullptr) {
            return fail(ErrorCode::OutOfMemory, "cannot allocate a camera's motion blur");
        }
        rendering::motion_blur::MotionBlurPassDescription description;
        description.width = output.width;
        description.height = output.height;
        if (Status ready = made->create(*allocator_, *device_, description); !ready) {
            return ready;
        }
        motion_pass_ = std::move(made);
    }
    return ok();
}

MotionBlurView AuthoredLens::motion_of(const EffectView& seen,
                                       const EffectView& before) const noexcept {
    MotionBlurView out;
    out.width = extent_.width;
    out.height = extent_.height;
    out.projection = seen.projection;
    out.relative_to_clip = seen.projection * seen.relative_to_view;
    // About where the camera is now, which is where the frame has its origin.
    out.previous_relative_to_clip =
        before.projection * before.relative_to_view * stands_at(seen.eye - before.eye);
    return out;
}

Status AuthoredLens::attach(rendering::assembly::FrameAssembly& assembly,
                            rendering::RenderGraph& graph, rendering::assembly::AssemblyView& view,
                            const EffectView& seen) noexcept {
    assembly.set_depth_of_field(focuses_);
    assembly.set_motion_blur(blurs_);
    if (focuses_) {
        focus_pass_->set_settings(settings_.focus.lens());
        if (Status set = focus_pass_->set_view({seen.projection, extent_.width, extent_.height});
            !set) {
            return set;
        }
    }
    if (blurs_) {
        // The first picture and one after a cut have no motion: what the frame wrote for theirs is
        // measured from a view that is not the one before.
        const bool moves = before_ && !view.cut;
        AuthoredMotionSettings motion = settings_.motion;
        motion.amount = moves ? motion.amount : 0.0F;
        motion_pass_->set_settings(motion.shutter(extent_.height));
        if (Status set = motion_pass_->set_view(motion_of(seen, moves ? *before_ : seen)); !set) {
            return set;
        }
        view.motion_blur = motion_pass_->import_target(graph);
        before_ = seen;
    } else {
        before_.reset();
    }
    return ok();
}

void AuthoredLens::declare(rendering::assembly::FrameSinks& sinks) noexcept {
    if (focuses_) {
        sinks.depth_of_field = focus_pass_->stage();
    }
    if (blurs_) {
        sinks.motion_blur = motion_pass_->stage();
    }
}

}  // namespace cy::sample::effects
