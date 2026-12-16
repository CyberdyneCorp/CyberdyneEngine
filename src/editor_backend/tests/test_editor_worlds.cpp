// SPDX-License-Identifier: MIT
// Authoring, preview and runtime worlds, alive at once and kept apart. `editor-documents-and-
// transactions`, "Authoring, preview, and runtime worlds are distinct".
//
// ================================================================================================
// WHAT THE REQUIREMENT ASKS, AND WHERE EACH WORLD LIVES
// ================================================================================================
//
//   Authoring  the engine's copy of the edited world: `cy::scene::serialization::World`, edited
//              by the editor's own transactions through `apply_transaction` — the bytes
//              `Message::Apply` carries over the live bridge.
//   Preview    an asset editor's isolated world: the VFX preview a C ABI service session owns,
//              opened, stepped and closed through `service_submit` exactly as the editor's
//              `vfx.preview.*` requests are.
//   Runtime    the world play mode instantiates FROM the authoring data: `PlaySession::enter`,
//              which is what the hosted runtime runs when the editor sends `play.enter`.
//
// The requirement's scenarios are "Editor data cannot leak" and "Previews are isolated". This suite
// holds all three worlds alive in one process at once — the hosted runtime's situation — and
// requires, in order:
//
//   * distinct identities: three objects, and the runtime one carries no authoring-only type;
//   * distinct schedules: stepping the preview advances neither the runtime's clock nor its bodies,
//     and ticking the runtime advances neither the preview's clock nor its particles;
//   * independent mutation: an authoring edit reaches neither of the others, a preview parameter
//     reaches neither of the others, and the simulation never reaches the preview;
//   * distinct persistence: closing the preview and leaving play leave the authored world holding
//     exactly the authoring edit — no particle, no simulated placement.

#include <cy/abi/cy_abi.h>
#include <cy/abi/host.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/editor/material_service.h>
#include <cy/gameplay/play/session.h>
#include <cy/scene/serialization/world_transaction.h>
#include <cy/scene/serialization/worldfile.h>
#include <cy/servers/physics/reference/server.h>
#include <cy/test/test.h>
#include <cy_reflect_generated_scene.h>

#include <cstring>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

using cy::f32;
using cy::u32;
using cy::u64;
using cy::u8;

namespace ser = cy::scene::serialization;

namespace {

cy::Allocator& allocator() noexcept {
    return cy::system_allocator(cy::MemoryDomain::World);
}

constexpr std::string_view kAssetPath = "worlds/arena.cyworld";

// A floor and a ball, and an authoring-only note on the ball. `authoring` is the file's word for a
// type the editor keeps and a runtime never sees.
[[nodiscard]] std::string authored_world() {
    return "cyworld 1\n"
           "type 1 runtime \"Transform\"\n"
           "  field 1 vec3 \"translation\" \"\"\n"
           "  field 2 quat \"rotation\" \"\"\n"
           "  field 3 vec3 \"scale\" \"\"\n"
           "type 2 runtime \"StaticBody\"\n"
           "type 3 runtime \"RigidBody\"\n"
           "  field 4 float \"mass\" \"\"\n"
           "  field 5 float \"gravity_scale\" \"\"\n"
           "type 4 runtime \"Collider\"\n"
           "  field 6 text \"shape\" \"\"\n"
           "  field 7 vec3 \"extent\" \"\"\n"
           "  field 8 float \"radius\" \"\"\n"
           "  field 9 float \"height\" \"\"\n"
           "type 5 authoring \"EditorNote\"\n"
           "  field 10 text \"text\" \"\"\n"
           "node 0 - \"default\"\n"
           "  component 1\n"
           "    field 1 0 0 0\n"
           "    field 2 0 0 0 1\n"
           "    field 3 1 1 1\n"
           "  component 4\n"
           "    field 6 \"box\"\n"
           "    field 7 5 0.5 5\n"
           "    field 8 0.5\n"
           "    field 9 1\n"
           "  component 2\n"
           "node 1 - \"default\"\n"
           "  component 1\n"
           "    field 1 0 4 0\n"
           "    field 2 0 0 0 1\n"
           "    field 3 1 1 1\n"
           "  component 4\n"
           "    field 6 \"sphere\"\n"
           "    field 7 0.5 0.5 0.5\n"
           "    field 8 0.5\n"
           "    field 9 1\n"
           "  component 3\n"
           "    field 4 0\n"
           "    field 5 1\n"
           "  component 5\n"
           "    field 10 \"first draft\"\n";
}

class ReferencePhysics {
public:
    ReferencePhysics() noexcept {
        const cy::Expected<cy::physics::PhysicsServer*, cy::Error> made =
            cy::physics::reference::create_server(allocator());
        if (made) {
            server_ = *made;
            ready_ = server_->initialize().has_value();
        }
    }
    ~ReferencePhysics() {
        if (server_ != nullptr) {
            server_->shutdown();
            cy::physics::reference::destroy_server(server_, allocator());
        }
    }
    ReferencePhysics(const ReferencePhysics&) = delete;
    ReferencePhysics& operator=(const ReferencePhysics&) = delete;

