// SPDX-License-Identifier: MIT
// The sample's world cooked and loaded as a game loads it: the plants the editor's evaluation
// placed are the plants the game holds, two cooks are the same bytes, and a world, a file or a
// package that is not whole is refused by name.

#include <cy/test/test.h>

#include <cy/core/memory/system_allocator.h>
#include <cy/core/serialize/record.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "world_cook.h"
#include "world_package.h"

namespace {

namespace files = std::filesystem;
using namespace sample::authored;
using cy::u32;
using cy::u8;
using cy::usize;

const std::string kProject =
    std::string(CY_TEST_ENGINE_ROOT) + "/samples/17-authored-world/project";
const std::string kExport = kProject + "/export/wood.cyground";
/// The level with a baked navigation mesh.
const std::string kLevel = std::string(CY_TEST_ENGINE_ROOT) + "/samples/17-authored-world/playable";

[[nodiscard]] cy::Allocator& allocator() noexcept {
    return cy::system_allocator(cy::MemoryDomain::Assets);
}

/// An empty directory of the case's own, removed with it.
class Folder {
public:
    explicit Folder(const char* name)
        : path_(files::path(CY_TEST_BINARY_DIR) / "test-worlds" / name) {
        files::remove_all(path_);
        files::create_directories(path_);
    }
    ~Folder() {
        std::error_code ignored;
        files::remove_all(path_, ignored);
    }
    Folder(const Folder&) = delete;
    Folder& operator=(const Folder&) = delete;

    [[nodiscard]] std::string at(const std::string& name) const { return (path_ / name).string(); }

private:
    files::path path_;
};

[[nodiscard]] std::string slurp(const std::string& path) {
    std::string bytes(static_cast<usize>(files::file_size(path)), '\0');
    CY_REQUIRE(std::ifstream(path, std::ios::binary)
                   .read(bytes.data(), static_cast<std::streamsize>(bytes.size()))
                   .good());
    return bytes;
}

void spill(const std::string& path, const std::string& bytes) {
    CY_REQUIRE((std::ofstream(path, std::ios::binary) << bytes).good());
}

[[nodiscard]] CookRequest request(const std::string& out, const std::string& source = kExport) {
    // The ground's compression has its own cases, in test_ground_images.cpp. Here it would be
    // most of every case, and say nothing about the package.
    return {source,
            kProject,
            CY_TEST_ENGINE_ROOT,
            CY_TEST_PLANTS,
            out,
            false,
            (files::path(CY_TEST_BINARY_DIR) / "kept-ground").string()};
}

/// The export's five parts, so a case can change one and write it back whole.
struct Parts {
    std::vector<std::string> texts;

    explicit Parts(const std::string& from = kExport) {
        const std::string bytes = slurp(from);
        cy::serialize::RecordReader reader(
            {reinterpret_cast<const u8*>(bytes.data()), bytes.size()});
        (void)reader.take_u32();
        (void)reader.take_u32();
        for (int part = 0; part < 5; ++part) {
            texts.emplace_back(reader.take_text());
        }
        CY_REQUIRE(reader.complete());
    }

    /// Every `from` of part `index` becomes `to`.
    Parts& replace(usize index, const std::string& from, const std::string& to) {
        std::string& text = texts[index];
        usize found = text.find(from);
        CY_REQUIRE(found != std::string::npos);
        for (; found != std::string::npos; found = text.find(from, found + to.size())) {
            text.replace(found, from.size(), to);
        }
        return *this;
    }

