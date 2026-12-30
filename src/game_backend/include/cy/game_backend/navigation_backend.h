// SPDX-License-Identifier: MIT
// cy/game_backend/navigation_backend.h — the `navigation` adapter behind ABI 1.3.
// `add-swift-game-api`.
//
// OWNER: implementer B. The contract is cy/abi/game/navigation.h and design.md; this is the half
// that knows `cy::navigation`.
//
// TWO JOBS, AND THE SECOND IS THE LARGER.
//
//   1. PATH QUERIES. `nav_find_path` is `find_path` plus `straighten` over the mesh bound to the
//      request's navigation world, with per-call scratch so it is safe from a job worker. The
//      asynchronous pair goes through that world's `PathQueue`, whose delivery tick is a function
//      of the submission tick only — `ai-system`'s "async completion is deterministic". A query id
//      packs the navigation world (high 32 bits) and the queue's own id plus one (low 32 bits), so
//      ids are issued in submission order and zero is never one. A READY path is taken out of the
//      queue on the first poll and held here until a poll has room for it, which is how
//      `nav_poll_path` can refuse a short buffer without losing the path.
//
//   2. AGENTS. `cy::navigation` has the pieces — the `NavAgent` component, `PathQueue`, `Crowd`,
//      `follow_path` — and no system that joins them into "walk there". `update()` is that system,
//      and it owns every agent `nav_agent_configure` made:
//
//        a. drop agents whose entity died or lost `NavAgent`; clear last tick's arrival event;
//        b. read each agent's position from `AgentMotion` when one is bound;
//        c. apply this tick's orders — `move_to` submits a path query (COMPUTING), or arrives at
//           once when already within the arrival distance; `stop` is IDLE — in entity order;
//        d. advance every navigation world's queue for the current tick;
//        e. take each COMPUTING agent's READY path (FOLLOWING, or FAILED with the event);
//        f. steer FOLLOWING agents along their path through the world's crowd (avoidance), and mark
//           those within the arrival distance of their last point ARRIVED with the event;
//        g. move them: `AgentMotion::drive` when bound, the agent's own position otherwise.
//
//      Orders take effect in (c), never at the call, so the order in which one tick's scripts issue
//      them cannot change the outcome; every loop runs in entity order and the crowd's own solver
//      is deterministic. The event flag set in (e) or (f) is cleared by the next update's (a), so
//      it is visible for exactly one tick.
//
//      A GROUP ORDER (`group_move_to`) searches no path for anybody. After (c) one flow field is
//      searched for the group, outward from the target, and once that has come to every member each
//      has a slot of its own near the target (cy/navigation/group_move.h) and is FOLLOWING. That is
//      in the same update or a few later: all groups together search `Config::cells_per_update`
//      cells in one, in equal shares, so that no order, and no number of them at once, holds a
//      frame up. Until then who stood is COMPUTING, and who walked walks on where it was going,
//      without arriving there. In (f) a member walks along the field
//      until the way to its slot is clear. One that can get no nearer because others stand
//      in the way takes the nearest free slot instead, and after a few has ARRIVED where it is. A
//      member the field cannot carry — it stands off it, or walks by other areas, costs or
//      capabilities than the group's first — gets a path of its own to its slot. A field goes with
//      its last member.
//
//      ONE THAT A STANDING CROWD HAS STOPPED passes through it, unless the crowd is its own group
//      at its target. Avoidance finds no gap there, and the mesh does not know of who stands. It
//      avoids others again once it is out, and does not go in when somebody stands where it was
//      sent.
//
//      SIDES BLOCK. Avoidance is a preference and prevents nothing, and one side walks through its
//      own. So in (g) whatever of a step would bring an agent nearer to one of another side than
//      their two bodies are wide is taken out of it. An agent has no side until `set_side`.
//
//      ONE THAT FIGHTS LEAVES THE WAY AND NOT THE GROUP: `pursue` and `stand_by` take an agent off
//      its way, its place and the group's field are kept, and `go_on` puts it back. Whoever runs
//      the fights calls these between the scripts and the update
//      (cy/game_backend/combat_backend.h).
//
//      THE MESH MAY CHANGE UNDER THEM: an obstacle is placed or removed, a tile baked again. Before
//      (c) every group's field takes what is blocked, so nobody walks into it, and the ways round
//      it are searched for as those of an order are; a slot that is cut off is dropped and whoever
//      had it gets another; a group whose target is covered is sent to the nearest place that is
//      not. An agent on a path of its own asks for a new one when the
//      change lies across what is left of it, or when that did not go all the way.
//
//      The adapter is THE agent system for the entities it configured: a host that also runs
//      `NavWorlds::update` over them would re-path idle agents behind its back. It does call
//      `PathQueue::update` for the worlds it has used; a host that runs other queries through the
//      same queues gets them delivered by that call too.

