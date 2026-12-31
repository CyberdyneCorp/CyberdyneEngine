// SPDX-License-Identifier: MIT
#pragma once
// The textures of a glTF's materials: which image each map names, and the cooked textures made of
// them. The engine's standard material wants a colour with its cut-out in alpha, a normal map, one
// packed map of occlusion, roughness and metallic, and an emissive colour; what glTF says in other
// words — a normal scale, an occlusion strength, two images for the packed map — is worked into the
// texels here, so that nothing at run time knows a material came from glTF.

#include <cy/core/math/vec.h>
#include <cy/import/image_codecs.h>
#include <cy/import/json.h>
#include <cy/import/model.h>

#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace cy::import {

/// How a map's coordinates are placed: `KHR_texture_transform`.
struct GltfTransform {
    f32 offset[2] = {0.0F, 0.0F};
    f32 rotation = 0.0F;
    f32 scale[2] = {1.0F, 1.0F};

    [[nodiscard]] bool operator==(const GltfTransform&) const noexcept = default;
    [[nodiscard]] Vec2 place(Vec2 uv) const noexcept;
};

/// One map of a material, as the document names it.
struct GltfMap {
    /// The image, or -1 for a map the material does not have.
    i32 image = -1;
    TextureWrap wrap[2] = {TextureWrap::Repeat, TextureWrap::Repeat};
    GltfTransform transform;
    /// The normal map's scale, or occlusion's strength.
    f32 amount = 1.0F;

    [[nodiscard]] bool present() const noexcept { return image >= 0; }
};

/// The maps of one material that can be carried. The rest have been reported.
struct GltfMaterialMaps {
    GltfMap base_color;
    GltfMap normal;
    GltfMap metallic_roughness;
    GltfMap occlusion;
    GltfMap emissive;
    /// Its red is how much of `transmission_factor` a place has.
    GltfMap transmission;
    f32 transmission_factor = 0.0F;
    /// Where the coordinates of a primitive with this material go, for all of its maps.
    GltfTransform transform;
};

/// The material extensions that are read, beside the textures' own transform.
inline constexpr std::string_view kEmissiveStrengthExtension = "KHR_materials_emissive_strength";
inline constexpr std::string_view kTransmissionExtension = "KHR_materials_transmission";

/// Reads the maps of every material, and cooks and links their textures.
class GltfTextures {
public:
    GltfTextures(const JsonDocument& json, const std::vector<Span<const u8>>& buffers,
                 const ImportRequest& request, SubAssetNames& names, ImportResult& out) noexcept
        : json_(&json), buffers_(&buffers), request_(&request), names_(&names), out_(&out) {}

    /// Read what every material names, and report what is not carried.
    [[nodiscard]] Status read() noexcept;

    /// Cook the textures of material `index`, whose record already has its factors and alpha mode.
    [[nodiscard]] Status link(usize index, StandardMaterial& record) noexcept;

    /// How much light a sheet of material `index` lets through: `StandardMaterial::transmission`.
    [[nodiscard]] f32 transmission_of(usize index) const noexcept;

    /// Whether any material has a map, and so whether a mesh needs its coordinates.
    [[nodiscard]] bool any() const noexcept { return any_; }

    /// Where the coordinates of a primitive with this material go.
    [[nodiscard]] GltfTransform transform_of(usize material) const noexcept;

private:
    /// What an image of the document turned out to be.
    enum class ImageState : u8 { Unread, Read, Refused };
    struct Image {
        ImageState state = ImageState::Unread;
        ImageData pixels;
        std::string name;
    };

    [[nodiscard]] Status report(const char* code, std::string_view detail,
                                std::string_view subject) noexcept;
    [[nodiscard]] Status read_material(usize index) noexcept;
    [[nodiscard]] Status read_transmission(JsonRef material, std::string_view name,
                                           GltfMaterialMaps& maps) noexcept;
    [[nodiscard]] Status read_map(JsonRef reference, std::string_view material,
                                  GltfMap& map) noexcept;
    [[nodiscard]] Status agree_on_transform(std::string_view material,
                                            GltfMaterialMaps& maps) noexcept;
    [[nodiscard]] Status report_extensions(JsonRef material, std::string_view name) noexcept;

    /// The pixels of an image, or null once it has been refused and reported.
    [[nodiscard]] Expected<const Image*, Error> image(i32 index) noexcept;
    [[nodiscard]] Expected<ImageData, Error> decode(JsonRef image, std::string_view uri) noexcept;
    [[nodiscard]] Status refuse(const Error& error, std::string_view subject) noexcept;

    /// What the alpha of a colour texture is kept for.
    enum class Alpha : u8 { None, CutOut, Blend };
    [[nodiscard]] Expected<std::string, Error> colour_texture(const GltfMap& map,
                                                              Alpha alpha) noexcept;
    /// The base colour, white where there is none, with how much light goes through in its alpha.
    [[nodiscard]] Expected<std::string, Error> glass_texture(const GltfMap& colour,
                                                             const GltfMap& through) noexcept;
    [[nodiscard]] Expected<std::string, Error> normal_texture(const GltfMap& map) noexcept;
    [[nodiscard]] Expected<std::string, Error> packed_texture(const GltfMap& surface,
                                                              const GltfMap& occlusion) noexcept;
    [[nodiscard]] Expected<std::string, Error> missing_texture() noexcept;
    [[nodiscard]] Expected<std::string, Error> add(const std::string& key, std::string_view name,
                                                   i32 image, ImageData pixels, bool srgb,
                                                   Alpha alpha) noexcept;

    const JsonDocument* json_;
    const std::vector<Span<const u8>>* buffers_;
    const ImportRequest* request_;
    SubAssetNames* names_;
    ImportResult* out_;
    std::vector<GltfMaterialMaps> materials_;
    std::vector<Image> images_;
    /// The sub-asset each use of an image was cooked to.
    std::map<std::string, std::string> cooked_;
    bool any_ = false;
};

}  // namespace cy::import
