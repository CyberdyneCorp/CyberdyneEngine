// SPDX-License-Identifier: MIT
// integration.editor_window_play_input — a key pressed in the editor's Game view, from the bytes
// the editor puts on its socket to the behaviour it moves, and what lets go of it.

#include <cy/backends/physics/jolt/server.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/core/reflect/registry.h>
#include <cy/game_backend/gameplay_input.h>
#include <cy/game_backend/trunk_colliders.h>
#include <cy/gameplay/play/session.h>
#include <cy/import/project_input.h>
#include <cy/runtime/editor_bridge/bridge.h>
#include <cy/scene/serialization/authoring_schema.h>
#include <cy/scene/serialization/worldfile.h>
#include <cy/test/test.h>
#include <cy_reflect_generated_scene.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "script_runtime.h"

namespace {

using cy::f32;
using cy::u32;
using cy::u8;
using cy::runtime::EditorBridge;
using cy::sample::editor_window::ScriptRuntime;
namespace ser = cy::scene::serialization;

constexpr std::string_view kWorld = R"(cyworld 1
type 1 runtime "Transform"
  field 1 quat "rotation" ""
  field 2 vec3 "translation" ""
  field 3 vec3 "scale" ""
type 2 runtime "ScriptBehaviour"
  field 4 text "class" ""
  field 5 float "speed" ""
type 3 runtime "TerrainAuthoring"
  field 6 text "source" ""
node 0 - "test" "Player"
  component 1
    field 1 0 0 0 1
    field 2 0 0 0
    field 3 1 1 1
  component 2
    field 4 "Mover"
    field 5 3
node 1 - "test" "Ground"
  component 1
    field 1 0 0 0 1
    field 2 0 0 0
    field 3 1 1 1
  component 3
    field 6 "ground"
)";

[[nodiscard]] cy::Allocator& allocator() noexcept {
    return cy::system_allocator(cy::MemoryDomain::World);
}

/// The hosted runtime's half of Play, with an editor at the other end of its socket.
class Hosted {
public:
    explicit Hosted(const std::string& project = "")
        : world_(allocator()), scripts_(allocator(), project.c_str(), CY_PLAYERS_MODULE) {
        cy::reflect::TypeRegistry registry;
        CY_REQUIRE(cy::reflect::register_scene_types(registry).has_value());
        ser::AuthoringSchema schema(allocator());
        CY_REQUIRE(ser::build_authoring_schema(registry, schema).has_value());
        CY_REQUIRE(ser::read_world(kWorld, "worlds/one.cyworld", world_).has_value());
        CY_REQUIRE(ser::resolve_against(world_, schema).has_value());
        const auto solver = cy::physics::jolt::create_server(allocator(), nullptr);
        CY_REQUIRE(solver.has_value());
        solver_ = *solver;
        CY_REQUIRE(solver_->initialize().has_value());
        session_ = std::make_unique<cy::gameplay::PlaySession>(allocator(), world_);

        char path[64] = {};
        (void)std::snprintf(path, sizeof(path), "/tmp/cy-play-input-%d.sock",
                            static_cast<int>(::getpid()));
        CY_REQUIRE(bridge_.listen(path).has_value());
        editor_ = ::socket(AF_UNIX, SOCK_STREAM, 0);
        CY_REQUIRE(editor_ >= 0);
        sockaddr_un address{};
        address.sun_family = AF_UNIX;
        std::memcpy(address.sun_path, path, std::strlen(path) + 1);
        CY_REQUIRE(
            ::connect(editor_, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) == 0);
        bridge_.service();
        CY_REQUIRE(bridge_.connected());
    }

    ~Hosted() {
        scripts_.stop();
        session_.reset();
        solver_->shutdown();
        cy::physics::jolt::destroy_server(solver_, allocator());
        (void)::close(editor_);
    }

    Hosted(const Hosted&) = delete;
    Hosted& operator=(const Hosted&) = delete;
    Hosted(Hosted&&) = delete;
    Hosted& operator=(Hosted&&) = delete;

