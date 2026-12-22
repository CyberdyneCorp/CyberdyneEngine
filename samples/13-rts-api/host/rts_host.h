// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_RTS_API_RTS_HOST_H
#define CY_SAMPLE_RTS_API_RTS_HOST_H
// rts_host.h — the engine side of samples/13-rts-api. It brings up the servers, binds the six ABI
// 1.3 adapters, loads the level content and the Swift module, and runs frames. It decides nothing.
//
// ================================================================================================
// WHAT CHANGED SINCE samples/04-character, AND WHY THIS HOST IS SMALLER
// ================================================================================================
//
// 04-character's host carried the game's intent across eight components every tick, because at ABI
// 1.0 the Swift module could not reach input, physics, the camera or audio. This host carries
// nothing. It binds `InputAdapter`, `CameraAdapter`, `PhysicsQueryAdapter`, `NavigationAdapter`,
// `AudioAdapter` and `SpawnAdapter` onto the ABI host once, and from then on the game calls the
// engine itself: `Input.pointer()`, `Camera.ray(under:)`, `Physics.raycast`, `NavAgent.move(to:)`,
// `Audio.play`, `Prefab.instantiate`.
//
// ================================================================================================
// ONE FRAME, IN ORDER
// ================================================================================================
//
//   scene tree pump                      (Swift tree callbacks: onEnterTree, onReady — phase N)
//   for the frame's one fixed tick:
//     clock.tick = tick
//     input adapter observes the pending events;  input server resolves the tick
//     behaviours' onFixedUpdate          (Swift, phase F)
//     the fixed stages of the schedule   (Swift `trainUnits` and the native roll, phase F)
//     navigation adapter update          (orders, paths, crowd; moves the scene nodes)
//     unit bodies follow their nodes;    physics step
//   input adapter begins the frame;      camera rig evaluates
//   interface: layout, the pointer routed, its events delivered
//                                        (Swift `onUIEvent` and button actions, phase U)
//   behaviours' onUpdate                 (Swift, phase U; the HUD is written here)
//   the frame stages of the schedule     (phase U; nothing in them yet)
//   interface layout                     (what a renderer would flatten)
//   audio adapter and audio server update; the null device mixes the frame
//
// ================================================================================================
// WHAT ABI 1.5 ADDED TO THIS HOST, AND WHY IT IS STILL NOT GAMEPLAY
// ================================================================================================
//
// Three more bindings — `PhysicsBodyAdapter`, `CharacterAdapter` and the `ScriptSceneBridge` — an
// `ecs::Schedule` with `cy::abi::ScriptSystems` in it, and a level of named nodes: `/Level` with
// `Barracks`, `Crate` (a dynamic body), `Commander` and `Scout`. The two script behaviours are
// attached to their nodes through the bridge, so the tree's pump drives their tree callbacks and
// their `@Node` paths resolve against the level. What the scout's hero does and how hard the crate
// is kicked are Swift's; the host builds the crate and reads where it went.
//
// The rig is evaluated BEFORE `onUpdate`, so what Swift reads from the camera is the view this
// frame shows. A `Camera.setTarget` from `onUpdate` shows on the next frame.
//
// ================================================================================================
// WHAT ABI 1.6 ADDED: AN INTERFACE THE GAME BUILDS
// ================================================================================================
//
// A CyberUI store with a screen root, a text painter on the built-in font, and
// `cy::game_backend::UiAdapter` bound on the ABI host. The commander mounts its HUD in it — the
// resource bar, the selection panel and the minimap of samples/13-rts-selection, plus a Build
// button — and writes it from the game every frame. The host lays the store out, routes the pointer
// through it, sets the input adapter's OVER_UI from what the pointer is over, and delivers the
// clicks to the behaviours that own the elements. The host is headless, so nothing is drawn here;
// `render.rts_api_hud` draws the same HUD on a device.
//
// ================================================================================================
// WHAT ABI 1.8 ADDED: A LOCKSTEP COMPANY THE GAME ORDERS IN FIXED POINT
// ================================================================================================
//
// A second world beside the level: the company's field (company.h), converted into a `Fixed` world
// and run as a lockstep session — an ISSUER the `LockstepAdapter` answers `lockstep_*` from, and a
// FOLLOWER that sees only the issuer's command log. The commander enlists sixteen units and orders
// them through the ABI, its waypoints computed with CyberdyneKit's `Fixed` and the engine's
// `Detmath`; the host runs one session tick per fixed step, after the behaviours' fixed updates
// recorded their orders for it. The company has no scene presentation: this host draws nothing,
// and the session's state is what the report and the cross-leg digest are about.
//
// ================================================================================================
// THE HAND
// ================================================================================================
//
// `press_key`, `move_pointer` and `press_button` inject synthetic events into the input server,
// the same door a recorded replay uses. `project` answers where a world point is on screen through
// the adapter the game reads, which is what the scripted player (script.h) uses to aim a click the
// way a person aims with their eyes. They are for a driver and a test; the game never sees them.

