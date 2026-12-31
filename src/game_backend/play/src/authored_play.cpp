// SPDX-License-Identifier: MIT
#include <cy/game_backend/authored_play.h>

#include <cy/abi/errors.h>
#include <cy/abi/game/animation.h>
#include <cy/game_backend/character_backend.h>
#include <cy/game_backend/collision_dispatch.h>
#include <cy/game_backend/painted_strokes.h>
#include <cy/game_backend/physics_backend.h>
#include <cy/game_backend/scene_bridge.h>
#include <cy/game_backend/trunk_colliders.h>
#include <cy/scene/node.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cstdio>
#include <string_view>
#include <utility>

#include "play_battle.h"
#include "play_camera.h"
#include "play_decals.h"
#include "play_fog.h"
#include "play_ground.h"
#include "play_marks.h"
#include "play_navigation.h"
#include "play_presence.h"
#include "play_spawn.h"
#include "play_state.h"
#include "script_component.h"

namespace cy::game_backend {
namespace {

namespace ser = scene::serialization;

/// Which body an entity has: its authored one, or the character a behaviour gave it.
class PlayBodies final : public EntityBodies {
public:
    PlayBodies(const physics::PhysicsBridge& bridge, const CharacterAdapter& characters) noexcept
        : bridge_(&bridge), characters_(&characters) {}

