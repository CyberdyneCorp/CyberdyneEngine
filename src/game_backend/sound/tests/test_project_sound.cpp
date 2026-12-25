// SPDX-License-Identifier: MIT
// `integration.project_sound` — a project's mixer, cues and sources as Play and a packaged game
// play them, heard through a backend that hands the cases its samples.

#include <cy/abi/cy_abi.h>
#include <cy/abi/host.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/core/reflect/registry.h>
#include <cy/ecs/world.h>
#include <cy/game_backend/project_sound.h>
#include <cy/scene/serialization/worldfile.h>
#include <cy/scene/tree.h>
#include <cy/test/test.h>
#include <cy_reflect_generated_scene.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace files = std::filesystem;
namespace ser = cy::scene::serialization;
using cy::f32;
using cy::u32;
using cy::usize;
using cy::Vec3;
using cy::game_backend::ProjectSound;

constexpr f32 kFrame = 1.0F / 60.0F;
constexpr u32 kFrames = 960;  // 20 ms, whole blocks

[[nodiscard]] cy::Allocator& allocator() noexcept {
    return cy::system_allocator(cy::MemoryDomain::Audio);
}

/// The loudest sample of each side.
struct Heard {
    f32 left = 0.0F;
    f32 right = 0.0F;
    [[nodiscard]] f32 peak() const noexcept { return std::max(left, right); }
};

/// A project directory, and its sound over a backend the case pulls.
struct Yard {
    files::path root;
    cy::audio::NullAudioBackend device;
    ProjectSound sound{allocator(), &device};
    std::string refused;

    explicit Yard(const char* name) : root(files::path(CY_TEST_BINARY_DIR) / name) {
        files::remove_all(root);
        write("game/audio/mixer.cymixer",
              "cymixer 1\nbus Master - 1 0 0 0\nbus SFX Master 0.5 0 0 0\n");
        write("sounds/hum.cycue", "cycue 1\nclip tone:220:0.5\nlooping 1\n");
        write("sounds/step.cycue", "cycue 1\nclip tone:440:1\nbus SFX\nvolume 0.5\n");
        CY_REQUIRE(sound.initialize());
        sound.set_project(root.string());
    }
    ~Yard() {
        std::error_code ignored;
        files::remove_all(root, ignored);
    }
    Yard(const Yard&) = delete;
    Yard& operator=(const Yard&) = delete;

    void write(const std::string& path, std::string_view text) const {
        files::create_directories((root / path).parent_path());
        std::ofstream(root / path, std::ios::binary) << text;
    }

    [[nodiscard]] cy::Status load(cy::scene::SceneTree* tree = nullptr) {
        return sound.load_play(cy::game_backend::project_cues(root.string()), tree, refused);
    }

    /// Two frames mixed: the first ramps what changed, the second is what is heard.
    [[nodiscard]] Heard hear() {
        std::vector<f32> samples(static_cast<usize>(kFrames) * 2U);
        for (int frame = 0; frame < 2; ++frame) {
            sound.pump(kFrame);
            CY_REQUIRE_EQ(device.advance(samples.data(), kFrames), kFrames);
        }
        sound.pump(0.0F);
        Heard heard;
        for (usize at = 0; at < samples.size(); at += 2) {
            heard.left = std::max(heard.left, std::fabs(samples[at]));
            heard.right = std::max(heard.right, std::fabs(samples[at + 1]));
        }
        return heard;
    }

    [[nodiscard]] CyAudioVoice play(const char* name, u32 flags = 0, CyEntity entity = 0) {
        CyAudioPlay request{};
        request.struct_size = sizeof(request);
        request.flags = flags;
        request.attach_to = entity;
        CY_REQUIRE_EQ(sound.adapter().find_cue(name, request.cue), CY_RESULT_OK);
        CyAudioVoice voice = 0;
        CY_REQUIRE_EQ(sound.adapter().play(request, voice), CY_RESULT_OK);
        return voice;
    }
};

/// One source called Hum, at x = 4.
constexpr std::string_view kWorld = R"(cyworld 1
type 1 runtime "Transform"
  field 1 quat "rotation" ""
  field 2 vec3 "translation" ""
  field 3 vec3 "scale" ""
type 2 runtime "cy::audio::AudioSource"
  field 4 text "cue" ""
  field 5 float "min_distance" ""
  field 6 float "max_distance" ""
  field 7 text "attenuation" ""
  field 8 bool "autoplay" ""
  field 9 bool "enabled" ""
