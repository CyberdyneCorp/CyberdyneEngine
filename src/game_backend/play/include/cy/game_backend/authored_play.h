// SPDX-License-Identifier: MIT
#pragma once
// The game on an authored world: its Swift behaviours, and everything they reach, over a
// `cy::gameplay::PlaySession`.
//
//     session.enter(...)              the world's nodes become entities and bodies
//     play.start(session, world, …)   the ground becomes solid, the module loads, and every node
//                                     with a `ScriptBehaviour` gets its behaviour and its exports
//     play.resolve_input(...)         before each tick: what a person pressed since the last
//     session.tick()                  physics, then `play.tick` as the session's gameplay step:
//                                     collisions, behaviours, characters
//     play.frame(...)                 once a frame: `onUpdate`, then the camera
//     play.stop()                     before `session.stop()`
//
// The editor's Play mode and a packaged world both run this, so what an author sees is what ships.
// What only one of them has — the editor's audio, animation, GI and effects — its host binds on
// `host()` before `start`; a behaviour that asks for a service nobody bound is told it is
// unavailable.
//
// A GAME MAKES THINGS WHILE IT RUNS. `Spawn` copies a node of the world with everything below it
// and what its author gave each (play_spawn.h); what stands in the way of a navigation mesh is an
// obstacle from the tick it is there. A node its author left disabled has no behaviour until it is
// enabled, so it can be a pattern that is only ever copied.
//
// SAME INPUT, SAME WORLD. Everything simulated happens in `tick`, in one order: this tick's
// contacts are delivered, behaviours run in the order their nodes are in the file, and characters
// move where their behaviours moved them. The camera is presentation and nothing simulated reads
// it.

