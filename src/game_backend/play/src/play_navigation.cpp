// SPDX-License-Identifier: MIT
#include "play_navigation.h"

#include <cy/core/base/diagnostic_sink.h>
#include <cy/scene/node.h>

#include <algorithm>
#include <cmath>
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
/// How far a link's end may be from the mesh: what the editor's own bake allows it.
constexpr Vec3 kLinkSnap{1.0F, 2.0F, 1.0F};
/// How far under a node its mesh is looked for.
constexpr Vec3 kStandingReach{0.5F, 4.0F, 0.5F};

[[nodiscard]] Status place_obstacles(const ser::World& authored, u32 world, Allocator& allocator,
                                     nav::NavMesh& mesh) noexcept {
    Array<nav::NavObstacleShape> shapes(allocator);
    if (Status read = gather_navigation(authored, world, navigation_obstacle, shapes); !read) {
        return read;
    }
    for (const nav::NavObstacleShape& shape : shapes) {
        if (const auto placed = nav::place_obstacle(mesh, shape); !placed) {
            return make_unexpected(placed.error());
        }
    }
    return ok();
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
    Level(Allocator& allocator, f32 tile_size) noexcept
        : mesh(allocator, Name::intern("play.agent"), tile_size),
          queue(allocator, mesh, kPathLatency) {
        queue.set_update_budget(kSearchPerStep);
    }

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

    [[nodiscard]] bool position(CyEntity entity, Vec3& out) const noexcept override {
        const scene::Node node = session_->tree()->node(abi::from_abi(entity));
        if (!node.valid()) {
            return false;
        }
        const physics::CharacterController* character = characters_->controller(entity);
        out = character != nullptr ? character->state().transform.translation
                                   : node.world_transform().translation;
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
        if (const physics::BodyHandle body = session_->bridge()->body_of(abi::from_abi(entity));
            !body.is_null()) {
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
    }

private:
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

    [[nodiscard]] Vec3 carry(const scene::Node& node, Vec3 from, Vec3 velocity, f32 dt) noexcept {
        Vec3 to = from + (Vec3{velocity.x, 0.0F, velocity.z} * dt);
        to.y += height_under(node, to, from.y) - height_under(node, from, from.y);
        Transform placed = node.world_transform();
        placed.translation = to;
        return node.set_world_transform(placed) ? to : from;
    }

    [[nodiscard]] f32 height_under(const scene::Node& node, Vec3 at, f32 otherwise) const noexcept {
        const auto* agent = session_->world()->get<nav::NavAgent>(node.entity(), agent_);
        const nav::NavMesh* mesh = agent == nullptr ? nullptr : worlds_->mesh(agent->world);
        Vec3 nearest;
        const bool found = mesh != nullptr &&
                           mesh->find_nearest(at, kStandingReach, nav::kAllAreas, nearest).valid();
        return found ? nearest.y : otherwise;
    }

    gameplay::PlaySession* session_;
    CharacterAdapter* characters_;
    const nav::NavWorlds* worlds_;
    ecs::ComponentTypeId agent_;
    std::vector<physics::BodyHandle> pushed_;
    std::vector<physics::BodyHandle> pushed_before_;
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
    return ok();
}

Status PlayNavigation::open(const ser::World& authored, const std::string& directory,
                            const NavigationWorldRecord& record, std::string& problem) {
    auto asset = read_navigation_bake(*allocator_, directory, record, problem);
    if (!asset) {
        return make_unexpected(asset.error());
    }
    const nav::NavBakeSettings settings = asset->settings;
    auto level = std::make_unique<Level>(*allocator_, settings.tile_size);
    level->mesh.set_profile(nav::agent_profile(settings, Name::intern("play.agent")));
    if (Status installed = nav::install_nav_bake(std::move(*asset), level->mesh); !installed) {
        return installed;
    }
    Array<nav::NavAreaVolume> areas(*allocator_);
    Status ready = gather_navigation(authored, record.world, navigation_area, areas);
    ready = ready ? place_obstacles(authored, record.world, *allocator_, level->mesh) : ready;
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
    const Status updated = adapter_->update(dt);
    motion_->settle();
    return updated;
}

}  // namespace cy::game_backend
