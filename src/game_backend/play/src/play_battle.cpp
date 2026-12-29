// SPDX-License-Identifier: MIT
#include "play_battle.h"

#include <cy/abi/host.h>
#include <cy/core/math/transform.h>

#include <algorithm>
#include <utility>

namespace cy::game_backend {
namespace {

/// Metres from one's top to its bar.
constexpr f32 kAbove = 0.35F;
/// A bar's thickness, in heights of the window, and its least width, in thicknesses.
constexpr f32 kThick = 1.0F / 216.0F;
constexpr f32 kLeast = 5.0F;
/// A person's is wider than they are, or it could not be read.
constexpr f32 kLeastMetres = 1.1F;

}  // namespace

void gather_shots(const CombatAdapter& combat, gameplay::PlaySession& session,
                  const scene::serialization::World& authored, const PlayFog& fog,
                  std::vector<PlayPicture::Flown>& out) {
    out.clear();
    // A game shoots few kinds of things, and each is looked up once.
    struct Look {
        CyEntity entity = 0;
        u64 node = 0;
        Vec3 scale;
    };
    std::vector<Look> looks;
    const auto look_of = [&](CyEntity entity) {
        const auto known = std::ranges::find(looks, entity, &Look::entity);
        if (known != looks.end()) {
            return *known;
        }
        const u32 row = session.row_of(abi::from_abi(entity));
        const scene::Node node = session.tree()->node(abi::from_abi(entity));
        Look made{.entity = entity, .node = 0, .scale = {}};
        if (row < authored.nodes().size() && node.valid()) {
            made.node = authored.nodes()[row].identity;
            made.scale = node.world_transform().scale;
        }
        looks.push_back(made);
        return made;
    };
    for (u32 index = 0; index < combat.shot_count(); ++index) {
        const CombatAdapter::Flight shot = combat.flight(index);
        const Look look = shot.look != 0 ? look_of(shot.look) : Look{};
        if (look.node == 0 || fog.covers(shot.position)) {
            continue;
        }
        Transform placed;
        placed.translation = shot.position;
        placed.rotation = Quat::look_rotation(shot.along, Vec3{0.0F, 1.0F, 0.0F});
        placed.scale = look.scale;
        out.push_back({shot.number, look.node, placed.to_matrix()});
    }
}

Status BattleBars::gather(const CombatAdapter& combat, CameraAdapter& camera,
                          const PlayMarks& marks, ecs::World& world, const PlayFog& fog) noexcept {
    bars_.clear();
    points_.clear();
    CyCamera eye{};
    CyCameraView view{};
    if (camera.active(eye) != CY_RESULT_OK || camera.view(eye, view) != CY_RESULT_OK) {
        return ok();
    }
    if (Status read = marks.read(world, marked_); !read) {
        return read;
    }
    const Quat turned{view.pose.rotation[0], view.pose.rotation[1], view.pose.rotation[2],
                      view.pose.rotation[3]};
    const Vec3 right = turned * Vec3{1.0F, 0.0F, 0.0F};
    for (u32 index = 0; index < combat.count(); ++index) {
        CombatAdapter::Bar bar;
        const CyEntity entity = combat.entity(index);
        if (!combat.bar(index, bar) || fog.hides(entity) ||
            (bar.left >= 1.0F && marked_.find(entity) == nullptr)) {
            continue;
        }
        const Vec3 middle = bar.position + Vec3{0.0F, bar.height + kAbove, 0.0F};
        const Vec3 end = middle + (right * (std::max(bar.width, kLeastMetres) * 0.5F));
        for (const f32 value : {middle.x, middle.y, middle.z, end.x, end.y, end.z}) {
            if (Status kept = points_.push_back(value); !kept) {
                return kept;
            }
        }
        bars_.push_back(WorldBar{.middle = {}, .size = {}, .left = bar.left, .colour = bar.colour});
    }
    if (bars_.empty()) {
        return ok();
    }
    if (Status room = screen_.resize(bars_.size() * 2U); !room) {
        return room;
    }
    if (camera.world_to_screen(eye, points_.span(), screen_.span()) != CY_RESULT_OK) {
        bars_.clear();
        return ok();
    }
    const f32 thick = std::max(3.0F, view.viewport[3] * kThick);
    usize kept = 0;
    for (usize index = 0; index < bars_.size(); ++index) {
        const CyScreenPoint& middle = screen_[index * 2U];
        const CyScreenPoint& end = screen_[(index * 2U) + 1U];
        if ((middle.flags & CY_SCREEN_POINT_ON_SCREEN) == 0U) {
            continue;
        }
        WorldBar bar = bars_[index];
        bar.middle = Vec2{middle.position[0], middle.position[1]};
        bar.size =
            Vec2{std::max((end.position[0] - middle.position[0]) * 2.0F, thick * kLeast), thick};
        bars_[kept++] = bar;
    }
    bars_.resize(kept);
    return ok();
}

}  // namespace cy::game_backend
