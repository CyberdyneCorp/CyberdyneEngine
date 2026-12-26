// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_AUTHORED_WORLD_PACKAGE_H
#define CY_SAMPLE_AUTHORED_WORLD_PACKAGE_H
// A world authored in the editor, as a game carries it.
//
// The cook (world_cook.h) writes a directory:
//
//   world.cypak          the world file, its ground, its painted foliage, and the list below
//   vegetation.cyplants  the engine's cooked plants, when any are painted
//   input.cytables       the project's own input actions, when it declares them
//   content/…            the engine's ground materials the terrain uses, compressed (`.cylayer`)
//   project/…            the project's meshes, materials and textures the world uses
//
// The package lists every file beside it with its size and hash, and the loader checks them all, so
// a directory that is not what was cooked is refused before anything is drawn.

#include <cy/core/base/expected.h>
#include <cy/core/memory/allocator.h>
#include <cy/core/memory/ownership.h>
#include <cy/foliage/painting_store.h>
#include <cy/scene/serialization/worldfile.h>
#include <cy/terrain/region_store.h>

#include <string>
#include <string_view>
#include <vector>

namespace sample::authored {

inline constexpr const char* kPackageName = "world.cypak";
inline constexpr const char* kPlantsName = "vegetation.cyplants";
inline constexpr const char* kProjectName = "project";
/// What the world's Swift module was built for. Only beside a world that has behaviours.
inline constexpr const char* kModuleName = "module.toml";
/// The project's own input actions, cooked. Only when it declares them.
inline constexpr const char* kInputName = "input.cytables";
/// The module itself, in a packaged game's `lib/`.
inline constexpr const char* kModuleLibrary = "libCyGame_g0.so";

struct AuthoredWorld {
    cy::scene::serialization::World world;
    cy::terrain::StoredRegion ground;
    cy::foliage::StoredFoliage foliage;
    /// The files beside the package, by path below its directory, in order.
    std::vector<std::string> files;

    explicit AuthoredWorld(cy::Allocator& allocator) noexcept
        : world(allocator), ground(allocator), foliage(allocator) {}
};

/// Whether `path` stays below the directory it is joined to.
[[nodiscard]] bool stays_inside(std::string_view path) noexcept;

/// A world's text, and the path its nodes' identities follow from: read under another path it has
/// other clouds than its author saw.
struct WorldSource {
    std::string_view path;
    std::string_view text;
};

/// The world's text, parsed and matched to the engine's types.
[[nodiscard]] cy::Status read_authored_world(const WorldSource& source,
                                             cy::scene::serialization::World& out) noexcept;

/// Write `<directory>/world.cypak`. `files` are already in the directory. Equal arguments give
/// equal bytes. On a refusal `detail` names what was refused.
[[nodiscard]] cy::Status write_package(const std::string& directory, const WorldSource& world,
                                       const cy::terrain::RegionDescription& region,
                                       const cy::terrain::RegionSnapshot& ground,
                                       const cy::foliage::PaintedFoliage& foliage,
                                       cy::Span<const std::string> keys,
                                       const std::vector<std::string>& files, std::string& detail);

/// Load what `write_package` wrote, checking every byte. On a refusal `detail` names the file.
[[nodiscard]] cy::Expected<cy::UniquePtr<AuthoredWorld>, cy::Error> load_package(
    cy::Allocator& allocator, const std::string& directory, std::string& detail);

/// Every plant and patch of grass, one a line in the order they are held, floats by their bits. Two
/// foliages with the same text are the same foliage.
[[nodiscard]] std::string describe_placements(const cy::foliage::PaintedFoliage& foliage,
                                              cy::Span<const std::string> keys);

}  // namespace sample::authored

#endif  // CY_SAMPLE_AUTHORED_WORLD_PACKAGE_H
