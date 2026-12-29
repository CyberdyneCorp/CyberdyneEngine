// SPDX-License-Identifier: MIT
#include "world_navigation.h"

#include <cy/core/assets/file.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/editor/navigation_service.h>
#include <cy/game_backend/authored_navigation.h>
#include <cy/navigation/bake.h>
#include <cy/navigation/bake_codec.h>
#include <cy/navigation/tile_identity.h>

#include "nav_sources.h"

namespace sample::authored {
namespace {

namespace backend = cy::game_backend;
namespace nav = cy::navigation;
using cy::Status;

[[nodiscard]] cy::Allocator& scratch() noexcept {
    return cy::system_allocator(cy::MemoryDomain::Assets);
}

/// The mesh of one world, built and written.
[[nodiscard]] Status bake_one(const std::string& project, const nav::NavBakeSettings& settings,
                              const nav::NavBakeSource& source, NavigationBake& out) {
    nav::NavMesh mesh(scratch(), cy::Name::intern("navigation.bake"), settings.tile_size);
    mesh.set_profile(nav::agent_profile(settings, cy::Name::intern("editor.agent")));
    const auto report = nav::bake_tiles(scratch(), settings, source,
                                        nav::surface_region(source.surfaces), mesh, nullptr);
    if (!report) {
        return cy::make_unexpected(report.error());
    }
    out.fingerprint = nav::source_fingerprint(settings, source, cy::editor::kNavigationBakeVersion);
    const auto identity = nav::mesh_bake_identity(out.fingerprint, mesh);
    if (!identity) {
        return cy::make_unexpected(identity.error());
    }
    out.identity = *identity;
    out.tiles = report->tiles_built;
    out.sidecar = backend::navigation_sidecar(out.identity);
    cy::Array<cy::u8> bytes(scratch());
    if (Status encoded = nav::encode_nav_bake(settings, out.fingerprint, mesh, bytes); !encoded) {
        return encoded;
    }
    if (Status made = cy::assets::fs::create_directories((project + "/navigation").c_str());
        !made) {
        return made;
    }
    return cy::assets::fs::write_atomic((project + "/" + out.sidecar).c_str(), bytes.data(),
                                        bytes.size());
}

}  // namespace

Status baked_navigation(const std::string& project, const cy::scene::serialization::World& world,
                        const cy::editor::TerrainPreview& terrain,
                        const cy::editor::FoliagePreview& foliage,
                        const backend::TrunkStand& trunks, std::vector<std::string>& out,
                        std::string& detail) {
    cy::Array<backend::NavigationWorldRecord> records(scratch());
    if (Status read = backend::read_navigation_worlds(world, records); !read) {
        return read;
    }
    cy::sample::editor_window::NavigationSources sources(scratch(), project);
    for (const backend::NavigationWorldRecord& record : records) {
        if (const auto baked = backend::read_navigation_bake(scratch(), project, record, detail);
            !baked) {
            return cy::make_unexpected(baked.error());
        }
        cy::editor::NavSourceBuffers now(scratch());
        if (Status gathered =
                sources.gather(world, {&terrain, &foliage, &trunks}, record.world, now);
            !gathered) {
            return gathered;
        }
        if (cy::navigation::source_fingerprint(record.settings, now.source(),
                                               cy::editor::kNavigationBakeVersion) !=
            record.source_fingerprint) {
            detail = "navigation world " + std::to_string(record.world);
            return cy::fail(cy::ErrorCode::InvalidArgument,
                            "its baked mesh is stale: the world changed after it was baked; bake "
                            "it again in the editor");
        }
        out.push_back(backend::navigation_sidecar(record.bake_identity));
    }
    return cy::ok();
}

Status bake_navigation(const std::string& project, const cy::scene::serialization::World& world,
                       const cy::editor::TerrainPreview& terrain,
                       const cy::editor::FoliagePreview& foliage, const backend::TrunkStand& trunks,
                       std::vector<NavigationBake>& out, std::string& detail) {
    cy::Array<backend::NavigationWorldRecord> records(scratch());
    if (Status read = backend::read_navigation_worlds(world, records); !read) {
        return read;
    }
    cy::sample::editor_window::NavigationSources sources(scratch(), project);
    for (const backend::NavigationWorldRecord& record : records) {
        detail = "navigation world " + std::to_string(record.world);
        cy::editor::NavSourceBuffers now(scratch());
        if (Status gathered =
                sources.gather(world, {&terrain, &foliage, &trunks}, record.world, now);
            !gathered) {
            return gathered;
        }
        NavigationBake baked;
        baked.world = record.world;
        if (Status made = bake_one(project, record.settings, now.source(), baked); !made) {
            return made;
        }
        out.push_back(std::move(baked));
    }
    return cy::ok();
}

}  // namespace sample::authored
