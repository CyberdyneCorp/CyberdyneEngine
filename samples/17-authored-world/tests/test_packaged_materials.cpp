// SPDX-License-Identifier: MIT
// A level's material graphs, compiled by the cook and loaded as a game loads them, with no device:
// what is stored is what was compiled, two cooks are the same bytes, and a graph that cannot be
// drawn or shaders that are not whole are refused naming the object and the material.
// smoke.packaged_materials compares the pictures.

#include <cy/test/test.h>

#include <cy/core/memory/system_allocator.h>
#include <cy/core/serialize/record.h>

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#include "material_cook.h"
#include "stored_program.h"
#include "world_cook.h"
#include "world_package.h"

namespace {

namespace files = std::filesystem;
namespace window = cy::sample::editor_window;
using namespace sample::authored;
using cy::u32;
using cy::u8;
using cy::usize;

const std::string kLevel = std::string(CY_TEST_ENGINE_ROOT) + "/samples/17-authored-world/playable";
const std::string kSurfaces = "project/.cy/cooked/surfaces";

[[nodiscard]] cy::Allocator& allocator() noexcept {
    return cy::system_allocator(cy::MemoryDomain::Assets);
}

[[nodiscard]] std::string slurp(const files::path& path) {
    std::string bytes(static_cast<usize>(files::file_size(path)), '\0');
    CY_REQUIRE(std::ifstream(path, std::ios::binary)
                   .read(bytes.data(), static_cast<std::streamsize>(bytes.size()))
                   .good());
    return bytes;
}

void spill(const files::path& path, const std::string& bytes) {
    files::create_directories(path.parent_path());
    CY_REQUIRE((std::ofstream(path, std::ios::binary) << bytes).good());
}

/// `from` in `text` becomes `to`.
void replace(std::string& text, const std::string& from, const std::string& to) {
    usize found = text.find(from);
    CY_REQUIRE(found != std::string::npos);
    for (; found != std::string::npos; found = text.find(from, found + to.size())) {
        text.replace(found, from.size(), to);
    }
}

/// The level's graphs that need shaders.
using Graphs = std::vector<std::string>;
const Graphs kGraphs = {"masonry", "paint", "steel", "beacon"};

/// A copy of the level that a case may change, and a directory to cook it into. Its objects keep
/// the graphs of `kept` and take the flat one for the others, which compiles nothing.
class Level {
public:
    Level(const char* name, const Graphs& kept)
        : root_(files::path(CY_TEST_BINARY_DIR) / "test-materials" / name) {
        files::remove_all(root_);
        files::create_directories(root_ / "level");
        for (const char* part : {"materials", "assets", ".cy", "export", "game", "navigation"}) {
            files::copy(files::path(kLevel) / part, root_ / "level" / part,
                        files::copy_options::recursive);
        }
        for (const std::string& graph : kGraphs) {
            if (std::ranges::find(kept, graph) == kept.end()) {
                rewrite("materials/" + graph + ".cygraph", "materials/signal.cygraph");
            }
        }
    }
    ~Level() {
        std::error_code ignored;
        files::remove_all(root_, ignored);
    }
    Level(const Level&) = delete;
    Level& operator=(const Level&) = delete;

    [[nodiscard]] files::path at(const std::string& name) const { return root_ / name; }
    [[nodiscard]] files::path material(const std::string& name) const {
        return root_ / "level/materials" / (name + ".cygraph");
    }

    /// Change the world's text in the export.
    void rewrite(const std::string& from, const std::string& to) const {
        const files::path path = root_ / "level/export/yard.cyground";
        const std::string bytes = slurp(path);
        cy::serialize::RecordReader reader(
            {reinterpret_cast<const u8*>(bytes.data()), bytes.size()});
        cy::Array<u8> changed(allocator());
        cy::serialize::RecordWriter writer(changed);
        writer.put_u32(reader.take_u32()).put_u32(reader.take_u32());
        std::string world(reader.take_text());
        replace(world, from, to);
        writer.put_text(world);
        for (int part = 1; part < 5; ++part) {
            writer.put_text(reader.take_text());
        }
        CY_REQUIRE(reader.complete());
        spill(path, std::string(reinterpret_cast<const char*>(changed.data()), changed.size()));
    }

