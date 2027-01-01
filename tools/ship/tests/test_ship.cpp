// SPDX-License-Identifier: MIT
// integration.ship_manifest — the signed shipping manifest, its startup check, and a game's launch.
// Issue #87.
//
// Every refusal case builds a real installation with `pack`, damages it the way a player's disk, a
// half-finished download or a person would, and requires the check to NAME what is wrong. A check
// that answered "corrupt" would pass half of these and help nobody.

#include <cy/core/assets/file.h>
#include <cy/platform/sdl3_platform.h>
#include <cy/ship/installation.h>
#include <cy/ship/launch.h>
#include <cy/ship/pack.h>
#include <cy/ship/settings.h>
#include <cy/ship/signature.h>
#include <cy/test/test.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

namespace fs = std::filesystem;
using namespace cy::ship;
using cy::u64;
using cy::u8;
using cy::usize;

namespace {

/// A directory under the suite's working directory that removes itself.
class Scratch {
public:
    explicit Scratch(const char* label) {
        static std::atomic<unsigned> serial{0};
        path_ = fs::current_path() /
                ("cy_ship_test_" + std::string(label) + "_" + std::to_string(serial.fetch_add(1)));
        std::error_code code;
        fs::remove_all(path_, code);
        fs::create_directories(path_, code);
        CY_REQUIRE(!code);
    }
    ~Scratch() {
        std::error_code code;
        fs::remove_all(path_, code);
    }
    Scratch(const Scratch&) = delete;
    Scratch& operator=(const Scratch&) = delete;

    [[nodiscard]] const fs::path& path() const noexcept { return path_; }

private:
    fs::path path_;
};

void write_file(const fs::path& path, const std::string& bytes) {
    std::error_code code;
    fs::create_directories(path.parent_path(), code);
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    CY_REQUIRE(static_cast<bool>(file));
}

[[nodiscard]] std::string read_file(const fs::path& path) {
    std::string bytes;
    CY_REQUIRE(cy::ship::read_file(path, bytes));
    return bytes;
}

/// Bytes that differ at every position, so that a chunk cut in the wrong place cannot read back.
[[nodiscard]] std::string pattern(usize size, u8 seed) {
    std::string bytes(size, '\0');
    for (usize index = 0; index < size; ++index) {
        bytes[index] = static_cast<char>(((index * 131U) + seed) & 0xFFU);
    }
    return bytes;
}

/// A staged game: an executable, a library, a document, and three content files that span four
/// chunks of 1000 bytes — the second file crosses two chunk boundaries.
struct Fixture {
    Scratch scratch;
    fs::path root;
    fs::path content;
    Manifest manifest;
    /// What the project declares its game to be called; empty for a game with a name of its own.
    std::string application;
    bool any_core = false;

    explicit Fixture(const char* label) : scratch(label) {
        root = scratch.path() / "game";
        content = scratch.path() / "content-staging";
        write_file(root / "bin" / "game", pattern(700, 1));
        write_file(root / "lib" / "libCyGame_g0.so", pattern(300, 2));
        write_file(root / "README.txt", "how to play\n");
        write_file(content / "map.cypak", pattern(900, 3));
        write_file(content / "audio" / "wind.cyaudio", pattern(2200, 4));
        write_file(content / "module.toml", "[module]\nname = \"game\"\n");
    }

    void pack_with(const SecretKey& key) {
        PackOptions options;
        options.root = root;
        options.content = content;
        options.header.game = "test";
        options.header.title = "The Test Game";
        options.header.application = application;
        options.header.any_core = any_core;
        options.header.version = "1.2.3";
        options.header.revision = "0123456789abcdef";
        options.header.target = "linux-x86_64";
        options.header.profile = "dev";
        options.chunk_bytes = 1000;
        options.key = key;
        std::string error;
        CY_REQUIRE_MESSAGE(pack(options, manifest, error), error);
    }

    [[nodiscard]] Location location() const { return Location{root, kManifestName}; }

    [[nodiscard]] Verification verify_with(const PublicKey& key) const {
        return verify_installation(location(), key);
    }

    [[nodiscard]] Verification verify() const {
        return verify_with(public_key(development_secret_key()));
    }
};

[[nodiscard]] bool names(const Verification& verification, ProblemKind kind,
                         const std::string& path) {
    return std::ranges::any_of(verification.problems, [&](const Problem& problem) {
        return problem.kind == kind && problem.path == path;
    });
}

[[nodiscard]] SecretKey key_from(const char* hex) {
    SecretKey key;
    CY_REQUIRE(parse_hex(hex, key.seed, sizeof(key.seed)));
    return key;
}

}  // namespace

