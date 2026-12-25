// SPDX-License-Identifier: MIT
#include "material_cook.h"

#include <cy/core/assets/file.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/core/values/asset_id.h>

#include <algorithm>
#include <map>

#include "graph_surface.h"
#include "scene_materials.h"
#include "stored_program.h"
#include "world_package.h"

namespace sample::authored {
namespace {

using cy::ErrorCode;
using cy::Status;
namespace window = cy::sample::editor_window;

[[nodiscard]] cy::Allocator& scratch() noexcept {
    return cy::system_allocator(cy::MemoryDomain::Assets);
}

/// The images as the cooked files are named.
[[nodiscard]] Status name_images(const window::SceneProgram& program,
                                 std::vector<std::string>& out) {
    for (const window::SceneProgramTexture& texture : program.textures) {
        if (texture.asset.empty()) {
            return cy::fail(ErrorCode::NotFound, "a texture node names no image");
        }
        const auto identity = cy::AssetId::parse(texture.asset);
        if (!identity) {
            return cy::fail(ErrorCode::InvalidArgument,
                            "a texture node names something that is not an imported image");
        }
        char name[cy::AssetId::kTextLength + 1] = {};
        (void)identity->format(name);
        out.emplace_back(name);
    }
    return cy::ok();
}

class GraphCompiler {
public:
    GraphCompiler(const std::string& project, CookedGraphs& out) noexcept
        : project_(&project), out_(&out) {}

    [[nodiscard]] Status use(const GraphUse& use) {
        auto found = std::ranges::find(out_->graphs, use.reference, &CookedGraph::reference);
        if (found == out_->graphs.end()) {
            CookedGraph graph{use.reference, use.object, {}, {}};
            if (Status read = read_text(graph); !read) {
                return read;
            }
            out_->graphs.push_back(std::move(graph));
            found = std::prev(out_->graphs.end());
        }
        const auto surface = window::read_graph_surface(found->text, scratch());
        if (!surface) {
            return cy::make_unexpected(surface.error());
        }
        return use.shaded && !surface->flat ? compile(*found) : cy::ok();
    }

private:
    [[nodiscard]] Status read_text(CookedGraph& graph) const {
        if (!stays_inside(graph.reference)) {
            return cy::fail(ErrorCode::InvalidArgument, "a file outside the project");
        }
        cy::Array<cy::u8> bytes(scratch());
        const std::string path = *project_ + "/" + graph.reference;
        if (Status read = cy::assets::fs::read_whole(path.c_str(), bytes); !read) {
            return read;
        }
        graph.text.assign(reinterpret_cast<const char*>(bytes.data()), bytes.size());
        return cy::ok();
    }

    [[nodiscard]] Status compile(CookedGraph& graph) {
        const auto known = images_.find(graph.text);
        if (known != images_.end()) {
            graph.images = known->second;
            return cy::ok();
        }
        if (!compiles_graphs()) {
            out_->needs_compiler = true;
            return cy::fail(
                ErrorCode::Unavailable,
                "its shaders have to be compiled, and this build of cy_world_cook has no "
                "shader compiler; a development build has");
        }
        const auto program = window::compile_scene_program(
            {graph.text, *project_, cy::shader::Target::SpirV}, scratch());
        if (!program) {
            return cy::make_unexpected(program.error());
        }
        if (Status named = name_images(*program, graph.images); !named) {
            return named;
        }
        cy::Array<cy::u8> bytes(scratch());
        if (Status stored = window::write_stored_program(graph.text, *program, bytes); !stored) {
            return stored;
        }
        out_->shaders.push_back(
            {window::stored_program_path(graph.text),
             std::string(reinterpret_cast<const char*>(bytes.data()), bytes.size())});
        images_.emplace(graph.text, graph.images);
        return cy::ok();
    }

    const std::string* project_;
    CookedGraphs* out_;
    /// By the text of each graph compiled.
    std::map<std::string, std::vector<std::string>> images_;
};

}  // namespace

bool compiles_graphs() noexcept {
#if defined(CY_SHADER_SLANG) && CY_SHADER_SLANG
    return true;
#else
    return false;
#endif
}

std::string_view shader_sources() noexcept {
    return window::scene_shader_sources();
}

Status compile_graphs(const std::string& project, const cy::scene::serialization::World& world,
                      CookedGraphs& out, std::string& detail) {
    GraphCompiler compiler(project, out);
    for (const GraphUse& use : graph_uses(world)) {
        if (Status compiled = compiler.use(use); !compiled) {
            detail = named_use(use.object, use.reference);
            return compiled;
        }
    }
    return cy::ok();
}

}  // namespace sample::authored