    void write(const std::string& path) const {
        cy::Array<u8> bytes(allocator());
        cy::serialize::RecordWriter writer(bytes);
        writer.put_u32(0x5847'5943).put_u32(1);
        for (const std::string& text : texts) {
            writer.put_text(text);
        }
        CY_REQUIRE(writer.status().has_value());
        spill(path, std::string(reinterpret_cast<const char*>(bytes.data()), bytes.size()));
    }
};

/// Cooks `source` expecting a refusal, and returns what it named.
[[nodiscard]] std::string refused_cook(const Folder& folder, const std::string& source,
                                       cy::ErrorCode why) {
    CookReport report;
    std::string detail;
    const cy::Status cooked = cook_world(request(folder.at("out"), source), report, detail);
    CY_REQUIRE_FALSE(cooked.has_value());
    CY_CHECK_EQ(static_cast<int>(cooked.error().code), static_cast<int>(why));
    CY_CHECK_FALSE(files::exists(folder.at("out/world.cypak")));
    return detail;
}

[[nodiscard]] std::string refused_load(const std::string& directory) {
    std::string detail;
    CY_CHECK_FALSE(load_package(allocator(), directory, detail).has_value());
    return detail;
}

constexpr const char* kColdTable =
    "LUT_3D_SIZE 2\n0 0 0\n1 0 0\n0 1 0\n1 1 0\n0 0 1\n1 0 1\n0 1 1\n1 1 1\n";

/// A project of its own with a look and a table, and the sample's world coloured by one of them.
struct Look {
    explicit Look(const char* name) : folder(name) {
        files::copy(kProject, folder.at("project"), files::copy_options::recursive);
        files::create_directories(folder.at("project/looks/tables"));
    }

    /// Cook the world with this file for its colours: nothing, or what the cook says is wrong.
    [[nodiscard]] std::string cook(const std::string& name) const {
        files::remove_all(folder.at("out"));
        Parts changed;
        std::string& world = changed.texts[0];
        // The numbers of a file have no gaps.
        const auto count = [&world](std::string_view of, usize end) {
            usize found = 0;
            for (usize at = world.find(of); at < end; at = world.find(of, at + 1)) {
                ++found;
            }
            return std::to_string(found);
        };
        const usize nodes = world.find("\nnode ");
        const std::string type = std::to_string(std::stoul(count("\ntype ", nodes)) + 1U);
        const std::string field = std::to_string(std::stoul(count("\n  field ", nodes)) + 1U);
        world += "node " + count("\nnode ", world.size()) +
                 " - \"test\" \"Colours\"\n  component " + type + "\n    field " + field + " \"" +
                 name + "\"\n";
        world.insert(nodes + 1, "type " + type + " runtime \"ColourGrading\"\n  field " + field +
                                    " text \"look\" \"\"\n");
        changed.write(source);
        CookRequest own = request(folder.at("out"), source);
        own.project = folder.at("project");
        CookReport report;
        std::string detail;
        const cy::Status cooked = cook_world(own, report, detail);
        return cooked ? std::string() : detail;
    }