CY_TEST_CASE("Ed25519 signatures match RFC 8032's test vectors") {
    // RFC 8032 §7.1, TEST 1 (the empty message) and TEST 2 (one byte, 0x72).
    struct Vector {
        const char* secret;
        const char* published;
        std::string message;
        const char* signature;
    };
    const Vector vectors[] = {
        {"9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60",
         "d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a", "",
         "e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e065224901555fb8821590a33bacc61e3970"
         "1cf9b46bd25bf5f0595bbe24655141438e7a100b"},
        {"4ccd089b28ff96da9db6c346ec114e0f5b8a319f35aba624da8cf6ed4fb8a6fb",
         "3d4017c3e843895a92b70aa74d1b7ebc9c982ccf2ec4968cc0cd55f12af4660c", "r",  // 0x72
         "92a009a9f0d4cab8720e820b5f642540a2b27b5416503f8fb3762223ebdb69da085ac1e43e15996e458f3613"
         "d0f11d8c387b2eaeb4302aeeb00d291612bb0c00"},
    };
    for (const Vector& vector : vectors) {
        const SecretKey secret = key_from(vector.secret);
        const PublicKey key = public_key(secret);
        CY_CHECK_EQ(to_hex(key.bytes, sizeof(key.bytes)), std::string(vector.published));
        const Signature signature = sign(secret, vector.message);
        CY_CHECK_EQ(to_hex(signature.bytes, sizeof(signature.bytes)),
                    std::string(vector.signature));
        CY_CHECK(verify(key, vector.message, signature));
    }
}

CY_TEST_CASE("a signature holds only for its own bytes and its own key") {
    const SecretKey secret = development_secret_key();
    const PublicKey key = public_key(secret);
    const Signature signature = sign(secret, "cyship 1\ngame rts\n");
    CY_CHECK(verify(key, "cyship 1\ngame rts\n", signature));
    CY_CHECK_FALSE(verify(key, "cyship 1\ngame rtS\n", signature));
    Signature flipped = signature;
    flipped.bytes[17] ^= 0x01U;
    CY_CHECK_FALSE(verify(key, "cyship 1\ngame rts\n", flipped));
    const PublicKey other =
        public_key(key_from("4ccd089b28ff96da9db6c346ec114e0f5b8a319f35aba624da8cf6ed4fb8a6fb"));
    CY_CHECK_FALSE(verify(other, "cyship 1\ngame rts\n", signature));
}

CY_TEST_CASE(
    "a manifest round-trips through its text, and a path outside the artefact is refused") {
    Manifest manifest;
    manifest.game = "rts";
    manifest.title = "CyberdyneEngine RTS";
    manifest.application = "The RTS";
    manifest.version = "0.1.0";
    manifest.revision = "abc";
    manifest.target = "linux-x86_64";
    manifest.profile = "release";
    manifest.signer = "0011223344556677";
    manifest.chunk_bytes = 10;
    manifest.content_bytes = 10;
    ManifestFile chunk;
    chunk.kind = FileKind::Chunk;
    chunk.path = "content/chunk-0000.cychunk";
    chunk.bytes = 10;
    manifest.files.push_back(chunk);
    ManifestFile spaced;
    spaced.path = "docs/Read Me.txt";
    spaced.bytes = 3;
    manifest.files.push_back(spaced);
    ManifestFile sealed;
    sealed.kind = FileKind::Sealed;
    sealed.path = "MacOS/cyberdyne-rts";
    manifest.files.push_back(sealed);
    manifest.content.push_back({"frontier.cypak", 0, 10, {}});
    const std::string text = write_manifest(manifest);
    Manifest read;
    std::string error;
    CY_REQUIRE_MESSAGE(parse_manifest(text, read, error), error);
    CY_CHECK_EQ(write_manifest(read), text);
    CY_CHECK_EQ(read.application, std::string("The RTS"));
    CY_CHECK_EQ(read.files[1].path, std::string("docs/Read Me.txt"));
    CY_CHECK(read.files[2].kind == FileKind::Sealed);

    for (const char* climbing : {"../escape", "/etc/passwd", "a/../../b", "C:/x", "a\\b", "a//b"}) {
        CY_CHECK_FALSE(valid_relative_path(climbing));
        std::string bad = text;
        bad.replace(bad.find("docs/Read Me.txt"), std::strlen("docs/Read Me.txt"), climbing);
        Manifest refused;
        CY_CHECK_FALSE(parse_manifest(bad, refused, error));
    }
    std::string twice = text;
    twice += "sealed docs/Read Me.txt\n";
    CY_CHECK_FALSE(parse_manifest(twice, read, error));
    CY_CHECK(error.find("listed twice") != std::string::npos);
    std::string short_stream = text;
    short_stream.replace(short_stream.find("content-bytes 10"), 16, "content-bytes 11");
    Manifest refused;
    CY_CHECK_FALSE(parse_manifest(short_stream, refused, error));
}