#pragma once

#include <cy/abi/cy_abi.h>
#include <cy/abi/game/navigation.h>
#include <cy/abi/game/services.h>
#include <cy/abi/host.h>
#include <cy/core/base/expected.h>
#include <cy/core/memory/allocator.h>
#include <cy/core/memory/array.h>
#include <cy/navigation/components.h>
#include <cy/navigation/crowd.h>
#include <cy/navigation/group_move.h>
#include <cy/navigation/query.h>

#include <cy/game_backend/side_grid.h>

namespace cy::game_backend {

class StateArchive;

/// Where an agent's motion comes from and goes to: a character controller, or a transform. With
/// none bound, the adapter moves `NavAgent::position` itself and the host reads it from there.
class AgentMotion {
public:
    virtual ~AgentMotion() = default;
    /// The entity's current position, best that of its feet: the floor nearest to it is the one it
    /// is taken to stand on. False when it has none (the agent's stored one is kept).
    [[nodiscard]] virtual bool position(CyEntity entity, Vec3& out) const noexcept = 0;
    /// Move the entity with `velocity` for `dt` seconds. Returns where it ended up — which a
    /// controller that collides may not be where the velocity pointed.
    [[nodiscard]] virtual Vec3 drive(CyEntity entity, Vec3 from, Vec3 velocity,
                                     f32 dt) noexcept = 0;
};

/// Implements `cy::abi::game::NavigationBackend`, and is the agent system for configured agents.
class NavigationAdapter final : public abi::game::NavigationBackend {
public:
    /// Tunables that are the host's rather than the ABI's.
    struct Config {
        /// Half-extents a path endpoint is snapped to the mesh within, when a request says zero.
        Vec3 default_extents{2.0F, 4.0F, 2.0F};
        /// The crowd's neighbour grid, in metres.
        f32 crowd_cell_size = 4.0F;
        /// The navigation world a script means by 0 where none is bound as 0. The editor numbers
        /// an author's from 1.
        u32 default_world = 0;
        /// How far from the mesh a group may be sent: the nearest walkable place within it is
        /// where the group goes. A person points at a cliff and means beside it.
        Vec3 group_extents{8.0F, 40.0F, 8.0F};
        /// How many cells of flow fields one update searches at most, for all groups together.
        u32 cells_per_update = 16384;
    };

    /// `components` must be registered in `world`; `worlds` pairs each navigation world id with its
    /// mesh and queue; `clock` is the host's (`host.game.clock`), read for the tick a query is
    /// submitted and delivered on. All are borrowed and must outlive the adapter.
    NavigationAdapter(Allocator& allocator, ecs::World& world,
                      const navigation::NavComponents& components, navigation::NavWorlds& worlds,
                      const abi::game::GameClock& clock, Config config) noexcept;
    NavigationAdapter(Allocator& allocator, ecs::World& world,
                      const navigation::NavComponents& components, navigation::NavWorlds& worlds,
                      const abi::game::GameClock& clock) noexcept;
    ~NavigationAdapter() override = default;

    NavigationAdapter(const NavigationAdapter&) = delete;
    NavigationAdapter& operator=(const NavigationAdapter&) = delete;
    NavigationAdapter(NavigationAdapter&&) = delete;
    NavigationAdapter& operator=(NavigationAdapter&&) = delete;

    /// Bind (or, with null, unbind) where agents' motion comes from. Borrowed.
    void set_motion(AgentMotion* motion) noexcept { motion_ = motion; }

    /// The fixed step's navigation update, for `clock.tick`, over `dt` seconds. Once per tick,
    /// after the tick's scripts and before physics, on the game thread. See the header for its
    /// steps.
    [[nodiscard]] Status update(f32 dt) noexcept;