    [[nodiscard]] bool ready() const noexcept { return ready_; }
    [[nodiscard]] cy::physics::PhysicsServer* server() const noexcept { return server_; }

private:
    cy::physics::PhysicsServer* server_ = nullptr;
    bool ready_ = false;
};

[[nodiscard]] std::string bytes_of(const ser::World& world) {
    cy::Array<char> out(allocator());
    CY_REQUIRE(ser::write_world(world, out));
    return {out.data(), out.size()};
}

// --- The editor's transaction bytes, as `cy_editor_documents::Transaction::encode` writes them ---

void put_u8(std::vector<u8>& out, u8 value) {
    out.push_back(value);
}

void put_u32(std::vector<u8>& out, u32 value) {
    for (u32 index = 0; index < 4; ++index) {
        out.push_back(static_cast<u8>(value >> (index * 8U)));
    }
}

void put_u64(std::vector<u8>& out, u64 value) {
    for (u32 index = 0; index < 8; ++index) {
        out.push_back(static_cast<u8>(value >> (index * 8U)));
    }
}

void put_f32(std::vector<u8>& out, f32 value) {
    u32 bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    put_u32(out, bits);
}

void put_text(std::vector<u8>& out, std::string_view value) {
    put_u32(out, static_cast<u32>(value.size()));
    out.insert(out.end(), value.begin(), value.end());
}

void put_identity(std::vector<u8>& out, const ser::EditorId& identity) {
    put_u64(out, identity.low);
    put_u64(out, identity.high);
}

/// One transaction: `SetField` of the note's text, from `before` to `after`.
[[nodiscard]] std::vector<u8> retitle_note(const ser::World& world, std::string_view before,
                                           std::string_view after) {
    std::vector<u8> out;
    put_u64(out, 1);  // transaction identity
    put_identity(out, world.document());
    put_text(out, "Edit note");
    put_u8(out, 0);  // a human actor
    put_text(out, "designer");
    put_u8(out, 0);  // no coalesce key
    put_u32(out, 1);
    put_u8(out, 6);  // SetField
    put_identity(out, world.nodes()[1].full_identity);
    put_u64(out, 5);   // EditorNote
    put_u64(out, 10);  // text
    put_u8(out, 9);    // the Text tag
    put_text(out, before);
    put_u8(out, 9);
    put_text(out, after);
    return out;
}

// --- The preview, over the C ABI service session ------------------------------------------------

[[nodiscard]] u32 read_u32(const u8* bytes) noexcept {
    return static_cast<u32>(bytes[0]) | (static_cast<u32>(bytes[1]) << 8U) |
           (static_cast<u32>(bytes[2]) << 16U) | (static_cast<u32>(bytes[3]) << 24U);
}

struct PreviewState {
    u64 cook_key = 0;
    f32 time = 0.0F;
    u32 live = 0;
};

class Preview {
public:
    Preview(cy::abi::Host& host, const CyInterface& api) noexcept : host_(&host), api_(&api) {
        opened_ = api.service_open(&host, &session_) == CY_RESULT_OK;
    }
    ~Preview() { close(); }
    Preview(const Preview&) = delete;
    Preview& operator=(const Preview&) = delete;

