// SPDX-License-Identifier: MIT
#include "world_package.h"
#include "world_materials.h"

#include <cy/core/assets/file.h>
#include <cy/core/assets/hash.h>
#include <cy/core/assets/package.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/core/reflect/registry.h>
#include <cy/core/serialize/record.h>
#include <cy/core/values/asset_id.h>
#include <cy/scene/serialization/resolve.h>
#include <cy_reflect_generated_scene.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cstdio>
#include <cstring>

namespace sample::authored {
namespace {

using cy::Array;
using cy::Error;
using cy::ErrorCode;
using cy::Expected;
using cy::Span;
using cy::Status;
using cy::u32;
using cy::u64;
using cy::u8;
using cy::usize;
namespace assets = cy::assets;
namespace foliage = cy::foliage;
namespace ser = cy::scene::serialization;

constexpr u64 kNamespace = 0x17A0'0000'0000'0001ULL;
constexpr cy::AssetId kWorldAsset{kNamespace, 1};
constexpr cy::AssetId kGroundAsset{kNamespace, 2};
constexpr cy::AssetId kFoliageAsset{kNamespace, 3};
constexpr cy::AssetId kFilesAsset{kNamespace, 4};

constexpr u32 kFilesVersion = 1;
/// The least a listed file takes: its path's length, its size and its hash.
constexpr u64 kFileRecord = 4 + 8 + assets::ContentHash::kByteLength;

[[nodiscard]] cy::Allocator& scratch() noexcept {
    return cy::system_allocator(cy::MemoryDomain::Assets);
}

[[nodiscard]] std::string beside(const std::string& directory, const std::string& file) {
    std::string path = directory;
    path.append("/").append(file);
    return path;
}

[[nodiscard]] Status write_files(const std::string& directory,
                                 const std::vector<std::string>& files, Array<u8>& out,
                                 std::string& detail) {
    cy::serialize::RecordWriter writer(out);
    writer.put_u32(kFilesVersion).put_u32(static_cast<u32>(files.size()));
    for (const std::string& file : files) {
        detail = file;
        if (!stays_inside(file)) {
            return cy::fail(ErrorCode::InvalidArgument, "a file outside the world's directory");
        }
        Array<u8> bytes(scratch());
        if (Status read = assets::fs::read_whole(beside(directory, file).c_str(), bytes); !read) {
            return read;
        }
        writer.put_text(file).put_u64(bytes.size());
        for (const u8 byte : assets::content_hash(bytes.data(), bytes.size()).bytes) {
            writer.put_u8(byte);
        }
    }
    detail.clear();
    return writer.status();
}

[[nodiscard]] Status check_files(const std::string& directory, Span<const u8> list,
                                 std::vector<std::string>& out, std::string& detail) {
    cy::serialize::RecordReader reader(list);
    if (reader.take_u32() != kFilesVersion) {
        return cy::fail(ErrorCode::InvalidArgument, "a file list of another version");
    }
    const u32 count = reader.take_u32();
    if (!reader.holds(count, kFileRecord)) {
        return cy::fail(ErrorCode::InvalidArgument, "the file list is cut short");
    }
    for (u32 index = 0; index < count; ++index) {
        const std::string file(reader.take_text());
        const u64 size = reader.take_u64();
        assets::ContentHash expected;
        for (u8& byte : expected.bytes) {
            byte = reader.take_u8();
        }
        if (reader.failed() || !stays_inside(file)) {
            return cy::fail(ErrorCode::InvalidArgument, "the file list is damaged");
        }
        detail = beside(directory, file);
        Array<u8> bytes(scratch());
        if (Status read = assets::fs::read_whole(detail.c_str(), bytes); !read) {
            return read;
        }
        if (bytes.size() != size || assets::content_hash(bytes.data(), bytes.size()) != expected) {
            return cy::fail(ErrorCode::InvalidArgument, "the file is not the one that was cooked");
        }
        out.push_back(file);
    }
    if (!reader.complete()) {
        return cy::fail(ErrorCode::InvalidArgument, "the file list is damaged");
    }
    return cy::ok();
}

[[nodiscard]] Status read_asset(const assets::PackageReader& package, cy::AssetId id,
                                Array<u8>& out) noexcept {
    const assets::PackageEntry* entry = package.find(id, assets::VariantKey{});
    if (entry == nullptr) {
        return cy::fail(ErrorCode::NotFound, "the package does not hold a world");
    }
    return package.read_entry(*entry, out);
}

[[nodiscard]] bool has_plants(const AuthoredWorld& world) {
    return std::ranges::find(world.files, kPlantsName) != world.files.end();
}

[[nodiscard]] Status load_into(const std::string& directory, AuthoredWorld& out,
                               std::string& detail) {
    const std::string path = directory + "/" + kPackageName;
    detail = path;
    assets::PackageOpenOptions options;
    options.verify_on_read = true;
    auto package = assets::PackageReader::open(path.c_str(), options);
    if (!package) {
        return Status{cy::make_unexpected(package.error())};
    }
    Array<u8> bytes(scratch());
    if (Status read = read_asset(**package, kWorldAsset, bytes); !read) {
        return read;
    }
    cy::serialize::RecordReader source(bytes.span());
    const std::string_view named = source.take_text();
    const std::string_view text = source.take_text();
    if (!source.complete()) {
        return cy::fail(ErrorCode::InvalidArgument, "the stored world is damaged");
    }
    if (Status read = read_authored_world({named, text}, out.world); !read) {
        return read;
    }
    if (Status read = read_asset(**package, kGroundAsset, bytes); !read) {
        return read;
    }
    auto ground = cy::terrain::read_region(scratch(), bytes.span());
    if (!ground) {
        return Status{cy::make_unexpected(ground.error())};
    }
    out.ground = std::move(*ground);
    if (Status read = read_asset(**package, kFoliageAsset, bytes); !read) {
        return read;
    }
    auto painted = foliage::read_painted(scratch(), bytes.span());
    if (!painted) {
        return Status{cy::make_unexpected(painted.error())};
    }
    out.foliage = std::move(*painted);
    if (Status read = read_asset(**package, kFilesAsset, bytes); !read) {
        return read;
    }
    if (Status whole = check_materials(directory + "/" + kProjectName, out.world, detail); !whole) {
        return whole;
    }
    if (Status checked = check_files(directory, bytes.span(), out.files, detail); !checked) {
        return checked;
    }
    if (!out.foliage.keys.empty() && !has_plants(out)) {
        detail = path;
        return cy::fail(ErrorCode::InvalidArgument, "the world has plants and no plant file");
    }
    detail.clear();
    return cy::ok();
}

void append_bits(std::string& out, std::initializer_list<cy::f32> values) {
    std::array<char, 16> text{};
    for (const cy::f32 value : values) {
        (void)std::snprintf(text.data(), text.size(), " %08x", std::bit_cast<u32>(value));
        out += text.data();
    }
}

}  // namespace

bool stays_inside(std::string_view path) noexcept {
    return !path.empty() && path.front() != '/' && path.find('\\') == std::string_view::npos &&
           path.find(':') == std::string_view::npos && path.find("..") == std::string_view::npos;
}

Status read_authored_world(const WorldSource& source, ser::World& out) noexcept {
    if (source.path.empty()) {
        return cy::fail(ErrorCode::InvalidArgument, "the world has no path");
    }
    if (auto read = ser::read_world(source.text, source.path, out); !read) {
        return Status{cy::make_unexpected(read.error())};
    }
    cy::reflect::TypeRegistry types;
    if (auto registered = cy::reflect::register_scene_types(types); !registered) {
        return Status{cy::make_unexpected(registered.error())};
    }
    ser::AuthoringSchema schema(scratch());
    if (auto built = ser::build_authoring_schema(types, schema); !built) {
        return Status{cy::make_unexpected(built.error())};
    }
    if (auto resolved = ser::resolve_against(out, schema); !resolved) {
        return Status{cy::make_unexpected(resolved.error())};
    }
    return cy::ok();
}

Status write_package(const std::string& directory, const WorldSource& world,
                     const cy::terrain::RegionDescription& region,
                     const cy::terrain::RegionSnapshot& ground,
                     const foliage::PaintedFoliage& foliage, Span<const std::string> keys,
                     const std::vector<std::string>& files, std::string& detail) {
    Array<u8> world_bytes(scratch());
    cy::serialize::RecordWriter source(world_bytes);
    if (Status stored = source.put_text(world.path).put_text(world.text).status(); !stored) {
        return stored;
    }
    Array<u8> ground_bytes(scratch());
    Array<u8> foliage_bytes(scratch());
    Array<u8> file_bytes(scratch());
    if (Status stored = cy::terrain::write_region(region, ground, ground_bytes); !stored) {
        return stored;
    }
    if (Status stored = foliage::write_painted(foliage, keys, foliage_bytes); !stored) {
        return stored;
    }
    if (Status stored = write_files(directory, files, file_bytes, detail); !stored) {
        return stored;
    }
    assets::PackageManifest manifest;
    assets::PackageWriter writer;
    Status made = manifest.set_build_id("authored-world-1");
    made = made ? manifest.set_bundle("authored-world") : made;
    made = made ? writer.set_manifest(manifest) : made;
    struct Entry {
        cy::AssetId id;
        assets::AssetKind kind;
        Span<const u8> bytes;
    };
    const Entry entries[] = {{kWorldAsset, assets::AssetKind::Binary, world_bytes.span()},
                             {kGroundAsset, assets::AssetKind::Terrain, ground_bytes.span()},
                             {kFoliageAsset, assets::AssetKind::Binary, foliage_bytes.span()},
                             {kFilesAsset, assets::AssetKind::Binary, file_bytes.span()}};
    for (const Entry& entry : entries) {
        assets::PackageWriter::EntryOptions options;
        options.kind = entry.kind;
        made = made ? writer.add(entry.id, assets::VariantKey{}, entry.bytes, options) : made;
    }
    detail = directory + "/" + kPackageName;
    made = made ? writer.write(detail.c_str()) : made;
    if (made) {
        detail.clear();
    }
    return made;
}

Expected<cy::UniquePtr<AuthoredWorld>, Error> load_package(cy::Allocator& allocator,
                                                           const std::string& directory,
                                                           std::string& detail) {
    auto out = cy::make_unique<AuthoredWorld>(allocator, allocator);
    if (!out) {
        return out;
    }
    if (Status loaded = load_into(directory, **out, detail); !loaded) {
        return cy::make_unexpected(loaded.error());
    }
    return out;
}

std::string describe_placements(const foliage::PaintedFoliage& foliage,
                                Span<const std::string> keys) {
    std::string out;
    const Span<const foliage::PaintSpecies> species = foliage.species();
    for (const foliage::PaintedFoliage::Cluster& cluster : foliage.clusters()) {
        for (const foliage::FoliageInstance& plant : cluster.plants.instances()) {
            const foliage::SpeciesId id = cluster.plants.species_at(plant.species_slot);
            const auto known = std::ranges::find_if(
                species, [id](const foliage::PaintSpecies& each) { return each.id == id; });
            const auto which = static_cast<usize>(known - species.begin());
            if (which >= keys.size()) {
                out += "unknown species\n";
                continue;
            }
            const cy::world::WorldVec3d stands = cluster.plants.bounds().decode(plant);
            out += keys[which];
            append_bits(out, {static_cast<cy::f32>(stands.x), static_cast<cy::f32>(stands.y),
                              static_cast<cy::f32>(stands.z), foliage::yaw_radians(plant),
                              foliage::tilt_x_radians(plant), foliage::tilt_z_radians(plant),
                              foliage::PaintedFoliage::scale_of(*known, plant)});
            out += " " + std::to_string(plant.variation) + "\n";
        }
        for (const foliage::GrassPatch& patch : cluster.grass) {
            out += "grass " + std::to_string(cluster.order) + " " + std::to_string(patch.seed) +
                   " " + std::to_string(patch.qx) + " " + std::to_string(patch.qz) + " " +
                   std::to_string(patch.edge_decimetres) + " " + std::to_string(patch.density) +
                   " " + std::to_string(patch.height_cm) + "\n";
        }
    }
    return out;
}

}  // namespace sample::authored
