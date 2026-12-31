// SPDX-License-Identifier: MIT
#pragma once
// The baked navigation of a playing world, and the agents a behaviour sends along it. Each fixed
// step finds the paths asked for and moves every agent on its way: a character through its
// controller, a body by its velocity, and any other node by its place, at the height it stood above
// the mesh. Those of them that are armed fight on their way: `combat`, bound with the navigation,
// because nobody fights where nobody can walk.

#include <cy/abi/host.h>
#include <cy/core/base/expected.h>
#include <cy/core/memory/allocator.h>
#include <cy/game_backend/authored_navigation.h>
#include <cy/game_backend/character_backend.h>
#include <cy/game_backend/combat_backend.h>
#include <cy/game_backend/navigation_backend.h>
#include <cy/game_backend/state_archive.h>
#include <cy/gameplay/play/session.h>
#include <cy/navigation/components.h>
#include <cy/navigation/navmesh.h>
#include <cy/navigation/query.h>
#include <cy/scene/node.h>
#include <cy/scene/serialization/worldfile.h>

#include <memory>
#include <string>
#include <vector>

namespace cy::game_backend {

class PlayNavigation {
public:
    PlayNavigation(Allocator& allocator, gameplay::PlaySession& session,
                   CharacterAdapter& characters) noexcept;
    ~PlayNavigation();

    PlayNavigation(const PlayNavigation&) = delete;
    PlayNavigation& operator=(const PlayNavigation&) = delete;
    PlayNavigation(PlayNavigation&&) = delete;
    PlayNavigation& operator=(PlayNavigation&&) = delete;

    /// Every navigation world `authored` recorded a bake of, read below `directory`, with its
    /// obstacles, links and area costs, and the service bound on `host`. A bake that is missing or
    /// damaged is refused and `problem` names it. A navigation world never baked has no mesh, which
    /// a behaviour that asks for a path on it is told.
    [[nodiscard]] Status start(abi::Host& host, const scene::serialization::World& authored,
                               const std::string& directory, std::string& problem);
    /// The obstacle the node at `row` authors, if it does. It is one for as long as the node is
    /// there and enabled, and goes where the node goes.
    [[nodiscard]] Status watch(const scene::serialization::World& authored, u32 row);
    /// After the step's behaviours, before the characters are placed.
    [[nodiscard]] Status update(f32 dt) noexcept;
    /// What stands in the way, who walks and who fights, written to `archive` or read from it,
    /// between two steps: to be read, everybody who was there is.
    void keep(StateArchive& archive) noexcept;
    /// Who fights. Null where there is no navigation.
    [[nodiscard]] const CombatAdapter* combat() const noexcept { return combat_.get(); }

private:
    struct Level;
    class Motion;
    /// A node that is in the way of a mesh, and what it has marked on it now.
    struct Obstacle {
        ecs::Entity entity;
        Level* level = nullptr;
        /// About the node's place.
        navigation::NavObstacleShape shape;
        Vec3 at;
        navigation::ObstacleId placed = navigation::kInvalidObstacle;
    };

    [[nodiscard]] Status open(const scene::serialization::World& authored,
                              const std::string& directory, const NavigationWorldRecord& record,
                              std::string& problem);
    /// Brings the meshes in line with the nodes that are in their way, `most` of them at a time: a
    /// mesh is cut anew where one changes, and whoever crosses the place looks for another way.
    [[nodiscard]] Status settle_obstacles(usize most) noexcept;
    void keep_obstacles(StateArchive& archive) noexcept;
    /// Whether anything changed.
    [[nodiscard]] static Expected<bool, Error> settle_obstacle(Obstacle& obstacle,
                                                               const scene::Node& node) noexcept;

    Allocator* allocator_;
    gameplay::PlaySession* session_;
    CharacterAdapter* characters_;
    navigation::NavWorlds worlds_;
    /// Before the adapter, which borrows them.
    std::vector<std::unique_ptr<Level>> levels_;
    std::vector<Obstacle> obstacles_;
    /// Which of them is looked at first in the next step, so that everyone has a turn.
    usize next_obstacle_ = 0;
    std::unique_ptr<Motion> motion_;
    std::unique_ptr<NavigationAdapter> adapter_;
    std::unique_ptr<CombatAdapter> combat_;
    const abi::game::GameClock* clock_ = nullptr;
};

}  // namespace cy::game_backend
