// SPDX-License-Identifier: MIT
#include "play_navigation.h"

#include <cy/core/base/diagnostic_sink.h>
#include <cy/scene/node.h>

#include <algorithm>
#include <cmath>
#include <optional>
#include <unordered_map>
#include <utility>

namespace cy::game_backend {
namespace {

namespace nav = navigation;
namespace ser = scene::serialization;

/// A path asked for in one step is there in the next, unless others were asked for before it.
constexpr u32 kPathLatency = 1;
/// How much searching a step does before the rest waits for the next: four long searches or a dozen
/// short ones, about 2 ms. `PathQueue::set_update_budget`.
constexpr u32 kSearchPerStep = 8192;
/// How many obstacles come, go or move in one step. Each takes up to a millisecond of cutting the
/// mesh, so when a dozen buildings fall at once the last opens the way a tenth of a second later.
constexpr usize kObstaclesPerStep = 2;
/// How far a link's end may be from the mesh: what the editor's own bake allows it.
constexpr Vec3 kLinkSnap{1.0F, 2.0F, 1.0F};
/// How far under a node its mesh is looked for.
constexpr Vec3 kStandingReach{0.5F, 4.0F, 0.5F};
/// The same, for a floor that is under it and not beside it.
constexpr Vec3 kUnderneath{0.02F, 4.0F, 0.02F};

/// `shape`, which is about its node's place, with the node at `at`.
[[nodiscard]] nav::NavObstacleShape shape_at(nav::NavObstacleShape shape, Vec3 at) noexcept {
    shape.centre = shape.centre + at;
    shape.bounds = Aabb::from_min_max(shape.bounds.min + at, shape.bounds.max + at);
    return shape;
}

/// A link whose ends are not on the mesh is left out, as the editor leaves it out.
[[nodiscard]] Status add_links(const ser::World& authored, u32 world, Allocator& allocator,
                               nav::NavMesh& mesh) noexcept {
    Array<nav::NavLink> links(allocator);
    if (Status read = gather_navigation(authored, world, navigation_link, links); !read) {
        return read;
    }
    for (const nav::NavLink& link : links) {
        if (!mesh.add_link(link, kLinkSnap)) {
            emit_diagnostic(DiagnosticSeverity::Warning, "navigation",
                            "a navigation link's ends are not on the mesh, and it is left out");
        }
    }
    return ok();
}

}  // namespace

struct PlayNavigation::Level {
    Level(Allocator& allocator, u32 number, f32 tile_size) noexcept
        : world(number),
          mesh(allocator, Name::intern("play.agent"), tile_size),
          queue(allocator, mesh, kPathLatency) {
        queue.set_update_budget(kSearchPerStep);
    }

    u32 world;
    nav::NavMesh mesh;
    nav::PathQueue queue;
};

class PlayNavigation::Motion final : public AgentMotion {
public:
    Motion(gameplay::PlaySession& session, CharacterAdapter& characters,
           const nav::NavWorlds& worlds, const nav::NavComponents& components) noexcept
        : session_(&session),
          characters_(&characters),
          worlds_(&worlds),
          agent_(components.agent) {}

    /// Where its body is, or, for a node that has none, where its feet are. A model's node is its
    /// middle, and from there the top of a rock beside it is nearer than the ground it stands on.
    [[nodiscard]] bool position(CyEntity entity, Vec3& out) const noexcept override {
        const scene::Node node = session_->tree()->node(abi::from_abi(entity));
        if (!node.valid()) {
            return false;
        }
        const physics::CharacterController* character = characters_->controller(entity);
        out = character != nullptr ? character->state().transform.translation
                                   : node.world_transform().translation;
        if (character == nullptr && body_of(entity).is_null()) {
            out.y -= lift(entity, out);
        }
        return true;
    }

    [[nodiscard]] Vec3 drive(CyEntity entity, Vec3 from, Vec3 velocity, f32 dt) noexcept override {
        const scene::Node node = session_->tree()->node(abi::from_abi(entity));
        if (!node.valid() || !node.effective_enabled()) {
            return from;
        }
        if (characters_->controller(entity) != nullptr) {
            return walk(entity, from, velocity, dt);
        }
        if (const physics::BodyHandle body = body_of(entity); !body.is_null()) {
            return push(body, from, velocity, dt);
        }
        return carry(node, from, velocity, dt);
    }

