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

/// How far past the group's own width a member that has stalled stands where it is, in slots.
constexpr f32 kSettleSlots = 2.0F;
/// And how long when nobody who stands is in its way.
constexpr f32 kPatienceSeconds = 4.0F;
/// How near one that stands counts as behind it, in slots.
constexpr f32 kBehindSlots = 1.5F;
/// Places to spare for each member, and at least so many: all round the target, so that one sent
/// where somebody stands has a place on its own side.
constexpr f32 kSpareSlots = 0.5F;
constexpr u32 kFewestSpare = 8;
/// How many places a member tries; and how near another may be to one, in slots, for it to be free.
constexpr u32 kMovesOver = 4;
/// And how many while it is in somebody, as the crowd may leave it. Each is a second or more in
/// which it is seen to go nowhere, so where there is no room for all this is not many.
constexpr u32 kMostMovesOver = 8;
constexpr f32 kFreeSlots = 0.8F;
/// The share of two radii from which one is beside another and not in it: a crowd at rest leaves
/// its members shoulder to shoulder, a centimetre either way.
constexpr f32 kTouchingBodies = 0.9F;
/// From how far, in slots, a member sees whether its place is still free.
constexpr f32 kClaimSlots = 4.0F;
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
        bounds.grow(mesh.tile_bounds(slot));
    }
    return bounds;
}