    [[nodiscard]] bool opened() const noexcept { return opened_; }
    [[nodiscard]] CyServiceSession session() const noexcept { return session_; }

    [[nodiscard]] PreviewState call(const char* operation, const std::vector<u8>& payload) {
        const CyServiceRequest request{
            sizeof(CyServiceRequest), 1, next_++, operation, payload.data(), payload.size()};
        CY_REQUIRE_EQ(api_->service_submit(host_, session_, &request), CY_RESULT_OK);
        CyServiceEvent event{};
        bool present = false;
        CY_REQUIRE_EQ(api_->service_poll(host_, session_, &event, &present), CY_RESULT_OK);
        CY_REQUIRE(present);
        CY_REQUIRE_EQ(event.kind, static_cast<u32>(CY_SERVICE_EVENT_COMPLETED));
        CY_REQUIRE(event.payload_size >= 25U);
        PreviewState state;
        std::memcpy(&state.cook_key, event.payload + 4, sizeof(state.cook_key));
        std::memcpy(&state.time, event.payload + 13, sizeof(state.time));
        state.live = read_u32(event.payload + 21);
        return state;
    }

    [[nodiscard]] PreviewState step(f32 seconds) {
        std::vector<u8> frame;
        put_f32(frame, seconds);
        return call("vfx.preview.step", frame);
    }

