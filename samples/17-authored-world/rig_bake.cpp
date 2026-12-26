// SPDX-License-Identifier: MIT
#include "rig_bake.h"

#include <cy/core/assets/cooked.h>
#include <cy/core/assets/file.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/editor/animation_rig.h>

#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

#include "animation_assets.h"

namespace sample::authored {
namespace {

using cy::AssetId;
using cy::ErrorCode;
using cy::Name;
using cy::Status;
namespace editor = cy::editor;
namespace files = std::filesystem;

[[nodiscard]] cy::Allocator& memory() noexcept {
    return cy::system_allocator(cy::MemoryDomain::Assets);
}

/// The text between the `index`th pair of quotes of `line`.
[[nodiscard]] std::string_view quoted(std::string_view line, int index) noexcept {
    for (;; --index) {
        const cy::usize open = line.find('"');
        const cy::usize close = open == std::string_view::npos ? open : line.find('"', open + 1);
        if (close == std::string_view::npos) {
            return {};
        }
        if (index == 0) {
            return line.substr(open + 1, close - open - 1);
        }
        line.remove_prefix(close + 1);
    }
}

struct Character {
    editor::AnimationCharacterRequest request;
    std::vector<editor::AnimationCharacterClip> clips;
};

/// The skeleton, the mesh and the clips that importing the model made, by its `.import` record.
[[nodiscard]] Status read_character(const std::string& project, const std::string& model,
                                    Character& out) {
    std::ifstream record(files::path(project) / (model + ".import"));
    out.request.model = model;
    for (std::string line; std::getline(record, line);) {
        const std::string_view name = quoted(line, 0);
        const auto id = AssetId::parse(quoted(line, 1));
        if (!line.starts_with("sub_asset.") || !id) {
            continue;
        }
        constexpr std::string_view kClip = "animation/";
        if (name.starts_with("skeleton/")) {
            out.request.skeleton = *id;
        } else if (name.starts_with("mesh/")) {
            out.request.mesh = *id;
        } else if (name.starts_with(kClip)) {
            out.clips.push_back({Name::intern(name.substr(kClip.size())), *id});
        }
    }
    out.request.clips = {out.clips.data(), out.clips.size()};
    return out.request.skeleton.is_nil()
               ? cy::fail(ErrorCode::NotFound, "the model was not imported with a skeleton")
               : cy::ok();
}

}  // namespace

Status bake_rig(const std::string& project, const std::string& graph, const std::string& model) {
    Character character;
    if (Status read = read_character(project, model, character); !read) {
        return read;
    }
    cy::Array<cy::u8> source(memory());
    if (Status read = cy::assets::fs::read_whole((project + "/" + graph).c_str(), source); !read) {
        return read;
    }
    const std::string rig = files::path(graph).stem().string();
    editor::AnimationBakeRequest request;
    request.rig = rig;
    request.source = {reinterpret_cast<const char*>(source.data()), source.size()};
    request.character = character.request;
    cy::sample::editor_window::ProjectAnimationAssets assets(memory(), project.c_str());
    editor::AnimationRigBaker baker(memory(), assets);
    editor::AnimationBakeResult result(memory());
    if (Status baked = baker.bake(request, result); !baked) {
        return baked;
    }
    if (!result.baked) {
        return cy::fail(ErrorCode::InvalidArgument, "the graph does not compile");
    }
    const files::path folder =
        files::path(project) / std::string(cy::animation::kRigDirectory) / rig;
    for (const editor::AnimationBakedFile& file : result.files) {
        const files::path path = folder / std::string(file.path.data(), file.path.size());
        std::error_code failed;
        files::create_directories(path.parent_path(), failed);
        std::ofstream out(path, std::ios::binary);
        out.write(reinterpret_cast<const char*>(file.bytes.data()),
                  static_cast<std::streamsize>(file.bytes.size()));
        if (!out) {
            return cy::fail(ErrorCode::Io, "a baked file could not be written");
        }
    }
    return cy::ok();
}

}  // namespace sample::authored
