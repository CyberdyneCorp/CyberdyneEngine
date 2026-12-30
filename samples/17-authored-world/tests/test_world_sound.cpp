// SPDX-License-Identifier: MIT
// `integration.world_sound` — a world with a sound source, cooked, loaded and heard as a packaged
// game hears it: the files that are carried, the ones that are refused and by what name, and the
// samples themselves.

#include <cy/core/memory/system_allocator.h>
#include <cy/core/serialize/record.h>
#include <cy/test/test.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "sound_cook.h"
#include "world_cook.h"
#include "world_package.h"
#include "world_sound.h"

namespace {

namespace files = std::filesystem;
using namespace sample::authored;
using cy::f32;
using cy::u32;
using cy::u8;
using cy::usize;
using cy::Vec3;

const std::string kSample = std::string(CY_TEST_ENGINE_ROOT) + "/samples/17-authored-world/project";

[[nodiscard]] cy::Allocator& allocator() noexcept {
    return cy::system_allocator(cy::MemoryDomain::Assets);
}

/// The sample's world with one source more, "Mill", at x = 10. Its type and fields are numbered
/// well past the world's own, which grow with the types that the project declares.
constexpr std::string_view kSourceType = R"(type 915 runtime "cy::audio::AudioSource"
  field 955 text "cue" ""
  field 956 float "min_distance" ""
  field 957 float "max_distance" ""
  field 958 text "attenuation" ""
  field 959 bool "autoplay" ""
  field 960 bool "enabled" ""
)";
constexpr std::string_view kSource = R"(node 16 - "" "Mill"
  component 3
    field 3 0 0 0 1
    field 4 10 0 0
    field 5 1 1 1
  component 915
    field 955 "sounds/mill.cycue"
    field 956 1
    field 957 40
    field 958 "inverse"
    field 959 true
    field 960 true
)";

[[nodiscard]] std::string slurp(const files::path& path) {
    std::ifstream file(path, std::ios::binary);
    CY_REQUIRE(file.good());
    std::ostringstream text;
    text << file.rdbuf();
    return text.str();
}

void spill(const files::path& path, std::string_view bytes) {
    files::create_directories(path.parent_path());
    CY_REQUIRE((std::ofstream(path, std::ios::binary) << bytes).good());
}

/// A 48 kHz mono clip of half a second at half scale.
[[nodiscard]] std::string wav(u32 rate = 48000) {
    const auto word = [](u32 value, int bytes) {
        std::string out;
        for (int byte = 0; byte < bytes; ++byte) {
            out.push_back(static_cast<char>((value >> (byte * 8)) & 0xFFU));
        }
        return out;
    };
    const u32 bytes = 24000 * 2;
    std::string out = "RIFF" + word(36 + bytes, 4) + "WAVEfmt " + word(16, 4) + word(1, 2) +
                      word(1, 2) + word(rate, 4) + word(rate * 2, 4) + word(2, 2) + word(16, 2) +
                      "data" + word(bytes, 4);
    for (u32 frame = 0; frame < bytes / 2; ++frame) {
        out += word(0x4000, 2);
    }
    return out;
}

/// A copy of the sample's project with sounds in it, and where its cooks go.
class Project {
public:
    explicit Project(const char* name)
        : path_(files::path(CY_TEST_BINARY_DIR) / "test-sounds" / name) {
        files::remove_all(path_);
        files::create_directories(path_);
        files::copy(kSample, path_ / "project", files::copy_options::recursive);
        spill(at("game/audio/mixer.cymixer"),
              "cymixer 1\nbus Master - 1 0 0 0\nbus SFX Master 1 0 0 0\n");
        spill(at("sounds/mill.cycue"), "cycue 1\nclip sounds/mill.wav\nbus SFX\nlooping 1\n");
        spill(at("sounds/mill.wav"), wav());
        spill(at("sounds/unused.cycue"), "cycue 1\nclip tone:440:1\n");
        write_export(kSource);
    }
    ~Project() {
        std::error_code ignored;
        files::remove_all(path_, ignored);
    }
    Project(const Project&) = delete;
    Project& operator=(const Project&) = delete;

    [[nodiscard]] files::path at(const std::string& name) const { return path_ / "project" / name; }
    [[nodiscard]] std::string out(const char* name = "out") const {
        return (path_ / name).string();
    }

    void write_export(std::string_view source) const {
        const std::string whole = slurp(kSample + "/export/wood.cyground");
        cy::serialize::RecordReader reader(
            {reinterpret_cast<const u8*>(whole.data()), whole.size()});
        cy::Array<u8> bytes(allocator());
        cy::serialize::RecordWriter writer(bytes);
        writer.put_u32(reader.take_u32()).put_u32(reader.take_u32());
        for (int part = 0; part < 5; ++part) {
            std::string text(reader.take_text());
            if (part == 0) {
                text.insert(text.find("node 0 "), kSourceType);
                text += source;
            }
            writer.put_text(text);
        }
        CY_REQUIRE(writer.status().has_value());
        spill(path_ / "sound.cyground",
              {reinterpret_cast<const char*>(bytes.data()), bytes.size()});
    }

