// SPDX-License-Identifier: MIT
#include "world_navigation.h"

#include <cy/core/memory/system_allocator.h>
#include <cy/editor/navigation_service.h>
#include <cy/game_backend/authored_navigation.h>
#include <cy/navigation/tile_identity.h>

#include "nav_sources.h"

namespace sample::authored {
namespace {

namespace backend = cy::game_backend;
using cy::Status;

[[nodiscard]] cy::Allocator& scratch() noexcept {
    return cy::system_allocator(cy::MemoryDomain::Assets);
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

}  // namespace sample::authored