node 0 - "audio" "Hum"
  component 1
    field 1 0 0 0 1
    field 2 4 0 0
    field 3 1 1 1
  component 2
    field 4 "sounds/hum.cycue"
    field 5 1
    field 6 30
    field 7 "inverse"
    field 8 true
    field 9 true
)";

void load_world(std::string text, ser::World& world, std::string_view from = {},
                std::string_view to = {}) {
    if (!from.empty()) {
        const usize at = text.find(from);
        CY_REQUIRE(at != std::string::npos);
        text.replace(at, from.size(), to);
    }
    CY_REQUIRE(ser::read_world(text, "worlds/yard.cyworld", world));
    cy::reflect::TypeRegistry registry;
    CY_REQUIRE(cy::reflect::register_scene_types(registry));
    ser::AuthoringSchema schema(allocator());
    CY_REQUIRE(ser::build_authoring_schema(registry, schema));
    CY_REQUIRE(ser::resolve_against(world, schema));
}

}  // namespace

CY_TEST_CASE("project sound: silent before Play, heard during it, silent after") {
    Yard yard("play");
    ser::World world(allocator());
    load_world(std::string(kWorld), world);
    CY_REQUIRE(yard.load());
    yard.sound.set_listener({0.0F, 0.0F, 0.0F}, {0.0F, 0.0F, -1.0F});
    CY_CHECK_EQ(yard.hear().peak(), 0.0F);

    CY_REQUIRE(yard.sound.start_play(world, yard.refused));
    CY_CHECK_GT(yard.hear().peak(), 0.01F);

    yard.sound.stop_play();
    (void)yard.hear();
    CY_CHECK_EQ(yard.hear().peak(), 0.0F);
    CY_CHECK_EQ(yard.sound.server().statistics().active_voices, 0U);
}

CY_TEST_CASE("project sound: a source is quieter from afar, and on the side it stands on") {
    Yard yard("place");
    ser::World world(allocator());
    load_world(std::string(kWorld), world);
    CY_REQUIRE(yard.load());
    CY_REQUIRE(yard.sound.start_play(world, yard.refused));

    const Vec3 ahead{0.0F, 0.0F, -1.0F};
    yard.sound.set_listener({2.0F, 0.0F, 0.0F}, ahead);
    const Heard near = yard.hear();
    yard.sound.set_listener({-16.0F, 0.0F, 0.0F}, ahead);
    const Heard far = yard.hear();
    CY_CHECK_GT(near.peak(), far.peak() * 3.0F);
    CY_CHECK_GT(far.peak(), 0.0F);
    CY_CHECK_GT(near.right, near.left * 2.0F);

    yard.sound.set_listener({6.0F, 0.0F, 0.0F}, ahead);
    const Heard passed = yard.hear();
    CY_CHECK_GT(passed.left, passed.right * 2.0F);
}

// Stop ended only the world's sources: a loop a behaviour had started went on in the editor.
CY_TEST_CASE("project sound: Stop and Pause hold what a behaviour started too") {
    Yard yard("behaviour");
    CY_REQUIRE(yard.load());
    const CyAudioVoice voice = yard.play("step", CY_AUDIO_PLAY_LOOP);
    CY_CHECK_GT(yard.hear().peak(), 0.05F);

    yard.sound.pause_play(true);
    (void)yard.hear();
    CY_CHECK_EQ(yard.hear().peak(), 0.0F);
    CY_CHECK(yard.sound.adapter().playing(voice));
    yard.sound.pause_play(false);
    CY_CHECK_GT(yard.hear().peak(), 0.05F);

    CyAudioBus effects = 0;
    CY_REQUIRE_EQ(yard.sound.adapter().find_bus("SFX", effects), CY_RESULT_OK);
    CY_REQUIRE_EQ(yard.sound.adapter().set_bus_volume(effects, 0.1F, 0.0F), CY_RESULT_OK);
    yard.sound.stop_play();
    (void)yard.hear();
    CY_CHECK_EQ(yard.hear().peak(), 0.0F);
    CY_CHECK_FALSE(yard.sound.adapter().playing(voice));
    CY_CHECK_EQ(yard.sound.server().buses().description(yard.sound.bus("SFX"))->volume, 0.5F);
}