#include <cy/abi/game/net_match.h>
#include <cy/abi/host.h>
#include <cy/abi/module.h>
#include <cy/abi/systems.h>
#include <cy/animation/animation_system.h>
#include <cy/core/base/expected.h>
#include <cy/core/determinism/clock.h>
#include <cy/core/math/shapes.h>
#include <cy/core/memory/array.h>
#include <cy/core/memory/ownership.h>
#include <cy/ecs/system.h>
#include <cy/ecs/world.h>
#include <cy/game_backend/animation_backend.h>
#include <cy/game_backend/audio_backend.h>
#include <cy/game_backend/camera_backend.h>
#include <cy/game_backend/character_backend.h>
#include <cy/game_backend/input_backend.h>
#include <cy/game_backend/lockstep_backend.h>
#include <cy/game_backend/lockstep_session.h>
#include <cy/game_backend/navigation_backend.h>
#include <cy/game_backend/physics_backend.h>
#include <cy/game_backend/scene_bridge.h>
#include <cy/game_backend/spawn_backend.h>
#include <cy/game_backend/ui_backend.h>
#include <cy/navigation/components.h>
#include <cy/navigation/navmesh.h>
#include <cy/navigation/query.h>
#include <cy/scene/tree.h>
#include <cy/servers/audio/backend.h>
#include <cy/servers/audio/server.h>
#include <cy/servers/camera/server.h>
#include <cy/servers/input/server.h>
#include <cy/servers/physics/server.h>
#include <cy/servers/text/server.h>
#include <cy/ui/store.h>
#include <cy/ui/text/text_painter.h>

#include "battle_host.h"
#include "fog.h"
#include "illumination.h"
#include "replay.h"
#include "units.h"
#include "worker_rig.h"

#include <cy/ui/toolkit/document_host.h>
#include <cy/ui/toolkit/toolkit.h>

#include <functional>
#include <memory>

namespace sample::rts {

/// An online match's half of every frame (online.h): the network's turn and how many fixed ticks
/// the frame runs — none while a tick is not closed, more than one to catch up — and what runs
/// around the session's own tick: the closed tick's commands recorded before it, the hash after.
class TickSource {
public:
    virtual ~TickSource() = default;
    /// The network's turn this frame, then the ticks to run.
    [[nodiscard]] virtual cy::u32 begin_frame() noexcept = 0;
    [[nodiscard]] virtual cy::Status before_tick() noexcept = 0;
    [[nodiscard]] virtual cy::Status after_tick() noexcept = 0;
};

/// How the host runs. Engine choices only.
struct HostOptions {
    const char* module_library = "";
    const char* module_manifest = "";
    /// THE NEGATIVE CONTROL. False loads the module but attaches no `Commander` and no `Scout`, so
    /// every C++ path runs with no game behind it: no units, no camera moves, no sound, no hero.
    bool behaviours = true;
    /// The scheduler's control. False registers the module's systems with the engine but never
    /// installs them in the schedule, so `trainUnits` runs only if the SCHEDULER runs it.
    bool systems = true;
    /// The interface's control (ABI 1.6). False brings up no interface: the game finds none, mounts
    /// no HUD, and every click is the world's.
    bool ui = true;
    /// Boxes the level's GI holds besides its own (`field_boxes`): the RTS test map's buildings
    /// and resources when a run draws the map (`--map`). None, the default, is the level the GI
    /// always held. Static, in the level's metres; the host does not own them.
    const FieldBox* extra_gi_boxes = nullptr;
    cy::u32 extra_gi_box_count = 0;
    /// The ground the fog of war's grid covers (fog_grid.h): the RTS test map's whole terrain when
    /// the run is on it (`map::map_bounds`). None, the default, is the level's square, the grid the
    /// level always had. The host does not own it.
    const cy::Aabb* fog_bounds = nullptr;
    /// ABI 1.16: a battle on the company's field (battle_host.h). The host places
    /// `/Level/Battlefield`, by which the game knows to fight one instead of patrolling with its
    /// company, registers the soldier prefab, the battle's effects, lights and cues, and runs
    /// `battle::kTicks` frames. Off, the default, is the run before the battle existed.
    bool battle = false;
    /// `--play`: a person plays the battle (game/Skirmish.swift). With `battle`. The host places
    /// `/Level/Skirmish` beside the battlefield, declares the skirmish's keys, attaches the widget
    /// toolkit the menus are made with, and — while the game asks for a pause through
    /// `SkirmishControl` — runs frames with no fixed step in them.
    bool skirmish = false;
    /// With `skirmish`, `--stress`: the host adds `/Level/StrategyStress`, by which the game
    /// enlists the strategy-stress armies — two hundred blue units — instead of the battle's.
    bool stress = false;
    /// With `skirmish`, `--replay`: every order the session runs comes from this recorded log,
    /// recorded before the tick it was given for; the host places `/Level/SkirmishReplay`, by which
    /// the game knows to give none. The host does not own it.
    const ReplayLog* replay = nullptr;
    /// The keyboard and the mouse are the platform's (`Sdl3InputSource`), connected to `input()`
    /// by the driver and handed over with `adopt_devices`, rather than the scripted pair the hand
    /// below injects through.
    bool platform_input = false;
    /// The output device a played run sounds on (samples/play's `PlayAudio`), borrowed; it must
    /// outlive the host. Null, the default, is the host's own null backend, driven a tick's frames
    /// at a time: what every scripted and headless run mixes into.
    cy::audio::AudioBackend* audio_device = nullptr;
};

/// What the game asked of the host in its last frame (`SkirmishControl`, game/Skirmish.swift).
struct SessionRequest {
    /// Run the next frames without a fixed step: the session, the bodies and the clock stop.
    bool paused = false;
    /// End the session after this frame.
    bool quit = false;
};

/// What the game and the engine say happened. Engine facts are read from the servers and the
/// adapters; `game` is the `RtsReport` component Swift writes, read and never acted on.
struct Observation {
    struct Game {
        bool found = false;
        CyEntity selected = CY_ENTITY_NULL;
        cy::f32 orders = 0.0F;
        cy::f32 arrivals = 0.0F;
        cy::f32 cues = 0.0F;
        cy::f32 spawns = 0.0F;
    };
    Game game;