CY_TEST_CASE("the manifest lists every file of the installation") {
    Fixture game("lists");
    game.pack_with(development_secret_key());
    std::vector<std::string> on_disk;
    for (const auto& entry : fs::recursive_directory_iterator(game.root)) {
        if (entry.is_regular_file()) {
            on_disk.push_back(entry.path().lexically_relative(game.root).generic_string());
        }
    }
    std::vector<std::string> listed = {kManifestName, std::string(kManifestName) + ".sig"};
    for (const ManifestFile& file : game.manifest.files) {
        listed.push_back(file.path);
    }
    std::ranges::sort(on_disk);
    std::ranges::sort(listed);
    CY_CHECK_EQ(listed, on_disk);
    // 3123 content bytes (900 + 2200 + 23) in 1000-byte chunks are four chunks.
    CY_CHECK_EQ(game.manifest.chunks().size(), 4U);
    CY_CHECK_EQ(game.manifest.content_bytes, 3123U);
    CY_CHECK_EQ(game.manifest.content.size(), 3U);
    const Verification verification = game.verify();
    CY_CHECK(verification.ok());
    CY_CHECK_EQ(verification.files, 3U);
    CY_CHECK_EQ(verification.chunks, 4U);
}

CY_TEST_CASE("a bundle's chunks go where its code signature seals them, and nowhere outside it") {
    Fixture game("bundle");
    PackOptions options;
    options.root = game.root;
    options.content = game.content;
    options.manifest = "Resources/ship.manifest";
    options.chunk_directory = "Resources/content";
    options.header.game = "test";
    options.chunk_bytes = 1000;
    options.key = development_secret_key();
    options.sealed = {"bin/game"};
    Manifest manifest;
    std::string error;
    CY_REQUIRE_MESSAGE(pack(options, manifest, error), error);
    CY_CHECK(fs::exists(game.root / "Resources" / "content" / "chunk-0003.cychunk"));
    CY_CHECK_FALSE(fs::exists(game.root / "content"));
    CY_CHECK(verify_installation(Location{game.root, "Resources/ship.manifest"},
                                 public_key(development_secret_key()))
                 .ok());
    options.chunk_directory = "../outside";
    CY_CHECK_FALSE(pack(options, manifest, error));
}

CY_TEST_CASE("every content entry reads back out of the chunks, across their boundaries") {
    Fixture game("reads");
    game.pack_with(development_secret_key());
    for (const char* name : {"map.cypak", "audio/wind.cyaudio", "module.toml"}) {
        std::string bytes;
        std::string error;
        CY_REQUIRE_MESSAGE(read_content(game.location(), game.manifest, name, bytes, error), error);
        CY_CHECK_EQ(bytes, read_file(game.content / name));
    }
}

CY_TEST_CASE("a tampered chunk is refused, and the refusal names the chunk") {
    Fixture game("tampered");
    game.pack_with(development_secret_key());
    const fs::path chunk = game.root / "content" / "chunk-0002.cychunk";
    std::string bytes = read_file(chunk);
    bytes[500] = static_cast<char>(bytes[500] ^ 0x40);
    write_file(chunk, bytes);
    const Verification verification = game.verify();
    CY_CHECK_FALSE(verification.ok());
    CY_REQUIRE_EQ(verification.problems.size(), 1U);
    CY_CHECK(names(verification, ProblemKind::Modified, "content/chunk-0002.cychunk"));
    // REQUIRE does not leave the case in this build (no exceptions), so the index is guarded.
    CY_CHECK((!verification.problems.empty() &&
              verification.problems[0].describe().find("content/chunk-0002.cychunk was modified") !=
                  std::string::npos));
}

CY_TEST_CASE("a chunk cut short is refused by its size") {
    Fixture game("short");
    game.pack_with(development_secret_key());
    const fs::path chunk = game.root / "content" / "chunk-0000.cychunk";
    write_file(chunk, read_file(chunk).substr(0, 999));
    const Verification verification = game.verify();
    CY_REQUIRE(names(verification, ProblemKind::Modified, "content/chunk-0000.cychunk"));
    CY_CHECK((!verification.problems.empty() &&
              verification.problems[0].detail.find("999 bytes") != std::string::npos));
}

