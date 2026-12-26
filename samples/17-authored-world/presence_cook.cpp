// SPDX-License-Identifier: MIT
#include "presence_cook.h"

#include <cy/core/assets/cooked.h>
#include <cy/core/assets/file.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/game_backend/authored_play.h>
#include <cy/import/gltf.h>

#include <algorithm>
#include <filesystem>
#include <system_error>

#include "authored_components.h"
#include "graph_surface.h"
#include "world_materials.h"
#include "world_package.h"

#if defined(CY_WORLD_HAS_ANIMATION)
#    include <cy/animation/rig_manifest.h>
#    include <cy/ecs/world.h>
#    include <cy/game_backend/authored_animation.h>

#    include "shared_workers.h"
#endif
#if defined(CY_EDITOR_WINDOW_HAS_VFX)
#    include <cy/vfx/stored.h>

#    include "scene_vfx_runtime.h"
#endif

namespace sample::authored {
namespace {

using cy::Array;
using cy::ErrorCode;
using cy::Status;
using cy::u8;
namespace ser = cy::scene::serialization;
namespace window = cy::sample::editor_window;

constexpr const char* kRigFolder = ".cy/cooked/animation";

[[nodiscard]] cy::Allocator& scratch() noexcept {
    return cy::system_allocator(cy::MemoryDomain::Assets);
}

#if defined(CY_WORLD_HAS_ANIMATION)

[[nodiscard]] std::string cooked_path(const cy::AssetId& id) {
    char name[cy::AssetId::kTextLength + 1] = {};
    (void)id.format(name);
    return std::string(".cy/cooked/") + name + ".cyasset";
}

[[nodiscard]] bool has_skin(const std::string& path) {
    Array<u8> cooked(scratch());
    if (!cy::assets::fs::read_whole(path.c_str(), cooked)) {
        return false;
    }
    const auto payload = cy::assets::read_cooked_payload(cooked.data(), cooked.size(), true);
    cy::import::MeshData mesh;
    return payload && cy::import::read_cooked_mesh(*payload, mesh) && !mesh.skin.empty();
}

/// Whether a graph is one colour, which needs no shader. One that does not read is compile_graphs'
/// to refuse.
[[nodiscard]] bool needs_shader(const std::string& project, const std::string& reference) {
    Array<u8> text(scratch());
    if (!stays_inside(reference) ||
        !cy::assets::fs::read_whole((project + "/" + reference).c_str(), text)) {
        return false;
    }
    const auto surface = window::read_graph_surface(
        {reinterpret_cast<const char*>(text.data()), text.size()}, scratch());
    return surface && !surface->flat;
}

/// The skinned pipelines draw a colour or an imported material, and no graph's own shader.
[[nodiscard]] Status check_drawn(const std::string& project, const ser::World& world,
                                 const std::string& mesh, std::string& detail) {
    for (const GraphUse& use : graph_uses(world)) {
        if (use.shaded && use.mesh == mesh && needs_shader(project, use.reference)) {
            detail = named_use(use.object, use.reference);
            return cy::fail(ErrorCode::Unsupported,
                            "an animated character takes an imported material or a graph of one "
                            "colour");
        }
    }
    return cy::ok();
}

[[nodiscard]] Status check_rig(const std::string& project, const std::string& rig,
                               const ser::World& world, CookedRigs& out, std::string& detail) {
    const std::string folder = std::string(kRigFolder) + "/" + rig + "/";
    const std::string file = folder + std::string(cy::animation::kRigManifestFile);
    Array<u8> text(scratch());
    cy::animation::RigManifest manifest(scratch());
    Status read = cy::assets::fs::read_whole((project + "/" + file).c_str(), text);
    read = read ? cy::animation::read_rig_manifest(
                      {reinterpret_cast<const char*>(text.data()), text.size()}, manifest)
                : read;
    if (!read) {
        return read;
    }
    out.files.push_back(file);
    out.files.push_back(folder + std::string(manifest.program.text()));
    for (const cy::animation::RigClip& clip : manifest.clips) {
        out.files.push_back(folder + std::string(clip.path.text()));
    }
    out.files.push_back(cooked_path(manifest.skeleton));
    if (manifest.mesh.is_nil()) {
        return cy::ok();
    }
    char mesh[cy::AssetId::kTextLength + 1] = {};
    (void)manifest.mesh.format(mesh);
    const bool drawn = std::ranges::any_of(world.nodes(), [&](const ser::WorldNode& node) {
        return node.live &&
               window::ComponentReader(world, node, "MeshRenderer").text("mesh") == mesh;
    });
    if (drawn && !has_skin(project + "/" + cooked_path(manifest.mesh))) {
        return cy::fail(ErrorCode::InvalidArgument, "its mesh has no skin; import its model again");
    }
    return check_drawn(project, world, mesh, detail);
}

#endif

}  // namespace

Status check_rigs(const std::string& project, const ser::World& world, CookedRigs& out,
                  std::string& detail) {
    std::error_code none;
    if (!cy::game_backend::has_behaviours(world) ||
        !std::filesystem::is_directory(std::filesystem::path(project) / kRigFolder, none)) {
        return cy::ok();
    }
    detail = "the project's animation rigs";
#if defined(CY_WORLD_HAS_ANIMATION)
    // Played as the game will: a rig whose records do not bind is found here and not there.
    const auto workers = window::shared_workers();
    if (!workers) {
        return cy::make_unexpected(workers.error());
    }
    cy::ecs::World stage(scratch());
    cy::game_backend::AuthoredAnimation animation(scratch());
    if (Status started = animation.start(project, stage, nullptr, **workers); !started) {
        return started;
    }
    if (!animation.problems().empty()) {
        const cy::game_backend::RigProblem& problem = animation.problems().front();
        detail = "the animation rig '" + problem.rig + "': " + problem.reason;
        return cy::fail(ErrorCode::InvalidArgument, "it cannot be packaged");
    }
    for (const std::string& rig : cy::game_backend::baked_rigs(project)) {
        detail = "the animation rig '" + rig + "'";
        if (Status checked = check_rig(project, rig, world, out, detail); !checked) {
            return checked;
        }
        ++out.count;
    }
    detail.clear();
    return cy::ok();
#else
    (void)out;
    return cy::fail(ErrorCode::Unsupported, "this build of cy_world_cook has no animation runtime");
#endif
}

Status compile_effects(const std::string& project, const ser::World& world,
                       std::vector<StoredEffect>& out, std::string& detail) {
#if defined(CY_EDITOR_WINDOW_HAS_VFX)
    // Loaded as the viewport loads them, which checks each object's parameters against its effect.
    window::SceneVfxRuntime effects(scratch(), project, &window::compile_effect_system);
    detail = "the world's effects";
    if (Status ready = effects.initialize(); !ready) {
        return ready;
    }
    if (Status loaded = effects.load(world); !loaded) {
        const cy::u32 index = world.index_of(effects.refused());
        if (index < world.nodes().size()) {
            const ser::WorldNode& node = world.nodes()[index];
            detail =
                named_use(std::string(world.text(node.name)),
                          window::ComponentReader(world, node, "cy::vfx::Effect").text("asset"));
        }
        return loaded;
    }
    for (const window::SceneVfxRuntime::System& system : effects.systems()) {
        detail = system.path;
        Array<u8> bytes(scratch());
        if (Status stored = cy::vfx::write_stored_system(system.compiled, bytes); !stored) {
            return stored;
        }
        out.push_back({window::stored_effect_path(system.path),
                       std::string(reinterpret_cast<const char*>(bytes.data()), bytes.size())});
    }
    detail.clear();
    return cy::ok();
#else
    (void)project;
    (void)out;
    for (const ser::WorldNode& node : world.nodes()) {
        if (node.live && window::ComponentReader(world, node, "cy::vfx::Effect").present()) {
            detail =
                named_use(std::string(world.text(node.name)),
                          window::ComponentReader(world, node, "cy::vfx::Effect").text("asset"));
            return cy::fail(ErrorCode::Unsupported, "this build of cy_world_cook has no effects");
        }
    }
    return cy::ok();
#endif
}

}  // namespace sample::authored