    /// ABI 1.5. The commander's tree callbacks, from `RtsReport`.
    struct Tree {
        cy::f32 entered = 0.0F;
        cy::f32 readied = 0.0F;
        cy::f32 barracks_found = 0.0F;
    };
    Tree tree;
    /// The scout's `ScoutReport`, and where the crate went, from the physics server.
    struct Scout {
        bool found = false;
        cy::f32 crate_found = 0.0F;
        cy::f32 hero_x = 0.0F;
        cy::f32 hero_ground = -1.0F;
        cy::f32 airborne = 0.0F;
        cy::f32 kicks = 0.0F;
        cy::f32 crate_speed = 0.0F;
        cy::f32 crate_moved = 0.0F;
    };
    Scout scout;
    /// The schedule: script systems installed, `trainUnits`' runs, what the native roll read, and
    /// whether the scheduler ordered the roll against `trainUnits` by their declarations.
    struct Systems {
        cy::u32 installed = 0;
        cy::u64 runs = 0;
        cy::u32 rows = 0;
        cy::f32 most = 0.0F;
        bool ordered = false;
    };
    Systems systems;
    /// ABI 1.6. The HUD as the store holds it — the texts and the layout the game's writes produced
    /// — and what the commander reported about it.
    struct Hud {
        cy::u32 elements = 0;  ///< module elements in the store
        cy::u32 clicks = 0;    ///< clicks the adapter routed
        cy::f32 mounted = 0.0F;
        cy::f32 builds = 0.0F;  ///< workers the Build button built
        cy::f32 heard = 0.0F;   ///< clicks the commander's `onUIEvent` saw
        char gold[16] = {};
        char wood[16] = {};
        char food[16] = {};
        char title[48] = {};
        char health[16] = {};  ///< the first selection row's
        cy::u32 rows = 0;      ///< selection rows shown
        cy::u32 dots = 0;      ///< minimap dots shown
        cy::f32 fill = 0.0F;   ///< the first health bar's fill, in pixels
        bool button = false;
    };
    Hud hud;
    /// Issue #76 stage 4: the workers' animators, as the engine ran them, and what the game heard.
    struct Animation {
        /// Units carrying an animator: what the game attached.
        cy::u32 animated = 0;
        /// Units seen in, or blending into, `walk` while their agent followed a path.
        cy::u32 walked = 0;
        /// Units seen in `cheer`, the one-shot the game plays on arrival.
        cy::u32 cheered = 0;
        /// Units back in `idle` after their cheer, which the game does on the cheer's event.
        cy::u32 idle_after = 0;
        /// Animated units that never left `idle`.
        cy::u32 only_idle = 0;
        /// The largest change, over the run, of any unit's skinning matrices from the pose it was
        /// first published with. Zero for a unit that stayed in its reference pose.
        cy::f32 departure = 0.0F;
        /// Events the game read from `Animation.events`: footfalls, and cheers finished.
        cy::f32 footsteps = 0.0F;
        cy::f32 cheer_events = 0.0F;
    };
    Animation animation;
    /// ABI 1.8: the lockstep company, from the session, and what the commander reported about it.
    struct Lockstep {
        cy::u32 units = 0;
        cy::u64 ticks = 0;
        cy::u64 commands = 0;
        cy::u32 orders_executed = 0;
        cy::u32 paths_found = 0;
        cy::u32 paths_planned = 0;
        cy::u64 digest = 0;
        cy::u64 follower_digest = 0;
        cy::u32 disagreements = 0;
        /// The first unit's x, raw: the session's, and the `Fixed` field the game wrote.
        cy::i64 lead = 0;
        cy::i64 reported_lead = 0;
        cy::f32 orders = 0.0F;    ///< the commander's count
        cy::f32 arrivals = 0.0F;  ///< arrivals the commander heard
    };
    Lockstep lockstep;
    /// ABI 1.9: the level's GI as the system holds it, and what the commander read of it and did
    /// to it (game/Lighting.swift), from `RtsReport`.
    struct Illumination {
        cy::u32 volumes = 0;
        cy::u32 promoted = 0;
        cy::u32 emitters = 0;
        cy::u32 disabled = 0;
        cy::u64 frame = 0;
        cy::f32 placed = 0.0F;   ///< volumes the game saw after placing its own
        cy::f32 lit = 0.0F;      ///< luminance by the beacon, lit
        cy::f32 dark = 0.0F;     ///< after the game put it out
        cy::f32 relit = 0.0F;    ///< after the game lit it again
        cy::f32 refused = 0.0F;  ///< calls a fixed step had refused
    };
    Illumination illumination;
    /// ABI 1.10: the level's fog of war as the grid holds it, and what the commander read of it
    /// and decided with it (game/Fog.swift), from `RtsReport`.
    struct Fog {
        cy::u32 width = 0;
        cy::u32 visions = 0;  ///< entities the game gave a vision
        cy::u32 units = 0;    ///< of which placed by the last update
        cy::u32 cells = 0;    ///< cells some unit sees
        cy::u32 ghosts = 0;
        cy::u64 tick = 0;
        cy::u64 digest = 0;
        /// Blue's view of the camp, from the grid: how many raiders it sees, and the tower's sight.
        cy::u32 raiders_visible = 0;
        cy::u32 tower_sight = 0;  ///< a CyFogSight
        cy::f32 radius = 0.0F;    ///< a worker's reveal radius the game read back
        cy::f32 game_cells = 0.0F;
        cy::f32 tower_seen = 0.0F;
        cy::f32 tower_ghost = 0.0F;
        cy::f32 raiders_seen = 0.0F;
        cy::f32 far_hidden = 0.0F;
        cy::f32 enemy_dots = 0.0F;
        cy::f32 refused = 0.0F;
    };
    Fog fog;
    /// ABI 1.16: the battle, when the run has one.
    BattleObservation battle;
    /// `--play`: what the skirmish did (`RtsReport`'s `skirmish*` fields), and the fixed ticks
    /// the host ran — fewer than its frames by the frames it held paused.
    struct Skirmish {
        bool on = false;
        bool replay = false;
        cy::u64 ticks = 0;
        cy::f32 moves = 0.0F;
        cy::f32 attack_moves = 0.0F;
        cy::f32 attacks = 0.0F;
        cy::f32 stops = 0.0F;
        cy::f32 opponent_orders = 0.0F;
        cy::f32 posture = 0.0F;
        cy::f32 selected = 0.0F;
        cy::f32 selections = 0.0F;
        cy::f32 assigned = 0.0F;
        cy::f32 recalled = 0.0F;
        cy::f32 minimap_jumps = 0.0F;
        cy::f32 menus = 0.0F;
        cy::f32 pauses = 0.0F;
        cy::f32 paused_frames = 0.0F;
        cy::f32 focus_x = 0.0F;
        cy::f32 focus_z = 0.0F;
        cy::f32 distance = 0.0F;
        cy::f32 heading = 0.0F;
        cy::f32 outcome = 0.0F;
        cy::f32 outcome_tick = 0.0F;
        /// Soldiers the game marks selected and hovered, from the engine's selection component.
        cy::u32 outlined = 0;
        cy::u32 hovered = 0;
    };
    Skirmish skirmish;
    /// Navigation agents with a body, which is every unit the game configured.
    cy::u32 units = 0;
    /// Agents the navigation adapter drives.
    cy::u32 agents = 0;
    /// Nodes named "Worker" alive in the scene: what the spawn adapter instantiated.
    cy::u32 workers = 0;
    /// The audio server's active voices after the last update.
    cy::u32 active_voices = 0;
};

class RtsHost {
public:
    RtsHost(cy::Allocator& allocator, const HostOptions& options) noexcept;
    ~RtsHost();

