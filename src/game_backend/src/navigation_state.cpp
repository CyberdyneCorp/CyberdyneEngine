// SPDX-License-Identifier: MIT
// What `NavigationAdapter` knows, to bytes and back (state_archive.h). Openspec change
// `menu-and-saves`.
//
// Between two updates nothing of an update is under way, so what is only scratch in one is left
// out: the sides' grid, and the crowd's.

#include <cy/game_backend/navigation_backend.h>
#include <cy/game_backend/state_archive.h>

namespace cy::game_backend {
namespace {

using navigation::NavMesh;
using navigation::PolyRef;

/// A polygon by its tile and its place in it. Its salt counts how often the tile was laid anew,
/// which is another number in another run. One that is gone is none.
void keep_poly(StateArchive& archive, const NavMesh* mesh, PolyRef& poly) noexcept {
    bool there = mesh != nullptr && mesh->poly(poly) != nullptr;
    u32 tile = there ? poly.tile() : 0U;
    u32 index = there ? poly.poly() : 0U;
    archive(there, tile, index);
    if (archive.reading()) {
        poly = there && mesh != nullptr ? mesh->tile_poly(tile, index) : navigation::kInvalidPoly;
    }
}

void keep_avoidance(StateArchive& archive, navigation::AvoidanceParams& how) noexcept {
    archive(how.radius, how.height, how.max_speed, how.max_acceleration, how.neighbour_distance,
            how.max_neighbours, how.time_horizon, how.time_horizon_obstacles, how.priority,
            how.separation_weight);
}

}  // namespace

void NavigationAdapter::keep(StateArchive& archive) noexcept {
    keep_agents(archive);
    keep_groups(archive);
    keep_worlds(archive);
    archive(next_group_, next_ground_, agent_paths_);
}

void NavigationAdapter::keep_agents(StateArchive& archive) noexcept {
    archive.list(
        agents_, [this] { return Agent(*allocator_); },
        [&](Agent& agent) {
            keep_agent(archive, agent);
            keep_component(archive, agent);
        });
}

void NavigationAdapter::keep_agent(StateArchive& archive, Agent& agent) noexcept {
    archive(agent.entity, agent.world, agent.crowd, agent.order, agent.order_target,
            agent.order_group, agent.joining, agent.group, agent.waiting, agent.partial);
    archive(agent.nearest, agent.least_walk, agent.stalled, agent.stood_with, agent.moved_over,
            agent.has_place, agent.squeezes, agent.errand, agent.errand_point, agent.returns,
            agent.away, agent.place, agent.side);
    const NavMesh* mesh = worlds_->mesh(agent.world);
    archive.list(
        agent.path, [] { return navigation::PathPoint{}; },
        [&archive, mesh](navigation::PathPoint& point) {
            archive(point.position, point.link, point.action, point.enters_link);
            keep_poly(archive, mesh, point.poly);
        });
}

void NavigationAdapter::keep_component(StateArchive& archive, const Agent& agent) noexcept {
    const ecs::Entity entity = ecs::Entity::from_bits(agent.entity);
    auto* component = archive.ok() && world_->is_alive(entity)
                          ? world_->get_mut<navigation::NavAgent>(entity, components_.agent)
                          : nullptr;
    // One that has died since the last update is an agent until the next one.
    bool there = component != nullptr;
    archive(there);
    if (!there) {
        return;
    }
    if (component == nullptr) {
        archive.refuse();
        return;
    }
    archive(component->position, component->target, component->capabilities, component->areas,
            component->query, component->corridor_version, component->path_cursor,
            component->last_repath_tick, component->arrival_distance, component->world,
            component->representation, component->status, component->event_pending,
            component->follows_field);
    component->costs.keep(archive);
    keep_avoidance(archive, component->avoidance);
    keep_poly(archive, worlds_->mesh(component->world), component->poly);
}

void NavigationAdapter::keep_groups(StateArchive& archive) noexcept {
    archive.list(
        grounds_,
        [this] {
            return Ground{0, 0, navigation::FlowGround(*allocator_, navigation::FlowFieldParams{}),
                          Aabb::empty()};
        },
        [&](Ground& ground) {
            archive(ground.id, ground.world, ground.changed);
            ground.cells.keep(archive);
        });
    archive.list(
        groups_, [this] { return Group(*allocator_, 0, Vec3{}, 0.0F); },
        [&](Group& group) {
            archive(group.id, group.world, group.ground, group.members, group.target, group.spacing,
                    group.settle, group.stage);
            archive.bulk(group.slots);
            group.field.keep(archive);
        });
}

void NavigationAdapter::keep_worlds(StateArchive& archive) noexcept {
    archive.bulk(used_worlds_);
    for (const u32 world : used_worlds_.span()) {
        navigation::PathQueue* queue = worlds_->queue(world);
        navigation::Crowd* crowd = archive.ok() ? crowd_for(world) : nullptr;
        if (queue == nullptr || crowd == nullptr) {
            archive.refuse();
            return;
        }
        queue->keep(archive);
        crowd->keep(archive, [&archive](navigation::CrowdAgent& agent) {
            archive(agent.position, agent.velocity, agent.desired_velocity, agent.tier,
                    agent.active);
            keep_avoidance(archive, agent.params);
        });
    }
}

}  // namespace cy::game_backend