    void close() noexcept {
        if (opened_) {
            api_->service_close(host_, session_);
            opened_ = false;
        }
    }

private:
    cy::abi::Host* host_;
    const CyInterface* api_;
    CyServiceSession session_ = nullptr;
    u64 next_ = 1;
    bool opened_ = false;
};

[[nodiscard]] std::vector<u8> preview_effect() {
    const std::string path =
        std::string(CY_SOURCE_DIR) +
        "/samples/05b-editor-window/project/effects/issue15_two_emitters.cyvfxdoc";
    std::ifstream input(path, std::ios::binary);
    CY_REQUIRE(input.good());
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

/// Where the runtime world itself has the ball: its own `WorldTransform` component, which is what
/// its renderer and its physics read. Not the authored world, which play also writes for display.
[[nodiscard]] f32 runtime_height(cy::gameplay::PlaySession& play, u64 identity) {
    const cy::ecs::Entity entity = play.entity_for(identity);
    CY_REQUIRE(play.world()->is_alive(entity));
    CY_REQUIRE(play.tree() != nullptr);
    const auto* placed = play.world()->get<cy::scene::WorldTransform>(
        entity, play.tree()->components().world_transform);
    CY_REQUIRE(placed != nullptr);
    return placed->value.translation.y;
}

}  // namespace

CY_TEST_CASE("authoring, preview and runtime worlds live together and stay distinct") {
    // --- The authoring world -----------------------------------------------------------------
    cy::reflect::TypeRegistry registry;
    ser::AuthoringSchema schema(allocator());
    CY_REQUIRE(cy::reflect::register_scene_types(registry));
    CY_REQUIRE(ser::build_authoring_schema(registry, schema));
    const std::string text = authored_world();
    ser::World authored(allocator());
    CY_REQUIRE(ser::read_world(text, kAssetPath, authored));
    CY_REQUIRE(ser::resolve_against(authored, schema));
    const std::string first_draft = bytes_of(authored);
    const u64 ball = authored.nodes()[1].identity;

    // --- The preview world, through the C ABI ------------------------------------------------
    cy::abi::Host host(allocator());
    cy::editor::MaterialService service(allocator());
    host.bind_editor_service(&service);
    const CyInterface* api = cy_get_interface(CY_ABI_MAJOR, CY_ABI_MINOR);
    CY_REQUIRE(api != nullptr);
    Preview preview(host, *api);
    CY_REQUIRE(preview.opened());
    const PreviewState loaded = preview.call("vfx.preview.load", preview_effect());
    const cy::vfx::SimulationWorld* preview_world =
        cy::editor::MaterialService::vfx_preview_world(preview.session());
    CY_REQUIRE(preview_world != nullptr);
    (void)preview.call("vfx.preview.control", {0});  // play
    const PreviewState warmed = preview.step(1.0F / 30.0F);
    CY_REQUIRE(warmed.live > 0U);

    // An authoring edit, as the editor sends it, reaches the authoring world and not the preview.
    ser::TransactionReport edited;
    const std::vector<u8> edit = retitle_note(authored, "first draft", "check the bounce");
    CY_REQUIRE(ser::apply_transaction(authored, {edit.data(), edit.size()}, edited));
    CY_CHECK_EQ(edited.applied, 1U);
    const std::string reviewed = bytes_of(authored);
    CY_CHECK_NE(reviewed, first_draft);
    CY_CHECK_NE(reviewed.find("check the bounce"), std::string::npos);
    const PreviewState after_edit = preview.call("vfx.preview.state", {});
    CY_CHECK_EQ(after_edit.cook_key, loaded.cook_key);
    CY_CHECK_EQ(after_edit.time, warmed.time);
    CY_CHECK_EQ(after_edit.live, warmed.live);

    // Stepping the preview leaves the authoring world as it was.
    const PreviewState stepped = preview.step(1.0F / 30.0F);
    CY_CHECK_GT(stepped.time, warmed.time);
    CY_CHECK_EQ(bytes_of(authored), reviewed);

    // --- The runtime world, compiled from the authoring world --------------------------------
    ReferencePhysics physics;
    CY_REQUIRE(physics.ready());
    cy::gameplay::PlayConfiguration configuration;
    configuration.physics = physics.server();
    configuration.schema = &schema;
    configuration.body_capacity = 16;
    cy::gameplay::PlaySession play(allocator(), authored);
    CY_REQUIRE(play.enter(configuration));
    cy::ecs::World* runtime = play.world();
    CY_REQUIRE(runtime != nullptr);

    // Three identities. The runtime world holds the two authored nodes as entities of its own, and
    // the authoring-only type never became a component of it: "Editor data cannot leak".
    CY_CHECK_NE(static_cast<const void*>(runtime), static_cast<const void*>(preview_world));
    CY_CHECK_NE(static_cast<const void*>(runtime), static_cast<const void*>(&authored));
    CY_CHECK_EQ(play.report().entities, 2U);
    CY_CHECK(runtime->is_alive(play.entity_for(ball)));
    CY_CHECK(runtime->components().find("EditorNote") == nullptr);

    // Two schedules. The runtime ticks on its own clock; the preview's clock and particles hold.
    const f32 dropped_from = runtime_height(play, ball);
    for (int tick = 0; tick < 30; ++tick) {
        CY_REQUIRE(play.tick());
    }
    const u64 runtime_ticks = play.clock().tick();
    CY_CHECK_EQ(runtime_ticks, 30U);
    const f32 fallen_to = runtime_height(play, ball);
    CY_CHECK_LT(fallen_to, dropped_from);
    const PreviewState while_playing = preview.call("vfx.preview.state", {});
    CY_CHECK_EQ(while_playing.time, stepped.time);
    CY_CHECK_EQ(while_playing.live, stepped.live);

    // And the preview steps on its own clock; the runtime's clock and bodies hold.
    std::vector<u8> faster;
    put_text(faster, "speed");
    put_u8(faster, 1);
    put_f32(faster, 4.0F);
    (void)preview.call("vfx.preview.parameter.update", faster);
    const PreviewState hurried = preview.step(1.0F / 30.0F);
    CY_CHECK_GT(hurried.time, stepped.time);
    CY_CHECK_EQ(play.clock().tick(), runtime_ticks);
    CY_CHECK_EQ(runtime_height(play, ball), fallen_to);

    // --- Persistence: close the preview, then leave play -------------------------------------
    preview.close();
    CY_REQUIRE(play.tick());
    CY_CHECK_EQ(play.clock().tick(), runtime_ticks + 1);
    CY_REQUIRE(play.stop());
    CY_CHECK(play.report().restored_exactly);
    // The authored world keeps the authoring edit, and nothing the preview or the simulation did.
    CY_CHECK_EQ(bytes_of(authored), reviewed);
}