/// A cell as wide as what two sides of a wall are apart (`FlowFieldParams::centres_only`), or as
/// large as keeps the field within its most cells. On the mesh's own grid, where that is known: the
/// edge of the mesh is as near a wall as its cells are wide, and a field's cells that lay across it
/// would add as much again and reach into the wall.
[[nodiscard]] f32 cell_size_for(const navigation::NavMesh& mesh, const Aabb& bounds) noexcept {
    const Vec3 size = bounds.size();
    const f32 own = mesh.profile().cell_size;
    f32 widest = std::clamp(mesh.profile().radius * 1.4F, 0.25F, 1.0F);
    if (own > 0.0F && own <= widest) {
        widest = own * std::floor((widest / own) + 0.01F);
    }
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

void NavigationAdapter::await_group(Agent& agent, NavAgent& component) noexcept {
    agent.joining = agent.order_group;
    if (agent.away) {
        drop_path(agent, component);  // it was after somebody, and that is over
        leave_group(agent);
        agent.away = false;
        component.status = NavPathStatus::Idle;
    }
    if (component.status == NavPathStatus::Following) {
        return;  // it walks on until the way is found
    }
    if (navigation::PathQueue* queue = worlds_->queue(agent.world);
        queue != nullptr && component.status == NavPathStatus::Computing) {
        (void)queue->cancel(component.query);
    }
    component.query = navigation::kInvalidQuery;
    component.status = NavPathStatus::Computing;
    if (const Group* group = find_group(agent.joining); group != nullptr) {
        component.target = group->target;
    }
}

void NavigationAdapter::let_go(Agent& agent, NavAgent& component) noexcept {
    component.query = navigation::kInvalidQuery;
    component.path_cursor = 0;
    agent.path.clear();
    leave_group(agent);
    set_squeezing(agent, component, false);
    agent.stood_with = 0;
    agent.joining = 0;
    agent.away = false;
}

void NavigationAdapter::finish(const Agent& agent, NavAgent& component,
                               NavPathStatus how) noexcept {
    if (agent.joining != 0) {
        component.query = navigation::kInvalidQuery;
        component.status = NavPathStatus::Computing;
        return;
    }
    raise_event(component, how);
}

void NavigationAdapter::search_fields(u32 tick) noexcept {
    u32 left = config_.cells_per_update;
    cells_searched_ = 0;
    auto waited_for = static_cast<u32>(std::ranges::count_if(groups_, &is_waited_for));
    // In equal shares, so that one sent a few metres does not wait for those sent far.
    for (Group& group : groups_.span()) {
        if (!is_waited_for(group)) {
            continue;
        }
        const Expected<u32, Error> took = bring_on(group, tick, left / waited_for);
        --waited_for;
        if (!took) {
            fail_group(group);
            continue;
        }
        left -= std::min(left, *took);
        cells_searched_ += *took;
    }
    // The rest of the fields that are walked by, for whoever is pushed far off the way.
    for (Group& group : groups_.span()) {
        if (left > 0 && !is_waited_for(group) && !group.field.complete()) {
            const u32 took = group.field.advance(left).value_or(left);
            left -= std::min(left, took);
            cells_searched_ += took;
        }
    }
}

Expected<u32, Error> NavigationAdapter::bring_on(Group& group, u32 tick, u32 budget) noexcept {
    u32 took = 0;
    if (group.stage == Stage::Ordered) {
        const Agent* leader = leader_of(group);
        if (leader == nullptr) {
            return took;  // every one of them was sent elsewhere
        }
        group.world = leader->world;
        const NavAgent& component = component_of(*leader);
        const Expected<Ground*, Error> ground = ground_for(group.world, component);
        if (!ground) {
            return make_unexpected(ground.error());
        }
        group.ground = (*ground)->id;
        Expected<u32, Error> sampled =
            (*ground)->cells.advance(*worlds_->mesh(group.world), budget);
        if (!sampled || !(*ground)->cells.complete()) {
            return sampled;
        }
        took = *sampled;
        if (Status begun = begin_field(group, component, **ground); !begun) {
            return make_unexpected(begun.error());
        }
        group.stage = Stage::Searching;
    }
    bool reached = false;
    Expected<u32, Error> searched = reach_members(group, budget - std::min(budget, took), reached);
    if (!searched) {
        return searched;
    }
    if (reached) {
        group.field.take();
        if (Status off = group.stage == Stage::Searching ? set_off(group, tick) : ok(); !off) {
            return make_unexpected(off.error());
        }
    }
    return took + *searched;
}

Expected<u32, Error> NavigationAdapter::reach_members(Group& group, u32 budget,
                                                      bool& reached) noexcept {
    u32 took = 0;
    for (const Agent& agent : agents_.span()) {
        if (agent.joining != group.id && agent.group != group.id) {
            continue;
        }
        const Vec3 position = component_of(agent).position;
        Vec3 where;
        while (navigation::group_waits_for(group.field, position, where)) {
            if (took >= budget) {
                return took;
            }
            Expected<u32, Error> searched = group.field.advance(budget - took, &where);
            if (!searched) {
                return searched;
            }
            took += *searched;
        }
    }
    reached = true;
    return took;
}

void NavigationAdapter::fail_group(Group& group) noexcept {
    for (Agent& agent : agents_.span()) {
        if (agent.joining == group.id) {
            NavAgent& component = component_of(agent);
            let_go(agent, component);
            raise_event(component, NavPathStatus::Failed);
        }
    }
    group.stage = Stage::Walking;
}

const NavigationAdapter::Agent* NavigationAdapter::leader_of(const Group& group) const noexcept {
    const auto* const found = std::ranges::find(agents_, group.id, &Agent::joining);
    return found != agents_.end() ? &*found : nullptr;
}

void NavigationAdapter::drop_empty_groups() noexcept {
    // Everybody has arrived, been sent elsewhere, or gone.
    for (usize index = groups_.size(); index > 0; --index) {
        const Group& group = groups_[index - 1U];
        if (group.members == 0 && leader_of(group) == nullptr) {
            groups_.erase(index - 1U);
        }
    }
}

NavigationAdapter::Ground* NavigationAdapter::find_ground(u32 id) noexcept {
    auto* const found = std::ranges::find(grounds_, id, &Ground::id);
    return found != grounds_.end() ? &*found : nullptr;
}

Expected<NavigationAdapter::Ground*, Error> NavigationAdapter::ground_for(
    u32 world, const NavAgent& leader) noexcept {
    const navigation::NavMesh* mesh = worlds_->mesh(world);
    if (mesh == nullptr || mesh->tile_count() == 0) {
        return fail(ErrorCode::NotFound, "no navigation mesh is bound for the group's world");
    }
    const navigation::NavAreaCosts costs = product(worlds_->costs(world), leader.costs);
    for (Ground& ground : grounds_.span()) {
        const navigation::FlowFieldParams& params = ground.cells.params();
        if (ground.world == world && params.areas == leader.areas &&
            same_costs(params.costs, costs)) {
            return &ground;
        }
    }
    // Those nobody walks by make room for it: costs that change would leave one each time.
    for (usize index = grounds_.size(); index > 0; --index) {
        if (std::ranges::find(groups_, grounds_[index - 1U].id, &Group::ground) == groups_.end()) {
            grounds_.erase(index - 1U);
        }
    }
    navigation::FlowFieldParams params;
    params.region = bounds_of(*mesh);
    params.cell_size = cell_size_for(*mesh, params.region);
    params.sample_height = params.region.size().y + 1.0F;
    params.areas = leader.areas;
    params.costs = costs;
    params.centres_only = true;
    if (Status kept = grounds_.push_back(Ground{
            next_ground_++, world, navigation::FlowGround(*allocator_, params), Aabb::empty()});
        !kept) {
        return make_unexpected(kept.error());
    }
    return &grounds_[grounds_.size() - 1U];
}

void NavigationAdapter::follow_grounds() noexcept {
    for (usize index = grounds_.size(); index > 0; --index) {
        Ground& ground = grounds_[index - 1U];
        ground.changed = Aabb::empty();
        const navigation::NavMesh* mesh = worlds_->mesh(ground.world);
        // One that has grown past its cells is sampled anew, on a grid that has room.
        if (mesh == nullptr || !ground.cells.params().region.contains(bounds_of(*mesh))) {
            grounds_.erase(index - 1U);
            continue;
        }
        if (mesh->version() == ground.cells.mesh_version()) {
            continue;
        }
        ground.changed = mesh->changed_since(ground.cells.mesh_version());
        if (!ground.cells.follow(*mesh, ground.changed)) {
            grounds_.erase(index - 1U);
        }
    }
}

Status NavigationAdapter::begin_field(Group& group, const NavAgent& leader,
                                      const Ground& ground) noexcept {
    const navigation::NavMesh& mesh = *worlds_->mesh(group.world);
    Vec3 nearest;
    if (!mesh.find_nearest(group.target, config_.group_extents, leader.areas, nearest).valid()) {
        return fail(ErrorCode::NotFound, "a group was sent where nothing can walk");
    }
    group.target = nearest;
    group.field = navigation::FlowField(*allocator_, ground.cells.params());
    // The place itself may be in a cell whose centre is off the mesh: the cells round it are as
    // good, and whoever comes to one is there.
    Status begun = group.field.begin(ground.cells, {&group.target, 1});
    if (!begun || group.field.passable_at(group.target)) {
        return begun;
    }
    const f32 size = group.field.params().cell_size;
    Vec3 around[9];
    usize count = 0;
    for (i32 z = -1; z <= 1; ++z) {
        for (i32 x = -1; x <= 1; ++x) {
            around[count++] =
                group.target + Vec3{static_cast<f32>(x) * size, 0.0F, static_cast<f32>(z) * size};
        }
    }
    const auto* const open =
        std::ranges::find_if(around, [&](Vec3 place) { return group.field.passable_at(place); });
    if (open != std::end(around)) {
        group.target = group.field.centre_at(*open);
    }
    return group.field.begin(ground.cells, {around, count});
}

Status NavigationAdapter::set_off(Group& group, u32 tick) noexcept {
    Array<u32> members(*allocator_);
    Array<Vec3> stand(*allocator_);
    f32 widest = 0.0F;
    for (u32 index = 0; index < agents_.size(); ++index) {
        if (agents_[index].joining != group.id) {
            continue;
        }
        const NavAgent& component = component_of(agents_[index]);
        widest = std::max(widest, component.avoidance.radius);
        Status kept = members.push_back(index);
        kept = kept ? stand.push_back(component.position) : kept;
        if (!kept) {
            return kept;
        }
    }
    group.stage = Stage::Walking;
    if (members.empty()) {
        return ok();
    }
    const auto count = static_cast<u32>(members.size());
    group.spacing = group.spacing > 0.0F ? group.spacing : widest * kDefaultRoom;
    Array<Vec3>& slots = group.slots;
    Array<u32> taken(*allocator_);
    Status placed = navigation::group_slots(
        group.field, group.target, group.spacing,
        count + std::max(kFewestSpare, static_cast<u32>(static_cast<f32>(count) * kSpareSlots)),
        slots);
    // More members than there is room for share the target, and stand where they get to.
    group.settle = group.spacing * (std::sqrt(static_cast<f32>(count)) + kSettleSlots);
    while (placed && slots.size() < members.size()) {
        placed = slots.push_back(group.target);
    }
    placed =
        placed ? navigation::assign_slots(stand.span(), slots.span(), group.target, taken) : placed;
    if (!placed) {
        return placed;
    }
    const NavAgent rules = component_of(agents_[members[0]]);
    for (usize index = 0; index < members.size(); ++index) {
        Agent& agent = agents_[members[index]];
        NavAgent& component = component_of(agent);
        if (agent.away) {
            leave_group(agent);
            agent.joining = 0;
            agent.group = group.id;
            ++group.members;
            agent.place = slots[taken[index]];
            continue;
        }
        let_go(agent, component);
        agent.group = group.id;
        ++group.members;
        component.target = slots[taken[index]];
        component.status = NavPathStatus::Following;
        agent.nearest = math::kInfinity;
        agent.least_walk = math::kInfinity;
        agent.stalled = 0.0F;
        agent.moved_over = 0;
        agent.has_place = false;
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

void NavigationAdapter::order_again(usize index) noexcept {
    const u32 old = groups_[index].id;
    const auto goes_on = [old](const Agent& agent) {
        return agent.group == old && agent.joining == 0;
    };
    if (std::ranges::none_of(agents_, goes_on)) {
        return;  // they have been already
    }
    // Without room for it they walk on to where the field still leads.
    if (!groups_.push_back(
            Group(*allocator_, next_group_, groups_[index].target, groups_[index].spacing))) {
        return;
    }
    for (Agent& agent : agents_.span()) {
        if (goes_on(agent)) {
            agent.joining = next_group_;
        }
    }
    ++next_group_;
}

void NavigationAdapter::refresh_group(Group& group, const Ground& ground) noexcept {
    if (!group.field.follow(ground.cells, ground.changed) || group.stage != Stage::Walking ||
        !group.field.passable_at(group.target)) {
        return;
    }
    for (usize index = group.slots.size(); index > 0; --index) {
        if (!group.field.clear_line(group.target, group.slots[index - 1U])) {
            group.slots.erase(index - 1U);
        }
    }
    for (Agent& agent : agents_.span()) {
        if (agent.group != group.id) {
            continue;
        }
        NavAgent& component = component_of(agent);
        if (group.field.clear_line(group.target, agent.away ? agent.place : component.target)) {
            continue;
        }
        if (agent.away) {
            agent.place = group.target;  // it takes a free one as it comes near
            continue;
        }
        if (!take_nearest_place(agent, component, group)) {
            component.target = group.target;
        }
    }
}

bool NavigationAdapter::place_free(const Agent& agent, Vec3 slot, const Group& group) noexcept {
    const f32 room = group.spacing * kFreeSlots;
    return std::ranges::none_of(agents_, [&](const Agent& other) {
        const NavAgent& theirs = component_of(other);
        const bool walks = theirs.status == NavPathStatus::Following;
        // One of a group that is still far from its slot may yet be given another.
        const bool far = walks && other.group != 0 && !other.has_place;
        return !far && other.entity != agent.entity && other.world == agent.world &&
               horizontal_distance(walks ? theirs.target : theirs.position, slot) < room;
    });
}

bool NavigationAdapter::take_nearest_place(Agent& agent, NavAgent& component,
                                           const Group& group) noexcept {
    const Vec3* best = nullptr;
    f32 nearest = math::kInfinity;
    for (const Vec3& slot : group.slots) {
        const f32 away = horizontal_distance(slot, component.position);
        // Not the one it has: it is given another because it cannot get there.
        if (away < nearest && !(slot == component.target) && place_free(agent, slot, group)) {
            nearest = away;
            best = &slot;
        }
    }
    if (best == nullptr) {
        return false;
    }
    component.target = *best;
    agent.has_place = true;
    agent.nearest = math::kInfinity;
    agent.stalled = 0.0F;
    return true;
}

void NavigationAdapter::claim_place(Agent& agent, NavAgent& component,
                                    const Group& group) noexcept {
    if (agent.has_place ||
        horizontal_distance(component.position, component.target) > group.spacing * kClaimSlots) {
        return;
    }
    agent.has_place = true;
    if (!place_free(agent, component.target, group)) {
        (void)take_nearest_place(agent, component, group);
    }
}

bool NavigationAdapter::stands_clear(const Agent& agent, const NavAgent& component,
                                     const Group& group) noexcept {
    return std::ranges::none_of(agents_, [&](const Agent& other) {
        const NavAgent& theirs = component_of(other);
        const f32 bodies = (component.avoidance.radius + theirs.avoidance.radius) * kTouchingBodies;
        return other.entity != agent.entity && other.world == agent.world &&
               theirs.status != NavPathStatus::Following &&
               horizontal_distance(theirs.position, component.position) <
                   std::min(bodies, group.spacing * kFreeSlots);
    });
}

bool NavigationAdapter::has_nobody_to_wait_for(const Agent& agent, const NavAgent& component,
                                               const Group& group) noexcept {
    const f32 left = group.field.cost_at(component.position);
    return std::ranges::none_of(agents_, [&](const Agent& other) {
        const NavAgent& theirs = component_of(other);
        if (other.entity == agent.entity || other.world != agent.world ||
            theirs.status != NavPathStatus::Following) {
            return false;
        }
        return other.group == group.id ? group.field.cost_at(theirs.position) < left
                                       : horizontal_distance(theirs.position, component.position) <=
                                             group.spacing * kClaimSlots;
    });
}

bool NavigationAdapter::may_stand(const Agent& agent, const NavAgent& component,
                                  const Group& group) noexcept {
    // Behind those who walk is a queue, which moves on; not for one that has been given another
    // place, which is past it. By the walk that is left, so that nobody stands on the wrong side of
    // a wall.
    // Farther out it is as far as it gets when nobody who walks may still make room. So the first
    // of those who walk can always end its walk, and with that everybody does.
    if ((agent.stalled >= kPatienceSeconds || agent.moved_over > 0) &&
        (group.field.cost_at(component.position) <= group.settle ||
         has_nobody_to_wait_for(agent, component, group))) {
        return true;
    }
    // Behind one of the group that stands: a doorway they fill is as far as anybody gets.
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
    claim_place(agent, component, group);
    const f32 to_slot = horizontal_distance(component.position, component.target);
    const f32 walk = group.field.cost_at(component.position);
    // Only a whole step nearer moves the mark, so a slow walk adds up to one.
    const f32 step = component.avoidance.max_speed * kLeastPace * kStalledSeconds;
    const bool to_slot_nearer = to_slot < agent.nearest - step;
    const bool walk_shorter = walk < agent.least_walk - step;
    agent.nearest = to_slot_nearer ? to_slot : agent.nearest;
    agent.least_walk = walk_shorter ? walk : agent.least_walk;
    agent.stalled = to_slot_nearer || walk_shorter ? 0.0F : agent.stalled + dt;
    const bool there = to_slot <= component.arrival_distance;
    if (there || (agent.stalled >= kStalledSeconds && may_stand(agent, component, group))) {
        // Somebody may have stopped in its place since it was free.
        const bool clear = stands_clear(agent, component, group);
        const u32 tries = clear ? kMovesOver : kMostMovesOver;
        if (!(there && clear) && agent.moved_over < tries &&
            take_nearest_place(agent, component, group)) {
            ++agent.moved_over;
            return;
        }
        agent.stood_with = group.id;
        set_squeezing(agent, component, false);
        leave_group(agent);
        finish(agent, component, NavPathStatus::Arrived);
        return;
    }
    // One near its place looks for a free one instead.
    if (agent.has_place) {
        set_squeezing(agent, component, false);
    } else {
        squeeze_past(agent, component, component.target);
    }
    Vec3 waypoint;
    if (!navigation::group_waypoint(group.field, component.position, component.target, waypoint)) {
        // Pushed off the field, or the mesh changed: a path of its own from here.
        set_squeezing(agent, component, false);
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
