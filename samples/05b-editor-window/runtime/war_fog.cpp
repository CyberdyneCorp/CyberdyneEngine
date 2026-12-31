// SPDX-License-Identifier: MIT
#include "war_fog.h"

#include <algorithm>
#include <new>

namespace cy::sample::editor_window {
namespace {

namespace fow = rendering::fog_of_war;

/// Land nobody has been to is a dim, blue haze that its hills and woods show through. A seventh of
/// its light, where explored land keeps nearly half and a little of its colour.
constexpr Vec3 kUnexploredTint{0.14F, 0.17F, 0.23F};

[[nodiscard]] f32 metres(i64 raw) noexcept {
    return static_cast<f32>(static_cast<f64>(raw) / static_cast<f64>(gameplay::fog::kOneMetreRaw));
}

}  // namespace

void WarFog::show(const gameplay::fog::FogOfWar* fog, gameplay::TeamId team) noexcept {
    fog_ = team != gameplay::kNoTeam && fog != nullptr && fog->created() ? fog : nullptr;
    team_ = team;
}

Status WarFog::create(const OverlayTarget& target) noexcept {
    target_ = target;
    // Without it whom a side does not see is still not drawn, over ground that is all lit.
    supported_ = fow::FogOfWarPass::supported(*target.device);
    return ok();
}

Status WarFog::fit() noexcept {
    const u32 width = fog_->width();
    const u32 height = fog_->height();
    if (pass_ != nullptr && pass_->description().grid_width == width &&
        pass_->description().grid_height == height) {
        return ok();
    }
    faded_ = nullptr;
    pass_.reset(new (std::nothrow) fow::FogOfWarPass());
    if (pass_ == nullptr) {
        return fail(ErrorCode::OutOfMemory, "cannot allocate the fog of war");
    }
    fow::FogOfWarPassDescription description;
    description.width = target_.width;
    description.height = target_.height;
    description.grid_width = width;
    description.grid_height = height;
    Status made = pass_->create(*allocator_, *target_.device, description);
    made = made ? field_.create(width, height) : made;
    made = made ? states_.resize(usize{width} * height) : made;
    if (!made) {
        pass_.reset();
    }
    return made;
}

Status WarFog::look(const OverlayView& view) noexcept {
    drawn_ = false;
    const f32 passed = std::max(view.seconds - seconds_, 0.0F);
    seconds_ = view.seconds;
    if (!supported_ || fog_ == nullptr) {
        faded_ = nullptr;
        return ok();
    }
    if (Status ready = fit(); !ready) {
        return ready;
    }
    if (Status written = fog_->write_states(team_, states_.span()); !written) {
        return written;
    }
    if (Status set = field_.set_states(states_.span()); !set) {
        return set;
    }
    if (faded_ == fog_ && faded_team_ == team_) {
        field_.advance(passed);
    } else {
        field_.snap();
        faded_ = fog_;
        faded_team_ = team_;
    }
    const gameplay::fog::FogGridDescription& grid = fog_->description();
    fow::FogOfWarFrame frame;
    frame.view = {view.projection, view.relative_view, view.eye};
    frame.placement = {metres(grid.origin_x_raw), metres(grid.origin_z_raw),
                       metres(grid.cell_size_raw)};
    frame.style.unexplored_tint = kUnexploredTint;
    frame.field = &field_;
    if (Status set = pass_->set_frame(frame); !set) {
        return set;
    }
    drawn_ = true;
    return ok();
}

Status WarFog::declare(const rendering::pipeline::FrameRecorder& /*recorder*/,
                       Span<const rendering::ResourceId> /*skinned*/,
                       rendering::assembly::FrameSinks& sinks) noexcept {
    if (drawn_) {
        sinks.fog_of_war = pass_->stage();
    }
    return ok();
}

}  // namespace cy::sample::editor_window