    [[nodiscard]] cy::Status cook(const std::string& out, CookReport& report,
                                  std::string& detail) const {
        return cook_world({at("level/export/yard.cyground").string(), at("level").string(),
                           CY_TEST_ENGINE_ROOT, CY_TEST_PLANTS, at(out).string()},
                          report, detail);
    }

    /// Cook expecting a refusal; what it named, and why.
    [[nodiscard]] std::string refused_cook() const {
        CookReport report;
        std::string detail;
        const cy::Status cooked = cook("refused", report, detail);
        CY_REQUIRE_FALSE(cooked.has_value());
        CY_CHECK_FALSE(files::exists(at("refused/world.cypak")));
        files::remove_all(at("refused"));
        return detail + ": " + cooked.error().message;
    }

    [[nodiscard]] std::string refused_load(const std::string& out) const {
        std::string detail;
        const auto loaded = load_package(allocator(), at(out).string(), detail);
        CY_REQUIRE_FALSE(loaded.has_value());
        return detail + ": " + loaded.error().message;
    }

private:
    files::path root_;
};

}  // namespace

#if defined(CY_SHADER_SLANG) && CY_SHADER_SLANG

namespace {

/// Every file below `root`, by its path there.
[[nodiscard]] std::map<std::string, std::string> tree(const files::path& root) {
    std::map<std::string, std::string> out;
    for (const auto& entry : files::recursive_directory_iterator(root)) {
        if (entry.is_regular_file()) {
            out.emplace(files::relative(entry.path(), root).string(), slurp(entry.path()));
        }
    }
    return out;
}

[[nodiscard]] bool contains(const std::string& text, const std::string& part) {
    CY_TEST_INFO(text);
    return text.find(part) != std::string::npos;
}

[[nodiscard]] cy::Span<const u8> bytes_of(const std::string& text) {
    return {reinterpret_cast<const u8*>(text.data()), text.size()};
}

void check_same(const window::SceneProgram& stored, const window::SceneProgram& compiled) {
    CY_CHECK_EQ(stored.has_wind, compiled.has_wind);
    CY_CHECK_EQ(stored.stages.standard_vertex, compiled.stages.standard_vertex);
    CY_REQUIRE_EQ(stored.parameters.size(), compiled.parameters.size());
    for (usize at = 0; at < stored.parameters.size(); ++at) {
        CY_CHECK_EQ(stored.parameters[at].name, compiled.parameters[at].name);
        CY_CHECK(stored.parameters[at].kind == compiled.parameters[at].kind);
        CY_CHECK_EQ(stored.parameters[at].offset, compiled.parameters[at].offset);
        CY_CHECK(stored.parameters[at].value == compiled.parameters[at].value);
    }
    CY_REQUIRE_EQ(stored.textures.size(), compiled.textures.size());
    for (usize at = 0; at < stored.textures.size(); ++at) {
        CY_CHECK_EQ(stored.textures[at].name, compiled.textures[at].name);
        CY_CHECK_EQ(stored.textures[at].asset, compiled.textures[at].asset);
        CY_CHECK_EQ(stored.textures[at].offset, compiled.textures[at].offset);
    }
    for (const auto stage :
         {&window::SceneMaterialArtefacts::depth, &window::SceneMaterialArtefacts::visible,
          &window::SceneMaterialArtefacts::shadow, &window::SceneMaterialArtefacts::fragment}) {
        CY_CHECK(
            std::ranges::equal((stored.stages.*stage).bytes(), (compiled.stages.*stage).bytes()));
    }
}

[[nodiscard]] window::SceneProgram compiled(const std::string& source) {
    auto program =
        window::compile_scene_program({source, {}, cy::shader::Target::SpirV}, allocator());
    CY_TEST_INFO((program ? "" : program.error().message));
    CY_REQUIRE(program.has_value());
    return std::move(*program);
}

[[nodiscard]] std::string stored(const std::string& source, const window::SceneProgram& program) {
    cy::Array<u8> bytes(allocator());
    CY_REQUIRE(window::write_stored_program(source, program, bytes).has_value());
    return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

/// Lifted by the wind, so all four stages and the wind field are in it.
constexpr const char* kWindy = R"(cygraph 1
graph "windy" version 1
capability
deterministic true
node 1 "material.constant" v1 {
    prop "type" : "name" = "float3"
    prop "value" : "vec4" = (0.2, 0.4, 0.1, 0, 0)
}
node 2 "material.constant" v1 {
    prop "type" : "name" = "float"
    prop "value" : "vec4" = (1, 0, 0, 0, 0)
}
node 3 "material.diffuse" v1 {
}
node 4 "material.output" v1 {
}
node 5 "material.field" v1 {
    prop "symbol" : "name" = "wind"
    prop "type" : "name" = "float3"
}
node 6 "material.vertex_output" v1 {
}
link 1 "out" -> 3 "colour"
link 2 "out" -> 4 "opacity"
link 3 "out" -> 4 "surface"
link 5 "out" -> 6 "offset"
)";

}  // namespace