    Folder folder;
    std::string file = folder.at("project/looks/night.cygrade");
    std::string table = folder.at("project/looks/tables/cold.cube");
    std::string source = folder.at("changed.cyground");
};

}  // namespace

CY_TEST_CASE("the game holds the plants the editor's evaluation placed") {
    const Folder folder("same");
    CookReport report;
    std::string detail;
    CY_REQUIRE(cook_world(request(folder.at("out")), report, detail).has_value());
    CY_CHECK_GT(report.plants, 100U);
    CY_CHECK_GT(report.grass_patches, 1000U);
    CY_CHECK_EQ(report.species, 5U);

    const auto loaded = load_package(allocator(), folder.at("out"), detail);
    CY_REQUIRE(loaded.has_value());
    const AuthoredWorld& world = **loaded;
    CY_CHECK_EQ(world.foliage.painted.plant_count(), report.plants);
    CY_CHECK(describe_placements(world.foliage.painted, world.foliage.keys.span()) ==
             report.placements);
    CY_CHECK_EQ(world.files.size(), usize{report.files});
    CY_CHECK(std::ranges::is_sorted(world.files));
}

// The clouds are shaped by their node's identity, which follows from the world's path: under a path
// of its own the game drew another sky than the editor.
CY_TEST_CASE("the game's nodes are the editor's nodes") {
    const Folder folder("identities");
    CookReport report;
    std::string detail;
    CY_REQUIRE(cook_world(request(folder.at("out")), report, detail).has_value());
    const auto loaded = load_package(allocator(), folder.at("out"), detail);
    CY_REQUIRE(loaded.has_value());
    namespace ser = cy::scene::serialization;
    ser::World opened(allocator());
    CY_REQUIRE(
        ser::read_world(slurp(kProject + "/worlds/wood.cyworld"), "worlds/wood.cyworld", opened)
            .has_value());
    const auto& ours = (**loaded).world.nodes();
    const auto& theirs = opened.nodes();
    CY_REQUIRE_EQ(ours.size(), theirs.size());
    for (usize at = 0; at < ours.size(); ++at) {
        CY_CHECK_EQ(ours[at].identity, theirs[at].identity);
    }
}

CY_TEST_CASE("cooking a world twice gives the same bytes") {
    const Folder folder("twice");
    CookReport report;
    std::string detail;
    CY_REQUIRE(cook_world(request(folder.at("a")), report, detail).has_value());
    // The second makes the ground's images itself, and not from what the first kept.
    CookRequest anew = request(folder.at("b"));
    anew.kept_ground.clear();
    CY_REQUIRE(cook_world(anew, report, detail).has_value());
    CY_CHECK(slurp(folder.at("a/world.cypak")) == slurp(folder.at("b/world.cypak")));
}

CY_TEST_CASE("only the ground images the world uses are carried") {
    const Folder folder("images");
    CookReport report;
    std::string detail;
    CY_REQUIRE(cook_world(request(folder.at("out")), report, detail).has_value());
    const std::string carried = folder.at("out/content/terrain/textures/dirt_albedo.png");
    CY_CHECK(files::exists(carried + ".cylayer"));
    // Its source is not: a game has nothing to decode it with.
    CY_CHECK_FALSE(files::exists(carried));
    CY_CHECK_FALSE(
        files::exists(folder.at("out/content/terrain/textures/sand_albedo.png.cylayer")));
}

CY_TEST_CASE("a file beside the package that is missing or altered is refused by name") {
    const Folder folder("beside");
    CookReport report;
    std::string detail;
    CY_REQUIRE(cook_world(request(folder.at("out")), report, detail).has_value());
    for (const std::string file : {"content/terrain/textures/materials.txt",
                                   "content/terrain/textures/dirt_albedo.png.cylayer"}) {
        CY_TEST_INFO(file);
        const std::string path = folder.at("out/" + file);
        const std::string whole = slurp(path);
        std::string altered = whole;
        altered[altered.size() / 2] = static_cast<char>(altered[altered.size() / 2] ^ 1);
        spill(path, altered);
        CY_CHECK(refused_load(folder.at("out")).ends_with(file));
        files::remove(path);
        CY_CHECK(refused_load(folder.at("out")).ends_with(file));
        spill(path, whole);
    }
    files::remove(folder.at("out/vegetation.cyplants"));
    CY_CHECK(refused_load(folder.at("out")).ends_with("vegetation.cyplants"));
}

CY_TEST_CASE("a package that is missing, cut short or altered is refused by name") {
    const Folder folder("package");
    CY_CHECK(refused_load(folder.at(".")).ends_with("world.cypak"));
    CookReport report;
    std::string detail;
    CY_REQUIRE(cook_world(request(folder.at("out")), report, detail).has_value());
    const std::string path = folder.at("out/world.cypak");
    const std::string whole = slurp(path);
    // Nothing beside it is read before the package is found good.
    files::remove(folder.at("out/vegetation.cyplants"));
    for (usize part = 1; part < 16; ++part) {
        spill(path, whole.substr(0, whole.size() * part / 16));
        CY_CHECK(refused_load(folder.at("out")).ends_with("world.cypak"));
    }
}

namespace {
/// A package with one byte altered, for every other one of the bytes tried, from the `first` of
/// them on.
void alter_every_other_byte(const char* name, usize first) {
    constexpr usize kApart = 997;
    const Folder folder(name);
    CookReport report;
    std::string detail;
    CY_REQUIRE(cook_world(request(folder.at("out")), report, detail).has_value());
    // The same world beside a small plant file: every load reads and checks the whole of it.
    files::create_directories(folder.at("small"));
    spill(folder.at("small/vegetation.cyplants"), "plants");
    const Parts parts;
    {
        const auto cooked = load_package(allocator(), folder.at("out"), detail);
        CY_REQUIRE(cooked.has_value());
        const AuthoredWorld& world = **cooked;
        CY_REQUIRE(write_package(folder.at("small"), {parts.texts[4], parts.texts[0]},
                                 world.ground.region, world.ground.snapshot, world.foliage.painted,
                                 world.foliage.keys.span(), {"vegetation.cyplants"}, detail)
                       .has_value());
    }
    const auto ground_of = [](const AuthoredWorld& world) {
        cy::Array<u8> bytes(allocator());
        CY_REQUIRE(cy::terrain::write_region(world.ground.region, world.ground.snapshot, bytes)
                       .has_value());
        return std::string(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    };
    const auto intact = load_package(allocator(), folder.at("small"), detail);
    CY_REQUIRE(intact.has_value());
    const std::string ground = ground_of(**intact);

    const std::string path = folder.at("small/world.cypak");
    const std::string whole = slurp(path);
    u32 refused = 0;
    u32 loads = 0;
    for (usize at = first * kApart; at < whole.size(); at += 2 * kApart) {
        CY_TEST_INFO(at);
        std::string altered = whole;
        altered[at] = static_cast<char>(altered[at] ^ 0x10);
        spill(path, altered);
        const auto loaded = load_package(allocator(), folder.at("small"), detail);
        ++loads;
        if (!loaded) {
            ++refused;
            CY_CHECK(detail.ends_with("world.cypak"));
            continue;
        }
        // The container has bytes that carry nothing: padding between entries.
        CY_CHECK(describe_placements((*loaded)->foliage.painted, (*loaded)->foliage.keys.span()) ==
                 report.placements);
        CY_CHECK(ground_of(**loaded) == ground);
    }
    CY_CHECK_GT(refused * 10, loads * 9);
}
}  // namespace

// Two cases, because every byte tried is a load: together they are past a debug build's time.
CY_TEST_CASE("a package with any byte altered is refused or is the same world") {
    alter_every_other_byte("altered", 0);
}

CY_TEST_CASE("a package with any byte altered is refused or is the same world, the bytes between") {
    alter_every_other_byte("altered-between", 1);
}

CY_TEST_CASE("an export that is not whole is refused") {
    const Folder folder("export");
    const std::string whole = slurp(kExport);
    const std::string cut = folder.at("cut.cyground");
    for (usize part = 0; part < 32; ++part) {
        spill(cut, whole.substr(0, whole.size() * part / 32));
        CY_CHECK_EQ(refused_cook(folder, cut, cy::ErrorCode::InvalidArgument), cut);
    }
    spill(cut, whole + "x");
    CY_CHECK_EQ(refused_cook(folder, cut, cy::ErrorCode::InvalidArgument), cut);
    CY_CHECK_EQ(refused_cook(folder, folder.at("absent.cyground"), cy::ErrorCode::NotFound),
                folder.at("absent.cyground"));
}

CY_TEST_CASE("what a game cannot draw is refused by the object's name") {
    const Folder folder("cannot");
    const std::string source = folder.at("changed.cyground");
    Parts().replace(0, "\"engine:ground/rock\"", "\"materials/moss.cygraph\"").write(source);
    CY_CHECK(refused_cook(folder, source, cy::ErrorCode::NotFound)
                 .starts_with("'Rock', materials/moss.cygraph"));
    files::remove_all(folder.at("out"));

    Parts().replace(0, "\"engine:ground/rock\"", "\"engine:ground/lava\"").write(source);
    const std::string missing = refused_cook(folder, source, cy::ErrorCode::NotFound);
    CY_CHECK(missing.starts_with("'Rock'"));
    CY_CHECK(missing.ends_with("lava_albedo.png"));
    files::remove_all(folder.at("out"));

    // "fern" is not a cooked plant once it is called something else, in the same number of letters.
    Parts().replace(2, "fern", "weed").write(source);
    CY_CHECK_EQ(refused_cook(folder, source, cy::ErrorCode::NotFound), "weed");
}

namespace {

/// The playable level, whose guard walks baked navigation, cooked after a change to it.
struct Level {
    explicit Level(const char* name) : folder(name) {
        // The graph of one colour in place of the others, so that no case compiles shaders.
        for (const char* graph : {"masonry", "paint", "steel", "beacon"}) {
            parts.replace(0, std::string("materials/") + graph + ".cygraph",
                          "materials/signal.cygraph");
        }
    }
    /// What the cook refused, or nothing.
    [[nodiscard]] std::string cook(const Parts& changed) {
        const std::string source = folder.at("changed.cyground");
        changed.write(source);
        CookRequest level = request(folder.at("out"), source);
        level.project = kLevel;
        CookReport report;
        const cy::Status cooked = cook_world(level, report, detail);
        return cooked ? std::string() : detail + ": " + cooked.error().message;
    }