    /// Agents this adapter is driving.
    [[nodiscard]] u32 agent_count() const noexcept { return static_cast<u32>(agents_.size()); }
    /// Flow fields alive: one for each group on its way.
    [[nodiscard]] u32 field_count() const noexcept { return static_cast<u32>(groups_.size()); }
    /// How many cells of flow fields the last update searched.
    [[nodiscard]] u32 cells_searched() const noexcept { return cells_searched_; }
    /// Path searches agents have been given since the adapter was made.
    [[nodiscard]] u64 agent_paths() const noexcept { return agent_paths_; }

    /// An agent as whoever runs the fights sees it.
    struct Body {
        /// Where the last update left it.
        Vec3 position;
        f32 radius = 0.0F;
        navigation::NavPathStatus status = navigation::NavPathStatus::Idle;
        /// It left its way by `pursue` or `stand_by`.
        bool away = false;
        /// The path of its own that it walks, or walked last, ends short of where it was to go.
        bool partial = false;
    };
    /// False for one that is no agent.
    [[nodiscard]] bool body(CyEntity entity, Body& out) const noexcept;
    /// Whose it is. Those of different sides block each other; one without a side blocks nobody.
    void set_side(CyEntity entity, u32 side) noexcept;
    /// The next update takes the agent off its way, towards `point`: straight, when the mesh is
    /// clear between, and else by a path of its own. It walks on by the last one until that is
    /// found. The way is kept for it only when it `returns`: a group's field goes with the last who
    /// needs it.
    void pursue(CyEntity entity, Vec3 point, bool returns) noexcept;
    /// The same, but it stands where it is.
    void stand_by(CyEntity entity, bool returns) noexcept;
    /// It takes up the way it left, or stands when that was none.
    void go_on(CyEntity entity) noexcept;
    /// It is an agent no longer, at once: in nobody's way, though its entity is still there.
    void retire(CyEntity entity) noexcept;

    /// Every agent on its way, its group, that one's field and the crowd, written to `archive` or
    /// read from it, between two updates: navigation_state.cpp. To be read, the meshes are as they
    /// were and everyone who was an agent is one again. A path that a script asked for is not
    /// kept.
    void keep(StateArchive& archive) noexcept;

    CyResult find_path(const CyNavPathRequest& request, Span<f32> out_points_xyz,
                       CyNavPathResult& out_result) noexcept override;
    CyResult request_path(const CyNavPathRequest& request, CyNavQuery& out_query) noexcept override;
    CyResult poll_path(CyNavQuery query, Span<f32> out_points_xyz,
                       CyNavPathResult& out_result) noexcept override;
    CyResult cancel_path(CyNavQuery query) noexcept override;
    CyResult agent_configure(CyEntity entity, const CyNavAgentParams& params,
                             bool& out_structural) noexcept override;
    CyResult agent_move_to(CyEntity entity, const f32* target_xyz) noexcept override;
    CyResult group_move_to(Span<const CyEntity> entities, const f32* target_xyz,
                           f32 spacing) noexcept override;
    CyResult agent_stop(CyEntity entity) noexcept override;
    CyResult agent_state(CyEntity entity, CyNavAgentState& out_state) const noexcept override;

private:
    enum class Order : u8 { None, Move, Stop, Join };
    enum class Errand : u8 { None, Pursue, Stand, GoOn };

    /// One configured agent. The path lives here, not in the component — see
    /// cy/navigation/components.h on why `NavAgent` holds no array.
    struct Agent {
        explicit Agent(Allocator& allocator) noexcept : path(allocator) {}
        u64 entity = 0;
        u32 world = 0;
        navigation::CrowdAgentId crowd = navigation::kInvalidCrowdAgent;
        Order order = Order::None;
        Vec3 order_target;
        Array<navigation::PathPoint> path;
        /// The group it was ordered into; the one it joins when that one's field has come to it;
        /// and the one it walks with. Zero is none.
        u32 order_group = 0;
        u32 joining = 0;
        u32 group = 0;
        /// The path query it waits for, so that it can be taken back when its entity is gone.
        navigation::QueryId waiting = navigation::kInvalidQuery;
        /// Whether its path stops short of its target, for want of a way.
        bool partial = false;
        /// The nearest it has been to its slot and the shortest walk it has had left, and for how
        /// long neither has got less. Round a wall only the walk does; past the target, only the
        /// line to the slot.
        f32 nearest = 0.0F;
        f32 least_walk = 0.0F;
        f32 stalled = 0.0F;
        /// The group it last arrived with: who comes up behind it stands there too.
        u32 stood_with = 0;
        /// How often it was given another slot because it could not get to the last.
        u32 moved_over = 0;
        /// Whether it has come near its slot and nobody else is given it.
        bool has_place = false;
        /// Whether it passes through others, as a crowd stands across its way.
        bool squeezes = false;
        /// What the fights want of it in this update.
        Errand errand = Errand::None;
        Vec3 errand_point;
        bool returns = false;
        /// Whether it is off its way, and its place in the group meanwhile.
        bool away = false;
        Vec3 place;
        u32 side = kNoSide;
    };