CY_TEST_CASE("a missing file is reported by name, and so is every other one") {
    Fixture game("missing");
    game.pack_with(development_secret_key());
    fs::remove(game.root / "lib" / "libCyGame_g0.so");
    fs::remove(game.root / "content" / "chunk-0003.cychunk");
    const Verification verification = game.verify();
    CY_CHECK_EQ(verification.problems.size(), 2U);
    CY_CHECK(names(verification, ProblemKind::Missing, "lib/libCyGame_g0.so"));
    CY_CHECK(names(verification, ProblemKind::Missing, "content/chunk-0003.cychunk"));
}

CY_TEST_CASE("a file the manifest does not list is refused by name") {
    Fixture game("unlisted");
    game.pack_with(development_secret_key());
    write_file(game.root / "lib" / "libinjected.so", "not ours");
    const Verification verification = game.verify();
    CY_CHECK_EQ(verification.problems.size(), 1U);
    CY_CHECK(names(verification, ProblemKind::Unlisted, "lib/libinjected.so"));
    // A macOS bundle's code signature and Finder's litter are not the game's files.
    fs::remove(game.root / "lib" / "libinjected.so");
    write_file(game.root / "_CodeSignature" / "CodeResources", "sealed");
    write_file(game.root / "lib" / ".DS_Store", "finder");
    CY_CHECK(game.verify().ok());
}

CY_TEST_CASE("a manifest changed after signing is refused before any file is read") {
    Fixture game("resigned");
    game.pack_with(development_secret_key());
    const fs::path manifest = game.root / kManifestName;
    std::string text = read_file(manifest);
    text.replace(text.find("version 1.2.3"), 13, "version 9.9.9");
    write_file(manifest, text);
    fs::remove(game.root / "README.txt");
    const Verification verification = game.verify();
    CY_CHECK_EQ(verification.problems.size(), 1U);
    CY_CHECK(names(verification, ProblemKind::BadSignature, kManifestName));

    fs::remove(game.root / (std::string(kManifestName) + ".sig"));
    CY_CHECK(names(game.verify(), ProblemKind::BadSignature, std::string(kManifestName) + ".sig"));
}

CY_TEST_CASE("an installation signed by a key this build does not trust is refused") {
    Fixture game("untrusted");
    const SecretKey stranger =
        key_from("4ccd089b28ff96da9db6c346ec114e0f5b8a319f35aba624da8cf6ed4fb8a6fb");
    game.pack_with(stranger);
    const Verification refused = game.verify();
    CY_CHECK(names(refused, ProblemKind::UntrustedKey, std::string(kManifestName) + ".sig"));
    CY_CHECK(game.verify_with(public_key(stranger)).ok());
}

CY_TEST_CASE("materialised content is verified, and a modified cached file is rewritten") {
    Fixture game("materialise");
    game.pack_with(development_secret_key());
    const fs::path cache = game.scratch.path() / "cache";
    fs::path out;
    std::string error;
    CY_REQUIRE_MESSAGE(materialise_content(game.location(), game.manifest, cache, out, error),
                       error);
    CY_CHECK_EQ(read_file(out / "audio" / "wind.cyaudio"),
                read_file(game.content / "audio" / "wind.cyaudio"));
    // The same size, one byte different: a cached file is trusted by its digest, never its size.
    std::string edited = read_file(out / "map.cypak");
    edited[10] = static_cast<char>(edited[10] ^ 0x01);
    write_file(out / "map.cypak", edited);
    CY_REQUIRE(materialise_content(game.location(), game.manifest, cache, out, error));
    CY_CHECK_EQ(read_file(out / "map.cypak"), read_file(game.content / "map.cypak"));
}

namespace {

/// Copies of one game launched at the same moment, a thread each: how many `launch` failed for.
template <class Launching>
[[nodiscard]] unsigned launches_that_failed(unsigned copies, const Launching& launch) {
    std::atomic<unsigned> ready{0};
    std::atomic<unsigned> failed{0};
    std::vector<std::thread> threads;
    threads.reserve(copies);
    for (unsigned copy = 0; copy < copies; ++copy) {
        threads.emplace_back([&] {
            ready.fetch_add(1);
            while (ready.load() < copies) {
                std::this_thread::yield();
            }
            failed.fetch_add(launch() ? 0U : 1U);
        });
    }
    for (std::thread& thread : threads) {
        thread.join();
    }
    return failed.load();
}

/// The cache is ready, and every file in it is whole.
[[nodiscard]] bool materialised_whole(const Fixture& game, const fs::path& cache) {
    fs::path out;
    std::string error;
    return materialise_content(game.location(), game.manifest, cache, out, error) &&
           std::ranges::all_of(game.manifest.content, [&](const ContentEntry& entry) {
               cy::assets::ContentHash digest;
               u64 bytes = 0;
               return digest_file(out / entry.name, digest, bytes) && digest == entry.digest;
           });
}

[[nodiscard]] std::vector<std::string> files_under(const fs::path& directory) {
    std::vector<std::string> names;
    for (const auto& entry : fs::recursive_directory_iterator(directory)) {
        if (entry.is_regular_file()) {
            names.push_back(entry.path().lexically_relative(directory).generic_string());
        }
    }
    std::ranges::sort(names);
    return names;
}

}  // namespace