CY_TEST_CASE("the game holds the shaders the cook compiled, one for each distinct graph") {
    const Level level("same", kGraphs);
    CookReport report;
    std::string detail;
    const cy::Status cooked = level.cook("out", report, detail);
    CY_TEST_INFO(detail);
    CY_REQUIRE(cooked.has_value());
    // Seven objects use masonry and paint; signal is one constant colour and needs no shader.
    CY_CHECK_EQ(report.graphs_compiled, 4U);
    CY_CHECK_EQ(tree(level.at("out/" + kSurfaces)).size(), 4U);
    CY_CHECK(load_package(allocator(), level.at("out").string(), detail).has_value());
    // An image, overrides and a clock between them.
    for (const std::string name : {"masonry", "beacon"}) {
        CY_TEST_INFO(name);
        const std::string text = slurp(level.at("out/project/materials/" + name + ".cygraph"));
        CY_CHECK(text == slurp(level.material(name)));
        const auto loaded =
            window::load_stored_program(text, level.at("out/project").string(), allocator());
        CY_REQUIRE(loaded.has_value());
        check_same(*loaded, compiled(text));
    }
}

CY_TEST_CASE("a graph moved by the wind is stored with its four stages") {
    const window::SceneProgram program = compiled(kWindy);
    CY_CHECK(program.has_wind);
    CY_CHECK_FALSE(program.stages.standard_vertex);
    const std::string bytes = stored(kWindy, program);
    const auto loaded = window::read_stored_program(kWindy, bytes_of(bytes), allocator());
    CY_REQUIRE(loaded.has_value());
    check_same(*loaded, program);
}

CY_TEST_CASE("a level cooked twice is the same bytes in every file") {
    const Level level("twice", {"masonry", "paint"});
    CookReport report;
    std::string detail;
    CY_REQUIRE(level.cook("a", report, detail).has_value());
    CY_REQUIRE(level.cook("b", report, detail).has_value());
    CY_CHECK(tree(level.at("a")) == tree(level.at("b")));
}

CY_TEST_CASE("two files that say the same graph are compiled once") {
    const Level level("shared", {"steel", "beacon"});
    files::copy_file(level.material("steel"), level.material("beacon"),
                     files::copy_options::overwrite_existing);
    CookReport report;
    std::string detail;
    CY_REQUIRE(level.cook("out", report, detail).has_value());
    CY_CHECK_EQ(report.graphs_compiled, 1U);
    CY_CHECK(files::exists(level.at("out/project/materials/beacon.cygraph")));
}

CY_TEST_CASE("a graph the viewport refuses is refused when packaging, by object and material") {
    const Level level("undrawable", {"masonry", "steel"});
    const std::string steel = slurp(level.material("steel"));
    std::string clear = steel;
    // Its last constant is the opacity.
    replace(clear, "(1, 0, 0, 0, 0)", "(0.5, 0, 0, 0, 0)");
    spill(level.material("steel"), clear);
    std::string told = level.refused_cook();
    CY_CHECK(told.starts_with("'Gate', materials/steel.cygraph"));
    CY_CHECK(contains(told, "opacity is not a constant 1"));

    spill(level.material("steel"), "cygraph 1\nnot a graph\n");
    CY_CHECK(level.refused_cook().starts_with("'Gate', materials/steel.cygraph"));

    files::remove(level.material("steel"));
    CY_CHECK(level.refused_cook().starts_with("'Gate', materials/steel.cygraph"));
    spill(level.material("steel"), steel);

    files::remove_all(level.at("level/.cy/cooked"));
    told = level.refused_cook();
    CY_CHECK(told.starts_with("'LeftWall', materials/masonry.cygraph"));
    CY_CHECK(contains(told, "8b4a9e2d7e45499a188cb311c2b6d6fd.cyasset"));

    level.rewrite("materials/steel.cygraph", "../steel.cygraph");
    CY_CHECK(contains(level.refused_cook(), "outside the project"));
}