    /// The ground of one world, for those who walk it by the same areas and costs.
    struct Ground {
        u32 id = 0;
        u32 world = 0;
        navigation::FlowGround cells;
        /// Where the mesh has changed since the last update.
        Aabb changed = Aabb::empty();
    };

    enum class Stage : u8 {
        Ordered,    ///< its ground is not sampled yet
        Searching,  ///< its field has not come to every member yet
        Walking,
    };

    /// Agents sent to one place together, from the order until the last has arrived or left.
    struct Group {
        Group(Allocator& allocator, u32 named, Vec3 where, f32 apart) noexcept
            : id(named),
              target(where),
              spacing(apart),
              slots(allocator),
              field(allocator, navigation::FlowFieldParams{}) {}
        u32 id = 0;
        u32 world = 0;
        u32 ground = 0;
        /// Those who walk with it.
        u32 members = 0;
        Vec3 target;
        f32 spacing = 0.0F;
        /// How long a walk from the target a member that gets no nearer to its slot may stand.
        f32 settle = 0.0F;
        Stage stage = Stage::Ordered;
        /// Its members' places, and some to spare.
        Array<Vec3> slots;
        navigation::FlowField field;
    };

    /// A script's asynchronous query, and its path once taken out of the queue.
    struct ScriptQuery {
        explicit ScriptQuery(Allocator& allocator) noexcept : points(allocator) {}
        CyNavQuery id = CY_NAV_QUERY_NULL;
        /// The request's endpoints, which `straighten` needs and the queue does not hand back.
        Vec3 start;
        Vec3 end;
        bool cancelled = false;
        bool taken = false;
        CyNavPathResult result{};
        Array<f32> points;
    };

    struct WorldCrowd {
        u32 world = 0;
        navigation::Crowd crowd;
    };

    // keep()'s parts.
    void keep_agents(StateArchive& archive) noexcept;
    void keep_agent(StateArchive& archive, Agent& agent) noexcept;
    void keep_component(StateArchive& archive, const Agent& agent) noexcept;
    void keep_groups(StateArchive& archive) noexcept;
    void keep_worlds(StateArchive& archive) noexcept;

    [[nodiscard]] Agent* find_agent(u64 entity) noexcept;
    [[nodiscard]] const Agent* find_agent(u64 entity) const noexcept;
    [[nodiscard]] ScriptQuery* find_query(CyNavQuery id) noexcept;
    /// The world's crowd, created on first use; null only when out of memory.
    [[nodiscard]] navigation::Crowd* crowd_for(u32 world) noexcept;
    /// The world's crowd if it has one. Never creates, so never moves the others.
    [[nodiscard]] navigation::Crowd* find_crowd(u32 world) noexcept;
    [[nodiscard]] const navigation::Crowd* find_crowd(u32 world) const noexcept;
    [[nodiscard]] Status note_world(u32 world) noexcept;
    [[nodiscard]] u32 named_world(u32 world) const noexcept;
    [[nodiscard]] Vec3 extents_of(const CyNavPathRequest& request) const noexcept;
    [[nodiscard]] CyResult take_ready(ScriptQuery& query) noexcept;
    void remove_agent(usize index) noexcept;

    // agent_configure()'s steps.
    void leave_world(Agent& agent, navigation::NavAgent& value) noexcept;
    [[nodiscard]] CyResult store_component(ecs::Entity entity, const navigation::NavAgent& value,
                                           bool& out_structural) noexcept;
    [[nodiscard]] Agent* add_record(u64 entity) noexcept;
    [[nodiscard]] static CyResult join_crowd(Agent& agent, navigation::Crowd& crowd,
                                             const navigation::NavAgent& value) noexcept;