    [[nodiscard]] physics::BodyHandle body_of(CyEntity entity) const noexcept override {
        const physics::BodyHandle authored = bridge_->body_of(abi::from_abi(entity));
        return authored.is_null() ? characters_->body_of(entity) : authored;
    }

private:
    const physics::PhysicsBridge* bridge_;
    const CharacterAdapter* characters_;
};

void append_bits(std::string& out, std::initializer_list<f32> values) {
    std::array<char, 16> text{};
    for (const f32 value : values) {
        (void)std::snprintf(text.data(), text.size(), " %08x", std::bit_cast<u32>(value));
        out += text.data();
    }
}

void append_value(std::string& out, const CyVar& value) {
    switch (value.type) {
        case CY_VAR_BOOL:
            out += value.payload.as_bool ? " true" : " false";
            break;
        case CY_VAR_I64:
            out += " " + std::to_string(value.payload.as_i64);
            break;
        case CY_VAR_F32:
            append_bits(out, {value.payload.as_f32});
            break;
        case CY_VAR_F64:
            out += " " + std::to_string(std::bit_cast<u64>(value.payload.as_f64));
            break;
        case CY_VAR_VEC2:
        case CY_VAR_VEC3:
        case CY_VAR_VEC4:
        case CY_VAR_QUAT:
            append_bits(out, {value.payload.as_f32x4[0], value.payload.as_f32x4[1],
                              value.type == CY_VAR_VEC2 ? 0.0F : value.payload.as_f32x4[2],
                              value.type == CY_VAR_VEC4 || value.type == CY_VAR_QUAT
                                  ? value.payload.as_f32x4[3]
                                  : 0.0F});
            break;
        default:
            out += " type " + std::to_string(value.type);
            break;
    }
}

/// The animator of an entity, if it has one: its state machine, and its pose folded.
void append_animator(std::string& out, const abi::game::AnimationBackend* animation,
                     ecs::Entity entity, const std::string& name) {
    CyAnimatorState state{};
    state.struct_size = static_cast<u32>(sizeof(CyAnimatorState));
    const u64 pose = animation != nullptr ? animation->pose_digest(abi::to_abi(entity)) : 0U;
    if (pose == 0 || animation->state(abi::to_abi(entity), state) != CY_RESULT_OK) {
        return;
    }
    std::array<char, 64> text{};
    (void)std::snprintf(text.data(), text.size(), " %016llx %016llx",
                        static_cast<unsigned long long>(state.state),
                        static_cast<unsigned long long>(state.target));
    out += "animator " + name + text.data();
    append_bits(out, {state.blend_weight, state.state_time});
    (void)std::snprintf(text.data(), text.size(), " pose %016llx\n",
                        static_cast<unsigned long long>(pose));
    out += text.data();
}

/// Everybody who is armed: the health for a person to read, and the rest folded.
void append_combat(std::string& out, const CombatAdapter* combat) {
    for (u32 index = 0; combat != nullptr && index < combat->count(); ++index) {
        CyCombatState state{};
        state.struct_size = static_cast<u32>(sizeof(state));
        (void)combat->state(combat->entity(index), state);
        std::array<char, 80> text{};
        (void)std::snprintf(text.data(), text.size(), "combat %u side %u health %u %016llx\n",
                            index, state.side, state.health,
                            static_cast<unsigned long long>(combat->digest(index)));
        out += text.data();
    }
    if (combat != nullptr && combat->count() > 0) {
        std::array<char, 48> text{};
        (void)std::snprintf(text.data(), text.size(), "shots %u %016llx\n", combat->shot_count(),
                            static_cast<unsigned long long>(combat->shots_digest()));
        out += text.data();
    }
}

void append_fog(std::string& out, const PlayFog& fog) {
    if (fog.in_use()) {
        std::array<char, 32> text{};
        (void)std::snprintf(text.data(), text.size(), "fog %016llx\n",
                            static_cast<unsigned long long>(fog.digest()));
        out += text.data();
    }
}

[[nodiscard]] const ser::WorldNode* terrain_node(const ser::World& world) noexcept {
    for (const ser::WorldNode& node : world.nodes()) {
        for (const ser::WorldComponent& component : node.components()) {
            const ser::WorldTypeDecl* type = world.type(component.file_type);
            if (node.live && type != nullptr && world.text(type->name) == "TerrainAuthoring") {
                return &node;
            }
        }
    }
    return nullptr;
}

/// The class a live node runs, or empty.
[[nodiscard]] std::string class_of(const ser::World& world, const ser::WorldNode& node) {
    return node.live ? script_class(world, script_component(world, node)) : std::string();
}

/// Whether a node and everything above it is enabled now. The scene carries that down once a tick,
/// which is too late for a node made or enabled in this one.
[[nodiscard]] bool there(scene::Node node) noexcept {
    while (node.valid() && node.enabled()) {
        node = node.parent();
    }
    return !node.valid();
}

}  // namespace

bool has_behaviours(const ser::World& world) {
    return std::ranges::any_of(world.nodes(), [&world](const ser::WorldNode& node) {
        return !class_of(world, node).empty();
    });
}

u32 play_body_capacity(const ser::World& world, const TrunkStand& trunks) noexcept {
    constexpr u32 kFewest = 1024;
    return std::max(kFewest, static_cast<u32>(world.nodes().size()) * 2U) + trunks.bodies();
}

struct AuthoredPlay::Running {
    Running(Allocator& allocator, gameplay::PlaySession& session, const ser::World& world,
            PlaySpawn::Populate populate, PlayState::Parts kept) noexcept
        : play(&session),
          authored(&world),
          binding(allocator, *session.world()),
          characters(allocator, *session.physics_server(), session.physics_world()),
          bodies(*session.bridge(), characters),
          queries(allocator, *session.physics_server(), session.physics_world(), bodies),
          forces(*session.physics_server(), bodies),
          navigation(allocator, session, characters),
          fog(allocator, session),
          camera(allocator),
          marks(allocator),
          decals(allocator, fog),
          bars(allocator),
          spawn(allocator, session, populate, kept.user),
          state(allocator, whole(kept)) {}

    /// `kept`, with everything there is here.
    [[nodiscard]] PlayState::Parts whole(PlayState::Parts kept) noexcept {
        kept.session = play;
        kept.authored = authored;
        kept.binding = &binding;
        kept.characters = &characters;
        kept.presence = &presence;
        kept.navigation = &navigation;
        kept.fog = &fog;
        kept.spawn = &spawn;
        return kept;
    }

