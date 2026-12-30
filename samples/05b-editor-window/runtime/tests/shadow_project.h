// SPDX-License-Identifier: MIT
#pragma once
// A project folder of a test's own, whose materials and meshes it cooks and cooks again.
#include "shadow_studio.h"

#include <cy/core/assets/cooked.h>
#include <cy/core/assets/file.h>
#include <cy/import/gltf.h>
#include <cy/import/model.h>
#include <cy/import/primitive.h>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

namespace cy::sample::shadow_studio {

inline Allocator& allocator() {
    return system_allocator(MemoryDomain::Renderer);
}

/// A folder with the two shapes that the scenes stand and the materials that a test gives it.
class Project {
public:
    Project() {
        static u32 counter = 0;
        root_ = std::filesystem::temp_directory_path() /
                ("cy-glass-" +
                 std::to_string(
                     std::filesystem::file_time_type::clock::now().time_since_epoch().count()) +
                 "-" + std::to_string(counter++));
        const std::filesystem::path meshes = std::filesystem::path("content") / "beauty" / "meshes";
        std::filesystem::create_directories(root_ / ".cy" / "cooked");
        std::filesystem::create_directories(root_ / meshes);
        for (const char* mesh : {"block.cyprim", "sphere.cyprim"}) {
            std::filesystem::copy_file(std::filesystem::path(CY_TEST_PROJECT) / meshes / mesh,
                                       root_ / meshes / mesh);
        }
    }
    ~Project() {
        std::error_code ignored;
        std::filesystem::remove_all(root_, ignored);
    }
    Project(const Project&) = delete;
    Project& operator=(const Project&) = delete;

    [[nodiscard]] std::string path() const { return root_.string(); }

    void cook(const char* name, const import::StandardMaterial& material) const {
        Array<u8> record(allocator());
        CY_REQUIRE(import::write_cooked_material(material, record).has_value());
        write(name, assets::AssetKind::Material, {record.data(), record.size()});
    }
    /// A shape 80 cm each way about its origin, as an imported model's mesh.
    void cook(const char* name, import::PrimitiveShape shape) const {
        import::PrimitiveSpec spec;
        spec.shape = shape;
        spec.parameters.extent = Vec3{0.8F, 0.8F, 0.8F};
        spec.parameters.radius = 0.4F;
        spec.parameters.height = 0.8F;
        import::MeshData mesh;
        CY_REQUIRE(import::build_primitive_mesh(spec, mesh).has_value());
        Array<u8> record(allocator());
        CY_REQUIRE(import::write_cooked_mesh(mesh, record).has_value());
        write(name, assets::AssetKind::Mesh, {record.data(), record.size()});
    }
    /// The record a version 3 cook wrote for it: without the transmission, a word after the header.
    void cook_as_before(const char* name, const import::StandardMaterial& material) const {
        constexpr usize kHeaderBytes = 52;
        Array<u8> record(allocator());
        CY_REQUIRE(import::write_cooked_material(material, record).has_value());
        CY_REQUIRE(record.size() > kHeaderBytes + 4U);
        CY_REQUIRE_EQ(record[0], 4U);
        std::vector<u8> before;
        for (usize at = 0; at < record.size(); ++at) {
            if (at < kHeaderBytes || at >= kHeaderBytes + 4U) {
                before.push_back(at == 0 ? u8{3} : record[at]);
            }
        }
        write(name, assets::AssetKind::Material, {before.data(), before.size()});
    }

private:
    void write(const char* name, assets::AssetKind kind, Span<const u8> record) const {
        Array<u8> cooked(allocator());
        CY_REQUIRE(
            assets::write_cooked_asset(kind, assets::VariantKey{}, record, cooked).has_value());
        const std::string file = (root_ / ".cy" / "cooked" / name).string() + ".cyasset";
        CY_REQUIRE(
            assets::fs::write_atomic(file.c_str(), cooked.data(), cooked.size()).has_value());
    }

    std::filesystem::path root_;
};

inline import::StandardMaterial coloured(Vec3 colour) {
    import::StandardMaterial material;
    material.base_colour[0] = colour.x;
    material.base_colour[1] = colour.y;
    material.base_colour[2] = colour.z;
    material.metallic = 0.0F;
    material.roughness = 0.6F;
    return material;
}
inline import::StandardMaterial blended(Vec3 colour, f32 alpha) {
    import::StandardMaterial material = coloured(colour);
    material.alpha_mode = 2;
    material.base_colour[3] = alpha;
    return material;
}
inline import::StandardMaterial glass(Vec3 colour) {
    import::StandardMaterial material = coloured(colour);
    material.roughness = 0.0F;
    material.transmission = 1.0F;
    return material;
}

inline i32 lane(u32 texel, u32 index) {
    return static_cast<i32>((texel >> (8U * index)) & 0xFFU);
}
/// The largest difference of a channel in any pixel.
inline i32 apart(const Picture& a, const Picture& b) {
    i32 worst = 0;
    for (usize at = 0; at < a.size(); ++at) {
        for (u32 index = 0; index < 3U; ++index) {
            worst = std::max(worst, std::abs(lane(a[at], index) - lane(b[at], index)));
        }
    }
    return worst;
}

}  // namespace cy::sample::shadow_studio