    RtsHost(const RtsHost&) = delete;
    RtsHost& operator=(const RtsHost&) = delete;
    RtsHost(RtsHost&&) = delete;
    RtsHost& operator=(RtsHost&&) = delete;

    /// Bring everything up. `detail` names what failed where the failure has a name.
    [[nodiscard]] cy::Status start(const char** detail) noexcept;
    /// One frame. See the header.
    [[nodiscard]] cy::Status frame() noexcept;
    /// Tear down in the one safe order. Idempotent; the destructor calls it.
    void shutdown() noexcept;

    // --- The hand ------------------------------------------------------------------------------
    [[nodiscard]] cy::Status press_key(cy::input::Key key, bool down) noexcept;
    [[nodiscard]] cy::Status move_pointer(cy::f32 x, cy::f32 y) noexcept;
    [[nodiscard]] cy::Status press_button(cy::input::MouseControl button, bool down) noexcept;
    /// Where `point` lands on screen through the primary camera, in window pixels.
    [[nodiscard]] bool project(cy::Vec3 point, cy::f32& out_x, cy::f32& out_y) noexcept;
    /// The centre of the first interface element named `name`, as the last layout placed it.
    [[nodiscard]] bool ui_centre(const char* name, cy::f32& out_x, cy::f32& out_y) const noexcept;