    /// `trunks` are the painted trees Play is started with.
    void play(const cy::game_backend::TrunkStand* trunks = nullptr) {
        CY_REQUIRE(try_play(trunks));
    }

    /// Whether the scripts started; the session is stopped again when they did not.
    [[nodiscard]] bool try_play(const cy::game_backend::TrunkStand* trunks = nullptr) {
        cy::gameplay::PlayConfiguration configuration;
        configuration.physics = solver_;
        configuration.gameplay_tick = [](void* user, cy::gameplay::PlaySession& play,
                                         f32 dt) noexcept {
            return static_cast<ScriptRuntime*>(user)->tick(play, dt);
        };
        configuration.gameplay_user = &scripts_;
        CY_REQUIRE(session_->enter(configuration).has_value());
        const bool started = scripts_.start(*session_, world_, &ground_, trunks).has_value();
        if (!started) {
            CY_REQUIRE(session_->stop().has_value());
        }
        return started;
    }

    void stop() {
        scripts_.stop();
        CY_REQUIRE(session_->stop().has_value());
    }

    /// `w` and the left button go down in the Game view.
    void press() {
        std::ifstream file(CY_GAME_INPUT_WIRE, std::ios::binary);
        const std::vector<u8> batch{std::istreambuf_iterator<char>(file),
                                    std::istreambuf_iterator<char>()};
        CY_REQUIRE_FALSE(batch.empty());
        // `Message::PlayInput`: the tag, the request, the schema, and the batch by its length.
        cy::Array<u8> message;
        const u8 header[] = {21, 7, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0};
        CY_REQUIRE(message.append(cy::Span<const u8>{header, sizeof(header)}).has_value());
        for (u32 lane = 0; lane < 4; ++lane) {
            CY_REQUIRE(message.push_back(static_cast<u8>(batch.size() >> (lane * 8U))).has_value());
        }
        CY_REQUIRE(message.append(cy::Span<const u8>{batch.data(), batch.size()}).has_value());
        cy::Array<u8> framed;
        CY_REQUIRE(EditorBridge::frame_message(message.span(), framed).has_value());
        CY_REQUIRE(::send(editor_, framed.data(), framed.size(), 0) ==
                   static_cast<ssize_t>(framed.size()));

        cy::runtime::EditorRequest request;
        CY_REQUIRE(bridge_.poll(request));
        CY_REQUIRE(request.kind == cy::runtime::EditorMessage::PlayInput);
        CY_REQUIRE(scripts_.receive_input(request.schema_version, request.payload).has_value());
    }

    /// How far forward the player goes in `ticks`.
    [[nodiscard]] f32 advance(u32 ticks) {
        const f32 from = forward();
        for (u32 tick = 0; tick < ticks; ++tick) {
            CY_REQUIRE(session_->tick().has_value());
        }
        return forward() - from;
    }

    [[nodiscard]] cy::gameplay::PlaySession& session() noexcept { return *session_; }
    [[nodiscard]] ScriptRuntime& scripts() noexcept { return scripts_; }

private:
    [[nodiscard]] f32 forward() const {
        return -session_->tree()
                    ->node(session_->entity_for(world_.nodes()[0].identity))
                    .world_transform()
                    .translation.z;
    }

    ser::World world_;
    /// No triangles, so the player falls as they walk.
    cy::terrain::RegionSnapshot ground_{allocator()};
    ScriptRuntime scripts_;
    cy::physics::PhysicsServer* solver_ = nullptr;
    std::unique_ptr<cy::gameplay::PlaySession> session_;
    EditorBridge bridge_;
    int editor_ = -1;
};

[[nodiscard]] std::string slurp(const std::string& path) {
    std::ostringstream text;
    text << std::ifstream(path, std::ios::binary).rdbuf();
    return text.str();
}