    /// Bodies driven in the last step and not in this one are left standing, not coasting.
    void settle() noexcept {
        for (const physics::BodyHandle body : pushed_before_) {
            if (std::ranges::find(pushed_, body) == pushed_.end()) {
                hold(body, Vec3{});
            }
        }
        pushed_before_.swap(pushed_);
        pushed_.clear();
        std::erase_if(lifts_, [this](const auto& lift) {
            return !session_->tree()->node(abi::from_abi(lift.first)).valid();
        });
    }

    /// Bodies are the solver's, and in no archive.
    void keep(StateArchive& archive) noexcept {
        Array<Lift> lifts;
        for (const auto& [entity, height] : lifts_) {
            (void)lifts.push_back(Lift{entity, height});
        }
        std::ranges::sort(lifts, {}, &Lift::entity);  // the same state is the same bytes
        archive.list(
            lifts, [] { return Lift{}; },
            [&archive](Lift& lift) { archive(lift.entity, lift.height); });
        lifts_.clear();
        for (const Lift& lift : lifts) {
            lifts_.emplace(lift.entity, lift.height);
        }
    }

private:
    struct Lift {
        CyEntity entity = 0;
        f32 height = 0.0F;
    };

    [[nodiscard]] Vec3 walk(CyEntity entity, Vec3 from, Vec3 velocity, f32 dt) noexcept {
        CyCharacterInput input{};
        input.struct_size = static_cast<u32>(sizeof(input));
        input.desired_velocity[0] = velocity.x;
        input.desired_velocity[2] = velocity.z;
        const CyResult moved = characters_->move(entity, input, dt);
        return moved == CY_RESULT_OK
                   ? characters_->controller(entity)->state().transform.translation
                   : from;
    }

    /// Where the solver will have it; the next step reads where it really went.
    [[nodiscard]] Vec3 push(physics::BodyHandle body, Vec3 from, Vec3 velocity, f32 dt) {
        const Vec3 level{velocity.x, 0.0F, velocity.z};
        hold(body, level);
        pushed_.push_back(body);
        return from + (level * dt);
    }

    /// The horizontal velocity only: how a body falls is the solver's.
    void hold(physics::BodyHandle body, Vec3 velocity) noexcept {
        physics::PhysicsServer& server = *session_->physics_server();
        if (const auto state = server.body_state(body); state) {
            velocity.y = state->linear_velocity.y;
            (void)server.set_body_velocity(body, velocity, state->angular_velocity);
        }
    }

    [[nodiscard]] physics::BodyHandle body_of(CyEntity entity) const noexcept {
        return session_->bridge()->body_of(abi::from_abi(entity));
    }

    /// `from` and what is returned are its feet. The node goes as far as they do.
    [[nodiscard]] Vec3 carry(const scene::Node& node, Vec3 from, Vec3 velocity, f32 dt) noexcept {
        Vec3 way = Vec3{velocity.x, 0.0F, velocity.z} * dt;
        way.y = floor_at(node.entity(), from + way, kStandingReach).value_or(from.y) -
                floor_at(node.entity(), from, kStandingReach).value_or(from.y);
        return node.set_world_position(node.world_transform().translation + way) ? from + way
                                                                                 : from;
    }

    /// How far a node at `at` is above its feet: measured once, when there is a floor right under
    /// it, and until then as if it were its middle.
    [[nodiscard]] f32 lift(CyEntity entity, Vec3 at) const noexcept {
        if (const auto known = lifts_.find(entity); known != lifts_.end()) {
            return known->second;
        }
        const ecs::Entity named = abi::from_abi(entity);
        if (const std::optional<f32> floor = floor_at(named, at, kUnderneath)) {
            return lifts_.emplace(entity, at.y - *floor).first->second;
        }
        const auto* agent = session_->world()->get<nav::NavAgent>(named, agent_);
        return agent == nullptr ? 0.0F : agent->avoidance.height * 0.5F;
    }