    Folder folder;
    std::string baked =
        files::directory_iterator(kLevel + "/navigation")->path().filename().string();
    Parts parts{kLevel + "/export/yard.cyground"};
    std::string detail;
};

}  // namespace

CY_TEST_CASE("a level's baked navigation is carried, and refused once a wall moved") {
    Level level("navigation");
    const std::string whole = level.cook(level.parts);
    CY_CHECK_EQ(whole, std::string());
    if (!whole.empty()) {
        return;  // There is nothing below to read, and reading it would end the suite.
    }
    CY_CHECK(slurp(level.folder.at("out/project/navigation/" + level.baked)) ==
             slurp(kLevel + "/navigation/" + level.baked));
    files::remove_all(level.folder.at("out"));

    // The guard's wall a metre further east than when the mesh was baked.
    const std::string moved =
        level.cook(Parts(level.parts).replace(0, " 31.3 1 14\n", " 32.3 1 14\n"));
    CY_CHECK(moved.starts_with("navigation world 1: "));
    CY_CHECK(moved.find("stale") != std::string::npos);
    files::remove_all(level.folder.at("out"));
}

CY_TEST_CASE("a level's baked navigation is refused by its number for other trees, or none") {
    Level level("navigation-trees");
    // Trees that stand elsewhere, and grass, which stops nobody.
    const auto coordinate = [](float value) {
        return std::string(reinterpret_cast<const char*>(&value), sizeof value);
    };
    const std::string trees =
        level.cook(Parts(level.parts).replace(2, coordinate(0.37F), coordinate(0.97F)));
    CY_CHECK(trees.starts_with("navigation world 1: "));
    CY_CHECK(trees.find("stale") != std::string::npos);
    files::remove_all(level.folder.at("out"));
    CY_CHECK_EQ(level.cook(Parts(level.parts).replace(2, coordinate(0.3F), coordinate(0.31F))),
                std::string());
    files::remove_all(level.folder.at("out"));

    // The file's name is the identity the world records, there as a signed number.
    const auto identity = static_cast<cy::i64>(std::stoull(level.baked, nullptr, 16));
    const std::string never =
        level.cook(Parts(level.parts).replace(0, " " + std::to_string(identity) + "\n", " 0\n"));
    CY_CHECK(never.starts_with("navigation world 1"));
    CY_CHECK(never.find("never") != std::string::npos);
}

CY_TEST_CASE("a reference that leaves the project copies nothing out of the output") {
    const Folder folder("outside");
    const std::string source = folder.at("changed.cyground");
    files::create_directories(folder.at("project"));
    spill(folder.at("secret.png"), "not the project's");
    Parts().replace(0, "\"engine:ground/rock\"", "\"../secret.png\"").write(source);
    CookRequest leaves = request(folder.at("out"), source);
    leaves.project = folder.at("project");
    CookReport report;
    std::string detail;
    CY_CHECK_FALSE(cook_world(leaves, report, detail).has_value());
    CY_CHECK(detail.starts_with("'Rock'"));
    CY_CHECK_FALSE(files::exists(folder.at("out/secret.png")));
}

CY_TEST_CASE("the look of a world's colours is carried with its table") {
    const Look look("look");
    spill(look.table, kColdTable);
    spill(look.file, "cygrade 1\ngain 0.8 0.9 1.1\ncube tables/cold.cube\n");
    CY_CHECK_EQ(look.cook("looks/night.cygrade"), "");
    CY_CHECK_EQ(slurp(look.folder.at("out/project/looks/night.cygrade")), slurp(look.file));
    CY_CHECK_EQ(slurp(look.folder.at("out/project/looks/tables/cold.cube")), slurp(look.table));
    CY_CHECK_EQ(look.cook("looks/tables/cold.cube"), "");
    CY_CHECK_FALSE(files::exists(look.folder.at("out/project/looks/night.cygrade")));
}

CY_TEST_CASE("the look of a world's colours is refused when it is wrong") {
    const Look look("look-refused");
    spill(look.file, "cygrade 1\ngain 0.8 0.9 1.1\ncube tables/cold.cube\n");
    CY_CHECK_EQ(look.cook("looks/night.cygrade"), "'Colours', looks/night.cygrade");
    spill(look.table, kColdTable);
    CY_CHECK_EQ(look.cook("looks/day.cygrade"), "'Colours', looks/day.cygrade");
    CY_CHECK_EQ(look.cook("../project/looks/night.cygrade"),
                "'Colours', ../project/looks/night.cygrade");
    // A table that is there and is not the project's.
    spill(look.folder.at("outside.cube"), kColdTable);
    spill(look.file, "cygrade 1\ncube ../../outside.cube\n");
    CY_CHECK_EQ(look.cook("looks/night.cygrade"), "'Colours', looks/night.cygrade");
    CY_CHECK_FALSE(files::exists(look.folder.at("out/outside.cube")));
    spill(look.file, "cygrade 1\nsaturaton 1.2\n");
    CY_CHECK_EQ(look.cook("looks/night.cygrade"), "'Colours', looks/night.cygrade");
}

CY_TEST_CASE("the output is a directory of the cook's own") {
    const Folder folder("own");
    files::create_directories(folder.at("out"));
    spill(folder.at("out/mine.txt"), "a file somebody kept here");
    CY_CHECK_EQ(refused_cook(folder, kExport, cy::ErrorCode::InvalidArgument), folder.at("out"));
    CY_CHECK_EQ(slurp(folder.at("out/mine.txt")), "a file somebody kept here");
}

CY_TEST_CASE("a project's own input is carried, checked, and refused by name when it is wrong") {
    const Folder folder("input");
    files::copy(kProject, folder.at("project"), files::copy_options::recursive);
    CookRequest own = request(folder.at("out"));
    own.project = folder.at("project");
    files::create_directories(folder.at("project/game/input"));
    const std::string map = folder.at("project/game/input/actions.cyinput");
    const std::string text =
        "cyinput 1\nidentity actions.cyinput-ids\naction wave Digital\ncontext gameplay\n"
        "binding wave Simple\n  control keyboard/1\n";
    spill(map, text);
    spill(folder.at("project/game/input/actions.cyinput-ids"),
          "cyinput-identity 1\nnext 2\naction 1 wave\n");
    CookReport report;
    std::string detail;
    CY_REQUIRE(cook_world(own, report, detail).has_value());
    const auto loaded = load_package(allocator(), folder.at("out"), detail);
    CY_REQUIRE(loaded.has_value());
    CY_CHECK_EQ(std::ranges::count((*loaded)->files, "input.cytables"), 1);
    // The game holds the tables, and no text to read.
    CY_CHECK(slurp(folder.at("out/input.cytables")).find("keyboard") == std::string::npos);

    const std::string tables = folder.at("out/input.cytables");
    const std::string whole = slurp(tables);
    spill(tables, whole.substr(0, whole.size() - 1));
    CY_CHECK(refused_load(folder.at("out")).ends_with("input.cytables"));
    files::remove(tables);
    CY_CHECK(refused_load(folder.at("out")).ends_with("input.cytables"));

    files::remove_all(folder.at("out"));
    spill(map, text + "  control keyboard/hyper\n");
    CY_CHECK_FALSE(cook_world(own, report, detail).has_value());
    CY_CHECK_EQ(detail, "game/input/actions.cyinput:7");
}