    [[nodiscard]] cy::Status cook(std::string& detail, const char* name = "out") const {
        CookReport report;
        // The ground's compression has its own cases, in test_ground_images.cpp.
        CookRequest request;
        request.source = (path_ / "sound.cyground").string();
        request.project = (path_ / "project").string();
        request.engine = CY_TEST_ENGINE_ROOT;
        request.plants = CY_TEST_PLANTS;
        request.out = out(name);
        request.compress_ground = false;
        request.kept_ground = (files::path(CY_TEST_BINARY_DIR) / "kept-ground").string();
        return cook_world(request, report, detail);
    }

    /// What a cook that must fail names.
    [[nodiscard]] std::string refused() const {
        std::string detail;
        files::remove_all(out());
        CY_CHECK_FALSE(cook(detail).has_value());
        return detail;
    }

private:
    files::path path_;
};

struct Heard {
    f32 left = 0.0F;
    f32 right = 0.0F;
};

/// 40 ms of the world heard from `ear`, the first half of it left to settle.
[[nodiscard]] Heard hear(WorldSound& sound, cy::audio::NullAudioBackend& device, Vec3 ear,
                         bool paused = false) {
    std::vector<f32> samples(usize{960} * 2);
    for (int frame = 0; frame < 2; ++frame) {
        sound.frame(0.02F, paused, ear, {0.0F, 0.0F, -1.0F});
        CY_REQUIRE_EQ(device.advance(samples.data(), 960), 960U);
    }
    Heard heard;
    for (usize at = 0; at < samples.size(); at += 2) {
        heard.left = std::max(heard.left, std::fabs(samples[at]));
        heard.right = std::max(heard.right, std::fabs(samples[at + 1]));
    }
    return heard;
}

/// A device that never opens.
class NoDevice final : public cy::audio::AudioBackend {
public:
    [[nodiscard]] const char* name() const noexcept override { return "none"; }
    [[nodiscard]] cy::Status initialize(const cy::audio::AudioBackendConfig&) noexcept override {
        return cy::fail(cy::ErrorCode::Unavailable, "no sound card");
    }
    void shutdown() noexcept override {}
    [[nodiscard]] cy::audio::AudioFormat format() const noexcept override { return {}; }
    [[nodiscard]] cy::Status enumerate_outputs(
        cy::Array<cy::audio::AudioDeviceInfo>&) noexcept override {
        return cy::ok();
    }
    [[nodiscard]] cy::Status select_output(cy::Name) noexcept override { return cy::ok(); }
    [[nodiscard]] cy::Status start(cy::audio::AudioRenderFn, void*) noexcept override {
        return cy::fail(cy::ErrorCode::Unavailable, "no sound card");
    }
    void stop() noexcept override {}
    [[nodiscard]] bool running() const noexcept override { return false; }
    [[nodiscard]] cy::u64 frames_played() const noexcept override { return 0; }
    [[nodiscard]] u32 output_latency_frames() const noexcept override { return 0; }
};

}  // namespace

CY_TEST_CASE("world sound: a packaged world is heard from where its player stands") {
    const Project project("heard");
    std::string detail;
    CY_REQUIRE(project.cook(detail).has_value());
    const auto world = load_package(allocator(), project.out(), detail);
    CY_REQUIRE(world.has_value());

    cy::audio::NullAudioBackend device;
    WorldSound sound(allocator(), **world, &device);
    CY_REQUIRE(sound.load(project.out(), nullptr, detail).has_value());
    CY_CHECK_EQ(hear(sound, device, {8.0F, 0.0F, 0.0F}).right, 0.0F);
    CY_REQUIRE(sound.start(detail).has_value());

    const Heard near = hear(sound, device, {8.0F, 0.0F, 0.0F});
    const Heard far = hear(sound, device, {-20.0F, 0.0F, 0.0F});
    const Heard passed = hear(sound, device, {12.0F, 0.0F, 0.0F});
    CY_CHECK_GT(near.right, 0.05F);
    CY_CHECK_GT(near.right, near.left * 2.0F);
    CY_CHECK_GT(near.right, far.right * 3.0F);
    CY_CHECK_GT(passed.left, passed.right * 2.0F);

    (void)hear(sound, device, {8.0F, 0.0F, 0.0F}, true);
    CY_CHECK_EQ(hear(sound, device, {8.0F, 0.0F, 0.0F}, true).right, 0.0F);
    CY_CHECK_GT(hear(sound, device, {8.0F, 0.0F, 0.0F}).right, 0.05F);

    sound.stop();
    (void)hear(sound, device, {8.0F, 0.0F, 0.0F});
    CY_CHECK_EQ(hear(sound, device, {8.0F, 0.0F, 0.0F}).right, 0.0F);
}

