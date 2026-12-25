// SPDX-License-Identifier: MIT
// integration.editor_window_play_input — a key pressed in the editor's Game view, from the bytes
// the editor puts on its socket to the behaviour it moves, and what lets go of it.

#include <cy/backends/physics/jolt/server.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/core/reflect/registry.h>
#include <cy/gameplay/play/session.h>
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
#include <fstream>
#include <iterator>
#include <memory>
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
node 0 - "test" "Player"
  component 1
    field 1 0 0 0 1
    field 2 0 0 0
    field 3 1 1 1
  component 2
    field 4 "Mover"
    field 5 3
)";

[[nodiscard]] cy::Allocator& allocator() noexcept {
    return cy::system_allocator(cy::MemoryDomain::World);
}

/// The hosted runtime's half of Play, with an editor at the other end of its socket.
class Hosted {
public:
    Hosted() : world_(allocator()), scripts_(allocator(), "", CY_PLAYERS_MODULE) {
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

    void play() {
        cy::gameplay::PlayConfiguration configuration;
        configuration.physics = solver_;
        configuration.gameplay_tick = [](void* user, cy::gameplay::PlaySession& play,
                                         f32 dt) noexcept {
            return static_cast<ScriptRuntime*>(user)->tick(play, dt);
        };
        configuration.gameplay_user = &scripts_;
        CY_REQUIRE(session_->enter(configuration).has_value());
        CY_REQUIRE(scripts_.start(*session_, world_).has_value());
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
    ScriptRuntime scripts_;
    cy::physics::PhysicsServer* solver_ = nullptr;
    std::unique_ptr<cy::gameplay::PlaySession> session_;
    EditorBridge bridge_;
    int editor_ = -1;
};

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