CY_TEST_CASE("copies of a game launched at once for the first time all start") {
    Fixture game("together");
    game.pack_with(development_secret_key());
    // Over one shared temporary name, about half of these sixty launches fail.
    unsigned failed = 0;
    for (unsigned round = 0; round < 10; ++round) {
        const fs::path cache = game.scratch.path() / ("cache-" + std::to_string(round));
        failed += launches_that_failed(6, [&] { return materialised_whole(game, cache); });
        CY_CHECK_EQ(files_under(cache),
                    (std::vector<std::string>{"audio/wind.cyaudio", "map.cypak", "module.toml"}));
    }
    CY_CHECK_EQ(failed, 0U);
}

CY_TEST_CASE("a launch never replaces a whole file another copy is already playing from") {
    // The slower copy is held at the point where it has its own bytes ready, by a folder in the
    // way. Then the other copy publishes the file and starts playing from it, which a second name
    // for that file stands for: were it replaced, the two names would no longer be one file, and
    // on Windows opening it during the replacement is refused.
    Fixture game("playing");
    game.pack_with(development_secret_key());
    const fs::path cache = game.scratch.path() / "cache";
    const fs::path target = cache / "map.cypak";
    const fs::path playing = game.scratch.path() / "playing.cypak";
    const std::string whole = read_file(game.content / "map.cypak");
    write_file(target / "held", "");
    std::error_code linked;
    std::thread other([&] {
        std::this_thread::sleep_for(std::chrono::milliseconds(35));
        std::error_code code;
        fs::remove_all(target, code);
        (void)cy::assets::fs::write_atomic_no_replace(target.string().c_str(), whole.data(),
                                                      whole.size());
        fs::create_hard_link(target, playing, linked);
    });
    CY_CHECK(materialised_whole(game, cache));
    other.join();
    CY_REQUIRE_FALSE(linked);
    CY_CHECK(fs::equivalent(playing, target));
}

CY_TEST_CASE("a launch leaves alone the file another copy is still writing") {
    // The moment inside the race, held still: both names are what a copy that is part way
    // through `map.cypak` has on disk. The first is the one every copy once shared, so the second
    // to finish moved the other's file away and the other could not start.
    Fixture game("rival");
    game.pack_with(development_secret_key());
    const fs::path cache = game.scratch.path() / "cache";
    const fs::path writing[] = {cache / "map.cypak.partial", cache / "map.cypak.1.0.cytmp"};
    for (const fs::path& file : writing) {
        write_file(file, "half");
    }
    CY_CHECK(materialised_whole(game, cache));
    for (const fs::path& file : writing) {
        CY_CHECK_EQ(read_file(file), std::string("half"));
    }
}

CY_TEST_CASE("a launch waits for a file it cannot replace yet") {
    // What Windows does while another copy reads or replaces the file, on every platform: a folder
    // with something in it cannot be replaced by a file either.
    Fixture game("held");
    game.pack_with(development_secret_key());
    const fs::path cache = game.scratch.path() / "cache";
    write_file(cache / "map.cypak" / "held", "");
    std::thread other([&] {
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
        std::error_code code;
        fs::remove_all(cache / "map.cypak", code);
    });
    CY_CHECK(materialised_whole(game, cache));
    other.join();
}

CY_TEST_CASE("a killed launch's unfinished file is never used, and is removed once it is old") {
    Fixture game("killed");
    game.pack_with(development_secret_key());
    const fs::path cache = game.scratch.path() / "cache";
    const fs::path old = cache / "audio" / "wind.cyaudio.1.0.cytmp";
    const fs::path young = cache / "map.cypak.2.0.cytmp";
    write_file(old, "half");
    write_file(young, "half");
    fs::last_write_time(old, fs::file_time_type::clock::now() - std::chrono::hours(2));
    fs::path out;
    std::string error;
    CY_REQUIRE_MESSAGE(materialise_content(game.location(), game.manifest, cache, out, error),
                       error);
    // The young one may belong to a copy that is still writing it.
    CY_CHECK_EQ(files_under(cache),
                (std::vector<std::string>{"audio/wind.cyaudio", "map.cypak", "map.cypak.2.0.cytmp",
                                          "module.toml"}));
    CY_CHECK_EQ(read_file(young), std::string("half"));
    CY_CHECK_EQ(read_file(out / "map.cypak"), read_file(game.content / "map.cypak"));
}

