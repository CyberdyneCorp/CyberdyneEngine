// SPDX-License-Identifier: MIT
// `integration.import_input` — input maps authored as assets and cooked. `input-and-actions`'
// "Input assets and cooking": names resolved to stable identifiers from the asset's identity
// manifest, control paths resolved, chains flattened, nothing parsed at runtime, and the asset in
// the one derived data cache like every other source.

#include <cy/core/assets/derived_cache.h>
#include <cy/core/assets/file.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/import/input_map.h>
#include <cy/import/pipeline.h>
#include <cy/import/project_input.h>
#include <cy/servers/input/server.h>
#include <cy/test/test.h>

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>

using namespace cy::import;
using cy::u32;
using cy::u8;
using cy::usize;

namespace {

cy::Allocator& allocator() noexcept {
    return cy::system_allocator(cy::MemoryDomain::World);
}

/// A first-person game's map: WASD and a stick on one movement action, a held sprint, a mouse look
/// through the player's sensitivity setting, and a menu context over it.
constexpr std::string_view kSource = R"(cyinput 1
identity game.cyinput-ids

action player.move Axis2 frame
action player.jump Digital buffer 0.15 frame
action player.sprint Digital
action camera.look Axis2
action menu.confirm Digital

context gameplay priority 0
binding player.move Axis2D schemes KeyboardMouse
  control keyboard/a -1 0
  control keyboard/d 1 0
  control keyboard/s 0 -1
  control keyboard/w 0 1
binding player.move Radial schemes Gamepad
  control gamepad/leftStickX 1 0
  control gamepad/leftStickY 0 1
  processor RadialDeadZone 0.15
  processor ResponseCurve 2
  trigger Down actuation 0.001
binding player.jump Simple
  control keyboard/space
binding player.sprint Simple
  control keyboard/leftShift
  trigger Hold duration 0.2
binding camera.look Axis2D interpretation Delta passthrough
  control mouse/moveX 1 0
  control mouse/moveY 0 1
  modifier SettingScale look.sensitivity 1

context menu priority 10
binding menu.confirm Simple
  control keyboard/enter
)";

constexpr std::string_view kManifest = R"(cyinput-identity 1
next 12
removed 3 player.dash
action 4 player.move
action 7 player.jump
action 9 player.sprint
action 10 camera.look
action 11 menu.confirm
)";

InputIdentityManifest manifest_of(std::string_view text) {
    auto parsed = parse_input_identity(text);
    CY_REQUIRE(parsed.has_value());
    return parsed.value();
}

cy::input::InputTables cook(std::string_view source, std::string_view manifest) {
    cy::input::InputTables tables(allocator());
    const cy::Status cooked = cook_input_source(source, manifest_of(manifest), tables);
    CY_REQUIRE_MESSAGE(cooked.has_value(), (cooked ? "" : cooked.error().message));
    return tables;
}

cy::Array<u8> encode(const cy::input::InputTables& tables) {
    cy::Array<u8> bytes(allocator());
    CY_REQUIRE(cy::input::encode_input_tables(tables, bytes).has_value());
    return bytes;
}

/// An input server with the cooked tables installed and the gameplay context pushed.
struct Game {
    Game() noexcept : server(allocator()), tables(allocator()), installed(allocator()) {}

    void start(const cy::Array<u8>& cooked) {
        CY_REQUIRE(server.configure(cy::input::InputServerConfig{}).has_value());
        CY_REQUIRE(server.initialize().has_value());
        CY_REQUIRE(
            cy::input::decode_input_tables(cy::Span<const u8>(cooked.data(), cooked.size()), tables)
                .has_value());
        CY_REQUIRE(
            cy::input::install_input_tables(server, tables, allocator(), installed).has_value());
        CY_REQUIRE(server.finalize_declarations().has_value());
        const cy::input::ContextHandle gameplay =
            installed.context(tables, cy::Name::intern("gameplay"));
        CY_REQUIRE_FALSE(gameplay.is_null());
        CY_REQUIRE(
            server.user(0).push_context(gameplay, 0, cy::input::FocusLayer::Gameplay).has_value());
        cy::input::DeviceDescription keyboard;
        keyboard.kind = cy::input::DeviceKind::Keyboard;
        keyboard.hardware_id = cy::Name::intern("test-keyboard");
        auto connected = server.devices().connect(keyboard, 0);
        CY_REQUIRE(connected.has_value());
        device = connected.value();
        CY_REQUIRE(server.assign(device, 0, 0).has_value());
    }