    // --- The eyes ------------------------------------------------------------------------------
    [[nodiscard]] cy::u32 unit_count() const noexcept { return bodies_->count(); }
    [[nodiscard]] CyEntity unit(cy::u32 index) const noexcept { return bodies_->entity(index); }
    /// The unit's feet, from its scene node.
    [[nodiscard]] cy::Vec3 unit_position(CyEntity unit) const noexcept;
    /// The unit's navigation status, as the adapter reports it.
    [[nodiscard]] CyNavPathStatus unit_status(CyEntity unit) const noexcept;
    /// The camera's position as last evaluated.
    [[nodiscard]] cy::Vec3 camera_position() const noexcept;
    /// Where the camera looks, and its vertical field of view, as last evaluated.
    [[nodiscard]] cy::Vec3 camera_forward() const noexcept;
    /// The ground point the camera looks at: where its view meets the level's floor.
    [[nodiscard]] cy::Vec3 camera_focus() const noexcept;
    [[nodiscard]] cy::f32 camera_fov() const noexcept;
    /// The crate's centre, from its body.
    [[nodiscard]] cy::Vec3 crate_position() const noexcept;
    /// The level's GI: what the game tunes through ABI 1.9 and a renderer lights its frame with.
    [[nodiscard]] RtsIllumination& illumination() noexcept { return *gi_; }
    /// The level's fog of war: what the game sees through ABI 1.10 and a renderer draws.
    [[nodiscard]] const RtsFog& fog() const noexcept { return *fog_; }
    /// The enemy camp's entities, in `kCamp`'s order.
    [[nodiscard]] CyEntity camp(cy::u32 index) const noexcept { return camp_[index]; }
    [[nodiscard]] Observation observe() noexcept;
    [[nodiscard]] cy::u64 frames() const noexcept { return frame_; }
    /// Fixed ticks run: the frames, less those the game held paused.
    [[nodiscard]] cy::u64 ticks() const noexcept { return ticks_; }

    // --- A person's session (`--play`) ---------------------------------------------------------
    /// The input server the platform's devices feed.
    [[nodiscard]] cy::input::InputServer& input() noexcept { return input_; }
    /// The mixer and the ABI's audio service, which `--play` routes through its buses.
    [[nodiscard]] cy::audio::AudioServer& audio_server() noexcept { return audio_; }
    [[nodiscard]] cy::game_backend::AudioAdapter& audio_adapter() noexcept {
        return audio_adapter_;
    }
    /// The widget toolkit `--play`'s menus are made with; null in a run without a player.
    [[nodiscard]] cy::ui::Toolkit* toolkit() noexcept { return toolkit_.get(); }
    /// Shown every interface event after its owner has had it: `--play` notes the settings
    /// widgets' changes this way. Empty stops.
    void set_ui_observer(std::function<void(const CyUiEvent&)> observer) noexcept {
        ui_observer_ = std::move(observer);
    }
    /// Give user 0 the platform's keyboard and mouse. With `HostOptions::platform_input`.
    [[nodiscard]] cy::Status adopt_devices(cy::input::DeviceId keyboard,
                                           cy::input::DeviceId mouse) noexcept;
    /// Whether the pointer is over the view, rather than off it or over a letterbox's bar.
    void set_pointer_in_window(bool inside) noexcept { pointer_in_window_ = inside; }
    /// What the game asked for in its last frame.
    [[nodiscard]] SessionRequest session_request() const noexcept;
    /// The world the game's entities live in: what a view gathers the selection outlines from.
    [[nodiscard]] cy::ecs::World& world() noexcept { return world_; }
    /// The following peer's digest: the session as the command log alone drives it.
    [[nodiscard]] cy::u64 follower_digest() const noexcept;