    // update()'s steps.
    void prune_and_refresh() noexcept;
    void apply_orders(u32 tick) noexcept;
    void apply_order(Agent& agent, navigation::NavAgent& component, u32 tick) noexcept;
    /// Ask for a path of `agent`'s own to its target; `waiting` is the query it keeps its turn
    /// with.
    void walk_alone(Agent& agent, navigation::NavAgent& component, navigation::QueryId waiting,
                    u32 tick) noexcept;
    void steer_along_path(Agent& agent, navigation::NavAgent& component, f32 dt) noexcept;
    /// Let an agent that has stalled pass through the standing crowd it is in or before, until it
    /// is out of it, but not to `end` when somebody stands there.
    void squeeze_past(Agent& agent, const navigation::NavAgent& component, Vec3 end) noexcept;
    void set_squeezing(Agent& agent, const navigation::NavAgent& component, bool on) noexcept;
    /// Whether somebody else stands at `point`, within `bodies` times both their radii. One that
    /// the agent's own group has left standing does not count: that is where it is going.
    [[nodiscard]] bool stands_at(const Agent& agent, const navigation::NavAgent& component,
                                 Vec3 point, f32 bodies) noexcept;

    // Fights: navigation_detours.cpp.
    void apply_errands(u32 tick) noexcept;
    void begin_pursuit(Agent& agent, navigation::NavAgent& component, u32 tick) noexcept;
    void take_up_way(Agent& agent, navigation::NavAgent& component) noexcept;
    void step_aside(Agent& agent, const navigation::NavAgent& component) noexcept;
    /// Forget its path, and the one it waits for.
    void drop_path(Agent& agent, navigation::NavAgent& component) noexcept;
    [[nodiscard]] static bool hostile(const Agent& a, const Agent& b) noexcept {
        return a.side != b.side && a.side != kNoSide && b.side != kNoSide && a.world == b.world;
    }
    void sort_sides(f32 dt) noexcept;
    /// What is left of `step` once nothing in it brings the agent into an enemy, and what is left
    /// of that once it does not leave the mesh or the group's field.
    [[nodiscard]] Vec3 allowed_step(const Agent& agent, const navigation::NavAgent& component,
                                    Vec3 step) noexcept;
    [[nodiscard]] Vec3 past_enemies(const Agent& agent, const navigation::NavAgent& component,
                                    Vec3 step) noexcept;
    /// The enemy that `step` brings the agent deepest into; null when none.
    [[nodiscard]] const Agent* deepest_enemy(const Agent& agent,
                                             const navigation::NavAgent& component,
                                             Vec3 step) noexcept;
    [[nodiscard]] Vec3 on_ground(const Agent& agent, const navigation::NavAgent& component,
                                 Vec3 step) noexcept;