    void key(cy::input::Key key, bool down, cy::Nanoseconds at) {
        cy::input::DeviceEvent event;
        event.timestamp = at;
        event.device = device;
        event.control = cy::input::key_control(key);
        event.value = down ? 1.0F : 0.0F;
        server.submit(event);
    }

    [[nodiscard]] const cy::input::ActionState& state(const char* name) const {
        const cy::input::ActionId id = server.actions().find(cy::Name::intern(name));
        CY_REQUIRE(id != cy::input::kInvalidAction);
        return server.user(0).action_state(id);
    }

    cy::input::InputServer server;
    cy::input::InputTables tables;
    cy::input::InstalledInput installed;
    cy::input::DeviceId device;
};

class MapResolver final : public ImportResolver {
public:
    explicit MapResolver(std::string_view manifest) : manifest_(manifest) {}

    cy::Expected<cy::Span<const u8>, cy::Error> read(std::string_view path) noexcept override {
        if (path != "game.cyinput-ids") {
            return cy::fail(cy::ErrorCode::NotFound, "no such file");
        }
        return cy::Span<const u8>(reinterpret_cast<const u8*>(manifest_.data()), manifest_.size());
    }
    cy::Status observe(std::string_view /*name*/,
                       const cy::assets::ContentHash& /*digest*/) noexcept override {
        return cy::ok();
    }

private:
    std::string_view manifest_;
};

class TempDir {
public:
    explicit TempDir(const char* label) {
        static std::atomic<unsigned> serial{0};
        char buffer[256] = {};
        (void)std::snprintf(buffer, sizeof(buffer), "cy_input_map_test_%s_%u", label,
                            serial.fetch_add(1));
        path_ = buffer;
        (void)cy::assets::fs::remove_directory_recursive(path_.c_str());
        CY_REQUIRE(cy::assets::fs::create_directories(path_.c_str()).has_value());
    }
    ~TempDir() { (void)cy::assets::fs::remove_directory_recursive(path_.c_str()); }
    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;

    [[nodiscard]] std::string file(const char* name) const { return path_ + "/" + name; }

private:
    std::string path_;
};

void write_text(const std::string& path, std::string_view text) {
    const std::string::size_type slash = path.rfind('/');
    if (slash != std::string::npos) {
        CY_REQUIRE(cy::assets::fs::create_directories(path.substr(0, slash).c_str()).has_value());
    }
    CY_REQUIRE(cy::assets::fs::write_atomic(path.c_str(), text.data(), text.size()).has_value());
}

}  // namespace

CY_TEST_CASE("input map: an authored asset cooks into the tables a game plays from") {
    const cy::input::InputTables tables = cook(kSource, kManifest);
    CY_REQUIRE_EQ(tables.actions.size(), 5);
    CY_REQUIRE_EQ(tables.contexts.size(), 2);
    CY_REQUIRE_EQ(tables.bindings.size(), 6);

    // NAMES RESOLVED TO STABLE IDENTIFIERS — the manifest's numbers, not an order or a hash.
    CY_CHECK_EQ(tables.actions[0].stable_id.value, 4U);
    CY_CHECK_EQ(tables.actions[1].stable_id.value, 7U);
    CY_CHECK_EQ(tables.actions[4].stable_id.value, 11U);
    CY_CHECK(tables.actions[1].in_command_frame);
    CY_CHECK_EQ(tables.actions[1].buffer_window_seconds, 0.15F);
    CY_CHECK(tables.actions[0].type == cy::input::ActionValueType::Axis2);

    // CONTROL PATHS RESOLVED, CHAINS FLATTENED. The pad binding is two resolved controls and two
    // processors in a fixed array; the mouse look keeps its interpretation and its setting.
    const cy::input::Binding& stick = tables.bindings[1];
    CY_CHECK(stick.kind == cy::input::BindingKind::Radial);
    CY_CHECK(stick.components[0].control ==
             cy::input::gamepad_control(cy::input::GamepadControl::LeftStickX));
    CY_CHECK_EQ(stick.processor_count, 2U);
    CY_CHECK(stick.processors[0].kind == cy::input::ProcessorKind::RadialDeadZone);
    CY_CHECK_EQ(stick.processors[0].a, 0.15F);
    CY_CHECK(stick.processors[1].kind == cy::input::ProcessorKind::ResponseCurve);
    CY_CHECK_EQ(stick.schemes, cy::input::scheme_mask(cy::input::SchemeKind::Gamepad));
    CY_CHECK_EQ(stick.trigger.actuation_threshold, 0.001F);
    CY_CHECK(tables.bindings[3].trigger.kind == cy::input::TriggerKind::Hold);
    CY_CHECK_EQ(tables.bindings[3].trigger.duration_seconds, 0.2F);
    const cy::input::Binding& look = tables.bindings[4];
    CY_CHECK(look.interpretation == cy::input::Interpretation::Delta);
    CY_CHECK_FALSE(look.consume);
    CY_CHECK(look.modifier.kind == cy::input::ModifierKind::SettingScale);
    CY_CHECK(look.modifier.key == cy::Name::intern("look.sensitivity"));
    CY_CHECK_EQ(tables.contexts[1].priority, 10);
    CY_CHECK_EQ(tables.contexts[1].first_binding, 5U);

    // And the cooked bytes are a game's input: W and D held give one diagonal move.
    Game game;
    game.start(encode(tables));
    game.key(cy::input::Key::W, true, 1'000'000);
    game.key(cy::input::Key::D, true, 2'000'000);
    game.server.resolve_tick(1, 16'000'000, 1.0F / 60.0F);
    const cy::input::ActionState& move = game.state("player.move");
    CY_CHECK_EQ(move.value.axis2().x, 1.0F);
    CY_CHECK_EQ(move.value.axis2().y, 1.0F);
    game.key(cy::input::Key::Space, true, 17'000'000);
    game.server.resolve_tick(2, 32'000'000, 1.0F / 60.0F);
    CY_CHECK(game.state("player.jump").just_pressed());
}