// A request that asks for nothing plays the cue as authored. It was played on the master bus, at
// full volume and once, whatever the cue said.
CY_TEST_CASE("project sound: a behaviour plays a cue as it is authored") {
    Yard yard("authored");
    CY_REQUIRE(yard.load());
    (void)yard.play("step");
    // Half of the tone's half, on a bus at half.
    CY_CHECK_LT(std::fabs(yard.hear().peak() - 0.125F), 0.01F);
    yard.sound.stop_play();

    const CyAudioVoice hum = yard.play("hum");
    for (int part = 0; part < 20; ++part) {  // 0.8 s of a half-second clip
        (void)yard.hear();
    }
    CY_CHECK(yard.sound.adapter().playing(hum));
}

CY_TEST_CASE("project sound: a cue that does not load is named, and the others play") {
    Yard yard("broken");
    yard.write("sounds/a.cycue", "cycue 1\nclip sounds/none.wav\n");
    CY_CHECK_FALSE(yard.load());
    CY_CHECK_EQ(yard.refused, std::string("sounds/a.cycue"));
    CY_CHECK(yard.sound.adapter().playing(yard.play("step")));

    yard.write("sounds/a.cycue", "cycue 1\nclip tone:100:1\nbus Voices\n");
    CY_CHECK_FALSE(yard.load());
    CY_CHECK_EQ(yard.refused, std::string("sounds/a.cycue"));
}

CY_TEST_CASE("project sound: a source that cannot play is refused by its entity's name") {
    Yard yard("source");
    CY_REQUIRE(yard.load());
    ser::World missing(allocator());
    load_world(std::string(kWorld), missing, "sounds/hum.cycue", "sounds/off.cycue");
    CY_CHECK_FALSE(yard.sound.start_play(missing, yard.refused));
    CY_CHECK_EQ(yard.refused, std::string("Hum"));

    yard.refused.clear();
    ser::World inverted(allocator());
    load_world(std::string(kWorld), inverted, "field 6 30", "field 6 0.5");
    CY_CHECK_FALSE(yard.sound.start_play(inverted, yard.refused));
    CY_CHECK_EQ(yard.refused, std::string("Hum"));
    CY_CHECK_FALSE(yard.sound.playing());
}

// A cue once heard was kept: Play went on with it after its file had changed or gone.
CY_TEST_CASE("project sound: each Play has the cues as their files are") {
    Yard yard("edited");
    CY_REQUIRE(yard.load());
    yard.write("sounds/step.cycue", "cycue 1\nclip tone:440:1\nvolume 0.1\n");
    files::remove(yard.root / "sounds/hum.cycue");
    CY_REQUIRE(yard.load());
    (void)yard.play("step");
    CY_CHECK_LT(std::fabs(yard.hear().peak() - 0.05F), 0.01F);
    CyAudioCue gone = 0;
    CY_CHECK_EQ(yard.sound.adapter().find_cue("hum", gone), CY_RESULT_NOT_FOUND);
}

CY_TEST_CASE("project sound: a sound attached to an entity is heard from where it goes") {
    Yard yard("attached");
    cy::ecs::World world(allocator());
    cy::scene::SceneTree tree(world);
    CY_REQUIRE(world.initialize());
    CY_REQUIRE(tree.initialize());
    const auto node = tree.create_node(cy::Name::intern("Crate"), tree.root());
    CY_REQUIRE(node);
    CY_REQUIRE(yard.load(&tree));
    yard.sound.set_listener({0.0F, 0.0F, 0.0F}, {0.0F, 0.0F, -1.0F});
    cy::Transform placed;
    placed.translation = {3.0F, 0.0F, 0.0F};
    CY_REQUIRE(tree.node(node->entity()).set_local_transform(placed));
    CY_REQUIRE(tree.propagate());
    (void)yard.play("step", CY_AUDIO_PLAY_ATTACH | CY_AUDIO_PLAY_LOOP,
                    cy::abi::to_abi(node->entity()));
    const Heard right = yard.hear();
    CY_CHECK_GT(right.right, right.left * 2.0F);

    placed.translation = {-3.0F, 0.0F, 0.0F};
    CY_REQUIRE(tree.node(node->entity()).set_local_transform(placed));
    CY_REQUIRE(tree.propagate());
    const Heard left = yard.hear();
    CY_CHECK_GT(left.left, left.right * 2.0F);
}