CY_TEST_CASE("world sound: a machine with no sound device plays the world in silence") {
    const Project project("deaf");
    std::string detail;
    CY_REQUIRE(project.cook(detail).has_value());
    const auto world = load_package(allocator(), project.out(), detail);
    CY_REQUIRE(world.has_value());
    NoDevice none;
    WorldSound sound(allocator(), **world, &none);
    CY_REQUIRE(sound.load(project.out(), nullptr, detail).has_value());
    CY_REQUIRE(sound.start(detail).has_value());
    CY_CHECK_EQ(sound.playing()->play_voices(), 1U);
    sound.frame(0.1F, false, {}, {0.0F, 0.0F, -1.0F});
    CY_CHECK_GT(sound.playing()->server().statistics().blocks_mixed, 0U);
}

CY_TEST_CASE("world sound: what a world can play is carried, the same bytes each time") {
    const Project project("carried");
    std::string detail;
    CY_REQUIRE(project.cook(detail, "a").has_value());
    CY_REQUIRE(project.cook(detail, "b").has_value());
    CY_CHECK(
        (slurp(project.out("a") + "/world.cypak") == slurp(project.out("b") + "/world.cypak")));
    for (const char* file : {"game/audio/mixer.cymixer", "sounds/mill.cycue", "sounds/mill.wav"}) {
        CY_TEST_INFO(file);
        CY_CHECK((slurp(project.at(file)) == slurp(project.out("a") + "/project/" + file)));
    }
    // Nothing in this world could play it.
    CY_CHECK_FALSE(files::exists(project.out("a") + "/project/sounds/unused.cycue"));

    spill(project.out("a") + "/project/sounds/mill.wav", wav(44100));
    CY_CHECK_FALSE(load_package(allocator(), project.out("a"), detail).has_value());
    CY_CHECK(detail.ends_with("sounds/mill.wav"));
}

// One file a case: each refusal is a cook, and five of them are past a debug build's time.
CY_TEST_CASE("world sound: a clip a game cannot play is refused by the object's name") {
    const Project project("refused-clip");
    spill(project.at("sounds/mill.wav"), wav(22050));
    CY_CHECK_EQ(project.refused(), std::string("'Mill', sounds/mill.wav"));
    files::remove(project.at("sounds/mill.wav"));
    CY_CHECK_EQ(project.refused(), std::string("'Mill', sounds/mill.wav"));
}

CY_TEST_CASE("world sound: a cue a game cannot play is refused by the object's name") {
    const Project project("refused-cue");
    spill(project.at("sounds/mill.cycue"), "cycue 1\nclip tone:440:1\nbus Voices\n");
    CY_CHECK_EQ(project.refused(), std::string("'Mill', sounds/mill.cycue"));
    files::remove(project.at("sounds/mill.cycue"));
    CY_CHECK_EQ(project.refused(), std::string("'Mill', sounds/mill.cycue"));
}

CY_TEST_CASE("world sound: a mixer without the cue's bus is refused by its name") {
    const Project project("refused-mixer");
    spill(project.at("sounds/mill.cycue"), "cycue 1\nclip tone:440:1\n");
    spill(project.at("game/audio/mixer.cymixer"), "cymixer 1\nbus SFX Master 1 0 0 0\n");
    CY_CHECK_EQ(project.refused(), std::string("game/audio/mixer.cymixer"));
}

// A behaviour can play any cue by its name, so none may be missing from the game or broken in it.
CY_TEST_CASE("world sound: a world with behaviours takes every cue of its project") {
    const Project project("behaviours");
    cy::scene::serialization::World world(allocator());
    const std::string text = slurp(kSample + "/../playable/worlds/yard.cyworld");
    CY_REQUIRE(read_authored_world({"worlds/yard.cyworld", text}, world).has_value());
    const std::string root = project.at("").string();
    std::vector<std::string> taken;
    std::string detail;
    // The yard's own sources need the yard's own cues.
    files::copy(kSample + "/../playable/game/audio", project.at("game/audio"),
                files::copy_options::recursive | files::copy_options::overwrite_existing);
    CY_REQUIRE(sounds_of(world, root, taken, detail).has_value());
    CY_CHECK(std::ranges::is_sorted(taken));
    CY_CHECK(std::ranges::find(taken, "sounds/unused.cycue") != taken.end());

    spill(project.at("sounds/unused.cycue"), "cycue 1\nclip sounds/gone.wav\n");
    CY_CHECK_FALSE(sounds_of(world, root, taken, detail).has_value());
    CY_CHECK_EQ(detail, std::string("sounds/unused.cycue, sounds/gone.wav"));
}