CY_TEST_CASE(
    "input map: a context that frees the cursor frees it in the game, wherever it stands") {
    const auto mode_of = [](std::string_view gameplay, std::string_view menu) {
        std::string source(kSource);
        source.replace(source.find("context gameplay priority 0"),
                       std::string_view("context gameplay priority 0").size(), gameplay);
        source.replace(source.find("context menu priority 10"),
                       std::string_view("context menu priority 10").size(), menu);
        Game game;
        game.start(encode(cook(source, kManifest)));
        return game.server.cursor_mode(0);
    };
    using cy::input::CursorMode;
    constexpr std::string_view kGameplay = "context gameplay priority 0";
    constexpr std::string_view kMenu = "context menu priority 10";
    CY_CHECK(mode_of(kGameplay, kMenu) == CursorMode::Held);
    CY_CHECK(mode_of("context gameplay priority 0 cursor held", kMenu) == CursorMode::Held);
    CY_CHECK(mode_of("context gameplay cursor free", kMenu) == CursorMode::Free);
}

CY_TEST_CASE("input map: no path is parsed at runtime, because the payload holds none") {
    const cy::Array<u8> bytes = encode(cook(kSource, kManifest));
    const std::string_view payload(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    // Scenario "No parsing at runtime": every control is a device kind and a code. The only text in
    // the payload is the names a diagnostic and a rebinding menu show, and a modifier's setting.
    CY_CHECK(payload.find("keyboard/") == std::string_view::npos);
    CY_CHECK(payload.find("gamepad/") == std::string_view::npos);
    CY_CHECK(payload.find("mouse/") == std::string_view::npos);
    CY_CHECK(payload.find("RadialDeadZone") == std::string_view::npos);
    CY_CHECK(payload.find("player.move") != std::string_view::npos);

    // The same asset cooks to the same bytes: the payload is a function of the source.
    const cy::Array<u8> again = encode(cook(kSource, kManifest));
    CY_REQUIRE_EQ(again.size(), bytes.size());
    CY_CHECK(std::string_view(reinterpret_cast<const char*>(again.data()), again.size()) ==
             payload);

    // A payload of another version, or truncated, is refused rather than misread.
    cy::input::InputTables refused(allocator());
    CY_CHECK_FALSE(
        cy::input::decode_input_tables(cy::Span<const u8>(bytes.data(), bytes.size() - 3), refused)
            .has_value());
    // The same bytes with the version field (byte 4, after the magic) changed.
    cy::Array<u8> other(allocator());
    usize index = 0;
    for (const u8 byte : bytes) {
        CY_REQUIRE(other.push_back(index == 4U ? u8{99} : byte).has_value());
        ++index;
    }
    cy::input::InputTables misread(allocator());
    CY_CHECK_FALSE(
        cy::input::decode_input_tables(cy::Span<const u8>(other.data(), other.size()), misread)
            .has_value());
}

CY_TEST_CASE("input map: an unassigned action is refused, and assigning one never recycles") {
    const std::string source = std::string(kSource).replace(
        std::string(kSource).find("action menu.confirm"), 0, "action player.dash Digital\n");
    cy::input::InputTables tables(allocator());
    u32 line = 0;
    const cy::Status refused = cook_input_source(source, manifest_of(kManifest), tables, &line);
    CY_REQUIRE_FALSE(refused.has_value());
    CY_CHECK(refused.error().code == cy::ErrorCode::NotFound);
    CY_CHECK_EQ(line, 8U);

    // Assignment is the one step that issues a number, and it is the next one: the tombstoned 3
    // that once named `player.dash` is never handed out again, even to the same name.
    InputIdentityManifest manifest = manifest_of(kManifest);
    const auto assigned = assign_input_identities(source, manifest);
    CY_REQUIRE(assigned.has_value());
    CY_CHECK_EQ(assigned.value(), 1U);
    CY_CHECK_EQ(manifest.find("player.dash"), 12U);
    CY_CHECK_EQ(manifest.next, 13U);
    // The new manifest round-trips, and with it the asset cooks.
    const std::string written = format_input_identity(manifest);
    cy::input::InputTables cooked(allocator());
    CY_CHECK(cook_input_source(source, manifest_of(written), cooked).has_value());

    // A manifest that would recycle a number is refused as it is read.
    CY_CHECK_FALSE(parse_input_identity("cyinput-identity 1\nnext 4\naction 4 a\n").has_value());
    CY_CHECK_FALSE(
        parse_input_identity("cyinput-identity 1\nnext 9\naction 2 a\nremoved 2 b\n").has_value());
}

CY_TEST_CASE(
    "input map: a renamed action keeps its identity, and a saved rebinding still applies") {
    // The manifest's name and the asset's are edited together — a reviewed rename — and the stable
    // id does not move, so a player's override keyed by it still lands.
    std::string renamed_source(kSource);
    for (std::string::size_type at = renamed_source.find("player.jump"); at != std::string::npos;
         at = renamed_source.find("player.jump")) {
        renamed_source.replace(at, 11, "player.leap");
    }
    std::string renamed_manifest(kManifest);
    renamed_manifest.replace(renamed_manifest.find("player.jump"), 11, "player.leap");
    const cy::input::InputTables tables = cook(renamed_source, renamed_manifest);
    CY_CHECK_EQ(tables.actions[1].stable_id.value, 7U);

    Game game;
    game.start(encode(tables));
    cy::input::BindingOverride saved;
    saved.action = cy::input::ActionStableId{7};
    saved.scheme = cy::input::SchemeKind::KeyboardMouse;
    saved.slot = 0;
    saved.control = cy::input::key_control(cy::input::Key::F);
    CY_REQUIRE(game.server.user(0).profile().set(saved).has_value());
    CY_REQUIRE(game.server.refresh_user(0).has_value());
    game.key(cy::input::Key::F, true, 1'000'000);
    game.server.resolve_tick(1, 16'000'000, 1.0F / 60.0F);
    CY_CHECK(game.state("player.leap").just_pressed());
}

CY_TEST_CASE("input map: a line the format does not know is refused, naming it") {
    const auto refuse = [](std::string_view source) {
        cy::input::InputTables tables(allocator());
        u32 line = 0;
        const cy::Status cooked = cook_input_source(source, manifest_of(kManifest), tables, &line);
        CY_CHECK_FALSE(cooked.has_value());
        return line;
    };
    CY_CHECK_EQ(refuse("cyinput 1\naction player.move Axis2\ncontext c\nbinding player.move "
                       "Simple\n  control keyboard/nosuchkey\n"),
                5U);
    CY_CHECK_EQ(refuse("cyinput 1\naction player.move Axis2\ncontext c\nbinding player.move "
                       "Simple\n  control keyboard/a\n  processor Bogus 1\n"),
                6U);
    CY_CHECK_EQ(refuse("cyinput 1\nactoin player.move Axis2\n"), 2U);
    CY_CHECK_EQ(refuse("cyinput 2\n"), 1U);
    // A binding nothing feeds is refused rather than cooked into a key that does nothing.
    CY_CHECK(refuse("cyinput 1\naction player.move Axis2\ncontext c\nbinding player.move "
                    "Simple\n") > 0U);
}

/// `text` with every `from` made `to`.
[[nodiscard]] std::string with_every(std::string text, std::string_view from, std::string_view to) {
    for (usize at = text.find(from); at != std::string::npos; at = text.find(from, at)) {
        text.replace(at, from.size(), to);
        at += to.size();
    }
    return text;
}

CY_TEST_CASE("input map: the cook accepts and refuses what the editor does") {
    std::ostringstream read;
    read << std::ifstream(CY_INPUT_MAP_CASES, std::ios::binary).rdbuf();
    const std::string text = with_every(read.str(), "\r", "");
    constexpr std::string_view kManifestMark = "--- manifest\n";
    const usize given = text.find(kManifestMark);
    CY_REQUIRE(given != std::string::npos);
    const usize begins = given + kManifestMark.size();
    usize at = text.find("\n=== ", begins) + 1;
    const InputIdentityManifest manifest = manifest_of(text.substr(begins, at - begins));
    u32 cases = 0;
    while (at != std::string::npos) {
        const usize body = text.find('\n', at) + 1;
        const usize next = text.find("\n=== ", body - 1);
        const std::string heading = text.substr(at, body - at - 1);
        CY_TEST_INFO(heading);
        const usize ends = next == std::string::npos ? text.size() : next + 1;
        const std::string source =
            with_every(with_every(text.substr(body, ends - body), "\\r", "\r"), "\\f", "\f");
        at = next == std::string::npos ? next : next + 1;
        ++cases;

        u32 expected = 0;
        if (heading.starts_with("=== refuse ")) {
            expected = static_cast<u32>(std::strtoul(heading.c_str() + 11, nullptr, 10));
            CY_REQUIRE(expected > 0U);
        }
        // As `cook_project_input` reads one: its manifest's name, then the map.
        u32 line = 0;
        cy::input::InputTables tables(allocator());
        if (input_identity_path(source, &line)) {
            line = 0;
            CY_CHECK_EQ(cook_input_source(source, manifest, tables, &line).has_value(),
                        expected == 0U);
        }
        CY_CHECK_EQ(line, expected);
    }
    CY_CHECK(cases > 40U);
}

CY_TEST_CASE("input map: a project's own actions cook, and a file that cannot is named") {
    const TempDir directory("project");
    const std::string project = directory.file("game");
    const std::string source = project + "/" + kProjectInput;
    const std::string manifest = project + "/game/input/game.cyinput-ids";
    cy::Array<u8> cooked(allocator());
    std::string detail;

    // No file is no actions of its own, whatever else the project has.
    write_text(project + "/project.json", "{}");
    CY_REQUIRE(cook_project_input(project, cooked, detail).has_value());
    CY_CHECK(cooked.empty());

    write_text(source, kSource);
    write_text(manifest, kManifest);
    CY_REQUIRE(cook_project_input(project, cooked, detail).has_value());
    Game game;
    game.start(cooked);
    game.key(cy::input::Key::Space, true, 1'000'000);
    game.server.resolve_tick(1, 16'000'000, 1.0F / 60.0F);
    CY_CHECK(game.state("player.jump").just_pressed());

    struct Refused {
        const char* what;
        std::string source;
        std::string_view manifest;
        std::string_view named;
    };
    const std::string whole(kSource);
    const Refused cases[] = {
        {"a control there is not", with_every(whole, "keyboard/space", "keyboard/hyper"), kManifest,
         "game/input/actions.cyinput:23"},
        {"a map of nothing", "", kManifest, "game/input/actions.cyinput:1"},
        {"a manifest elsewhere", with_every(whole, "game.cyinput-ids", "../game.cyinput-ids"),
         kManifest, "game/input/actions.cyinput"},
        {"a manifest that is not there", with_every(whole, "game.cyinput-ids", "no.cyinput-ids"),
         kManifest, "game/input/no.cyinput-ids"},
        {"a manifest that is not one", whole, "cyinput-identity 1\nnext 12\naction x y\n",
         "game/input/game.cyinput-ids:3"}};
    for (const Refused& each : cases) {
        CY_TEST_INFO(std::string(each.what));
        write_text(source, each.source);
        write_text(manifest, each.manifest);
        CY_CHECK_FALSE(cook_project_input(project, cooked, detail).has_value());
        CY_CHECK_EQ(detail, each.named);
        CY_CHECK(cooked.empty());
    }
}

CY_TEST_CASE("input map: the importer is one of the registry's, and reads its manifest") {
    ImporterRegistry registry;
    CY_REQUIRE(register_builtin_importers(registry).has_value());
    Importer* found = registry.find_for_extension(".cyinput");
    CY_REQUIRE(found != nullptr);
    CY_CHECK(found->info().name == "input");
    CY_CHECK(found->schema().validate().has_value());

    MapResolver resolver(kManifest);
    ImportRequest request;
    request.source = cy::assets::VirtualPath::normalise("input/game.cyinput").value();
    request.bytes = cy::Span<const u8>(reinterpret_cast<const u8*>(kSource.data()), kSource.size());
    request.resolver = &resolver;
    ImportResult result;
    CY_REQUIRE(found->import(request, result).has_value());
    CY_REQUIRE_FALSE(result.has_errors());
    const SubAsset* primary = result.primary();
    CY_REQUIRE(primary != nullptr);
    CY_CHECK(primary->kind == cy::assets::AssetKind::Input);
    cy::input::InputTables tables(allocator());
    CY_CHECK(cy::input::decode_input_tables(
                 cy::Span<const u8>(primary->payload.data(), primary->payload.size()), tables)
                 .has_value());
    CY_CHECK_EQ(tables.actions.size(), 5);

    // A missing manifest is a diagnostic naming it, not a crash or a silently invented identity.
    MapResolver empty("");
    request.resolver = &empty;
    const std::string elsewhere = std::string(kSource).replace(
        std::string(kSource).find("game.cyinput-ids"), 16, "nowhere.cyinput-ids");
    request.bytes =
        cy::Span<const u8>(reinterpret_cast<const u8*>(elsewhere.data()), elsewhere.size());
    ImportResult missing;
    CY_REQUIRE(found->import(request, missing).has_value());
    CY_CHECK(missing.has_errors());
}

CY_TEST_CASE("input map: cached by the one key, re-cooked when the asset or its manifest change") {
    TempDir directory("cache");
    const std::string project = directory.file("project");
    const std::string output = directory.file("cooked");
    const std::string cache_root = directory.file("cache");
    ImporterRegistry registry;
    CY_REQUIRE(register_builtin_importers(registry).has_value());
    cy::assets::DerivedCache cache;
    cy::assets::DerivedCacheTiers tiers;
    tiers.local = cache_root.c_str();
    CY_REQUIRE(cache.configure(tiers).has_value());

    const auto path = cy::assets::VirtualPath::normalise("input/game.cyinput").value();
    const auto cook_once = [&](cy::assets::CacheOutcome expected, const char* reason) {
        ImportPipeline pipeline(registry, cache);
        CY_REQUIRE(pipeline.set_project_root(project).has_value());
        CY_REQUIRE(pipeline.set_output_directory(output).has_value());
        auto outcome = pipeline.import_file(path, ImportSettings{});
        CY_REQUIRE(outcome.has_value());
        CY_CHECK(outcome.value().succeeded());
        CY_CHECK(outcome.value().cache == expected);
        if (reason != nullptr) {
            CY_CHECK(std::string_view(outcome.value().cache_reason).find(reason) !=
                     std::string_view::npos);
        }
    };

    write_text(project + "/input/game.cyinput", kSource);
    write_text(project + "/input/game.cyinput-ids", kManifest);
    cook_once(cy::assets::CacheOutcome::Miss, nullptr);
    // UNCHANGED: a hit. Nothing about cooking an input map is redone.
    cook_once(cy::assets::CacheOutcome::Hit, nullptr);
    // THE MANIFEST is a recorded dependency: an assigned action invalidates the cooked tables,
    // naming the manifest as the reason.
    std::string assigned(kManifest);
    assigned.replace(assigned.find("next 12"), 7, "next 13");
    assigned += "action 12 player.crouch\n";
    write_text(project + "/input/game.cyinput-ids", assigned);
    cook_once(cy::assets::CacheOutcome::Invalidated, "game.cyinput-ids");
    cook_once(cy::assets::CacheOutcome::Hit, nullptr);
    // THE ASSET: a changed binding is a new key, so a miss.
    std::string rebound(kSource);
    rebound.replace(rebound.find("keyboard/space"), 14, "keyboard/f");
    write_text(project + "/input/game.cyinput", rebound);
    cook_once(cy::assets::CacheOutcome::Miss, nullptr);
}
