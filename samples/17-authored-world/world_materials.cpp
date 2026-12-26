// SPDX-License-Identifier: MIT
#include "world_materials.h"

#include <cy/core/assets/file.h>
#include <cy/core/memory/system_allocator.h>

#include <algorithm>
#include <set>

#include "authored_components.h"
#include "graph_surface.h"
#include "stored_program.h"
#include "world_package.h"

namespace sample::authored {
namespace {

using cy::Status;
namespace ser = cy::scene::serialization;
namespace window = cy::sample::editor_window;

[[nodiscard]] cy::Allocator& scratch() noexcept {
    return cy::system_allocator(cy::MemoryDomain::Assets);
}

[[nodiscard]] Status check_graph(const std::string& project, const GraphUse& use) {
    if (!stays_inside(use.reference)) {
        return cy::fail(cy::ErrorCode::InvalidArgument, "a file outside the project");
    }
    cy::Array<cy::u8> bytes(scratch());
    if (Status read = cy::assets::fs::read_whole((project + "/" + use.reference).c_str(), bytes);
        !read) {
        return cy::fail(read.error().code, "the package does not hold this material");
    }
    const std::string_view text(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    const auto surface = window::read_graph_surface(text, scratch());
    if (!surface) {
        return cy::make_unexpected(surface.error());
    }
    if (!use.shaded || surface->flat) {
        return cy::ok();
    }
    const auto program = window::load_stored_program(text, project, scratch());
    return program ? cy::ok() : Status{cy::make_unexpected(program.error())};
}

}  // namespace

bool is_graph(std::string_view reference) noexcept {
    return reference.ends_with(".cygraph");
}

std::vector<GraphUse> graph_uses(const ser::World& world) {
    std::vector<GraphUse> uses;
    const auto add = [&](const ser::WorldNode& node, std::string_view type, std::string_view field,
                         bool shaded) {
        std::string reference = window::ComponentReader(world, node, type).text(field);
        if (is_graph(reference)) {
            uses.push_back({std::string(world.text(node.name)), std::move(reference), shaded,
                            window::ComponentReader(world, node, "MeshRenderer").text("mesh")});
        }
    };
    for (const ser::WorldNode& node : world.nodes()) {
        if (!node.live) {
            continue;
        }
        add(node, "MeshRenderer", "material", true);
        for (const ser::WorldComponent& component : node.components()) {
            const ser::WorldTypeDecl* type = world.type(component.file_type);
            if (type == nullptr || world.text(type->name) != "ImportedMaterialSlots") {
                continue;
            }
            for (const ser::WorldFieldDecl& field : type->fields()) {
                add(node, "ImportedMaterialSlots", world.text(field.name), true);
            }
        }
        add(node, "TerrainAuthoring", "ground", false);
        add(node, "TerrainMaterialLayer", "material", false);
    }
    return uses;
}

std::string named_use(const std::string& object, const std::string& reference) {
    std::string named = "'";
    return named.append(object).append("', ").append(reference);
}

Status check_materials(const std::string& project, const ser::World& world, std::string& detail) {
    std::set<std::pair<std::string, bool>> checked;
    for (const GraphUse& use : graph_uses(world)) {
        if (!checked.emplace(use.reference, use.shaded).second) {
            continue;
        }
        if (Status whole = check_graph(project, use); !whole) {
            detail = named_use(use.object, use.reference);
            return whole;
        }
    }
    return cy::ok();
}

}  // namespace sample::authored
