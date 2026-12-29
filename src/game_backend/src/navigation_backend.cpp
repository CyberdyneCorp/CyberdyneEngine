// SPDX-License-Identifier: MIT
// The `navigation` adapter: `cy::abi::game::NavigationBackend` over `cy::navigation`'s path
// queries, `PathQueue` and `Crowd`, and the agent system that joins them. `add-swift-game-api`.
// See include/cy/game_backend/navigation_backend.h for the steps of `update()` and why they are in
// that order, and tests/test_navigation_backend.cpp for the proof.

#include <cy/game_backend/navigation_backend.h>

#include <cy/abi/errors.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <utility>

#include "navigation_agents.h"

namespace cy::game_backend {
namespace {

using navigation::NavAgent;
using navigation::NavPathStatus;
using navigation::PathPoint;
using navigation::QueryId;
using navigation::QueryState;

// The ABI mirrors these enums value for value; a reorder on either side is a build failure here.
static_assert(static_cast<u32>(NavPathStatus::Idle) == CY_NAV_PATH_STATUS_IDLE);
static_assert(static_cast<u32>(NavPathStatus::Computing) == CY_NAV_PATH_STATUS_COMPUTING);
static_assert(static_cast<u32>(NavPathStatus::Following) == CY_NAV_PATH_STATUS_FOLLOWING);
static_assert(static_cast<u32>(NavPathStatus::Arrived) == CY_NAV_PATH_STATUS_ARRIVED);
static_assert(static_cast<u32>(NavPathStatus::Failed) == CY_NAV_PATH_STATUS_FAILED);
static_assert(static_cast<u32>(QueryState::Pending) == CY_NAV_QUERY_PENDING);
static_assert(static_cast<u32>(QueryState::Ready) == CY_NAV_QUERY_READY);
static_assert(static_cast<u32>(QueryState::Consumed) == CY_NAV_QUERY_CONSUMED);
static_assert(static_cast<u32>(QueryState::Cancelled) == CY_NAV_QUERY_CANCELLED);

/// A script query's owner in the queue. An agent's query is owned by its entity, which is never
/// zero, so a script can never poll an agent's path out from under it.
constexpr u64 kScriptOwner = 0;
constexpr u32 kMaxPriority = 255;
/// From how near one that stands is beside an agent and may be what stops it, in both their radii:
/// more than from one row of a crowd to the next.
constexpr f32 kBesideBodies = 2.0F;
/// The cells that those of one side are sorted into for the others, in metres: a few bodies wide.
constexpr f32 kSideCell = 2.0F;

Vec3 vec3(const f32* value) noexcept {
    return Vec3{value[0], value[1], value[2]};
}

void write3(f32* out, Vec3 value) noexcept {
    out[0] = value.x;
    out[1] = value.y;
    out[2] = value.z;
}

/// The walk along what is left of a path.
f32 walk_left(Span<const navigation::PathPoint> path, Vec3 from) noexcept {
    f32 left = 0.0F;
    for (const navigation::PathPoint& point : path) {
        left += length(point.position - from);
        from = point.position;
    }
    return left;
}

CyNavQuery pack_query(u32 world, QueryId id) noexcept {
    return (static_cast<u64>(world) << 32U) | (static_cast<u64>(id) + 1U);
}

u32 world_of(CyNavQuery query) noexcept {
    return static_cast<u32>(query >> 32U);
}

QueryId id_of(CyNavQuery query) noexcept {
    return static_cast<QueryId>((query & 0xFFFFFFFFULL) - 1U);
}

navigation::AreaMask areas_of(u64 mask) noexcept {
    return mask == 0U ? navigation::kAllAreas : (mask & navigation::kAllAreas);
}

navigation::CapabilityMask capabilities_of(u64 mask) noexcept {
    return mask == 0U ? navigation::kAllCapabilities : mask;
}

/// Where a straightened path ends: the target, or — for a partial search — the centre of the last
/// polygon the search reached, which is what `PathQueue`'s own path length measures to.
Vec3 path_end(const navigation::NavMesh& mesh, const navigation::PathCorridor& corridor,
              const navigation::PathResult& result, Vec3 target) noexcept {
    if (!result.partial || corridor.empty()) {
        return target;
    }
    const navigation::NavPoly* last = mesh.poly(corridor.polys()[corridor.size() - 1U]);
    return last != nullptr ? last->centre : target;
}

/// Straighten a search's corridor into `points` and describe it in `out`.
Status straighten_into(const navigation::NavMesh& mesh, const navigation::PathCorridor& corridor,
                       const navigation::PathResult& result, Vec3 start, Vec3 target,
                       Array<PathPoint>& points, CyNavPathResult& out) noexcept {
    points.clear();
    out.flags = (result.found ? CY_NAV_PATH_FOUND : 0U) |
                (result.partial ? CY_NAV_PATH_PARTIAL : 0U) |
                (result.budget_exceeded ? CY_NAV_PATH_BUDGET_EXCEEDED : 0U);
    out.cost = result.cost;
    out.state = CY_NAV_QUERY_READY;
    out.point_count = 0;
    out.length = 0.0F;
    if (!result.found || corridor.empty()) {
        return ok();
    }
    if (Status made = navigation::straighten(mesh, corridor, start,
                                             path_end(mesh, corridor, result, target), points);
        !made) {
        return made;
    }
    out.point_count = static_cast<u32>(points.size());
    for (usize index = 1; index < points.size(); ++index) {
        out.length += length(points[index].position - points[index - 1U].position);
    }
    return ok();
}

void copy_points(Span<const PathPoint> points, Span<f32> out) noexcept {
    const usize count = std::min(points.size(), out.size() / 3U);
    for (usize index = 0; index < count; ++index) {
        write3(&out[index * 3U], points[index].position);
    }
}

/// Narrow `from`..`to`, a stretch of the segment in 0..1, to where it is between `low` and `high`
/// along one axis. False when it never is.
bool within(f32 start, f32 end, f32 low, f32 high, f32& from, f32& to) noexcept {
    const f32 along = end - start;
    if (along == 0.0F) {
        return start >= low && start <= high;
    }
    const f32 a = (low - start) / along;
    const f32 b = (high - start) / along;
    from = std::max(from, std::min(a, b));
    to = std::min(to, std::max(a, b));
    return from <= to;
}

/// Whether the walk from `position` along `path` goes over `box`, seen from above.
bool crosses(Vec3 position, Span<const PathPoint> path, const Aabb& box) noexcept {
    Vec3 start = position;
    return std::ranges::any_of(path, [&](const PathPoint& point) {
        const Vec3 begin = std::exchange(start, point.position);
        f32 from = 0.0F;
        f32 to = 1.0F;
        return within(begin.x, point.position.x, box.min.x, box.max.x, from, to) &&
               within(begin.z, point.position.z, box.min.z, box.max.z, from, to);
    });
}

/// Where `key` goes in `sorted`, ordered by `projection`.
template <class T, class Key, class Projection>
usize sorted_index(const Array<T>& sorted, const Key& key, Projection projection) noexcept {
    return static_cast<usize>(std::ranges::lower_bound(sorted, key, {}, projection) -
                              sorted.begin());
}

/// Insert `value` at `index`, keeping everything after it in order.
template <class T>
Status insert_at(Array<T>& sorted, usize index, T value) noexcept {
    if (Status pushed = sorted.push_back(std::move(value)); !pushed) {
        return pushed;
    }
    std::ranges::rotate(sorted.begin() + index, sorted.end() - 1, sorted.end());
    return ok();
}

navigation::PathFilter filter_of(const CyNavPathRequest& request,
                                 const navigation::NavAreaCosts& costs) noexcept {
    navigation::PathFilter filter;
    filter.costs = costs;
    filter.areas = areas_of(request.area_mask);
    filter.capabilities = capabilities_of(request.capabilities);
    if (request.node_budget != 0U) {
        filter.node_budget = request.node_budget;
    }
    return filter;
}

/// `CyNavAgentParams` onto an agent, zero fields taking the engine's defaults.
void apply_params(const CyNavAgentParams& params, NavAgent& value) noexcept {
    const navigation::AvoidanceParams defaults;
    const auto pick = [](f32 given, f32 fallback) noexcept {
        return given > 0.0F ? given : fallback;
    };
    value.avoidance.radius = pick(params.radius, defaults.radius);
    value.avoidance.height = pick(params.height, defaults.height);
    value.avoidance.max_speed = pick(params.max_speed, defaults.max_speed);
    value.avoidance.max_acceleration = pick(params.max_acceleration, defaults.max_acceleration);
    value.avoidance.priority = static_cast<u8>(std::min(params.priority, kMaxPriority));
    // With no neighbours it steers by its path alone.
    value.avoidance.max_neighbours =
        params.priority == CY_NAV_PRIORITY_UNYIELDING ? 0U : defaults.max_neighbours;
    value.arrival_distance = pick(params.arrival_distance, NavAgent{}.arrival_distance);
    value.areas = areas_of(params.area_mask);
    value.capabilities = capabilities_of(params.capabilities);
}

}  // namespace

NavigationAdapter::NavigationAdapter(Allocator& allocator, ecs::World& world,
                                     const navigation::NavComponents& components,
                                     navigation::NavWorlds& worlds,
                                     const abi::game::GameClock& clock, Config config) noexcept
    : allocator_(&allocator),
      world_(&world),
      components_(components),
      worlds_(&worlds),
      clock_(&clock),
      config_(config),
      agents_(allocator),
      queries_(allocator),
      used_worlds_(allocator),
      crowds_(allocator),
      groups_(allocator),
      grounds_(allocator),
      sides_(allocator, kSideCell) {}

NavigationAdapter::NavigationAdapter(Allocator& allocator, ecs::World& world,
                                     const navigation::NavComponents& components,
                                     navigation::NavWorlds& worlds,
                                     const abi::game::GameClock& clock) noexcept
    : NavigationAdapter(allocator, world, components, worlds, clock, Config{}) {}

// --- Lookups
// ---------------------------------------------------------------------------------------

NavigationAdapter::Agent* NavigationAdapter::find_agent(u64 entity) noexcept {
    const usize index = sorted_index(agents_, entity, &Agent::entity);
    return index < agents_.size() && agents_[index].entity == entity ? &agents_[index] : nullptr;
}

const NavigationAdapter::Agent* NavigationAdapter::find_agent(u64 entity) const noexcept {
    const usize index = sorted_index(agents_, entity, &Agent::entity);
    return index < agents_.size() && agents_[index].entity == entity ? &agents_[index] : nullptr;
}

NavigationAdapter::ScriptQuery* NavigationAdapter::find_query(CyNavQuery id) noexcept {
    const usize index = sorted_index(queries_, id, &ScriptQuery::id);
    return index < queries_.size() && queries_[index].id == id ? &queries_[index] : nullptr;
}

navigation::Crowd* NavigationAdapter::find_crowd(u32 world) noexcept {
    for (WorldCrowd& entry : crowds_.span()) {
        if (entry.world == world) {
            return &entry.crowd;
        }
    }
    return nullptr;
}

const navigation::Crowd* NavigationAdapter::find_crowd(u32 world) const noexcept {
    for (const WorldCrowd& entry : crowds_.span()) {
        if (entry.world == world) {
            return &entry.crowd;
        }
    }
    return nullptr;
}

navigation::Crowd* NavigationAdapter::crowd_for(u32 world) noexcept {
    if (navigation::Crowd* existing = find_crowd(world); existing != nullptr) {
        return existing;
    }
    // Kept in world order, so the crowds step in the same order on every run.
    const usize index = sorted_index(crowds_, world, &WorldCrowd::world);
    if (!insert_at(crowds_, index,
                   WorldCrowd{world, navigation::Crowd(*allocator_, config_.crowd_cell_size)})) {
        return nullptr;
    }
    return &crowds_[index].crowd;
}

u32 NavigationAdapter::named_world(u32 world) const noexcept {
    return world == 0 && worlds_->mesh(0) == nullptr ? config_.default_world : world;
}

Status NavigationAdapter::note_world(u32 world) noexcept {
    const usize index = sorted_index(used_worlds_, world, std::identity{});
    if (index < used_worlds_.size() && used_worlds_[index] == world) {
        return ok();
    }
    return insert_at(used_worlds_, index, world);
}

Vec3 NavigationAdapter::extents_of(const CyNavPathRequest& request) const noexcept {
    const Vec3 extents = vec3(request.extents);
    return (extents.x == 0.0F && extents.y == 0.0F && extents.z == 0.0F) ? config_.default_extents
                                                                         : extents;
}

// --- Path queries
// ------------------------------------------------------------------------------------

CyResult NavigationAdapter::find_path(const CyNavPathRequest& request, Span<f32> out_points_xyz,
                                      CyNavPathResult& out_result) noexcept {
    const u32 world = named_world(request.world);
    const navigation::NavMesh* mesh = worlds_->mesh(world);
    if (mesh == nullptr) {
        return abi::report(CY_RESULT_NOT_FOUND, "no navigation mesh is bound for that world");
    }
    // Per-call scratch: this entry is callable from a job worker, so nothing here is shared.
    navigation::PathCorridor corridor(*allocator_);
    Array<PathPoint> points(*allocator_);
    const Vec3 start = vec3(request.start);
    const Vec3 end = vec3(request.end);
    const navigation::PathResult result =
        navigation::find_path(*mesh, start, end, extents_of(request),
                              filter_of(request, worlds_->costs(world)), corridor);
    if (Status made = straighten_into(*mesh, corridor, result, start, end, points, out_result);
        !made) {
        return abi::report(made.error());
    }
    copy_points(points.span(), out_points_xyz);
    return CY_RESULT_OK;
}

CyResult NavigationAdapter::request_path(const CyNavPathRequest& request,
                                         CyNavQuery& out_query) noexcept {
    const u32 world = named_world(request.world);
    navigation::PathQueue* queue = worlds_->queue(world);
    if (queue == nullptr) {
        return abi::report(CY_RESULT_NOT_FOUND, "no navigation path queue is bound for that world");
    }
    const Expected<QueryId, Error> submitted =
        queue->submit(kScriptOwner, vec3(request.start), vec3(request.end), extents_of(request),
                      filter_of(request, worlds_->costs(world)), static_cast<u32>(clock_->tick));
    if (!submitted) {
        return abi::report(submitted.error());
    }
    if (Status noted = note_world(world); !noted) {
        (void)queue->cancel(*submitted);
        return abi::report(noted.error());
    }
    const CyNavQuery id = pack_query(world, *submitted);
    ScriptQuery record(*allocator_);
    record.id = id;
    record.start = vec3(request.start);
    record.end = vec3(request.end);
    record.result.struct_size = static_cast<u32>(sizeof(CyNavPathResult));
    if (Status inserted =
            insert_at(queries_, sorted_index(queries_, id, &ScriptQuery::id), std::move(record));
        !inserted) {
        (void)queue->cancel(*submitted);
        return abi::report(inserted.error());
    }
    out_query = id;
    return CY_RESULT_OK;
}

CyResult NavigationAdapter::take_ready(ScriptQuery& query) noexcept {
    const u32 world = world_of(query.id);
    navigation::PathQueue* queue = worlds_->queue(world);
    const navigation::NavMesh* mesh = worlds_->mesh(world);
    if (queue == nullptr || mesh == nullptr) {
        return abi::report(CY_RESULT_NOT_FOUND, "the query's navigation world is no longer bound");
    }
    navigation::PathCorridor corridor(*allocator_);
    navigation::PathResult result;
    if (!queue->consume(id_of(query.id), corridor, result)) {
        return abi::report(CY_RESULT_NOT_FOUND, "the path query has no result to take");
    }
    Array<PathPoint> points(*allocator_);
    if (Status made =
            straighten_into(*mesh, corridor, result, query.start, query.end, points, query.result);
        !made) {
        return abi::report(made.error());
    }
    if (!query.points.resize(points.size() * 3U)) {
        return abi::report(CY_RESULT_OUT_OF_MEMORY, "navigation query path");
    }
    copy_points(points.span(), query.points.span());
    query.taken = true;
    return CY_RESULT_OK;
}

CyResult NavigationAdapter::poll_path(CyNavQuery query, Span<f32> out_points_xyz,
                                      CyNavPathResult& out_result) noexcept {
    ScriptQuery* record = find_query(query);
    if (record == nullptr) {
        return abi::report(CY_RESULT_NOT_FOUND,
                           "no such path query: it was consumed, retired or never issued");
    }
    const auto index = static_cast<usize>(record - queries_.begin());
    if (record->cancelled) {
        out_result.state = CY_NAV_QUERY_CANCELLED;
        queries_.erase(index);  // retired: answered CANCELLED once
        return CY_RESULT_OK;
    }
    if (!record->taken) {
        const navigation::PathQueue* queue = worlds_->queue(world_of(query));
        if (queue == nullptr) {
            return abi::report(CY_RESULT_NOT_FOUND,
                               "the query's navigation world is no longer bound");
        }
        if (queue->state(id_of(query)) == QueryState::Pending) {
            out_result.state = CY_NAV_QUERY_PENDING;
            return CY_RESULT_OK;
        }
        if (const CyResult taken = take_ready(*record); taken != CY_RESULT_OK) {
            return taken;
        }
    }
    out_result = record->result;
    // Left READY, and nothing written, when the caller's buffer cannot hold the whole path.
    if (out_points_xyz.size() < record->points.size()) {
        return CY_RESULT_OK;
    }
    std::ranges::copy(record->points, out_points_xyz.begin());
    queries_.erase(index);
    return CY_RESULT_OK;
}

CyResult NavigationAdapter::cancel_path(CyNavQuery query) noexcept {
    ScriptQuery* record = find_query(query);
    if (record == nullptr) {
        return abi::report(CY_RESULT_NOT_FOUND,
                           "no such path query: it was consumed, retired or never issued");
    }
    if (record->taken) {
        // Its path was already out of the queue; dropping it is the whole of cancelling it.
        queries_.erase(static_cast<usize>(record - queries_.begin()));
        return CY_RESULT_OK;
    }
    if (navigation::PathQueue* queue = worlds_->queue(world_of(query)); queue != nullptr) {
        (void)queue->cancel(id_of(query));
        // A search that already completed is not cancelled by the queue; take its result so the
        // corridor does not sit in the queue for ever.
        navigation::PathCorridor corridor(*allocator_);
        navigation::PathResult result;
        (void)queue->consume(id_of(query), corridor, result);
    }
    record->cancelled = true;
    return CY_RESULT_OK;
}

// --- Agents: the ABI half
// --------------------------------------------------------------------------

CyResult NavigationAdapter::agent_configure(CyEntity entity, const CyNavAgentParams& params,
                                            bool& out_structural) noexcept {
    out_structural = false;
    const ecs::Entity target = ecs::Entity::from_bits(entity);
    if (entity == CY_ENTITY_NULL || !world_->is_alive(target)) {
        return abi::report(CY_RESULT_NOT_FOUND, "nav_agent_configure: the entity is not alive");
    }
    const u32 named = named_world(params.world);
    if (worlds_->mesh(named) == nullptr) {
        return abi::report(CY_RESULT_NOT_FOUND, "no navigation mesh is bound for that world");
    }
    navigation::Crowd* crowd = crowd_for(named);
    if (crowd == nullptr || !note_world(named)) {
        return abi::report(CY_RESULT_OUT_OF_MEMORY, "navigation crowd");
    }

    NavAgent value;
    if (const auto* existing = world_->get<NavAgent>(target, components_.agent);
        existing != nullptr) {
        value = *existing;
    } else if (motion_ != nullptr) {
        (void)motion_->position(entity, value.position);
    }
    apply_params(params, value);

    Agent* agent = find_agent(entity);
    if (agent != nullptr && agent->world != named) {
        leave_world(*agent, value);
    }
    value.world = named;
    if (const CyResult stored = store_component(target, value, out_structural);
        stored != CY_RESULT_OK) {
        return stored;
    }
    if (agent == nullptr) {
        agent = add_record(entity);
        if (agent == nullptr) {
            return abi::report(CY_RESULT_OUT_OF_MEMORY, "navigation agent record");
        }
    }
    agent->world = named;
    return join_crowd(*agent, *crowd, value);
}

void NavigationAdapter::leave_world(Agent& agent, NavAgent& value) noexcept {
    // A different navigation world is a different mesh: whatever it was doing is void.
    if (navigation::Crowd* old = find_crowd(agent.world); old != nullptr) {
        (void)old->remove(agent.crowd);
    }
    agent.crowd = navigation::kInvalidCrowdAgent;
    leave_group(agent);
    agent.path.clear();
    agent.order = Order::None;
    value.status = NavPathStatus::Idle;
    value.event_pending = false;
}

CyResult NavigationAdapter::store_component(ecs::Entity entity, const NavAgent& value,
                                            bool& out_structural) noexcept {
    if (world_->has(entity, components_.agent)) {
        const Status set = world_->set(entity, components_.agent, value);
        return set ? CY_RESULT_OK : abi::report(set.error());
    }
    const Status added = world_->add(entity, components_.agent, &value);
    if (!added) {
        return abi::report(added.error());
    }
    out_structural = true;
    return CY_RESULT_OK;
}

NavigationAdapter::Agent* NavigationAdapter::add_record(u64 entity) noexcept {
    Agent record(*allocator_);
    record.entity = entity;
    const usize index = sorted_index(agents_, entity, &Agent::entity);
    if (!insert_at(agents_, index, std::move(record))) {
        return nullptr;
    }
    return &agents_[index];
}

CyResult NavigationAdapter::join_crowd(Agent& agent, navigation::Crowd& crowd,
                                       const NavAgent& value) noexcept {
    if (agent.crowd != navigation::kInvalidCrowdAgent) {
        if (navigation::CrowdAgent* member = crowd.agent(agent.crowd); member != nullptr) {
            member->params = value.avoidance;
            agent.squeezes = false;
        }
        return CY_RESULT_OK;
    }
    const Expected<navigation::CrowdAgentId, Error> added =
        crowd.add(value.position, value.avoidance);
    if (!added) {
        return abi::report(added.error());
    }
    agent.crowd = *added;
    return CY_RESULT_OK;
}

CyResult NavigationAdapter::agent_move_to(CyEntity entity, const f32* target_xyz) noexcept {
    Agent* agent = find_agent(entity);
    if (agent == nullptr || !world_->has(ecs::Entity::from_bits(entity), components_.agent)) {
        return abi::report(CY_RESULT_NOT_FOUND, "nav_agent_move_to: the entity is not an agent");
    }
    // Applied in the next update, never here: see the header.
    agent->order = Order::Move;
    agent->order_target = vec3(target_xyz);
    return CY_RESULT_OK;
}

CyResult NavigationAdapter::agent_stop(CyEntity entity) noexcept {
    Agent* agent = find_agent(entity);
    if (agent == nullptr || !world_->has(ecs::Entity::from_bits(entity), components_.agent)) {
        return abi::report(CY_RESULT_NOT_FOUND, "nav_agent_stop: the entity is not an agent");
    }
    agent->order = Order::Stop;
    return CY_RESULT_OK;
}

CyResult NavigationAdapter::agent_state(CyEntity entity,
                                        CyNavAgentState& out_state) const noexcept {
    const Agent* agent = find_agent(entity);
    const NavAgent* component =
        agent != nullptr ? world_->get<NavAgent>(ecs::Entity::from_bits(entity), components_.agent)
                         : nullptr;
    if (component == nullptr) {
        return abi::report(CY_RESULT_NOT_FOUND, "nav_agent_state: the entity is not an agent");
    }
    out_state.status = static_cast<u32>(component->status);
    out_state.flags = component->event_pending ? CY_NAV_AGENT_EVENT : 0U;
    write3(out_state.position, component->position);
    write3(out_state.target, component->target);

    if (component->status == NavPathStatus::Following) {
        const navigation::Crowd* crowd = find_crowd(agent->world);
        const navigation::CrowdAgent* member =
            crowd != nullptr ? crowd->agent(agent->crowd) : nullptr;
        if (member != nullptr) {
            write3(out_state.velocity, member->velocity);
        }
        // In a group the field knows the rest of the way, to within the group's own width.
        const Group* group = find_group(agent->group);
        out_state.remaining_distance =
            group == nullptr
                ? walk_left(agent->path.span().subspan(component->path_cursor), component->position)
                : std::max(horizontal_distance(component->position, component->target),
                           group->field.reachable_at(component->position)
                               ? group->field.cost_at(component->position)
                               : 0.0F);
    } else if (component->status == NavPathStatus::Computing) {
        out_state.remaining_distance = length(component->target - component->position);
    }
    return CY_RESULT_OK;
}

// --- Agents: the fixed step
// ------------------------------------------------------------------------

void NavigationAdapter::remove_agent(usize index) noexcept {
    if (navigation::Crowd* crowd = find_crowd(agents_[index].world); crowd != nullptr) {
        (void)crowd->remove(agents_[index].crowd);
    }
    if (navigation::PathQueue* queue = worlds_->queue(agents_[index].world); queue != nullptr) {
        (void)queue->cancel(agents_[index].waiting);
    }
    leave_group(agents_[index]);
    agents_.erase(index);
}

void NavigationAdapter::prune_and_refresh() noexcept {
    for (usize index = agents_.size(); index > 0; --index) {
        const Agent& agent = agents_[index - 1U];
        const ecs::Entity entity = ecs::Entity::from_bits(agent.entity);
        if (!world_->is_alive(entity) || !world_->has(entity, components_.agent)) {
            remove_agent(index - 1U);
        }
    }
    for (Agent& agent : agents_.span()) {
        auto* component =
            world_->get_mut<NavAgent>(ecs::Entity::from_bits(agent.entity), components_.agent);
        // The event lasts from the update that raised it to the next one: exactly one tick.
        component->event_pending = false;
        if (motion_ != nullptr) {
            (void)motion_->position(agent.entity, component->position);
        }
        if (navigation::Crowd* crowd = find_crowd(agent.world); crowd != nullptr) {
            if (navigation::CrowdAgent* member = crowd->agent(agent.crowd); member != nullptr) {
                member->position = component->position;
                member->desired_velocity = Vec3{};
            }
        }
    }
}

navigation::NavAgent& NavigationAdapter::component_of(const Agent& agent) noexcept {
    // `prune_and_refresh` has just dropped every agent without one.
    return *world_->get_mut<NavAgent>(ecs::Entity::from_bits(agent.entity), components_.agent);
}

void NavigationAdapter::apply_orders(u32 tick) noexcept {
    for (Agent& agent : agents_.span()) {
        if (agent.order != Order::None) {
            apply_order(agent, component_of(agent), tick);
        }
    }
}

void NavigationAdapter::apply_order(Agent& agent, NavAgent& component, u32 tick) noexcept {
    const Order order = agent.order;
    agent.order = Order::None;
    if (order == Order::Join) {
        await_group(agent, component);
        return;
    }
    navigation::PathQueue* queue = worlds_->queue(agent.world);
    const QueryId waiting = component.query;
    let_go(agent, component);

    const bool here =
        order == Order::Move &&
        horizontal_distance(component.position, agent.order_target) <= component.arrival_distance;
    if ((order != Order::Move || here) && queue != nullptr) {
        (void)queue->cancel(waiting);
    }
    if (order == Order::Stop) {
        component.status = NavPathStatus::Idle;
        component.target = component.position;
        return;
    }
    component.target = agent.order_target;
    if (here) {
        raise_event(component, NavPathStatus::Arrived);
        return;
    }
    walk_alone(agent, component, waiting, tick);
}

void NavigationAdapter::walk_alone(Agent& agent, NavAgent& component, QueryId waiting,
                                   u32 tick) noexcept {
    navigation::PathQueue* queue = worlds_->queue(agent.world);
    if (queue == nullptr) {
        finish(agent, component, NavPathStatus::Failed);
        return;
    }
    navigation::PathFilter filter;
    filter.costs = product(worlds_->costs(agent.world), component.costs);
    filter.areas = component.areas;
    filter.capabilities = component.capabilities;
    // An agent sent somewhere else while it waits keeps its turn, or one that follows
    // something that moves would never get one.
    const bool kept = queue->replace(waiting, component.position, component.target,
                                     config_.default_extents, filter);
    const Expected<QueryId, Error> issued =
        kept ? Expected<QueryId, Error>(waiting)
             : queue->submit(agent.entity, component.position, component.target,
                             config_.default_extents, filter, tick);
    if (!issued) {
        finish(agent, component, NavPathStatus::Failed);
        return;
    }
    ++agent_paths_;
    agent.waiting = *issued;
    component.query = *issued;
    component.status = NavPathStatus::Computing;
    component.last_repath_tick = tick;
}

void NavigationAdapter::follow_mesh(u32 tick) noexcept {
    follow_grounds();
    // By index, and only those there are now: a group whose target is covered is ordered again.
    const usize count = groups_.size();
    for (usize index = 0; index < count; ++index) {
        Group& group = groups_[index];
        const Ground* ground = find_ground(group.ground);
        if (ground != nullptr && !ground->changed.is_empty() && group.stage != Stage::Ordered) {
            refresh_group(group, *ground);
        }
        const bool lost = group.stage != Stage::Ordered &&
                          (ground == nullptr || !group.field.passable_at(group.target));
        if (lost && group.stage == Stage::Walking) {
            order_again(index);
        } else if (lost) {
            group.stage = Stage::Ordered;
        }
    }
    for (Agent& agent : agents_.span()) {
        NavAgent& component = component_of(agent);
        const bool own = agent.group == 0 || agent.away;
        if (own && component.status == NavPathStatus::Following) {
            refresh_path(agent, component, tick);
        }
    }
}

void NavigationAdapter::refresh_path(Agent& agent, NavAgent& component, u32 tick) noexcept {
    const navigation::NavMesh* mesh = worlds_->mesh(agent.world);
    if (mesh == nullptr || mesh->version() == component.corridor_version) {
        return;
    }
    const Aabb changed = mesh->changed_since(component.corridor_version);
    component.corridor_version = mesh->version();
    if (agent.partial ||
        crosses(component.position, agent.path.span().subspan(component.path_cursor), changed)) {
        walk_alone(agent, component, component.query, tick);
    }
}

void NavigationAdapter::advance_queues(u32 tick) noexcept {
    for (const u32 world : used_worlds_.span()) {
        if (navigation::PathQueue* queue = worlds_->queue(world); queue != nullptr) {
            (void)queue->update(tick);
        }
    }
}

void NavigationAdapter::take_queries() noexcept {
    for (ScriptQuery& query : queries_.span()) {
        const navigation::PathQueue* queue = worlds_->queue(world_of(query.id));
        if (!query.taken && !query.cancelled && queue != nullptr &&
            queue->state(id_of(query.id)) == QueryState::Ready) {
            (void)take_ready(query);  // one that cannot be is told of when it is asked for
        }
    }
}

void NavigationAdapter::take_paths() noexcept {
    for (Agent& agent : agents_.span()) {
        auto* component =
            world_->get_mut<NavAgent>(ecs::Entity::from_bits(agent.entity), components_.agent);
        // One that waits for a group's way is Computing too, and has no query. One that pursues
        // somebody may walk on by its last path while it has one.
        if (component->status != NavPathStatus::Computing &&
            (component->status != NavPathStatus::Following ||
             component->query == navigation::kInvalidQuery)) {
            continue;
        }
        navigation::PathQueue* queue = worlds_->queue(agent.world);
        const navigation::NavMesh* mesh = worlds_->mesh(agent.world);
        if (queue == nullptr || mesh == nullptr ||
            queue->state(component->query) == QueryState::Cancelled) {
            finish(agent, *component, NavPathStatus::Failed);
            continue;
        }
        if (queue->state(component->query) != QueryState::Ready) {
            continue;
        }
        navigation::PathCorridor corridor(*allocator_);
        navigation::PathResult result;
        (void)queue->consume(component->query, corridor, result);
        component->query = navigation::kInvalidQuery;
        agent.waiting = navigation::kInvalidQuery;
        CyNavPathResult described{};
        agent.partial = result.partial;
        const Status made = straighten_into(*mesh, corridor, result, component->position,
                                            component->target, agent.path, described);
        if (!made || agent.path.empty()) {
            finish(agent, *component, NavPathStatus::Failed);
            continue;
        }
        component->status = NavPathStatus::Following;
        component->path_cursor = 0;
        component->corridor_version = mesh->version();
        agent.nearest = math::kInfinity;
        agent.stalled = 0.0F;
    }
}

void NavigationAdapter::steer(f32 dt) noexcept {
    for (Agent& agent : agents_.span()) {
        NavAgent& component = component_of(agent);
        if (component.status != NavPathStatus::Following) {
            continue;
        }
        if (agent.group != 0 && !agent.away) {
            steer_in_group(agent, component, dt);
        } else {
            steer_along_path(agent, component, dt);
        }
    }
    for (WorldCrowd& entry : crowds_.span()) {
        navigation::CrowdReport report;
        (void)entry.crowd.step(dt, report);
    }
}

void NavigationAdapter::steer_along_path(Agent& agent, NavAgent& component, f32 dt) noexcept {
    const PathPoint& last = agent.path[agent.path.size() - 1U];
    const f32 to_end = horizontal_distance(component.position, last.position);
    if (to_end <= component.arrival_distance) {
        drop_path(agent, component);
        finish(agent, component, NavPathStatus::Arrived);
        return;
    }
    u32 cursor = component.path_cursor;
    const Vec3 desired =
        navigation::follow_path(agent.path.span(), component.position,
                                component.avoidance.max_speed, component.arrival_distance, cursor);
    component.path_cursor = cursor;
    const f32 left = walk_left(agent.path.span().subspan(cursor), component.position);
    const bool nearer =
        left < agent.nearest - (component.avoidance.max_speed * kLeastPace * kStalledSeconds);
    agent.nearest = nearer ? left : agent.nearest;
    agent.stalled = nearer ? 0.0F : agent.stalled + dt;
    squeeze_past(agent, component, last.position);
    if (navigation::Crowd* crowd = find_crowd(agent.world); crowd != nullptr) {
        crowd->set_desired_velocity(agent.crowd, no_further_than(desired, to_end, dt));
    }
}

void NavigationAdapter::squeeze_past(Agent& agent, const NavAgent& component, Vec3 end) noexcept {
    if (agent.squeezes || agent.stalled >= kStalledSeconds) {
        set_squeezing(agent, component,
                      stands_at(agent, component, component.position, kBesideBodies) &&
                          !stands_at(agent, component, end, 1.0F));
    }
}

void NavigationAdapter::set_squeezing(Agent& agent, const NavAgent& component, bool on) noexcept {
    if (agent.squeezes == on) {
        return;
    }
    agent.squeezes = on;
    navigation::Crowd* crowd = find_crowd(agent.world);
    if (navigation::CrowdAgent* member = crowd != nullptr ? crowd->agent(agent.crowd) : nullptr;
        member != nullptr) {
        member->params.max_neighbours = on ? 0U : component.avoidance.max_neighbours;
    }
}

bool NavigationAdapter::stands_at(const Agent& agent, const NavAgent& component, Vec3 point,
                                  f32 bodies) noexcept {
    return std::ranges::any_of(agents_, [&](const Agent& other) {
        const NavAgent& theirs = component_of(other);
        // Nobody passes through an enemy, so one is no reason to try.
        return other.entity != agent.entity && other.world == agent.world &&
               !hostile(agent, other) && theirs.status != NavPathStatus::Following &&
               (agent.group == 0 || other.stood_with != agent.group) &&
               horizontal_distance(theirs.position, point) <
                   (component.avoidance.radius + theirs.avoidance.radius) * bodies;
    });
}

void NavigationAdapter::move(f32 dt) noexcept {
    sort_sides(dt);
    for (Agent& agent : agents_.span()) {
        auto* component =
            world_->get_mut<NavAgent>(ecs::Entity::from_bits(agent.entity), components_.agent);
        navigation::Crowd* crowd = find_crowd(agent.world);
        navigation::CrowdAgent* member = crowd != nullptr ? crowd->agent(agent.crowd) : nullptr;
        if (member == nullptr) {
            continue;
        }
        if (component->status != NavPathStatus::Following) {
            // It stands, so the others must not avoid it as if it moved the way it is pushed.
            member->velocity = Vec3{};
            continue;
        }
        if (dt > 0.0F) {
            const Vec3 step = member->velocity * dt;
            const Vec3 allowed = allowed_step(agent, *component, step);
            member->velocity = allowed == step ? member->velocity : allowed * (1.0F / dt);
        }
        const Vec3 velocity = member->velocity;
        const Vec3 moved = motion_ != nullptr
                               ? motion_->drive(agent.entity, component->position, velocity, dt)
                               : component->position + (velocity * dt);
        component->position = moved;
        member->position = moved;
    }
}

Status NavigationAdapter::update(f32 dt) noexcept {
    const auto tick = static_cast<u32>(clock_->tick);
    prune_and_refresh();
    follow_mesh(tick);
    apply_orders(tick);
    apply_errands(tick);
    search_fields(tick);
    advance_queues(tick);
    take_queries();
    take_paths();
    steer(dt);
    drop_empty_groups();
    move(dt);
    return ok();
}

void bind(cy::abi::Host& host, NavigationAdapter* adapter) noexcept {
    host.game.navigation = adapter;
}

}  // namespace cy::game_backend