#include <cy/abi/game/play_request.h>
#include <cy/abi/host.h>
#include <cy/abi/module.h>
#include <cy/core/base/expected.h>
#include <cy/core/memory/ownership.h>
#include <cy/game_backend/input_backend.h>
#include <cy/game_backend/play_interface.h>
#include <cy/game_backend/play_picture.h>
#include <cy/gameplay/play/session.h>
#include <cy/rendering/selection/highlight.h>
#include <cy/scene/serialization/worldfile.h>
#include <cy/servers/camera/camera.h>
#include <cy/servers/input/server.h>
#include <cy/terrain/region.h>

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace cy::game_backend {

class StateArchive;
struct TrunkStand;

/// Whether any node of `world` runs a behaviour: whether playing it needs a module.
[[nodiscard]] bool has_behaviours(const scene::serialization::World& world);

/// How many bodies the solver needs room for to play `world`: two for each node, the trees' trunks,
/// and some that behaviours make. One rule, so that a world Play runs is not refused in its
/// package.
[[nodiscard]] u32 play_body_capacity(const scene::serialization::World& world,
                                     const TrunkStand& trunks) noexcept;

struct AuthoredPlayStart {
    /// The project's module. Not needed by a world with no `ScriptBehaviour`.
    std::string library;
    /// Kept for as long as the module is: the runtime reads it again on a reload.
    abi::ModuleManifest manifest;
    /// The sculpted terrain, or null. Read during `start` only.
    const terrain::RegionSnapshot* ground = nullptr;
    /// The trunks of the trees on it, or null while its plants have not grown: a world that paints
    /// some is refused then, as one without its ground is. Read during `start` only.
    const TrunkStand* trunks = nullptr;
    /// The directory the world's baked navigation is below: the project, or a package's copy of it.
    std::string navigation;
};

/// What a game asks of whoever runs it (`play_request`), until they take it.
class PlayRequests final : public abi::game::PlayRequestBackend {
public:
    /// Which of them the host does; neither until it says so.
    void allow(bool restart, bool quit) noexcept {
        restart_ = restart;
        quit_ = quit;
    }
    [[nodiscard]] CyResult request(CyPlayRequest what) noexcept override;
    /// What has been asked since the last time, ending before starting over.
    [[nodiscard]] std::optional<CyPlayRequest> take() noexcept;
    [[nodiscard]] bool asked(CyPlayRequest what) const noexcept { return asked_ == what; }

private:
    bool restart_ = false;
    bool quit_ = false;
    std::optional<CyPlayRequest> asked_;
};

struct PlayFrame {
    f32 seconds = 0.0F;
    f64 interpolation = 0.0;
    bool paused = false;
    /// The last one, as the window is being closed.
    bool closing = false;
};

class AuthoredPlay {
public:
    /// `input` has the gameplay actions (`gameplay_input.h`) and outlives this.
    AuthoredPlay(Allocator& allocator, input::InputServer& input) noexcept;
    ~AuthoredPlay();

    AuthoredPlay(const AuthoredPlay&) = delete;
    AuthoredPlay& operator=(const AuthoredPlay&) = delete;
    AuthoredPlay(AuthoredPlay&&) = delete;
    AuthoredPlay& operator=(AuthoredPlay&&) = delete;

    /// Everything or nothing: a refusal leaves no behaviour, body or module behind, and `problem()`
    /// names what was refused. `session` has entered; `authored` is the world it entered with.
    [[nodiscard]] Status start(gameplay::PlaySession& session,
                               const scene::serialization::World& authored,
                               const AuthoredPlayStart& what) noexcept;
    void stop() noexcept;

    void resolve_input(Nanoseconds now, f32 dt) noexcept;
    [[nodiscard]] Status tick(f32 dt) noexcept;
    [[nodiscard]] Status frame(const PlayFrame& frame) noexcept;

    /// The picture fills the window.
    void set_viewport(u32 width, u32 height) noexcept;
    /// `picture` is where in a window of `window` the camera is seen: the pointer, the interface
    /// and `Camera.project` are all in the window's pixels, whatever bars there are beside the
    /// picture.
    void set_viewport(const render::ViewportRect& picture, Vec2 window) noexcept;
    /// What the behaviours draw with, or null. Outlives this, and is set before `start`.
    void set_interface(PlayInterface* interface) noexcept { interface_ = interface; }
    /// The camera a behaviour drives, or null while none does.
    [[nodiscard]] const camera::EvaluatedCamera* camera() const noexcept;

    [[nodiscard]] bool scripted() const noexcept { return static_cast<bool>(runtime_); }
    /// How many behaviours there are now.
    [[nodiscard]] u32 count() const noexcept { return static_cast<u32>(scripts_.size()); }
    /// What the behaviours have marked now (`World.highlight`), by the node each draw is of, for
    /// the picture's outlines. Empty while nothing plays.
    [[nodiscard]] Status gather_marks(rendering::selection::HighlightSet& out) noexcept;
    /// What the picture shows beyond the world's nodes, and which of those it leaves out.
    void gather_picture(PlayPicture& out);
    /// How many bodies hold the trunks of the terrain's trees.
    [[nodiscard]] u32 trunk_bodies() const noexcept;
    /// Contacts a behaviour received since `start`.
    [[nodiscard]] u64 collisions() const noexcept { return collisions_; }
    /// What the last refused `start` refused, for a person; empty after a good one.
    [[nodiscard]] const std::string& problem() const noexcept { return problem_; }
    /// The `ScriptBehaviour` field the last refused `start` could not apply, or empty.
    [[nodiscard]] const std::string& refused_override() const noexcept { return refused_override_; }

    /// What the game asks of its host. A host that starts worlds over allows it before `start`,
    /// and before each tick takes what was asked: `stop`, then `start` again.
    [[nodiscard]] PlayRequests& requests() noexcept { return requests_; }

    [[nodiscard]] abi::Host& host() noexcept { return host_; }
    /// Null while no module is loaded.
    [[nodiscard]] abi::BehaviourRuntime* runtime() noexcept { return runtime_.get(); }
    [[nodiscard]] Expected<CyVar, Error> read_export(u64 identity, const char* name) const noexcept;

    /// The simulation, a line for each node and each export, floats by their bits: two runs with
    /// the same text are in the same state.
    [[nodiscard]] std::string describe() const;

private:
    struct Script {
        u32 row = 0;
        ecs::Entity entity;
        u32 slot = 0;
        std::string type;
    };
    /// What exists only while a session runs; authored_play.cpp.
    struct Running;

    [[nodiscard]] Status start_services(const AuthoredPlayStart& what) noexcept;
    [[nodiscard]] Status start_ground(const terrain::RegionSnapshot& surface) noexcept;
    [[nodiscard]] Status start_trunks(const TrunkStand& stand) noexcept;
    [[nodiscard]] Status start_scripts(const AuthoredPlayStart& what) noexcept;
    [[nodiscard]] Status load_module(const AuthoredPlayStart& what) noexcept;
    /// The behaviour the node at `row` runs, if it does; or once it is enabled.
    [[nodiscard]] Status attach(u32 row) noexcept;
    [[nodiscard]] Status attach(u32 row, const std::string& type) noexcept;
    [[nodiscard]] Status apply_overrides(u32 slot, u32 row) noexcept;
    /// What a copy made while playing is given: behaviours, obstacles.
    [[nodiscard]] Status populate(const gameplay::CopiedNode& copy) noexcept;
    /// Behaviours for the nodes that have been enabled since they were authored or copied.
    [[nodiscard]] Status wake() noexcept;
    /// The same for one of them, that another play had enabled when it came to this.
    [[nodiscard]] Status rouse(u32 row) noexcept;
    /// `onEnterTree` and `onReady` of whoever has not heard them yet.
    [[nodiscard]] Status tell_ready() noexcept;
    /// What the behaviours export, written to `archive` or read from it: play_state.h.
    void keep_scripts(StateArchive& archive) noexcept;
    /// Forget the behaviours whose node is gone.
    void prune() noexcept;
    /// The author's name for an authored node, the tree's own for a copy.
    [[nodiscard]] std::string name_of(u32 row) const;
    [[nodiscard]] Status place_characters() noexcept;
    [[nodiscard]] Status route_pointer(f32 seconds) noexcept;
    [[nodiscard]] Status show_bars() noexcept;

    Allocator* allocator_;
    input::InputServer* input_;
    InputAdapter input_adapter_;
    PlayRequests requests_;
    abi::Host host_;
    abi::ModuleManifest manifest_;
    std::unique_ptr<Running> running_;
    UniquePtr<abi::BehaviourRuntime> runtime_;
    std::vector<Script> scripts_;
    /// Rows with a behaviour that wait to be enabled for it.
    std::vector<u32> dormant_;
    std::string problem_;
    std::string refused_override_;
    render::ViewportRect picture_{0, 0, 1280, 720};
    Vec2 window_{1280.0F, 720.0F};
    PlayInterface* interface_ = nullptr;
    u64 collisions_ = 0;
};

}  // namespace cy::game_backend
