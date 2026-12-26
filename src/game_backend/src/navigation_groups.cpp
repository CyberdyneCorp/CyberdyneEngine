// SPDX-License-Identifier: MIT
// The group half of the `navigation` adapter: one flow field for everybody sent to one place. See
// include/cy/game_backend/navigation_backend.h, and cy/navigation/group_move.h for the arithmetic.

#include <cy/game_backend/navigation_backend.h>

#include <cy/abi/errors.h>

#include <algorithm>
#include <cmath>
#include <utility>

#include "navigation_agents.h"

namespace cy::game_backend {
namespace {

using navigation::NavAgent;
using navigation::NavPathStatus;

/// How long a member gets no nearer to its slot before it stands where it is, once it is with the
/// group: the others stand between it and its slot. How far past the group's own width that
/// reaches, in slots.
constexpr f32 kStalledSeconds = 1.0F;
constexpr f32 kSettleSlots = 2.0F;
/// How near one that stands counts as behind it, in slots.
constexpr f32 kBehindSlots = 1.5F;
/// Places to spare, for each member; how many a member tries; and how near another may be to a
/// place, in slots, for it to be free.
constexpr f32 kSpareSlots = 0.5F;
constexpr u32 kMovesOver = 4;
constexpr f32 kFreeSlots = 0.8F;
/// What counts as nearer.
constexpr f32 kNearer = 0.05F;
/// The room between two members when the order names none, in the radii of the widest.
constexpr f32 kDefaultRoom = 3.0F;
/// A field's cells at most: beyond it they grow, and a passage narrower than one may be missed.
constexpr f32 kMostCells = 262'144.0F;

[[nodiscard]] bool same_costs(const navigation::NavAreaCosts& a,
                              const navigation::NavAreaCosts& b) noexcept {
    return std::ranges::equal(a.multiplier, b.multiplier);
}

/// Whether one field is right for both.
[[nodiscard]] bool walks_as(const NavAgent& a, const NavAgent& b) noexcept {
    return a.areas == b.areas && same_costs(a.costs, b.costs);
}

[[nodiscard]] Aabb bounds_of(const navigation::NavMesh& mesh) noexcept {
    Aabb bounds = Aabb::empty();
    for (u32 slot = 0; slot < mesh.tile_capacity(); ++slot) {
        for (const Vec3& vertex : mesh.tile_vertices(slot)) {
            bounds.min = cwise_min(bounds.min, vertex);
            bounds.max = cwise_max(bounds.max, vertex);
        }
    }
    return bounds;
}

/// A cell as wide as what two sides of a wall are apart (`FlowFieldParams::centres_only`), or as
/// large as keeps the field within its most cells.
[[nodiscard]] f32 cell_size_for(const navigation::NavMesh& mesh, const Aabb& bounds) noexcept {
    const Vec3 size = bounds.size();
    const f32 widest = std::clamp(mesh.profile().radius * 1.4F, 0.25F, 1.0F);
    return std::max(widest, std::sqrt((size.x * size.z) / kMostCells));
}

}  // namespace

NavigationAdapter::Group* NavigationAdapter::find_group(u32 id) noexcept {
    auto* const found = std::ranges::find(groups_, id, &Group::id);
    return id != 0 && found != groups_.end() ? &*found : nullptr;
}

const NavigationAdapter::Group* NavigationAdapter::find_group(u32 id) const noexcept {
    const auto* const found = std::ranges::find(groups_, id, &Group::id);
    return id != 0 && found != groups_.end() ? &*found : nullptr;
}

CyResult NavigationAdapter::group_move_to(Span<const CyEntity> entities, const f32* target_xyz,
                                          f32 spacing) noexcept {
    const auto is_agent = [this](CyEntity entity) {
        return find_agent(entity) != nullptr &&
               world_->has(ecs::Entity::from_bits(entity), components_.agent);
    };
    // Everybody or nobody, so half a group does not walk off on a bad handle.
    if (!std::ranges::all_of(entities, is_agent)) {
        return abi::report(CY_RESULT_NOT_FOUND, "nav_group_move_to: an entity is not an agent");
    }
    if (entities.empty()) {
        return CY_RESULT_OK;
    }
    const Vec3 target{target_xyz[0], target_xyz[1], target_xyz[2]};
    if (Status kept = groups_.push_back(Group(*allocator_, next_group_, target, spacing)); !kept) {
        return abi::report(kept.error());
    }
    for (const CyEntity entity : entities) {
        Agent& agent = *find_agent(entity);
        agent.order = Order::Join;
        agent.order_group = next_group_;
    }
    ++next_group_;
    return CY_RESULT_OK;
}

void NavigationAdapter::leave_group(Agent& agent) noexcept {
    if (Group* group = find_group(agent.group); group != nullptr && group->members > 0) {
        --group->members;
    }
    agent.group = 0;
}

void NavigationAdapter::form_groups(u32 tick) noexcept {
    for (Group& group : groups_.span()) {
        if (group.formed) {
            continue;
        }
        group.formed = true;
        if (form_group(group, tick)) {
            continue;
        }
        for (Agent& agent : agents_.span()) {
            if (agent.group == group.id) {
                agent.group = 0;
                raise_event(component_of(agent), NavPathStatus::Failed);
            }
        }
        group.members = 0;
    }
}

void NavigationAdapter::drop_empty_groups() noexcept {
    // Everybody has arrived, been sent elsewhere, or gone.
    for (usize index = groups_.size(); index > 0; --index) {
        if (groups_[index - 1U].members == 0) {
            groups_.erase(index - 1U);
        }
    }
}

Status NavigationAdapter::build_field(Group& group, const NavAgent& leader) noexcept {
    const navigation::NavMesh* mesh = worlds_->mesh(group.world);
    if (mesh == nullptr || mesh->tile_count() == 0) {
        return fail(ErrorCode::NotFound, "no navigation mesh is bound for the group's world");
    }
    Vec3 nearest;
    if (!mesh->find_nearest(group.target, config_.group_extents, leader.areas, nearest).valid()) {
        return fail(ErrorCode::NotFound, "a group was sent where nothing can walk");
    }
    group.target = nearest;
    navigation::FlowFieldParams params;
    params.region = bounds_of(*mesh);
    params.cell_size = cell_size_for(*mesh, params.region);
    params.sample_height = params.region.size().y + 1.0F;
    params.areas = leader.areas;
    params.costs = product(worlds_->costs(group.world), leader.costs);
    params.centres_only = true;
    group.field = navigation::FlowField(*allocator_, params);
    // The place itself may be in a cell whose centre is off the mesh: the cells round it are as
    // good, and whoever comes to one is there.
    Vec3 around[9];
    usize count = 0;
    for (i32 z = -1; z <= 1; ++z) {
        for (i32 x = -1; x <= 1; ++x) {
            around[count++] = group.target + Vec3{static_cast<f32>(x) * params.cell_size, 0.0F,
                                                  static_cast<f32>(z) * params.cell_size};
        }
    }
    auto built = group.field.build(*mesh, {&group.target, 1});
    if (built && !group.field.reachable_at(group.target)) {
        built = group.field.build(*mesh, {around, count});
        for (const Vec3& place : around) {
            if (group.field.reachable_at(place)) {
                group.target = group.field.centre_at(place);
                break;
            }
        }
    }
    return built ? ok() : Status{make_unexpected(built.error())};
}

Status NavigationAdapter::form_group(Group& group, u32 tick) noexcept {
    Array<u32> members(*allocator_);
    Array<Vec3> stand(*allocator_);
    const NavAgent* leader = nullptr;
    f32 widest = 0.0F;
    for (u32 index = 0; index < agents_.size(); ++index) {
        const Agent& agent = agents_[index];
        if (agent.group != group.id) {
            continue;
        }
        const NavAgent& component = component_of(agent);
        if (leader == nullptr) {
            leader = &component;
            group.world = agent.world;
        }
        widest = std::max(widest, component.avoidance.radius);
        Status kept = members.push_back(index);
        kept = kept ? stand.push_back(component.position) : kept;
        if (!kept) {
            return kept;
        }
    }
    if (leader == nullptr) {
        return ok();  // every one of them was sent elsewhere in the same tick
    }
    group.members = static_cast<u32>(members.size());
    group.spacing = group.spacing > 0.0F ? group.spacing : widest * kDefaultRoom;
    if (Status built = build_field(group, *leader); !built) {
        return built;
    }
    Array<Vec3>& slots = group.slots;
    Array<u32> taken(*allocator_);
    Status placed = navigation::group_slots(
        group.field, group.target, group.spacing,
        group.members + static_cast<u32>(static_cast<f32>(group.members) * kSpareSlots) + 1U,
        slots);
    // More members than there is room for share the target, and stand where they get to.
    group.settle = group.spacing * (std::sqrt(static_cast<f32>(group.members)) + kSettleSlots);
    while (placed && slots.size() < members.size()) {
        placed = slots.push_back(group.target);
    }
    placed =
        placed ? navigation::assign_slots(stand.span(), slots.span(), group.target, taken) : placed;
    if (!placed) {
        return placed;
    }
    const NavAgent rules = *leader;
    for (usize index = 0; index < members.size(); ++index) {
        Agent& agent = agents_[members[index]];
        NavAgent& component = component_of(agent);
        component.target = slots[taken[index]];
        component.status = NavPathStatus::Following;
        agent.nearest = math::kInfinity;
        agent.least_walk = math::kInfinity;
        agent.stalled = 0.0F;
        agent.moved_over = 0;
        Vec3 first;
        const bool carried =
            agent.world == group.world && walks_as(component, rules) &&
            navigation::group_waypoint(group.field, component.position, component.target, first);
        if (!carried) {
            leave_group(agent);
            walk_alone(agent, component, navigation::kInvalidQuery, tick);
        }
    }
    return ok();
}

void NavigationAdapter::refresh_fields() noexcept {
    for (Group& group : groups_.span()) {
        const navigation::NavMesh* mesh = worlds_->mesh(group.world);
        if (!group.formed || mesh == nullptr || mesh->version() == group.field.mesh_version()) {
            continue;
        }
        (void)group.field.build(*mesh, {&group.target, 1});
    }
}

bool NavigationAdapter::move_over(Agent& agent, NavAgent& component, const Group& group) noexcept {
    const f32 room = group.spacing * kFreeSlots;
    const auto free = [&](Vec3 slot) {
        return std::ranges::none_of(agents_, [&](const Agent& other) {
            const NavAgent& theirs = component_of(other);
            const bool walks = theirs.status == NavPathStatus::Following;
            return other.entity != agent.entity && other.world == agent.world &&
                   horizontal_distance(walks ? theirs.target : theirs.position, slot) < room;
        });
    };
    const Vec3* best = nullptr;
    f32 nearest = math::kInfinity;
    for (const Vec3& slot : group.slots) {
        const f32 away = horizontal_distance(slot, component.position);
        if (away < nearest && free(slot)) {
            nearest = away;
            best = &slot;
        }
    }
    if (best == nullptr) {
        return false;
    }
    component.target = *best;
    agent.nearest = math::kInfinity;
    agent.stalled = 0.0F;
    ++agent.moved_over;
    return true;
}

bool NavigationAdapter::may_stand(const Agent& agent, const NavAgent& component,
                                  const Group& group) noexcept {
    // By the walk that is left, so nobody stands on the wrong side of a wall.
    if (group.field.cost_at(component.position) <= group.settle) {
        return true;
    }
    // Or behind one of the group that stands: a doorway they fill is as far as anybody gets.
    return std::ranges::any_of(agents_, [&](const Agent& other) {
        if (other.stood_with != group.id || other.entity == agent.entity) {
            return false;
        }
        const Vec3 at = component_of(other).position;
        return horizontal_distance(at, component.position) <= group.spacing * kBehindSlots &&
               group.field.clear_line(component.position, at);
    });
}

void NavigationAdapter::steer_in_group(Agent& agent, NavAgent& component, f32 dt) noexcept {
    const Group& group = *find_group(agent.group);
    const f32 to_slot = horizontal_distance(component.position, component.target);
    const f32 walk = group.field.cost_at(component.position);
    // Only a whole step nearer moves the mark, so a slow walk adds up to one.
    const bool to_slot_nearer = to_slot < agent.nearest - kNearer;
    const bool walk_shorter = walk < agent.least_walk - kNearer;
    agent.nearest = to_slot_nearer ? to_slot : agent.nearest;
    agent.least_walk = walk_shorter ? walk : agent.least_walk;
    agent.stalled = to_slot_nearer || walk_shorter ? 0.0F : agent.stalled + dt;
    const bool stuck = agent.stalled >= kStalledSeconds && may_stand(agent, component, group);
    if (stuck && agent.moved_over < kMovesOver && move_over(agent, component, group)) {
        return;
    }
    if (to_slot <= component.arrival_distance || stuck) {
        agent.stood_with = group.id;
        leave_group(agent);
        raise_event(component, NavPathStatus::Arrived);
        return;
    }
    Vec3 waypoint;
    if (!navigation::group_waypoint(group.field, component.position, component.target, waypoint)) {
        // Pushed off the field, or the mesh changed: a path of its own from here.
        leave_group(agent);
        walk_alone(agent, component, navigation::kInvalidQuery, static_cast<u32>(clock_->tick));
        return;
    }
    const Vec3 ahead{waypoint.x - component.position.x, 0.0F, waypoint.z - component.position.z};
    const f32 distance = length(ahead);
    const Vec3 desired =
        distance > 0.0F ? ahead * (component.avoidance.max_speed / distance) : Vec3{};
    if (navigation::Crowd* crowd = find_crowd(agent.world); crowd != nullptr) {
        crowd->set_desired_velocity(agent.crowd, no_further_than(desired, to_slot, dt));
    }
}

}  // namespace cy::game_backend
