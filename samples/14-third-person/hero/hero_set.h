// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_THIRD_PERSON_HERO_SET_H
#define CY_SAMPLE_THIRD_PERSON_HERO_SET_H
// hero_set.h — what `cy_hero_cook` writes and the sample reads: the hero's package.
//
// ONE PACKAGE, EACH RECORD UNDER A FIXED ID: the skeleton, the clips and the compiled pose program
// in the animation runtime's own cooked records, which `cy::animation::AnimationLibrary` loads by
// id; the skinned mesh in this file's record; and the four pictures of its material in the map
// kit's texture record, mips built.

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/math/vec.h>
#include <cy/core/values/asset_id.h>

#include <vector>

#include "map_format.h"

namespace sample::tps {

inline constexpr cy::u64 kHeroNamespace = 0x14A0'0000'0000'0001ULL;
inline constexpr cy::AssetId kHeroSkeletonAsset{kHeroNamespace, 1};
inline constexpr cy::AssetId kHeroProgramAsset{kHeroNamespace, 2};
inline constexpr cy::AssetId kHeroMeshAsset{kHeroNamespace, 3};

/// The clips, in the order their ids and the pose program's samples take.
enum HeroClip : cy::u32 { kIdle = 0, kWalk, kJog, kJump, kFall, kLand, kLeap, kReach, kHeroClips };
inline constexpr cy::AssetId kHeroClipAssets[kHeroClips] = {
    {kHeroNamespace, 10}, {kHeroNamespace, 11}, {kHeroNamespace, 12}, {kHeroNamespace, 13},
    {kHeroNamespace, 14}, {kHeroNamespace, 15}, {kHeroNamespace, 16}, {kHeroNamespace, 17}};

/// The material's pictures: base colour and emission in sRGB; the normal map; occlusion, roughness
/// and metalness in one.
enum HeroPicture : cy::u32 { kAlbedo = 0, kNormal, kOrm, kEmission, kHeroPictures };
inline constexpr cy::AssetId kHeroPictureAssets[kHeroPictures] = {
    {kHeroNamespace, 20}, {kHeroNamespace, 21}, {kHeroNamespace, 22}, {kHeroNamespace, 23}};

struct HeroVertex {
    cy::Vec3 position;
    cy::Vec3 normal;
    cy::Vec2 uv;
    /// Up to four joints of the skeleton, and how much of 255 each has.
    cy::u8 joints[4] = {};
    cy::u8 weights[4] = {};
};

struct HeroMesh {
    cy::u32 joint_count = 0;
    std::vector<HeroVertex> vertices;
    std::vector<cy::u32> indices;
};

/// The hero as the renderer draws it.
struct HeroLook {
    HeroMesh mesh;
    rts::map::TextureData pictures[kHeroPictures];
};

void encode_hero_mesh(const HeroMesh& mesh, std::vector<cy::u8>& out);
/// Refuses a record that is not the size it declares, an index outside the vertices and a joint
/// outside the skeleton.
[[nodiscard]] cy::Status decode_hero_mesh(cy::Span<const cy::u8> bytes, HeroMesh& out);

}  // namespace sample::tps

#endif  // CY_SAMPLE_THIRD_PERSON_HERO_SET_H
