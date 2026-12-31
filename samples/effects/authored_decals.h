// SPDX-License-Identifier: MIT
#pragma once
// The pictures an authored world has on its surfaces: a poster, a stain, a painted line, a scorch.
//
// A `Decal` is an object with a `Transform`. It is a box as large as the object's scale, in metres,
// and it paints whatever of the world is inside it, downwards: along the box's own -Y, so that one
// laid on the ground needs no turning. What it paints is lit with the surface it is on.
//
//   Decal
//     enabled          (bool)
//     image            (text)  a texture of the project, or empty for a plain patch. Its alpha says
//                              where the decal is; its colour is multiplied by `colour`.
//     colour.r .g .b   (float) 0 to 1
//     roughness        (float) 0 to 1
//     opacity          (float) 0 to 1
//     fade_angle       (float) degrees from the way it is painted at which a surface takes nothing
//     distance_metres  (float) from the camera, where it is gone; it fades over the last quarter
//     order            (int)   a higher one lies over a lower one
//     on_characters    (bool)  whether it is painted on what is posed, too
//
// AN ANIMATED CHARACTER TAKES NONE unless a decal asks to be on them: what walks through the box of
// a stain would have the stain slide over it.
//
// A GAME ADDS MORE while it plays (`PlacedDecal`), each with the look of a `Decal` of the world,
// shown or not. How many there can be is the game's budget's:
// src/game_backend/play/src/play_decals.h.

#include "authored_shade.h"

#include <cy/core/values/asset_id.h>
#include <cy/rendering/decals/decal_table.h>
#include <cy/rendering/lighting/decals.h>

#include <string>
#include <vector>

namespace cy::sample::effects {

/// The layer by which a surface takes a decal that is not `on_characters`: the frame puts all it
/// draws on it, but what a skeleton moves. Lamps and views are matched by the first, where
/// everything is.
inline constexpr u32 kDecalReceiver = 1U << 31U;

/// The most a world's own can be. The rest are not drawn.
inline constexpr usize kMostDecals = 1024;

struct AuthoredDecal {
    /// The object.
    u64 identity = 0;
    /// Whether the world itself has it on its surfaces, and not only for a game to place.
    bool shown = false;
    /// A cooked texture. Nil for none.
    AssetId image;
    /// The world names an image that is no texture's identity, such as the path of its file.
    bool image_unknown = false;
    rendering::DecalInstance placed;
    rendering::decals::DecalMaterial paint;
};

/// One that a game placed: the look, the opacity and what takes it are those of the world's object
/// `like`; the box, the fades and the order its own.
struct PlacedDecal {
    u64 like = 0;
    rendering::DecalInstance placed;
};

/// Every decal of a world, in the order of its objects. Past `kMostDecals` none is shown.
[[nodiscard]] std::vector<AuthoredDecal> read_decals(const scene::serialization::World& world);
/// The same, with none shown of an object in `hidden`, identities in ascending order.
[[nodiscard]] std::vector<AuthoredDecal> read_drawn_decals(const scene::serialization::World& world,
                                                           Span<const u64> hidden);

/// The twelve edges of a decal's box, two ends each, and the arrow it is painted along.
void outline_decal(const AuthoredDecal& decal, std::vector<Vec3>& ends);

/// Where an image is in the frame's texture table: the frame's own cache of a project's textures.
struct DecalImages {
    rhi::BindlessIndex (*slot)(void* user, const AssetId& image) noexcept = nullptr;
    void* user = nullptr;
};

class AuthoredDecals {
public:
    AuthoredDecals(Allocator& allocator, rhi::Device& device) noexcept
        : allocator_(&allocator), device_(&device), order_(allocator), words_(allocator) {}

    void read(const scene::serialization::World& world);
    /// The objects whose own decals the next frames leave out, identities in ascending order.
    void hide(Span<const u64> hidden) { hidden_.assign(hidden.begin(), hidden.end()); }
    /// The game's, for the next frames.
    void place(Span<const PlacedDecal> placed) { placed_.assign(placed.begin(), placed.end()); }
    /// Outside a frame.
    [[nodiscard]] Status prepare(const DecalImages& images) noexcept;
    /// What changes the picture when it changes, but for where the decals are.
    void append_to(std::vector<f32>& said) const;

    [[nodiscard]] bool wanted() const noexcept { return !instances_.empty(); }
    [[nodiscard]] rhi::TextureViewHandle view() const noexcept { return table_.view(); }
    void put(rhi::BindlessIndex slot) noexcept { slot_ = slot; }

    [[nodiscard]] Status attach(rendering::RenderGraph& graph,
                                rendering::assembly::AssemblyView& view, Vec3 eye) noexcept;
    /// The opaque pass reads the table, besides what it reads already.
    void declare(rendering::assembly::FrameSinks& sinks);
    [[nodiscard]] bool active() const noexcept { return active_; }
    void settle(rendering::pipeline::FrameViewData& data) const noexcept;

    /// The world's, for the editor's marks.
    [[nodiscard]] Span<const AuthoredDecal> authored() const noexcept {
        return {authored_.data(), authored_.size()};
    }
    /// The objects whose image cannot be had, which are drawn as nothing.
    [[nodiscard]] Span<const u64> without_image() const noexcept {
        return {without_image_.data(), without_image_.size()};
    }
    /// How many the last frame had near enough to be seen.
    [[nodiscard]] usize drawn() const noexcept { return active_ ? near_.size() : 0; }

private:
    void gather(const DecalImages& images);
    void add(const AuthoredDecal& look, rendering::DecalInstance placed, const DecalImages& images);

    Allocator* allocator_;
    rhi::Device* device_;
    std::vector<AuthoredDecal> authored_;
    std::vector<PlacedDecal> placed_;
    std::vector<u64> hidden_;
    std::vector<u64> without_image_;
    std::vector<rendering::DecalInstance> instances_;
    std::vector<rendering::DecalInstance> near_;
    std::vector<rendering::decals::DecalMaterial> paints_;
    Array<u32> order_;
    Array<u32> words_;
    rendering::decals::DecalTableTexture table_;
    std::vector<rendering::FrameResourceRead> reads_;
    rendering::ResourceId resource_ = rendering::kInvalidResource;
    rhi::BindlessIndex slot_ = rendering::pipeline::kNoMaterialTexture;
    bool initialized_ = false;
    bool active_ = false;
};

}  // namespace cy::sample::effects