    // The steps of a group's move.
    [[nodiscard]] Group* find_group(u32 id) noexcept;
    [[nodiscard]] const Group* find_group(u32 id) const noexcept;
    void leave_group(Agent& agent) noexcept;
    /// The agent joins its `order_group`, now or in a later update.
    void await_group(Agent& agent, navigation::NavAgent& component) noexcept;
    /// Whatever the agent was doing is over.
    void let_go(Agent& agent, navigation::NavAgent& component) noexcept;
    /// Its walk has ended. That is told, unless it is to go on with a group.
    static void finish(const Agent& agent, navigation::NavAgent& component,
                       navigation::NavPathStatus how) noexcept;
    /// Spend the update's cells: on those who wait for a way, then on the rest of the fields.
    void search_fields(u32 tick) noexcept;
    /// Whether somebody waits for more of the group's field. No new way leads to a target that is
    /// covered: who walks there goes on by the old one until sent elsewhere.
    [[nodiscard]] static bool is_waited_for(const Group& group) noexcept {
        return group.stage != Stage::Walking ||
               (group.field.replacing() && group.field.passable_at(group.target));
    }
    /// Bring the group on by at most `budget` cells. How many it took.
    [[nodiscard]] Expected<u32, Error> bring_on(Group& group, u32 tick, u32 budget) noexcept;
    [[nodiscard]] Status begin_field(Group& group, const navigation::NavAgent& leader,
                                     const Ground& ground) noexcept;
    /// Search until everyone who walks with the group, or joins it, has a way: `reached`.
    [[nodiscard]] Expected<u32, Error> reach_members(Group& group, u32 budget,
                                                     bool& reached) noexcept;
    /// Everyone who joins the group gets a slot and is on its way.
    [[nodiscard]] Status set_off(Group& group, u32 tick) noexcept;
    void fail_group(Group& group) noexcept;
    /// The first of those who join the group, whose world, areas and costs it goes by; null with
    /// none left.
    [[nodiscard]] const Agent* leader_of(const Group& group) const noexcept;
    [[nodiscard]] Ground* find_ground(u32 id) noexcept;
    /// The world's ground for those who walk as `leader`, made when there is none.
    [[nodiscard]] Expected<Ground*, Error> ground_for(u32 world,
                                                      const navigation::NavAgent& leader) noexcept;
    /// Bring everybody's way up to date with a mesh that changed.
    void follow_mesh(u32 tick) noexcept;
    void follow_grounds() noexcept;
    void refresh_group(Group& group, const Ground& ground) noexcept;
    /// Send everyone who walks with `groups_[index]` to its target anew, by a field of its own.
    void order_again(usize index) noexcept;
    void refresh_path(Agent& agent, navigation::NavAgent& component, u32 tick) noexcept;
    void drop_empty_groups() noexcept;
    /// Whether nobody stands in `slot`, or has it as its place.
    [[nodiscard]] bool place_free(const Agent& agent, Vec3 slot, const Group& group) noexcept;
    /// Give the agent the nearest free slot of its group other than its own. False, and nothing
    /// changed, with none free.
    [[nodiscard]] bool take_nearest_place(Agent& agent, navigation::NavAgent& component,
                                          const Group& group) noexcept;
    /// A member that comes near its slot keeps it, or takes another when somebody stands there
    /// already, so that it does not find out by pushing at them.
    void claim_place(Agent& agent, navigation::NavAgent& component, const Group& group) noexcept;
    /// Whether the agent is in nobody who stands.
    [[nodiscard]] bool stands_clear(const Agent& agent, const navigation::NavAgent& component,
                                    const Group& group) noexcept;
    /// Whether nobody who still walks may make room for the agent: one of its group nearer the
    /// target, or one of no group or another beside it.
    [[nodiscard]] bool has_nobody_to_wait_for(const Agent& agent,
                                              const navigation::NavAgent& component,
                                              const Group& group) noexcept;
    [[nodiscard]] bool may_stand(const Agent& agent, const navigation::NavAgent& component,
                                 const Group& group) noexcept;
    void steer_in_group(Agent& agent, navigation::NavAgent& component, f32 dt) noexcept;
    [[nodiscard]] navigation::NavAgent& component_of(const Agent& agent) noexcept;
    void advance_queues(u32 tick) noexcept;
    /// The points of the scripts' paths that are found, out of the queue before the mesh changes
    /// under them: a tile that is put anew has none of the polygons a path was found over.
    void take_queries() noexcept;
    void take_paths() noexcept;
    void steer(f32 dt) noexcept;
    void move(f32 dt) noexcept;

    Allocator* allocator_;
    ecs::World* world_;
    navigation::NavComponents components_;
    navigation::NavWorlds* worlds_;
    const abi::game::GameClock* clock_;
    Config config_;
    AgentMotion* motion_ = nullptr;
    /// Sorted by entity bits, so every pass over agents is in entity order.
    Array<Agent> agents_;
    /// Sorted by id, which is submission order within a world.
    Array<ScriptQuery> queries_;
    /// Both sorted by world id, so worlds are always visited in the same order.
    Array<u32> used_worlds_;
    Array<WorldCrowd> crowds_;
    Array<Group> groups_;
    Array<Ground> grounds_;
    /// Everybody with a side, by where they were when the update began to move them; empty when
    /// there are no two sides. And the widest of them, and the longest step one may take.
    SideGrid sides_;
    f32 widest_ = 0.0F;
    f32 longest_step_ = 0.0F;
    u32 next_group_ = 1;
    u32 next_ground_ = 1;
    u32 cells_searched_ = 0;
    u64 agent_paths_ = 0;
};

/// Bind `adapter` as `host`'s navigation backend (`host.game.navigation`), or unbind with null. The
/// one place an embedder wires the navigation service; the adapter must outlive the binding.
void bind(cy::abi::Host& host, NavigationAdapter* adapter) noexcept;

}  // namespace cy::game_backend