    // --- What a renderer draws besides the boxes
    // ---------------------------------------------------
    /// A unit's skinning matrices as the engine's animation system last published them — model
    /// times inverse bind, one a joint of the worker rig — or empty for a unit with no animator.
    [[nodiscard]] cy::Span<const cy::Mat4> unit_pose(CyEntity unit) const noexcept;
    /// The worker's rig, as the loader read it back: what a renderer evaluates the clips of for a
    /// figure the game does not animate.
    [[nodiscard]] const cy::animation::AnimationRig& worker_rig() const noexcept {
        return worker_rig_.rig();
    }
    /// The lockstep session — the company's, or the battle's — as the issuing peer holds it.
    [[nodiscard]] const cy::game_backend::LockstepSession* lockstep() const noexcept {
        return company_.get();
    }
    /// The same session, for the online match that drives it (online.h).
    [[nodiscard]] cy::game_backend::LockstepSession* lockstep_session() noexcept {
        return company_.get();
    }

    // --- Online (`--host`, `--join`) -----------------------------------------------------------
    /// Play the session online: `ticks` paces every frame and runs around each tick, the game's
    /// `lockstep_order` goes to `sink` instead of the session, and ABI 1.20's `net_match_*` reach
    /// `match`. All three are borrowed and outlive the host's frames; null for each goes offline.
    void go_online(TickSource* ticks, cy::game_backend::LockstepOrderSink* sink,
                   cy::abi::game::NetMatchBackend* match) noexcept;
    [[nodiscard]] bool online() const noexcept { return online_ != nullptr; }
    /// The side the player sees the battle as: blue offline, the match's local team online.
    [[nodiscard]] cy::u32 viewer_team() const noexcept;
    /// ABI 1.16: the battle's presentation, or null on a run without one.
    [[nodiscard]] const BattleStage* battle() const noexcept { return battle_.get(); }
    /// The lockstep company's units, from the issuing peer.
    [[nodiscard]] cy::u32 company_units() const noexcept;
    [[nodiscard]] bool company_unit(cy::u32 index,
                                    cy::game_backend::LockstepUnitState& out) const noexcept;
    /// The interface (ABI 1.6) as the host laid it out this frame, for a renderer to flatten and
    /// draw. Null without one (`--no-ui`).
    [[nodiscard]] cy::ui::ElementStore* ui_store() noexcept {
        return ui_adapter_.get() == nullptr ? nullptr : &ui_store_;
    }
    [[nodiscard]] cy::ui::TextPainter& ui_text() noexcept { return text_; }
    /// The extent the interface is laid out in, in pixels.
    [[nodiscard]] static cy::Vec2 ui_viewport() noexcept;
    /// The wall time of the last `frame`: the game's frame, its fixed tick and the GI's update,
    /// less the time it waited at the device fence (which the renderer counts as its own wait).
    [[nodiscard]] cy::f64 last_frame_ms() const noexcept { return frame_ms_; }

