// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_AUTHORED_LEVEL_COPY_H
#define CY_SAMPLE_AUTHORED_LEVEL_COPY_H
// A copy of samples/17-authored-world/playable that a case may break, cook and load.

#include <cy/core/memory/system_allocator.h>
#include <cy/core/serialize/record.h>
#include <cy/test/test.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "world_cook.h"
#include "world_package.h"

namespace sample::authored::testing {

namespace files = std::filesystem;
using cy::u32;
using cy::u8;
using cy::usize;

inline const std::string kLevel =
    std::string(CY_TEST_ENGINE_ROOT) + "/samples/17-authored-world/playable";

[[nodiscard]] inline cy::Allocator& allocator() noexcept {
    return cy::system_allocator(cy::MemoryDomain::Assets);
}

[[nodiscard]] inline std::string slurp(const files::path& path) {
    std::string bytes(static_cast<usize>(files::file_size(path)), '\0');
    CY_REQUIRE(std::ifstream(path, std::ios::binary)
                   .read(bytes.data(), static_cast<std::streamsize>(bytes.size()))
                   .good());
    return bytes;
}

inline void spill(const files::path& path, const std::string& bytes) {
    files::create_directories(path.parent_path());
    CY_REQUIRE((std::ofstream(path, std::ios::binary) << bytes).good());
}

/// `from` in `text` becomes `to`.
inline void replace(std::string& text, const std::string& from, const std::string& to) {
    usize found = text.find(from);
    CY_REQUIRE(found != std::string::npos);
    for (; found != std::string::npos; found = text.find(from, found + to.size())) {
        text.replace(found, from.size(), to);
    }
}

/// The level's graphs that need shaders.
using Graphs = std::vector<std::string>;
inline const Graphs kGraphs = {"masonry", "paint", "steel", "beacon"};

/// A copy of the level that a case may change, and a directory to cook it into. Its objects keep
/// the graphs of `kept` and take the flat one for the others, which compiles nothing.
class Level {
public:
    Level(const char* name, const Graphs& kept)
        : root_(files::path(CY_TEST_BINARY_DIR) / "test-levels" / name) {
        files::remove_all(root_);
        files::create_directories(root_ / "level");
        for (const char* part : {"materials", "effects", "assets", ".cy", "characters", "export",
                                 "game", "navigation"}) {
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
        change([&](std::string& world) { replace(world, from, to); });
    }
    /// Add to it a component's type and nodes that have one, each `{node, fields}`, whose lines
    /// say `@1` for the type's first field and so on.
    void add(const std::string& type, const std::string& fields,
             const std::vector<std::pair<std::string, std::string>>& nodes) const {
        change([&](std::string& world) {
            const auto next = [&world](const std::string& what) {
                u32 most = 0;
                for (usize at = world.find("\n" + what); at != std::string::npos;
                     at = world.find("\n" + what, at + 1)) {
                    const auto number = std::stoul(world.substr(at + 1 + what.size(), 9));
                    most = std::max(most, static_cast<u32>(number) + 1);
                }
                return most;
            };
            const u32 kind = next("type ");
            const u32 first = next("  field ");
            const auto numbered = [first](std::string text) {
                for (u32 lane = 1; text.find('@') != std::string::npos; ++lane) {
                    replace(text, "@" + std::to_string(lane), std::to_string(first + lane - 1));
                }
                return text;
            };
            u32 node = next("node ");
            std::string told;
            for (const auto& [name, values] : nodes) {
                told += "node " + std::to_string(node++) + " - \"\" \"" + name +
                        "\"\n  component " + std::to_string(kind) + "\n" + numbered(values);
            }
            world.insert(world.find("\nnode ") + 1, "type " + std::to_string(kind) + " runtime \"" +
                                                        type + "\"\n" + numbered(fields));
            world += told;
        });
    }
    template <class Change>
    void change(const Change& make) const {
        const files::path path = root_ / "level/export/yard.cyground";
        const std::string bytes = slurp(path);
        cy::serialize::RecordReader reader(
            {reinterpret_cast<const u8*>(bytes.data()), bytes.size()});
        cy::Array<u8> changed(allocator());
        cy::serialize::RecordWriter writer(changed);
        writer.put_u32(reader.take_u32()).put_u32(reader.take_u32());
        std::string world(reader.take_text());
        make(world);
        writer.put_text(world);
        for (int part = 1; part < 5; ++part) {
            writer.put_text(reader.take_text());
        }
        CY_REQUIRE(reader.complete());
        spill(path, std::string(reinterpret_cast<const char*>(changed.data()), changed.size()));
    }

    [[nodiscard]] cy::Status cook(const std::string& out, CookReport& report,
                                  std::string& detail) const {
        // The ground's compression has its own cases, in test_ground_images.cpp.
        CookRequest request;
        request.source = at("level/export/yard.cyground").string();
        request.project = at("level").string();
        request.engine = CY_TEST_ENGINE_ROOT;
        request.plants = CY_TEST_PLANTS;
        request.out = at(out).string();
        request.compress_ground = false;
        request.kept_ground = (files::path(CY_TEST_BINARY_DIR) / "kept-ground").string();
        return cook_world(request, report, detail);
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

/// Every file below `root`, by its path there.
[[nodiscard]] inline std::map<std::string, std::string> tree(const files::path& root) {
    std::map<std::string, std::string> out;
    for (const auto& entry : files::recursive_directory_iterator(root)) {
        if (entry.is_regular_file()) {
            out.emplace(files::relative(entry.path(), root).string(), slurp(entry.path()));
        }
    }
    return out;
}

[[nodiscard]] inline bool contains(const std::string& text, const std::string& part) {
    CY_TEST_INFO(text);
    return text.find(part) != std::string::npos;
}

}  // namespace sample::authored::testing

#endif  // CY_SAMPLE_AUTHORED_LEVEL_COPY_H