/// A project on disk whose input is the one the editor gives a project that asks for its own.
class Project {
public:
    Project()
        : root_("/tmp/cy-play-input-project-" + std::to_string(::getpid())),
          map(slurp(std::string(CY_DEFAULT_INPUT) + ".cyinput")) {
        std::filesystem::remove_all(root_);
        std::filesystem::create_directories(root_ + "/game/input");
        std::filesystem::copy_file(std::string(CY_DEFAULT_INPUT) + ".cyinput-ids",
                                   root_ + "/game/input/actions.cyinput-ids");
        CY_REQUIRE_FALSE(map.empty());
    }
    ~Project() { std::filesystem::remove_all(root_); }
    Project(const Project&) = delete;
    Project& operator=(const Project&) = delete;
    Project(Project&&) = delete;
    Project& operator=(Project&&) = delete;

    void write(std::string_view from, std::string_view to) {
        const std::string::size_type at = map.find(from);
        CY_REQUIRE(at != std::string::npos);
        map.replace(at, from.size(), to);
        write();
    }
    void write() const {
        std::ofstream(root_ + "/game/input/actions.cyinput", std::ios::binary) << map;
    }
    void remove() const { std::filesystem::remove(root_ + "/game/input/actions.cyinput"); }
    [[nodiscard]] const std::string& root() const noexcept { return root_; }

private:
    std::string root_;

public:
    std::string map;
};

/// Whether two bindings are the same one, their actions apart.
[[nodiscard]] bool same_binding(const cy::input::Binding& a, const cy::input::Binding& b) {
    bool same = a.kind == b.kind && a.interpretation == b.interpretation &&
                a.schemes == b.schemes && a.consume == b.consume &&
                a.component_count == b.component_count && a.processor_count == b.processor_count &&
                a.modifier.kind == b.modifier.kind && a.trigger.kind == b.trigger.kind &&
                a.trigger.actuation_threshold == b.trigger.actuation_threshold &&
                a.trigger.duration_seconds == b.trigger.duration_seconds &&
                a.trigger.threshold == b.trigger.threshold;
    for (u32 index = 0; same && index < a.component_count; ++index) {
        same = a.components[index].control == b.components[index].control &&
               a.components[index].weight == b.components[index].weight;
    }
    for (u32 index = 0; same && index < a.processor_count; ++index) {
        same = a.processors[index].kind == b.processors[index].kind &&
               a.processors[index].a == b.processors[index].a &&
               a.processors[index].b == b.processors[index].b;
    }
    return same;
}

}  // namespace

CY_TEST_CASE("a key pressed in the Game view moves the behaviour that reads it") {
    Hosted hosted;
    hosted.play();
    CY_CHECK_NEAR(hosted.advance(30), 0.0F, 0.01F);
    hosted.press();
    CY_CHECK_NEAR(hosted.advance(60), 3.0F, 0.2F);
    hosted.scripts().release_input();
    (void)hosted.advance(5);
    CY_CHECK_NEAR(hosted.advance(30), 0.0F, 0.01F);
}

CY_TEST_CASE("a key let go while paused is up on the first tick after") {
    Hosted hosted;
    hosted.play();
    hosted.press();
    CY_CHECK(hosted.advance(30) > 1.0F);
    CY_REQUIRE(hosted.session().pause().has_value());
    hosted.scripts().release_input();
    CY_REQUIRE(hosted.session().resume().has_value());
    (void)hosted.advance(2);
    CY_CHECK_NEAR(hosted.advance(30), 0.0F, 0.01F);
}

CY_TEST_CASE("a key held as Play stops is not held in the next session") {
    Hosted hosted;
    hosted.play();
    hosted.press();
    CY_CHECK(hosted.advance(30) > 1.0F);
    hosted.stop();
    hosted.play();
    CY_CHECK_NEAR(hosted.advance(30), 0.0F, 0.01F);
}

