// SPDX-License-Identifier: MIT
// The part of the `navigation` adapter that fights need: who leaves the way without leaving the
// group, and whose step stops at whom. See include/cy/game_backend/navigation_backend.h.

#include <cy/game_backend/navigation_backend.h>

#include <algorithm>
#include <cmath>
#include <utility>

#include "navigation_agents.h"

namespace cy::game_backend {
namespace {

using navigation::NavAgent;
using navigation::NavPathStatus;

/// How often a step is turned along another enemy before it is given up.
constexpr u32 kTurns = 3;
/// How much nearer than touching two bodies may come by rounding, in metres.
constexpr f32 kHairsBreadth = 1e-4F;
/// How far beside the mesh is still on it; and how far a step that leaves it may be led back.
constexpr Vec3 kOnMesh{0.01F, 4.0F, 0.01F};
constexpr Vec3 kLedBack{0.5F, 4.0F, 0.5F};

[[nodiscard]] Vec3 level(Vec3 v) noexcept {
    return Vec3{v.x, 0.0F, v.z};
}

}  // namespace

// --- What the fights ask for
// -----------------------------------------------------------------------

bool NavigationAdapter::body(CyEntity entity, Body& out) const noexcept {
    const Agent* agent = find_agent(entity);
    const auto* component =
        agent != nullptr ? world_->get<NavAgent>(ecs::Entity::from_bits(entity), components_.agent)
                         : nullptr;
    if (component == nullptr) {
        return false;
    }
    out = Body{component->position, component->avoidance.radius, component->status, agent->away,
               agent->partial};
    return true;
}

void NavigationAdapter::set_side(CyEntity entity, u32 side) noexcept {
    if (Agent* agent = find_agent(entity); agent != nullptr) {
        agent->side = side;
    }
}

void NavigationAdapter::pursue(CyEntity entity, Vec3 point, bool returns) noexcept {
    if (Agent* agent = find_agent(entity); agent != nullptr) {
        agent->errand = Errand::Pursue;
        agent->errand_point = point;
        agent->returns = returns;
    }
}

void NavigationAdapter::stand_by(CyEntity entity, bool returns) noexcept {
    if (Agent* agent = find_agent(entity); agent != nullptr) {
        agent->errand = Errand::Stand;
        agent->returns = returns;
    }
}

void NavigationAdapter::go_on(CyEntity entity) noexcept {
    if (Agent* agent = find_agent(entity); agent != nullptr) {
        agent->errand = Errand::GoOn;
    }
}

void NavigationAdapter::retire(CyEntity entity) noexcept {
    if (const Agent* agent = find_agent(entity); agent != nullptr) {
        remove_agent(static_cast<usize>(agent - agents_.begin()));
    }
}

// --- Off the way and back
// --------------------------------------------------------------------------

void NavigationAdapter::apply_errands(u32 tick) noexcept {
    for (Agent& agent : agents_.span()) {
        const Errand errand = std::exchange(agent.errand, Errand::None);
        if (errand == Errand::None) {
            continue;
        }
        NavAgent& component = component_of(agent);
        if (errand == Errand::Pursue) {
            begin_pursuit(agent, component, tick);
        } else if (errand == Errand::GoOn) {
            take_up_way(agent, component);
        } else if (!agent.away || component.status != NavPathStatus::Idle) {
            step_aside(agent, component);
            drop_path(agent, component);
            component.status = NavPathStatus::Idle;
            component.target = component.position;
        }
    }
}

void NavigationAdapter::step_aside(Agent& agent, const NavAgent& component) noexcept {
    if (!agent.away) {
        agent.place = component.target;
        agent.nearest = math::kInfinity;
        agent.stalled = 0.0F;
    }
    agent.away = true;
    agent.stood_with = 0;
    if (!agent.returns) {
        leave_group(agent);
        agent.joining = 0;
    }
}

void NavigationAdapter::drop_path(Agent& agent, NavAgent& component) noexcept {
    if (navigation::PathQueue* queue = worlds_->queue(agent.world); queue != nullptr) {
        (void)queue->cancel(component.query);
    }
    component.query = navigation::kInvalidQuery;
    agent.waiting = navigation::kInvalidQuery;
    component.path_cursor = 0;
    agent.path.clear();
    set_squeezing(agent, component, false);
}

void NavigationAdapter::begin_pursuit(Agent& agent, NavAgent& component, u32 tick) noexcept {
    const navigation::NavMesh* mesh = worlds_->mesh(agent.world);
    if (mesh == nullptr) {
        return;
    }
    const bool pursued = agent.away && component.status == NavPathStatus::Following;
    step_aside(agent, component);
    component.target = agent.errand_point;
    navigation::PathPoint end;
    if (navigation::clear_line(*mesh, component.position, agent.errand_point,
                               config_.default_extents, component.areas, end.position)) {
        drop_path(agent, component);
        agent.partial = false;
        component.corridor_version = mesh->version();
        component.status =
            agent.path.push_back(end) ? NavPathStatus::Following : NavPathStatus::Failed;
        return;
    }
    if (!pursued) {
        agent.path.clear();
    }
    walk_alone(agent, component, component.query, tick);
    if (!agent.path.empty() && component.status == NavPathStatus::Computing) {
        component.status = NavPathStatus::Following;  // by the last one, until this is found
    }
}

void NavigationAdapter::take_up_way(Agent& agent, NavAgent& component) noexcept {
    if (!agent.away) {
        return;
    }
    drop_path(agent, component);
    agent.away = false;
    agent.nearest = math::kInfinity;
    agent.least_walk = math::kInfinity;
    agent.stalled = 0.0F;
    agent.has_place = false;
    if (find_group(agent.group) != nullptr) {
        component.target = agent.place;
        component.status = NavPathStatus::Following;
    } else {
        component.status = agent.joining != 0 ? NavPathStatus::Computing : NavPathStatus::Idle;
    }
}

// --- Whose step stops at whom
// ----------------------------------------------------------------------

void NavigationAdapter::sort_sides(f32 dt) noexcept {
    sides_.clear();
    widest_ = 0.0F;
    longest_step_ = 0.0F;
    for (usize index = 0; index < agents_.size(); ++index) {
        if (agents_[index].side == kNoSide) {
            continue;
        }
        const NavAgent& component = component_of(agents_[index]);
        widest_ = std::max(widest_, component.avoidance.radius);
        longest_step_ = std::max(longest_step_, component.avoidance.max_speed * dt);
        if (!sides_.add(agents_[index].side, component.position, static_cast<u32>(index))) {
            return;
        }
    }
    (void)sides_.sort();
}

const NavigationAdapter::Agent* NavigationAdapter::deepest_enemy(const Agent& agent,
                                                                 const NavAgent& component,
                                                                 Vec3 step) noexcept {
    const Agent* deepest = nullptr;
    f32 depth = kHairsBreadth;
    // The others may have made this tick's step since they were sorted.
    const f32 reach = component.avoidance.radius + widest_ + length(step) + longest_step_;
    sides_.visit_others(agent.side, component.position, reach, [&](u32 index) {
        const Agent& other = agents_[index];
        if (!hostile(agent, other)) {
            return;
        }
        const NavAgent& theirs = component_of(other);
        const f32 now = horizontal_distance(theirs.position, component.position);
        // One that is in them already may leave, and go no deeper.
        const f32 apart = std::min(component.avoidance.radius + theirs.avoidance.radius, now);
        const f32 into = apart - horizontal_distance(theirs.position, component.position + step);
        if (into > depth ||
            (into == depth && deepest != nullptr && other.entity < deepest->entity)) {
            deepest = &other;
            depth = into;
        }
    });
    return deepest;
}

Vec3 NavigationAdapter::past_enemies(const Agent& agent, const NavAgent& component,
                                     Vec3 step) noexcept {
    for (u32 turn = 0; turn < kTurns; ++turn) {
        const Agent* enemy = deepest_enemy(agent, component, step);
        if (enemy == nullptr) {
            return step;
        }
        const Vec3 toward = level(component_of(*enemy).position - component.position);
        const f32 distance = length(toward);
        if (distance <= 0.0F) {
            return Vec3{};
        }
        const Vec3 ahead = toward * (1.0F / distance);
        const f32 inward = (step.x * ahead.x) + (step.z * ahead.z);
        step = step - (ahead * std::max(inward, 0.0F));
    }
    return deepest_enemy(agent, component, step) == nullptr ? step : Vec3{};
}

Vec3 NavigationAdapter::on_ground(const Agent& agent, const NavAgent& component,
                                  Vec3 step) noexcept {
    if (const Group* group = find_group(agent.group);
        group != nullptr && group->field.reachable_at(component.position)) {
        return navigation::group_step(group->field, component.position, step);
    }
    const navigation::NavMesh* mesh = worlds_->mesh(agent.world);
    Vec3 nearest;
    if (mesh == nullptr ||
        mesh->find_nearest(component.position + step, kOnMesh, component.areas, nearest).valid() ||
        !mesh->find_nearest(component.position, kOnMesh, component.areas, nearest).valid()) {
        return step;  // it stays on the mesh, or was off it before
    }
    return mesh->find_nearest(component.position + step, kLedBack, component.areas, nearest).valid()
               ? level(nearest - component.position)
               : Vec3{};
}

Vec3 NavigationAdapter::allowed_step(const Agent& agent, const NavAgent& component,
                                     Vec3 step) noexcept {
    const bool blocked = agent.side != kNoSide && sides_.sides() > 1;
    const Vec3 past = blocked ? past_enemies(agent, component, step) : step;
    const Vec3 grounded = on_ground(agent, component, past);
    // Led along a wall, it may be led at an enemy.
    const bool into =
        blocked && !(grounded == past) && deepest_enemy(agent, component, grounded) != nullptr;
    return into ? Vec3{} : grounded;
}

}  // namespace cy::game_backend