    /// What the host's frame calls before it first writes memory the device reads: the GI's
    /// update retires the probes and cards an earlier frame gathered and submits the next ones
    /// (`gi::ProbeGatherBackend`: the frame that ran the submission it retires has completed by
    /// then). A renderer that lets the host's frame run beside the device's (`MapRenderer`) sets it
    /// to wait for that frame — with `frames_ahead` one, the frame before last; with none set,
    /// nothing waits.
    using DeviceFence = cy::Status (*)(void* user) noexcept;
    void set_device_fence(DeviceFence fence, void* user) noexcept {
        device_fence_ = fence;
        device_fence_user_ = user;
    }
    /// Where the last `frame`'s time went, milliseconds: what `--frame-log` breaks it into.
    struct FrameParts {
        /// The fixed ticks: the Swift game's fixed step and its stages, the lockstep session (the
        /// issuer and the follower), the soldiers' nodes, the bodies and physics, the fog.
        cy::f64 swift_fixed = 0.0;
        cy::f64 lockstep = 0.0;
        cy::f64 physics = 0.0;
        cy::f64 fog = 0.0;
        /// The frame: the Swift game's update and its stages, the GI's host half, the interface.
        cy::f64 swift_frame = 0.0;
        cy::f64 gi = 0.0;
        cy::f64 ui = 0.0;
    };
    [[nodiscard]] const FrameParts& last_parts() const noexcept { return parts_; }
    [[nodiscard]] cy::u32 behaviours() const noexcept { return runtime_.live_instances(); }

private:
    [[nodiscard]] cy::Status start_input() noexcept;
    [[nodiscard]] cy::Status start_camera() noexcept;
    [[nodiscard]] cy::Status start_physics() noexcept;
    [[nodiscard]] cy::Status start_navigation() noexcept;
    [[nodiscard]] cy::Status start_audio() noexcept;
    [[nodiscard]] cy::Status start_scene() noexcept;
    [[nodiscard]] cy::Status start_props() noexcept;
    [[nodiscard]] cy::Status start_ui() noexcept;
    [[nodiscard]] cy::Status ui_frame() noexcept;
    /// Lay the interface out; with the toolkit, its frame of `seconds`.
    [[nodiscard]] cy::Status ui_layout(cy::f32 seconds) noexcept;
    void observe_hud(Observation& seen) noexcept;
    [[nodiscard]] cy::Status start_animation() noexcept;
    [[nodiscard]] cy::Status start_lockstep() noexcept;
    [[nodiscard]] cy::Status start_illumination() noexcept;
    [[nodiscard]] cy::Status start_fog() noexcept;
    [[nodiscard]] cy::Status start_battle() noexcept;
    /// `--play`: the selection component and the `Skirmish` (and `SkirmishReplay`) nodes.
    [[nodiscard]] cy::Status start_skirmish(cy::scene::Node level) noexcept;
    void observe_battle(Observation& seen, const cy::abi::ComponentRecord* report,
                        const void* bytes) noexcept;
    void observe_fog(Observation& seen, const cy::abi::ComponentRecord* report,
                     const void* bytes) noexcept;
    void observe_illumination(Observation& seen, const cy::abi::ComponentRecord* report,
                              const void* bytes) noexcept;
    void observe_lockstep(Observation& seen, const cy::abi::ComponentRecord* report,
                          const void* bytes) noexcept;
    /// After every frame: what each unit's animator was doing, for the report.
    [[nodiscard]] cy::Status track_animation() noexcept;
    [[nodiscard]] cy::Status load_module(const char** detail) noexcept;
    [[nodiscard]] cy::Status start_systems() noexcept;
    [[nodiscard]] cy::Status attach_behaviours(const char** detail) noexcept;
    [[nodiscard]] cy::Status run_stages(cy::ecs::Stage first, cy::ecs::Stage last) noexcept;
    /// One frame; with `advance` false, one the game asked to hold — input, the camera, the
    /// interface and the game's frame update, and no fixed step.
    [[nodiscard]] cy::Status run_frame(cy::u32 ticks) noexcept;
    /// The lockstep session's half of a fixed tick: a replay's orders or the match's, the tick,
    /// and the match's hash.
    [[nodiscard]] cy::Status lockstep_tick() noexcept;
    /// The frame's half after its fixed step: the pointer, the camera, the interface, the game's
    /// frame update, the GI and the sound.
    [[nodiscard]] cy::Status present_frame(bool advance) noexcept;
    /// Its start: the pointer's edges, the animation events, the camera.
    [[nodiscard]] cy::Status begin_presentation() noexcept;
    /// The device fence, timed apart from the frame (`set_device_fence`).
    [[nodiscard]] cy::Status wait_for_device() noexcept;
    /// The input of the frame being run, resolved.
    void resolve_input() noexcept;
    void observe_skirmish(Observation& seen, const cy::abi::ComponentRecord* report,
                          const void* bytes) noexcept;
    [[nodiscard]] cy::Status fixed_tick() noexcept;
    void observe_scout(Observation& seen) noexcept;
    void update_audio() noexcept;
    [[nodiscard]] cy::Nanoseconds event_time() noexcept;

    cy::Allocator& allocator_;
    HostOptions options_;

    // The world, the scene over it, and the schedule its systems run in.
    cy::ecs::World world_;
    cy::scene::SceneTree tree_;
    cy::ecs::Schedule schedule_;

    // The ABI, innermost first: the runtime destroys instances through the host, which reaches the
    // world through the binding — reverse destruction order is the safe one.
    cy::abi::World binding_;
    cy::abi::Host host_;
    cy::abi::BehaviourRuntime runtime_;
    cy::abi::ScriptSystems script_systems_;
    cy::game_backend::ScriptSceneBridge bridge_;
    cy::Array<char> manifest_text_;
    cy::abi::ModuleManifest manifest_;

    // Servers.
    cy::input::InputServer input_;
    cy::camera::CameraServer camera_;
    cy::physics::PhysicsServer* physics_ = nullptr;
    cy::physics::WorldHandle physics_world_;
    cy::audio::NullAudioBackend audio_device_;
    cy::audio::AudioServer audio_;

    // The interface (ABI 1.6): the store, its screen root, text on the built-in font, the adapter.
    cy::text::TextServer text_server_;
    cy::ui::TextPainter text_;
    cy::ui::ElementStore ui_store_;
    cy::ui::ElementId ui_root_;
    cy::UniquePtr<cy::game_backend::UiAdapter> ui_adapter_;
    // `--play`: the widget toolkit the menus are made with, on the same store.
    std::unique_ptr<cy::ui::Toolkit> toolkit_;
    std::function<void(const CyUiEvent&)> ui_observer_;
    std::unique_ptr<cy::ui::FileDocumentResolver> resolver_;