CY_TEST_CASE("the actions a project starts its own from are the ones it had without") {
    const Project project;
    project.write();
    cy::Array<u8> cooked(allocator());
    std::string detail;
    CY_REQUIRE(cy::import::cook_project_input(project.root(), cooked, detail).has_value());
    cy::input::InputServer without(allocator());
    cy::input::InputServer with(allocator());
    CY_REQUIRE(cy::game_backend::start_gameplay_input(without, allocator()).has_value());
    CY_REQUIRE(
        cy::game_backend::start_gameplay_input(with, allocator(), cooked.span()).has_value());

    CY_REQUIRE_EQ(with.actions().count(), without.actions().count());
    for (u32 action = 0; action < with.actions().count(); ++action) {
        const cy::input::ActionDeclaration& own = with.actions().at(action);
        const cy::input::ActionDeclaration& given = without.actions().at(action);
        CY_CHECK(own.name == given.name);
        // A player's saved rebinding goes on naming the same action.
        CY_CHECK(own.stable_id == given.stable_id);
        CY_CHECK(own.type == given.type);
    }
    const auto first = cy::input::ContextHandle::from_slot(0, 1);
    const cy::input::MappingContext& own = *with.context(first);
    const cy::input::MappingContext& given = *without.context(first);
    CY_REQUIRE_EQ(own.binding_count(), given.binding_count());
    for (u32 index = 0; index < own.binding_count(); ++index) {
        CY_TEST_INFO(index);
        CY_CHECK_EQ(own.binding(index).action, given.binding(index).action);
        CY_CHECK(same_binding(own.binding(index), given.binding(index)));
    }
}

CY_TEST_CASE("an edit to the project's input counts from the next Play, and not before") {
    Project project;
    Hosted hosted(project.root());
    hosted.play();
    hosted.press();
    CY_CHECK_NEAR(hosted.advance(60), 3.0F, 0.2F);

    // The key that is pressed is `w`, which now walks the other way.
    project.write("keyboard/w 0 1", "keyboard/w 0 -1");
    CY_CHECK_NEAR(hosted.advance(60), 3.0F, 0.2F);
    hosted.stop();
    hosted.play();
    hosted.press();
    CY_CHECK_NEAR(hosted.advance(60), -3.0F, 0.2F);
    hosted.stop();

    // And back to the engine's own once the project declares none.
    project.remove();
    hosted.play();
    hosted.press();
    CY_CHECK_NEAR(hosted.advance(60), 3.0F, 0.2F);
}

CY_TEST_CASE("an input file that cannot be read refuses Play by its name and line") {
    Project project;
    project.write("keyboard/w 0 1", "keyboard/hyper 0 1");
    Hosted hosted(project.root());
    CY_REQUIRE_FALSE(hosted.try_play());
    CY_CHECK(hosted.scripts().problem().starts_with("game/input/actions.cyinput:18: "));
    CY_CHECK_FALSE(hosted.scripts().active());

    project.write("keyboard/hyper", "keyboard/w");
    hosted.play();
    CY_CHECK(hosted.scripts().problem().empty());
    hosted.press();
    CY_CHECK_NEAR(hosted.advance(60), 3.0F, 0.2F);
}

CY_TEST_CASE("the trees Play is started with stop the player, and are gone from the next session") {
    cy::game_backend::TrunkStand tree;
    tree.species.emplace_back("fir");
    tree.segments.push_back({{0.0F, -50.0F, -1.5F}, {0.0F, 50.0F, -1.5F}, 0.05F});
    tree.cells.push_back({0, 0, 1});
    tree.trees = 1;
    Hosted hosted;
    hosted.play(&tree);
    CY_CHECK_EQ(hosted.scripts().game().trunk_bodies(), 1U);
    hosted.press();
    CY_CHECK_NEAR(hosted.advance(60), 1.15F, 0.1F);
    hosted.stop();
    CY_CHECK_EQ(hosted.scripts().game().trunk_bodies(), 0U);
    hosted.play();
    hosted.press();
    CY_CHECK_NEAR(hosted.advance(60), 3.0F, 0.2F);
}