namespace {

constexpr Setting kSettings[] = {
    {"vsync", "on", SettingKind::Switch, nullptr, "--no-vsync", "Wait for the display."},
    {"window", "1280x720", SettingKind::Size, "--window", nullptr, "The window's size."},
    {"fullscreen", "off", SettingKind::Switch, "--fullscreen", nullptr, "Borderless."},
};
constexpr const char* kDefaults[] = {"--play"};

[[nodiscard]] LaunchSpec spec() {
    LaunchSpec spec{"test", "TestGame"};
    spec.settings = kSettings;
    spec.setting_count = 3;
    spec.settings_when = "--play";
    spec.default_arguments = kDefaults;
    spec.default_argument_count = 1;
    return spec;
}

/// Those directories, whoever asks.
[[nodiscard]] DirectoriesOf at(const LaunchDirectories& directories) {
    return [directories](const char*, LaunchDirectories& out) {
        out = directories;
        return true;
    };
}

[[nodiscard]] std::vector<std::string> arguments_of(Launch& launch) {
    return {launch.argv(), launch.argv() + launch.argc()};
}

}  // namespace

CY_TEST_CASE("a launch out of a build tree changes nothing") {
    Scratch scratch("tree");
    char program[] = "game";
    char flag[] = "--battle";
    char* argv[] = {program, flag, nullptr};
    Launch launch;
    CY_REQUIRE(start_at(scratch.path() / "samples" / "game", 2, argv, spec(), nullptr, launch));
    CY_CHECK_FALSE(launch.packaged());
    CY_CHECK_EQ(std::string(launch.application()), std::string("TestGame"));
    CY_CHECK_EQ(std::string(launch.title("development")), std::string("development"));
    CY_CHECK_EQ(arguments_of(launch), (std::vector<std::string>{"game", "--battle"}));
    CY_CHECK_EQ(std::string(launch.library("/build/libCyGame_g0.so", "libCyGame_g0.so")),
                std::string("/build/libCyGame_g0.so"));
    CY_CHECK_EQ(std::string(launch.content("/build/map.cypak", "map.cypak")),
                std::string("/build/map.cypak"));
}

CY_TEST_CASE("a game's user directories are the packaged ones from a build tree too") {
    // What a played game keeps its player's settings under: the same directories a packaged
    // launch uses, under CY_SHIP_USER_DIR when it is set, without an installation.
    Scratch scratch("user");
    cy::Sdl3Platform platform;
    CY_REQUIRE(static_cast<bool>(platform.initialise(0, nullptr)));
    CY_REQUIRE(static_cast<bool>(
        platform.set_environment_variable("CY_SHIP_USER_DIR", scratch.path().string().c_str())));
    LaunchDirectories directories;
    const bool known = user_directories("CyberdyneTest", directories);
    CY_REQUIRE(static_cast<bool>(platform.set_environment_variable("CY_SHIP_USER_DIR", "")));
    CY_REQUIRE(known);
    CY_CHECK(directories.config == scratch.path() / "CyberdyneTest" / "config");
    CY_CHECK(directories.data == scratch.path() / "CyberdyneTest" / "data");
    platform.shutdown();
}

CY_TEST_CASE("a packaged launch verifies, materialises, and writes and applies the settings") {
    Fixture game("launch");
    game.pack_with(development_secret_key());
    const LaunchDirectories directories{game.scratch.path() / "user" / "data",
                                        game.scratch.path() / "user" / "config",
                                        game.scratch.path() / "user" / "cache"};
    char program[] = "game";
    char* argv[] = {program, nullptr};
    Launch launch;
    CY_REQUIRE(start_at(game.root / "bin" / "game", 1, argv, spec(), at(directories), launch));
    CY_CHECK(launch.packaged());
    // No arguments: the defaults, with the settings file's translation ahead of them.
    CY_CHECK_EQ(arguments_of(launch),
                (std::vector<std::string>{"game", "--window", "1280x720", "--play"}));
    CY_CHECK(fs::exists(directories.config / "settings.cfg"));
    CY_CHECK_EQ(read_file(launch.content("/nowhere", "map.cypak")),
                read_file(game.content / "map.cypak"));
    CY_CHECK_EQ(fs::path(launch.library("/nowhere", "libCyGame_g0.so")),
                game.root / "lib" / "libCyGame_g0.so");

    // An edited settings file is applied, a typo in it is not a refusal, and the player's own
    // arguments come after it so that a flag typed on the command line wins.
    write_file(directories.config / "settings.cfg",
               "vsync = off\nwindow = huge\nfullscreen = on\nnonsense = 1\n");
    char play[] = "--play";
    char window[] = "--window";
    char size[] = "640x360";
    char* played[] = {program, play, window, size, nullptr};
    Launch again;
    CY_REQUIRE(start_at(game.root / "bin" / "game", 4, played, spec(), at(directories), again));
    CY_CHECK_EQ(arguments_of(again), (std::vector<std::string>{"game", "--no-vsync", "--fullscreen",
                                                               "--play", "--window", "640x360"}));
}

