// SPDX-License-Identifier: MIT
// The editor's effect systems: a `.cyvfxdoc` and the modules it composes, compiled as they are
// read.
#include "scene_effect_system.h"

#include <cy/vfx/authoring.h>
#include <cy/vfx/catalogue.h>
#include <cy/vfx/interfaces.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <utility>
#include <vector>

namespace cy::sample::editor_window {
namespace {

[[nodiscard]] Expected<std::string, Error> read(std::string_view reference,
                                                const std::string& project) noexcept {
    if (Status inside = check_effect_path(reference); !inside) {
        return make_unexpected(inside.error());
    }
    std::ifstream input(std::filesystem::path(project) / reference, std::ios::binary);
    if (!input.is_open()) {
        return fail(ErrorCode::NotFound, "scene VFX asset could not be opened");
    }
    std::ostringstream buffer;
    buffer << input.rdbuf();
    if (input.bad() || buffer.str().empty()) {
        return fail(ErrorCode::Io, "scene VFX asset could not be read");
    }
    return buffer.str();
}

}  // namespace

Expected<vfx::CompiledSystem, Error> compile_effect_system(std::string_view asset_path,
                                                           const std::string& project,
                                                           Allocator& allocator) noexcept {
    auto source = read(asset_path, project);
    if (!source) {
        return make_unexpected(source.error());
    }
    auto asset = vfx::read_authoring_document(*source, allocator);
    if (!asset) {
        return make_unexpected(asset.error());
    }
    std::vector<std::pair<Name, std::string>> modules;
    modules.reserve(asset->module_assets().size());
    for (const vfx::ModuleAssetRef& mapped : asset->module_assets()) {
        auto text = read(mapped.path.text(), project);
        if (!text) {
            return make_unexpected(text.error());
        }
        modules.emplace_back(mapped.name, std::move(*text));
    }
    std::vector<vfx::ModuleSource> sources;
    sources.reserve(modules.size());
    for (const auto& [name, text] : modules) {
        sources.push_back({name, text});
    }
    graph::DiagnosticSink diagnostics(allocator);
    vfx::CompileReport report(allocator);
    if (Status resolved = vfx::resolve_authoring_modules(*asset, {sources.data(), sources.size()},
                                                         diagnostics, report, allocator);
        !resolved) {
        return make_unexpected(resolved.error());
    }
    graph::NodeRegistry registry(allocator);
    vfx::DataInterfaceRegistry interfaces(allocator);
    if (Status registered = vfx::register_vfx_nodes(registry); !registered) {
        return make_unexpected(registered.error());
    }
    if (Status registered = vfx::register_builtin_interfaces(interfaces); !registered) {
        return make_unexpected(registered.error());
    }
    asset->resolve(registry);
    return vfx::compile_system(*asset, registry, interfaces, vfx::CompileOptions{}, diagnostics,
                               report);
}

}  // namespace cy::sample::editor_window