    [[nodiscard]] std::optional<f32> floor_at(ecs::Entity entity, Vec3 at,
                                              Vec3 reach) const noexcept {
        const auto* agent = session_->world()->get<nav::NavAgent>(entity, agent_);
        const nav::NavMesh* mesh = agent == nullptr ? nullptr : worlds_->mesh(agent->world);
        Vec3 nearest;
        const bool found =
            mesh != nullptr && mesh->find_nearest(at, reach, nav::kAllAreas, nearest).valid();
        return found ? std::optional<f32>(nearest.y) : std::nullopt;
    }

    gameplay::PlaySession* session_;
    CharacterAdapter* characters_;
    const nav::NavWorlds* worlds_;
    ecs::ComponentTypeId agent_;
    std::vector<physics::BodyHandle> pushed_;
    std::vector<physics::BodyHandle> pushed_before_;
    /// Of the nodes that walk now. Looked up only, so its order is nobody's business.
    mutable std::unordered_map<CyEntity, f32> lifts_;
};

PlayNavigation::PlayNavigation(Allocator& allocator, gameplay::PlaySession& session,
                               CharacterAdapter& characters) noexcept
    : allocator_(&allocator), session_(&session), characters_(&characters), worlds_(allocator) {}

PlayNavigation::~PlayNavigation() = default;

Status PlayNavigation::start(abi::Host& host, const ser::World& authored,
                             const std::string& directory, std::string& problem) {
    Array<NavigationWorldRecord> records(*allocator_);
    if (Status read = read_navigation_worlds(authored, records); !read) {
        return read;
    }
    if (records.empty()) {
        return ok();
    }
    u32 first = 0;
    for (const NavigationWorldRecord& record : records) {
        if (record.bake_identity == 0) {
            emit_diagnostic(DiagnosticSeverity::Warning, "navigation",
                            "a navigation world has never been baked: nothing finds a path on it");
            continue;
        }
        if (Status opened = open(authored, directory, record, problem); !opened) {
            return opened;
        }
        first = first == 0 ? record.world : first;
    }
    const auto components = nav::NavComponents::register_all(*session_->world());
    if (!components) {
        return make_unexpected(components.error());
    }
    motion_ = std::make_unique<Motion>(*session_, *characters_, worlds_, *components);
    NavigationAdapter::Config config;
    config.default_world = first;
    adapter_ = std::make_unique<NavigationAdapter>(*allocator_, *session_->world(), *components,
                                                   worlds_, host.game.clock, config);
    adapter_->set_motion(motion_.get());
    bind(host, adapter_.get());
    combat_ =
        std::make_unique<CombatAdapter>(*allocator_, *session_->world(), *adapter_, motion_.get());
    bind(host, combat_.get());
    clock_ = &host.game.clock;
    for (u32 row = 0; row < authored.nodes().size(); ++row) {
        if (Status watched = watch(authored, row); !watched) {
            return watched;
        }
    }
    return settle_obstacles(obstacles_.size());
}

Status PlayNavigation::watch(const ser::World& authored, u32 row) {
    const auto obstacle = navigation_obstacle(authored, authored.nodes()[row], Mat4::identity());
    if (!obstacle) {
        return ok();
    }
    const auto level = std::ranges::find_if(
        levels_, [&obstacle](const auto& each) { return each->world == obstacle->world; });
    if (level != levels_.end()) {
        obstacles_.push_back({session_->entity_at(row), level->get(), obstacle->value, {}});
    }
    return ok();
}

Status PlayNavigation::settle_obstacles(usize most) noexcept {
    usize changed = 0;
    const usize first = next_obstacle_;
    for (usize turn = 0; turn < obstacles_.size() && changed < most; ++turn) {
        next_obstacle_ = (first + turn) % obstacles_.size();
        Obstacle& obstacle = obstacles_[next_obstacle_];
        const auto settled = settle_obstacle(obstacle, session_->tree()->node(obstacle.entity));
        if (!settled) {
            return make_unexpected(settled.error());
        }
        changed += *settled ? 1U : 0U;
    }
    ++next_obstacle_;
    std::erase_if(obstacles_, [this](const Obstacle& obstacle) {
        return obstacle.placed == nav::kInvalidObstacle &&
               !session_->tree()->node(obstacle.entity).valid();
    });
    return ok();
}

Expected<bool, Error> PlayNavigation::settle_obstacle(Obstacle& obstacle,
                                                      const scene::Node& node) noexcept {
    const bool stands = node.valid() && node.effective_enabled();
    const Vec3 at = stands ? node.world_transform().translation : obstacle.at;
    const bool placed = obstacle.placed != nav::kInvalidObstacle;
    if (placed == stands && at == obstacle.at) {
        return false;
    }
    if (placed) {
        if (Status removed = obstacle.level->mesh.remove_obstacle(obstacle.placed); !removed) {
            return make_unexpected(removed.error());
        }
        obstacle.placed = nav::kInvalidObstacle;
    }
    if (stands) {
        const auto added = obstacle.level->mesh.add_obstacle(shape_at(obstacle.shape, at));
        if (!added) {
            return make_unexpected(added.error());
        }
        obstacle.placed = *added;
        obstacle.at = at;
    }
    return placed || stands;
}

Status PlayNavigation::open(const ser::World& authored, const std::string& directory,
                            const NavigationWorldRecord& record, std::string& problem) {
    auto asset = read_navigation_bake(*allocator_, directory, record, problem);
    if (!asset) {
        return make_unexpected(asset.error());
    }
    const nav::NavBakeSettings settings = asset->settings;
    auto level = std::make_unique<Level>(*allocator_, record.world, settings.tile_size);
    level->mesh.set_carving(true);
    level->mesh.set_profile(nav::agent_profile(settings, Name::intern("play.agent")));
    if (Status installed = nav::install_nav_bake(std::move(*asset), level->mesh); !installed) {
        return installed;
    }
    Array<nav::NavAreaVolume> areas(*allocator_);
    Status ready = gather_navigation(authored, record.world, navigation_area, areas);
    ready = ready ? add_links(authored, record.world, *allocator_, level->mesh) : ready;
    ready = ready ? worlds_.bind(record.world, level->mesh, level->queue) : ready;
    ready = ready ? worlds_.set_costs(record.world, nav::area_costs(areas.span())) : ready;
    levels_.push_back(std::move(level));
    return ready;
}

Status PlayNavigation::update(f32 dt) noexcept {
    if (!adapter_) {
        return ok();
    }
    if (Status settled = settle_obstacles(kObstaclesPerStep); !settled) {
        return settled;
    }
    if (Status fought = combat_->update(clock_->tick, dt); !fought) {
        return fought;
    }
    const Status updated = adapter_->update(dt);
    motion_->settle();
    return updated;
}

void PlayNavigation::keep(StateArchive& archive) noexcept {
    bool there = adapter_ != nullptr;
    archive(there);
    if (there != (adapter_ != nullptr)) {
        archive.refuse();
    }
    if (!there || !archive.ok()) {
        return;
    }
    keep_obstacles(archive);
    motion_->keep(archive);
    adapter_->keep(archive);
    combat_->keep(archive);
}

void PlayNavigation::keep_obstacles(StateArchive& archive) noexcept {
    for (const std::unique_ptr<Level>& level : levels_) {
        level->mesh.keep_obstacles(archive);
    }
    auto count = static_cast<u32>(obstacles_.size());
    auto next = static_cast<u64>(next_obstacle_);
    archive(count, next);
    if (archive.reading()) {
        obstacles_.clear();
        next_obstacle_ = static_cast<usize>(next);
    }
    for (u32 index = 0; index < count && archive.ok(); ++index) {
        if (archive.reading()) {
            obstacles_.push_back({});
        }
        Obstacle& one = obstacles_[index];
        u64 entity = one.entity.bits();
        u32 world = one.level != nullptr ? one.level->world : 0U;
        archive(entity, world, one.shape.centre, one.shape.radius, one.shape.height,
                one.shape.bounds, one.shape.area, one.at, one.placed);
        const auto level =
            std::ranges::find(levels_, world, [](const auto& each) { return each->world; });
        if (level == levels_.end()) {
            archive.refuse();
            return;
        }
        one.entity = ecs::Entity::from_bits(entity);
        one.level = level->get();
    }
}

}  // namespace cy::game_backend