CY_TEST_CASE("a packaged game keeps its player's files under the name its manifest gives it") {
    Fixture game("named");
    char program[] = "game";
    char* argv[] = {program, nullptr};
    for (const char* declared : {"", "My Game"}) {
        game.application = declared;
        game.pack_with(development_secret_key());
        const std::string expected = *declared == '\0' ? "TestGame" : declared;
        const DirectoriesOf directories = [&](const char* application, LaunchDirectories& out) {
            const fs::path base = game.scratch.path() / "user" / application;
            out = LaunchDirectories{base / "data", base / "config", base / "cache"};
            return true;
        };
        Launch launch;
        CY_REQUIRE(start_at(game.root / "bin" / "game", 1, argv, spec(), directories, launch));
        CY_CHECK_EQ(std::string(launch.application()), expected);
        CY_CHECK_EQ(std::string(launch.title("development")), std::string("The Test Game"));
        CY_CHECK(fs::exists(game.scratch.path() / "user" / expected / "config" / "settings.cfg"));
        CY_CHECK(fs::exists(game.scratch.path() / "user" / expected / "cache" / "content"));
    }
}

CY_TEST_CASE(
    "a project that turns the fast cores off is heard, and a player's flag is heard last") {
    Fixture game("cores");
    game.any_core = true;
    game.pack_with(development_secret_key());
    const LaunchDirectories directories{game.scratch.path() / "user" / "data",
                                        game.scratch.path() / "user" / "config",
                                        game.scratch.path() / "user" / "cache"};
    char program[] = "game";
    char play[] = "--play";
    char fast[] = "--fast-cores";
    char* argv[] = {program, play, fast, nullptr};
    Launch launch;
    CY_REQUIRE(start_at(game.root / "bin" / "game", 3, argv, spec(), at(directories), launch));
    CY_CHECK_EQ(arguments_of(launch),
                (std::vector<std::string>{"game", "--any-core", "--window", "1280x720", "--play",
                                          "--fast-cores"}));

    std::string text = write_manifest(game.manifest);
    CY_CHECK(text.find("\ncores any\n") != std::string::npos);
    text.replace(text.find("cores any"), 9, "cores one");
    Manifest read;
    std::string error;
    CY_CHECK_FALSE(parse_manifest(text, read, error));
    CY_CHECK(error.find("cores is not 'any'") != std::string::npos);
}

CY_TEST_CASE("a manifest cannot send a player's files outside their folder") {
    Fixture game("climbing");
    game.pack_with(development_secret_key());
    const std::string text = write_manifest(game.manifest);
    for (const char* name : {"..", "a/b", "/tmp", "a\\b", "C:"}) {
        std::string named = text;
        named.insert(named.find("version "), "application " + std::string(name) + "\n");
        Manifest read;
        std::string error;
        CY_CHECK_FALSE(parse_manifest(named, read, error));
        CY_CHECK(error.find("not a folder's name") != std::string::npos);
    }
}

CY_TEST_CASE("a stored setting replaces its line, keeps the rest, and is read back") {
    Scratch scratch("store");
    const fs::path file = scratch.path() / "config" / "settings.cfg";
    write_file(file, "# The window.\nwindow = 1280x720\nvsync = on\nwindow = 800x600\n");
    std::string error;
    CY_REQUIRE(store_setting(file, "window", "1600x900", error));
    CY_REQUIRE(store_setting(file, "fullscreen", "on", error));
    CY_CHECK_EQ(read_file(file), std::string("# The window.\nwindow = 1280x720\nvsync = on\n"
                                             "window = 1600x900\nfullscreen = on\n"));
    CY_CHECK_EQ(files_under(scratch.path() / "config"), (std::vector<std::string>{"settings.cfg"}));
    Settings settings;
    CY_REQUIRE(load_settings(file, nullptr, 0, settings, error));
    CY_REQUIRE(settings.find("window") != nullptr);
    CY_CHECK_EQ(*settings.find("window"), std::string("1600x900"));
}