    // Navigation.
    cy::navigation::NavComponents nav_components_;
    cy::navigation::NavMesh nav_mesh_;
    cy::navigation::PathQueue nav_queue_;
    cy::navigation::NavWorlds nav_worlds_;

    // The adapters, and the plumbing two of them need.
    cy::game_backend::InputAdapter input_adapter_;
    cy::game_backend::CameraAdapter camera_adapter_;
    cy::game_backend::AudioAdapter audio_adapter_;
    cy::game_backend::SpawnAdapter spawn_adapter_;
    NodeMotion motion_;
    cy::UniquePtr<UnitBodies> bodies_;
    cy::UniquePtr<cy::game_backend::PhysicsQueryAdapter> physics_adapter_;
    cy::UniquePtr<cy::game_backend::NavigationAdapter> nav_adapter_;
    // ABI 1.5: characters, the one entity-to-body map, rigid-body writes, and the native observer.
    cy::UniquePtr<cy::game_backend::CharacterAdapter> characters_;
    cy::UniquePtr<LevelBodies> level_bodies_;
    cy::UniquePtr<cy::game_backend::PhysicsBodyAdapter> body_adapter_;
    VeterancyRoll roll_;
    cy::ecs::SystemId roll_id_ = cy::ecs::kInvalidSystem;
    // Issue #76 stage 4: the worker's rig, the engine's animation system in the schedule, and the
    // adapter the Swift game drives it through.
    WorkerRig worker_rig_;
    cy::determinism::SimulationClock animation_clock_;
    cy::ecs::ComponentTypeId animator_ = cy::ecs::kInvalidComponent;
    std::unique_ptr<cy::animation::AnimationSystem> animation_;
    std::unique_ptr<cy::game_backend::AnimationAdapter> animation_adapter_;
    /// What the report needs to know about each animated unit, across the run.
    struct UnitAnimation {
        CyEntity entity = CY_ENTITY_NULL;
        cy::Mat4 first[kWorkerJoints] = {};
        cy::f32 departure = 0.0F;
        bool walked = false;
        bool cheered = false;
        bool idle_after = false;
        bool left_idle = false;
    };
    cy::Array<UnitAnimation> unit_animation_;
    // ABI 1.8: the company's field, the two peers of its lockstep session, and the adapter.
    cy::navigation::NavMesh company_field_;
    std::unique_ptr<cy::game_backend::LockstepSession> company_;
    std::unique_ptr<cy::game_backend::LockstepSession> company_follower_;
    std::unique_ptr<cy::game_backend::LockstepAdapter> lockstep_adapter_;
    /// Online: the match's pacing and the hooks round every tick (`go_online`).
    TickSource* online_ = nullptr;
    // ABI 1.9: the level's global illumination and the adapter the game tunes it through.
    std::unique_ptr<RtsIllumination> gi_;
    // ABI 1.10: the level's fog of war, and the camp's and the barracks' nodes it places.
    std::unique_ptr<RtsFog> fog_;
    CyEntity camp_[kCampSize] = {};
    cy::scene::Node barracks_;
    // ABI 1.16: the battle's presentation, with `--battle`.
    std::unique_ptr<BattleStage> battle_;

    // Content.
    cy::Array<cy::f32> click_samples_;
    cy::Array<cy::f32> mix_scratch_;
    cy::physics::ShapeHandle ground_shape_;
    cy::physics::BodyHandle ground_;
    cy::camera::RigHandle rig_;
    cy::input::DeviceId keyboard_;
    cy::input::DeviceId mouse_;
    cy::physics::ShapeHandle crate_shape_;
    cy::physics::BodyHandle crate_body_;
    cy::f32 crate_start_z_ = 0.0F;
    // The level's nodes. The commander and the scout are where the two behaviours live.
    cy::scene::Node commander_;
    cy::scene::Node scout_;
    cy::scene::Node crate_;

    cy::u64 frame_ = 0;
    cy::u64 ticks_ = 0;
    cy::ecs::ComponentTypeId highlight_component_ = cy::ecs::kInvalidComponent;
    cy::usize replay_cursor_ = 0;
    bool pointer_in_window_ = true;
    cy::f64 frame_ms_ = 0.0;
    FrameParts parts_;
    DeviceFence device_fence_ = nullptr;
    void* device_fence_user_ = nullptr;
    cy::f64 fence_ms_ = 0.0;
    cy::u32 events_this_frame_ = 0;
    bool started_ = false;
};

}  // namespace sample::rts

#endif  // CY_SAMPLE_RTS_API_RTS_HOST_H