CY_TEST_CASE("shaders that are missing, damaged or of another version are refused by name") {
    const Level level("damaged", {"paint", "steel"});
    CookReport report;
    std::string detail;
    CY_REQUIRE(level.cook("out", report, detail).has_value());
    const std::string source = slurp(level.material("steel"));
    const files::path path = level.at("out/project/" + window::stored_program_path(source));
    const std::string whole = slurp(path);
    const auto refused_with = [&](const std::string& bytes) {
        spill(path, bytes);
        const std::string told = level.refused_load("out");
        CY_TEST_INFO(told);
        CY_CHECK(told.starts_with("'Gate', materials/steel.cygraph"));
        return told;
    };
    for (usize at = 0; at < whole.size(); at += (whole.size() / 24) + 1) {
        std::string altered = whole;
        altered[at] = static_cast<char>(altered[at] ^ 0x10);
        (void)refused_with(altered);
    }
    CY_CHECK(contains(refused_with(whole.substr(0, whole.size() / 2)), "damaged"));
    CY_CHECK(contains(refused_with(""), "not in this format"));
    CY_CHECK(contains(refused_with("PNG" + whole), "not in this format"));
    std::string older = whole;
    older[4] = 0;
    CY_CHECK(contains(refused_with(older), "another version"));
    std::string elsewhere = whole;
    const usize sources = elsewhere.find(window::scene_shader_sources());
    CY_REQUIRE(sources != std::string::npos);
    elsewhere[sources] = elsewhere[sources] == '0' ? '1' : '0';
    CY_CHECK(contains(refused_with(elsewhere), "other shader sources"));
    const std::string other = slurp(
        level.at("out/project/" + window::stored_program_path(slurp(level.material("paint")))));
    CY_CHECK(contains(refused_with(other), "another graph's"));
    files::remove(path);
    CY_CHECK(level.refused_load("out").starts_with("'Gate', materials/steel.cygraph"));
    spill(path, whole);
    CY_CHECK(load_package(allocator(), level.at("out").string(), detail).has_value());

    // An edited graph has no shaders, and is not drawn with the old ones.
    spill(level.at("out/project/materials/steel.cygraph"), source + "\n");
    CY_CHECK(contains(level.refused_load("out"), "holds no shaders"));
}

CY_TEST_CASE("a value outside the material block is refused") {
    window::SceneProgram program = compiled(slurp(kLevel + "/materials/paint.cygraph"));
    CY_REQUIRE_FALSE(program.parameters.empty());
    program.parameters.back().offset = cy::rendering::kMaterialBlockBytes;
    const std::string beyond = stored("graph", program);
    CY_CHECK_FALSE(window::read_stored_program("graph", bytes_of(beyond), allocator()).has_value());
    program.parameters.back().offset = 0;
    program.textures.push_back({"image", "", cy::rendering::kMaterialBlockBytes - 2});
    const std::string across = stored("graph", program);
    CY_CHECK_FALSE(window::read_stored_program("graph", bytes_of(across), allocator()).has_value());
}

CY_TEST_CASE("a terrain layer takes a graph's colour and needs no shader") {
    const Level level("layer", {"steel"});
    level.rewrite("engine:ground/rock", "materials/masonry.cygraph");
    CookReport report;
    std::string detail;
    CY_REQUIRE(level.cook("out", report, detail).has_value());
    CY_CHECK_EQ(report.graphs_compiled, 1U);
    CY_CHECK(files::exists(level.at("out/project/materials/masonry.cygraph")));
    CY_CHECK(load_package(allocator(), level.at("out").string(), detail).has_value());
}

#else

CY_TEST_CASE("a cook without a compiler refuses the level before it writes anything") {
    const Level level("none", kGraphs);
    CookReport report;
    std::string detail;
    CY_CHECK_FALSE(level.cook("out", report, detail).has_value());
    CY_CHECK(report.needs_compiler);
    CY_CHECK(detail.starts_with("'"));
    CY_CHECK_FALSE(files::exists(level.at("out")));
}

#endif