CY_TEST_CASE("copies of a game launched at once for the first time read whole settings") {
    Scratch scratch("settings_together");
    unsigned failed = 0;
    for (unsigned round = 0; round < 10; ++round) {
        const fs::path file = scratch.path() / std::to_string(round) / "settings.cfg";
        failed += launches_that_failed(6, [&] {
            Settings settings;
            std::string error;
            return load_settings(file, kSettings, 3, settings, error) &&
                   settings.values.size() == 3U && settings.warnings.empty();
        });
        CY_CHECK_EQ(files_under(file.parent_path()), (std::vector<std::string>{"settings.cfg"}));
    }
    CY_CHECK_EQ(failed, 0U);
}

CY_TEST_CASE("a packaged launch from a tampered installation does not start") {
    Fixture game("refused");
    game.pack_with(development_secret_key());
    write_file(game.root / "content" / "chunk-0001.cychunk", pattern(1000, 9));
    const LaunchDirectories directories{game.scratch.path() / "d", game.scratch.path() / "c",
                                        game.scratch.path() / "k"};
    char program[] = "game";
    char* argv[] = {program, nullptr};
    Launch launch;
    CY_CHECK_FALSE(start_at(game.root / "bin" / "game", 1, argv, spec(), at(directories), launch));
    CY_CHECK(names(launch.verification(), ProblemKind::Modified, "content/chunk-0001.cychunk"));
    CY_CHECK_FALSE(fs::exists(directories.cache));

    // Content intact, and a library planted beside the executable: still refused.
    Fixture planted("planted");
    planted.pack_with(development_secret_key());
    write_file(planted.root / "bin" / "libplanted.so", "not ours");
    Launch again;
    CY_CHECK_FALSE(
        start_at(planted.root / "bin" / "game", 1, argv, spec(), at(directories), again));
    CY_CHECK(names(again.verification(), ProblemKind::Unlisted, "bin/libplanted.so"));
}

CY_TEST_CASE("settings: a value the game cannot take is a warning, never a refusal") {
    Scratch scratch("settings");
    Settings settings;
    std::string error;
    CY_REQUIRE(load_settings(scratch.path() / "settings.cfg", kSettings, 3, settings, error));
    CY_CHECK(settings.created);
    write_file(scratch.path() / "settings.cfg", "vsync = sometimes\nwindow = 0x720\nnot a line\n");
    CY_REQUIRE(load_settings(scratch.path() / "settings.cfg", kSettings, 3, settings, error));
    std::vector<std::string> flags;
    settings_arguments(kSettings, 3, settings, flags);
    CY_CHECK(flags.empty());
    CY_CHECK_EQ(settings.warnings.size(), 3U);
    CY_CHECK(valid_setting(SettingKind::Size, "1920x1080"));
    CY_CHECK_FALSE(valid_setting(SettingKind::Size, "1920x"));
    CY_CHECK_FALSE(valid_setting(SettingKind::Count, "-3"));
}

CY_TEST_CASE("settings: a percentage is passed on, and `auto` leaves it to the game") {
    constexpr Setting kScale[] = {{"render_scale", "auto", SettingKind::Percent, "--render-scale",
                                   nullptr, "The scale.", 50}};
    Scratch scratch("percent");
    const fs::path file = scratch.path() / "settings.cfg";
    const auto flags = [&](const char* text) {
        Settings settings;
        std::string error;
        if (text != nullptr) {
            write_file(file, text);
        }
        CY_REQUIRE(load_settings(file, kScale, 1, settings, error));
        std::vector<std::string> out;
        settings_arguments(kScale, 1, settings, out);
        CY_CHECK_EQ(settings.warnings.empty(), !out.empty() || text == nullptr);
        return out;
    };
    CY_CHECK(flags(nullptr).empty());
    CY_CHECK(flags("render_scale = 67\n") == std::vector<std::string>{"--render-scale", "67"});
    CY_CHECK(flags("render_scale = most\n").empty());
    // One that is less than can be drawn is not passed on in silence.
    Settings low;
    std::vector<std::string> passed;
    low.values.emplace_back("render_scale", "30");
    settings_arguments(kScale, 1, low, passed);
    CY_CHECK(passed == std::vector<std::string>{"--render-scale", "50"});
    CY_REQUIRE_EQ(low.warnings.size(), 1U);
    CY_CHECK_EQ(low.warnings[0], std::string("render_scale = 30 is less than 50, so it is 50"));
    for (const char* good : {"0", "5", "50", "99", "100", "auto"}) {
        CY_CHECK(valid_setting(SettingKind::Percent, good));
    }
    for (const char* bad : {"", "101", "-1", "050", "6.5", "on"}) {
        CY_CHECK_FALSE(valid_setting(SettingKind::Percent, bad));
    }
}