    gameplay::PlaySession* play;
    const ser::World* authored;
    abi::World binding;
    CharacterAdapter characters;
    PlayBodies bodies;
    PhysicsQueryAdapter queries;
    PhysicsBodyAdapter forces;
    PlayGround ground;
    TrunkColliders trunks;
    PlayNavigation navigation;
    PlayFog fog;
    PlayCamera camera;
    PlayPresence presence;
    PlayMarks marks;
    PlayDecals decals;
    BattleBars bars;
    PlaySpawn spawn;
    PlayState state;
    /// Made once the module is loaded, and gone before the runtime it calls.
    std::unique_ptr<ScriptSceneBridge> nodes;
    std::vector<camera::TargetSample> targets;
};

CyResult PlayRequests::request(CyPlayRequest what) noexcept {
    const bool quit = what == CY_PLAY_REQUEST_QUIT;
    if (!(quit ? quit_ : restart_)) {
        return abi::report(CY_RESULT_UNAVAILABLE, quit
                                                      ? "play_request: whoever started this ends it"
                                                      : "play_request: this host does not start "
                                                        "a world over");
    }
    if (quit || !asked_) {
        asked_ = what;
    }
    return CY_RESULT_OK;
}

std::optional<CyPlayRequest> PlayRequests::take() noexcept {
    return std::exchange(asked_, std::nullopt);
}

AuthoredPlay::AuthoredPlay(Allocator& allocator, input::InputServer& input) noexcept
    : allocator_(&allocator), input_(&input), input_adapter_(input), host_(allocator) {}

AuthoredPlay::~AuthoredPlay() {
    stop();
}

// --- Starting and stopping -----------------------------------------------------------------------

Status AuthoredPlay::start(gameplay::PlaySession& session, const ser::World& authored,
                           const AuthoredPlayStart& what) noexcept {
    // The services the host bound for this start are the ones `stop` would clear.
    abi::game::GameServices bound = host_.game;
    bound.scene = nullptr;
    abi::VfxEffectBackend* effects = host_.vfx_effects;
    stop();
    host_.game = bound;
    host_.bind_vfx_effects(effects);
    problem_.clear();
    refused_override_.clear();
    collisions_ = 0;
    input_adapter_.forget_pointers();
    if (session.world() == nullptr || session.bridge() == nullptr) {
        problem_ = "the world is not simulating";
        return fail(ErrorCode::InvalidArgument, "play the world before starting its behaviours");
    }
    running_ = std::make_unique<Running>(
        *allocator_, session, authored,
        [](void* self, const gameplay::CopiedNode& copy) noexcept {
            return static_cast<AuthoredPlay*>(self)->populate(copy);
        },
        PlayState::Parts{
            .requests = &requests_,
            .keep_scripts =
                [](void* self, StateArchive& archive) noexcept {
                    static_cast<AuthoredPlay*>(self)->keep_scripts(archive);
                },
            .wake = [](void* self,
                       u32 row) noexcept { return static_cast<AuthoredPlay*>(self)->rouse(row); },
            .user = this});
    Status started = start_services(what);
    started = started ? start_scripts(what) : started;
    if (!started) {
        if (problem_.empty()) {
            problem_ = started.error().message;
        }
        stop();
    }
    return started;
}

Status AuthoredPlay::start_services(const AuthoredPlayStart& what) noexcept {
    gameplay::PlaySession& session = *running_->play;
    // Everything on it would fall from the first tick, and look like the level's own mistake.
    const ser::WorldNode* terrain = terrain_node(*running_->authored);
    if (terrain != nullptr && what.ground == nullptr) {
        problem_ = "the terrain " + shown_name(*running_->authored, *terrain) +
                   " is not built yet; play again when it is drawn";
        return fail(ErrorCode::Unavailable, "the world's terrain is not built yet");
    }
    // A tree drawn a moment later would be one that is walked through.
    if (terrain != nullptr && what.trunks == nullptr && paints_plants(*running_->authored)) {
        problem_ = "the plants painted on " + shown_name(*running_->authored, *terrain) +
                   " have not grown yet; play again when they are drawn";
        return fail(ErrorCode::Unavailable, "the world's plants have not grown yet");
    }
    if (what.ground != nullptr) {
        if (Status solid = start_ground(*what.ground); !solid) {
            problem_ = "the terrain could not be made solid";
            return solid;
        }
        if (terrain != nullptr) {
            Transform placed;
            (void)ser::world_transform_of(*running_->authored, *terrain, placed);
            if (Status fogged = running_->fog.start(host_, *what.ground, placed.translation);
                !fogged) {
                problem_ = "the terrain could not be given a fog of war";
                return fogged;
            }
        }
    }
    if (what.trunks != nullptr) {
        if (Status solid = start_trunks(*what.trunks); !solid) {
            problem_ = "the trees' trunks could not be made solid";
            return solid;
        }
    }
    running_->camera.set_viewport(picture_);
    if (Status ready = running_->camera.start(*session.physics_server(), session.physics_world());
        !ready) {
        return ready;
    }
    if (Status ready = running_->marks.start(*session.world()); !ready) {
        return ready;
    }
    if (Status ready = running_->decals.start(host_, *running_->authored); !ready) {
        return ready;
    }
    host_.bind_world(&running_->binding);
    bind(host_, &input_adapter_);
    bind(host_, &running_->camera.adapter());
    bind(host_, &running_->queries);
    bind_bodies(host_, &running_->forces);
    bind_characters(host_, &running_->characters);
    host_.game.spawn = &running_->spawn;
    host_.game.requests = &requests_;
    host_.game.state = &running_->state;
    host_.game.clock = abi::game::GameClock{};
    if (interface_ != nullptr) {
        interface_->bind(host_);
    }
    return running_->navigation.start(host_, *running_->authored, what.navigation, problem_);
}

Status AuthoredPlay::start_ground(const terrain::RegionSnapshot& surface) noexcept {
    const ser::WorldNode* node = terrain_node(*running_->authored);
    if (node == nullptr) {
        return ok();
    }
    // The viewport draws a terrain where its node stands and turns it by nothing.
    Transform placed;
    (void)ser::world_transform_of(*running_->authored, *node, placed);
    gameplay::PlaySession& session = *running_->play;
    return running_->ground.start(*session.physics_server(), session.physics_world(), surface,
                                  placed.translation, session.entity_for(node->identity));
}

// A node for each kind of tree, below the terrain's and named for it: what a ray or a contact on a
// trunk reports, and gone with the session.
Status AuthoredPlay::start_trunks(const TrunkStand& stand) noexcept {
    const ser::WorldNode* node = terrain_node(*running_->authored);
    if (node == nullptr || stand.cells.empty()) {
        return ok();
    }
    Transform placed;
    (void)ser::world_transform_of(*running_->authored, *node, placed);
    gameplay::PlaySession& session = *running_->play;
    scene::SceneTree& tree = *session.tree();
    std::vector<u64> owners(stand.species.size(), 0);
    for (const TrunkCell& cell : stand.cells) {
        if (cell.species >= owners.size() || owners[cell.species] != 0) {
            continue;
        }
        const auto made = tree.create_node(Name::intern(stand.species[cell.species]),
                                           tree.node(session.entity_for(node->identity)));
        if (!made) {
            return make_unexpected(made.error());
        }
        owners[cell.species] = made->entity().bits();
    }
    return running_->trunks.start(*session.physics_server(), session.physics_world(), stand,
                                  placed.translation, {owners.data(), owners.size()});
}

Status AuthoredPlay::start_scripts(const AuthoredPlayStart& what) noexcept {
    const ser::World& world = *running_->authored;
    // Of these: a behaviour may copy others from its `onCreate`, and those have theirs by then.
    const auto rows = static_cast<u32>(world.nodes().size());
    u32 first = 0;
    while (first < rows && class_of(world, world.nodes()[first]).empty()) {
        ++first;
    }
    if (first == rows) {
        return ok();
    }
    if (what.library.empty()) {
        problem_ = "the world runs " + class_of(world, world.nodes()[first]) + " on " +
                   shown_name(world, world.nodes()[first]) + ", and there is no built Swift module";
        return fail(ErrorCode::Unavailable,
                    "scene scripts need a built Swift module; run project.build first");
    }
    if (Status loaded = load_module(what); !loaded) {
        return loaded;
    }
    for (u32 row = first; row < rows; ++row) {
        if (Status attached = attach(row); !attached) {
            problem_ = "the behaviour " + class_of(world, world.nodes()[row]) + " on " +
                       shown_name(world, world.nodes()[row]) + " was refused: ";
            if (!refused_override_.empty()) {
                problem_ += refused_override_ + ": ";
            }
            problem_ += attached.error().message;
            return attached;
        }
    }
    return place_characters();
}

Status AuthoredPlay::load_module(const AuthoredPlayStart& what) noexcept {
    auto runtime = make_unique<abi::BehaviourRuntime>(*allocator_, *allocator_, host_);
    if (!runtime) {
        return make_unexpected(runtime.error());
    }
    runtime_ = std::move(*runtime);
    manifest_ = what.manifest;
    if (const auto loaded = runtime_->load(manifest_, what.library.c_str()); !loaded) {
        problem_ = "the Swift module " + what.library + " was refused: " + loaded.error().message;
        return make_unexpected(loaded.error());
    }
    running_->nodes =
        std::make_unique<ScriptSceneBridge>(*allocator_, *running_->play->tree(), host_, *runtime_);
    bind_scene(host_, running_->nodes.get());
    const auto synced = running_->nodes->sync_types();
    return synced ? ok() : Status{make_unexpected(synced.error())};
}

Status AuthoredPlay::attach(u32 row) noexcept {
    const std::string type = class_of(*running_->authored, running_->authored->nodes()[row]);
    if (type.empty()) {
        return ok();
    }
    const scene::Node node = running_->play->tree()->node(running_->play->entity_at(row));
    if (node.valid() && !there(node)) {
        dormant_.push_back(row);
        return ok();
    }
    return attach(row, type);
}

// One node's behaviour, made on its entity and given its authored exports. Its `onReady` comes at
// the next tick, when every other node has its own.
Status AuthoredPlay::attach(u32 row, const std::string& type) noexcept {
    const ecs::Entity entity = running_->play->entity_at(row);
    if (!entity.valid()) {
        return fail(ErrorCode::NotFound, "scripted scene node has no Play entity");
    }
    if (host_.find_behaviour(type.c_str()) == nullptr) {
        return fail(ErrorCode::NotFound, "the module has no behaviour of that name");
    }
    if (Status attached =
            running_->nodes->attach(running_->play->tree()->node(entity), type.c_str());
        !attached) {
        return attached;
    }
    const u32 slot = running_->nodes->slot_of(abi::to_abi(entity));
    if (Status applied = apply_overrides(slot, row); !applied) {
        return applied;
    }
    scripts_.push_back(Script{row, entity, slot, type});
    return ok();
}

Status AuthoredPlay::populate(const gameplay::CopiedNode& copy) noexcept {
    for (u32 row = copy.row; row < copy.row + copy.count; ++row) {
        running_->presence.note_row(*running_->play, row);
        if (Status watched = running_->navigation.watch(*running_->authored, row); !watched) {
            return watched;
        }
    }
    for (u32 row = copy.row; row < copy.row + copy.count; ++row) {
        if (Status attached = attach(row); !attached) {
            return attached;
        }
    }
    return ok();
}

Status AuthoredPlay::wake() noexcept {
    // By index: a behaviour may copy others from its `onCreate`, which adds to these.
    for (usize index = 0; index < dormant_.size();) {
        const u32 row = dormant_[index];
        const scene::Node node = running_->play->tree()->node(running_->play->entity_at(row));
        if (node.valid() && !there(node)) {
            ++index;
            continue;
        }
        dormant_.erase(dormant_.begin() + static_cast<std::ptrdiff_t>(index));
        if (!node.valid()) {
            continue;
        }
        if (Status roused = rouse(row); !roused) {
            return roused;
        }
    }
    return ok();
}

Status AuthoredPlay::rouse(u32 row) noexcept {
    std::erase(dormant_, row);
    running_->spawn.log().note({PlayLog::Kind::Wake, row, 0, 0, {}});
    // What its `onCreate` makes comes with it, whoever wakes it.
    const PlaySpawn::Within within(running_->spawn);
    return attach(row, class_of(*running_->authored, running_->authored->nodes()[row]));
}

void AuthoredPlay::keep_scripts(StateArchive& archive) noexcept {
    prune();
    archive(collisions_);
    auto count = static_cast<u32>(scripts_.size());
    archive(count);
    if (count != scripts_.size()) {
        archive.refuse();
    }
    Array<u8> held(*allocator_);
    for (usize index = 0; index < scripts_.size() && archive.ok(); ++index) {
        const Script& script = scripts_[index];
        u32 row = script.row;
        u32 slot = script.slot;
        archive(row, slot);
        held.clear();
        if (!archive.reading() && !runtime_->save(script.slot, held)) {
            archive.refuse();
        }
        archive.bulk(held);
        if (row != script.row || slot != script.slot ||
            (archive.reading() && archive.ok() && !runtime_->load(script.slot, held.span()))) {
            archive.refuse();
        }
    }
}

void AuthoredPlay::prune() noexcept {
    scene::SceneTree& tree = *running_->play->tree();
    std::erase_if(scripts_,
                  [&tree](const Script& script) { return !tree.node(script.entity).valid(); });
}

// Every field of the node's ScriptBehaviour but `class` is an override of the export it is named
// for, applied through the engine's export path: converted to the declared kind and checked
// against the declared range BEFORE the instance sees it, so a stale or hand-edited world is
// refused by name rather than half-applied. A field the behaviour no longer exports is refused the
// same way, which is how a renamed property surfaces instead of silently reverting.
Status AuthoredPlay::apply_overrides(u32 slot, u32 row) noexcept {
    const ser::World& world = *running_->authored;
    const ScriptComponent script = script_component(world, world.nodes()[row]);
    for (const ser::WorldFieldDecl& field : script.type->fields()) {
        const std::string name(world.text(field.name));
        const ser::WorldField* held = script.component->find(field.file_field);
        if (held == nullptr || name == "class" || name.empty()) {
            continue;
        }
        CyVar value{};
        Status set = authored_value(world, held->value, value)
                         ? runtime_->set_export(slot, name.c_str(), value)
                         : fail(ErrorCode::InvalidArgument,
                                "a ScriptBehaviour override is of a kind no export has");
        if (!set) {
            refused_override_ = name;
            return set;
        }
    }
    return ok();
}

void AuthoredPlay::stop() noexcept {
    // The services first: what a behaviour's `onDestroy` asks for is on its way out.
    host_.game = abi::game::GameServices{};
    (void)requests_.take();
    host_.bind_vfx_effects(nullptr);
    scripts_.clear();
    dormant_.clear();
    if (running_) {
        running_->nodes.reset();
    }
    runtime_.reset();
    host_.bind_world(nullptr);
    if (running_) {
        running_->camera.stop();
        running_->trunks.stop();
        running_->ground.stop();
        running_.reset();
        if (interface_ != nullptr) {
            interface_->clear();
        }
    }
    input_adapter_.pop_pushed();
}

// --- Running -------------------------------------------------------------------------------------

void AuthoredPlay::resolve_input(Nanoseconds now, f32 dt) noexcept {
    const u64 tick = running_ ? running_->play->clock().tick() + 1U : 0U;
    input_adapter_.observe_pending();
    input_->resolve_tick(tick, now, dt);
}

Status AuthoredPlay::tell_ready() noexcept {
    const PlaySpawn::Telling telling(running_->spawn);
    Status pumped = running_->play->tree()->pump();
    running_->spawn.log().note_ready();
    return pumped;
}

Status AuthoredPlay::tick(f32 dt) noexcept {
    if (!running_ || !runtime_) {
        return ok();
    }
    gameplay::PlaySession& session = *running_->play;
    host_.game.clock.tick = session.clock().tick();
    host_.game.clock.fixed_delta = static_cast<f64>(dt);
    // `onEnterTree` and `onReady`, before a behaviour's first step.
    prune();
    if (Status woken = wake(); !woken) {
        return woken;
    }
    if (Status pumped = tell_ready(); !pumped) {
        return pumped;
    }
    running_->presence.note(session, *running_->authored);
    collisions_ += dispatch_collisions(*session.world(), session.bridge()->collision_channel(),
                                       session.clock().tick(), *runtime_);
    runtime_->fixed_update(dt);
    if (Status sent = running_->navigation.update(dt); !sent) {
        return sent;
    }
    if (Status settled = running_->presence.update(session, running_->characters); !settled) {
        return settled;
    }
    if (Status placed = place_characters(); !placed) {
        return placed;
    }
    if (Status seen = running_->fog.update(session.clock().tick()); !seen) {
        return seen;
    }
    running_->decals.update();
    if (Status kept = running_->state.step_over(); !kept) {
        return kept;
    }
    prune();
    running_->spawn.log().note_step();
    for (const Script& script : scripts_) {
        const scene::Node node = session.tree()->node(script.entity);
        if (Status changed = node.mark_transform_changed(); !changed) {
            return changed;
        }
    }
    return ok();
}

// A character's node stands at the centre of its capsule, as an authored body's node does. Which
// way it faces is the behaviour's.
Status AuthoredPlay::place_characters() noexcept {
    scene::SceneTree& tree = *running_->play->tree();
    for (u32 index = 0; index < running_->characters.count(); ++index) {
        const CyEntity entity = running_->characters.entity(index);
        const physics::CharacterController* character = running_->characters.controller(entity);
        const scene::Node node = tree.node(abi::from_abi(entity));
        if (character == nullptr || !node.valid()) {
            continue;
        }
        if (Status moved = node.set_world_position(character->state().transform.translation);
            !moved) {
            return moved;
        }
    }
    return ok();
}

Status AuthoredPlay::frame(const PlayFrame& frame) noexcept {
    if (!running_ || !runtime_) {
        return ok();
    }
    input_adapter_.begin_frame();
    if (Status routed = route_pointer(frame.seconds); !routed) {
        return routed;
    }
    host_.game.clock.interpolation = frame.interpolation;
    host_.game.clock.flags =
        (frame.paused ? CY_TIME_PAUSED : 0U) | (frame.closing ? CY_TIME_CLOSING : 0U);
    running_->decals.begin_frame(running_->play->clock().tick());
    runtime_->frame_update(frame.seconds);
    // What it marked, by the sight there is as it does.
    running_->decals.update();

    running_->targets.clear();
    for (const Script& script : scripts_) {
        const scene::Node node = running_->play->tree()->node(script.entity);
        if (!node.valid()) {
            continue;
        }
        camera::TargetSample sample;
        sample.stable_id = abi::to_abi(script.entity);
        sample.transform = node.world_transform();
        sample.valid = true;
        running_->targets.push_back(sample);
    }
    std::vector<physics::BodyHandle> capsules;
    capsules.reserve(running_->characters.count());
    for (u32 index = 0; index < running_->characters.count(); ++index) {
        capsules.push_back(running_->characters.body_of(running_->characters.entity(index)));
    }
    if (Status seen = running_->camera.frame(frame.paused ? 0.0F : frame.seconds,
                                             {running_->targets.data(), running_->targets.size()},
                                             {capsules.data(), capsules.size()});
        !seen) {
        return seen;
    }
    return show_bars();
}

Status AuthoredPlay::show_bars() noexcept {
    const CombatAdapter* combat = running_->navigation.combat();
    if (interface_ == nullptr || combat == nullptr) {
        return ok();
    }
    if (Status gathered =
            running_->bars.gather(*combat, running_->camera.adapter(), running_->marks,
                                  *running_->play->world(), running_->fog);
        !gathered) {
        return gathered;
    }
    interface_->show_bars(running_->bars.bars());
    return ok();
}

Status AuthoredPlay::route_pointer(f32 seconds) noexcept {
    CyInputPointer pointer{};
    pointer.struct_size = static_cast<u32>(sizeof(CyInputPointer));
    (void)input_adapter_.pointer(0, pointer);
    const f32 x = pointer.position[0];
    const f32 y = pointer.position[1];
    // A pointer that has not moved yet is nowhere, not in the window's corner.
    const bool inside = input_adapter_.pointer_placed(0) && x >= 0.0F && y >= 0.0F &&
                        x < window_.x && y < window_.y;
    if (interface_ == nullptr) {
        input_adapter_.set_pointer_focus(0, inside, false);
        return ok();
    }
    abi::BehaviourRuntime& runtime = *runtime_;
    const Status laid =
        interface_->frame(seconds, window_, pointer,
                          [&runtime](const CyUiEvent& event) { (void)runtime.ui_event(event); });
    input_adapter_.set_pointer_focus(0, inside, interface_->pointer_over());
    return laid;
}

void AuthoredPlay::set_viewport(u32 width, u32 height) noexcept {
    set_viewport({0, 0, width, height}, {static_cast<f32>(width), static_cast<f32>(height)});
}

void AuthoredPlay::set_viewport(const render::ViewportRect& picture, Vec2 window) noexcept {
    picture_ = picture;
    window_ = window;
    if (running_) {
        running_->camera.set_viewport(picture);
    }
}

Status AuthoredPlay::gather_marks(rendering::selection::HighlightSet& out) noexcept {
    if (!running_) {
        out.clear();
        return ok();
    }
    return running_->marks.gather(*running_->play, *running_->play->world(), *running_->authored,
                                  out);
}

void AuthoredPlay::gather_picture(PlayPicture& out) {
    out = PlayPicture{.hidden = std::move(out.hidden),
                      .flown = std::move(out.flown),
                      .marks = std::move(out.marks)};
    out.hidden.clear();
    out.flown.clear();
    out.marks.clear();
    if (!running_) {
        return;
    }
    running_->fog.gather(*running_->authored, out);
    running_->decals.gather(*running_->authored, out);
    if (const CombatAdapter* combat = running_->navigation.combat(); combat != nullptr) {
        gather_shots(*combat, *running_->play, *running_->authored, running_->fog, out.flown);
    }
}

u32 AuthoredPlay::trunk_bodies() const noexcept {
    return running_ ? running_->trunks.count() : 0U;
}

const camera::EvaluatedCamera* AuthoredPlay::camera() const noexcept {
    return running_ ? running_->camera.driven() : nullptr;
}

Expected<CyVar, Error> AuthoredPlay::read_export(u64 identity, const char* name) const noexcept {
    for (const Script& script : scripts_) {
        if (running_->authored->nodes()[script.row].identity == identity) {
            return runtime_->get_export(script.slot, name);
        }
    }
    return fail(ErrorCode::NotFound, "no scripted node with that identity is playing");
}

std::string AuthoredPlay::name_of(u32 row) const {
    const ser::World& world = *running_->authored;
    if (running_->play->origin_of(row) == row) {
        return shown_name(world, world.nodes()[row]);
    }
    return running_->play->tree()->node(running_->play->entity_at(row)).name().c_str();
}

std::string AuthoredPlay::describe() const {
    std::string out;
    if (!running_) {
        return out;
    }
    const auto rows = static_cast<u32>(running_->authored->nodes().size());
    for (u32 row = 0; row < rows; ++row) {
        const ecs::Entity entity = running_->play->entity_at(row);
        const scene::Node simulated = running_->play->tree()->node(entity);
        if (!simulated.valid()) {
            continue;
        }
        const Transform placed = simulated.world_transform();
        const std::string name = name_of(row);
        out += "node " + name;
        append_bits(out,
                    {placed.translation.x, placed.translation.y, placed.translation.z,
                     placed.rotation.x, placed.rotation.y, placed.rotation.z, placed.rotation.w});
        out += "\n";
        append_animator(out, host_.game.animation, entity, name);
    }
    for (const Script& script : scripts_) {
        const auto exports = runtime_->exports(script.type.c_str());
        if (!exports) {
            continue;
        }
        for (const CyExportDesc& each : *exports) {
            const auto value = runtime_->get_export(script.slot, each.name);
            out += "export " + script.type + "." + each.name;
            if (value) {
                append_value(out, *value);
            }
            out += "\n";
        }
    }
    append_combat(out, running_->navigation.combat());
    append_fog(out, running_->fog);
    out += "collisions " + std::to_string(collisions_) + "\n";
    return out;
}

}  // namespace cy::game_backend
