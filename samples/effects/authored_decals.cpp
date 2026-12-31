// SPDX-License-Identifier: MIT
// See authored_decals.h.

#include "authored_decals.h"

#include "authored_fields.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <numbers>
#include <string>

namespace cy::sample::effects {
namespace {

using rendering::DecalInstance;
using rendering::pipeline::kNoMaterialTexture;

/// `cy-editor-services`' `ENGINE_FIELDS` has the same.
constexpr FieldRange kFadeAngle{1.0F, 89.0F};
constexpr FieldRange kDistance{1.0F, 10000.0F};
constexpr f32 kDefaultAngle = 65.0F;
constexpr f32 kDefaultDistance = 100.0F;
/// The share of a decal's distance over which it is whole.
constexpr f32 kWholeShare = 0.75F;
/// The share of the box's height, from its top and its bottom, over which the decal fades out.
constexpr f32 kSoftEnds = 0.15F;

/// The box a unit cube about the object's origin becomes, painted along its own -Y.
void stand(const Transform& stands, DecalInstance& decal) noexcept {
    decal.center = stands.translation;
    decal.half_extent =
        Vec3{std::abs(stands.scale.x), std::abs(stands.scale.z), std::abs(stands.scale.y)} * 0.5F;
    // The picture's right, its down, and out of the surface. Seen from above with the camera to the
    // south it is upright: its top is to the north, which is -Z.
    decal.axis_x = stands.rotation * Vec3{1.0F, 0.0F, 0.0F};
    decal.axis_y = stands.rotation * Vec3{0.0F, 0.0F, 1.0F};
    decal.axis_z = stands.rotation * Vec3{0.0F, 1.0F, 0.0F};
}

/// Sixteen bits to a number, which holds them exactly.
void append_identity(const AssetId& image, std::vector<f32>& said) {
    for (const u64 half : {image.high(), image.low()}) {
        for (u32 shift = 0; shift < 64U; shift += 16U) {
            said.push_back(static_cast<f32>((half >> shift) & 0xFFFFU));
        }
    }
}

[[nodiscard]] AuthoredDecal read_decal(const WorldNode& node, const ComponentReader& from) {
    AuthoredDecal out;
    out.identity = node.identity;
    if (const std::string named(from.text("image")); !named.empty()) {
        const auto image = AssetId::parse(named);
        out.image = image ? *image : AssetId{};
        out.image_unknown = out.image.is_nil();
    }
    const f32 opacity = number(from, "opacity", 1.0F, FieldRange{});
    out.paint.albedo = Vec3{number(from, "colour.r", 1.0F, FieldRange{}),
                            number(from, "colour.g", 1.0F, FieldRange{}),
                            number(from, "colour.b", 1.0F, FieldRange{})};
    out.paint.roughness = number(from, "roughness", 0.8F, FieldRange{});
    out.paint.edge_softness = kSoftEnds;
    DecalInstance& placed = out.placed;
    placed.weights = rendering::DecalBlendWeights{.albedo = opacity,
                                                  .normal = 0.0F,
                                                  .roughness = opacity,
                                                  .metallic = opacity,
                                                  .emission = 0.0F};
    placed.fade_angle_radians =
        number(from, "fade_angle", kDefaultAngle, kFadeAngle) * (std::numbers::pi_v<f32> / 180.0F);
    placed.fade_end = number(from, "distance_metres", kDefaultDistance, kDistance);
    placed.fade_start = placed.fade_end * kWholeShare;
    placed.sort_order =
        static_cast<i32>(std::clamp<i64>(from.integer("order", 0), -1'000'000, 1'000'000));
    placed.channels = from.flag("on_characters", false) ? rendering::kAllChannels : kDecalReceiver;
    return out;
}

}  // namespace

std::vector<AuthoredDecal> read_decals(const World& world) {
    return read_drawn_decals(world, {});
}

std::vector<AuthoredDecal> read_drawn_decals(const World& world, Span<const u64> hidden) {
    std::vector<AuthoredDecal> out;
    if (!declares(world, "Decal")) {
        return out;
    }
    usize shown = 0;
    for (const WorldNode& node : world.nodes()) {
        const ComponentReader from(world, node, "Decal");
        if (!node.live || !from.present()) {
            continue;
        }
        AuthoredDecal decal = read_decal(node, from);
        decal.shown = node.shown() && !std::ranges::binary_search(hidden, node.identity) &&
                      from.flag("enabled", true) && decal.placed.weights.albedo > 0.0F &&
                      shown < kMostDecals;
        shown += decal.shown ? 1U : 0U;
        Transform stands;
        (void)scene::serialization::world_transform_of(world, node, stands);
        stand(stands, decal.placed);
        out.push_back(decal);
    }
    return out;
}

void outline_decal(const AuthoredDecal& decal, std::vector<Vec3>& ends) {
    const DecalInstance& box = decal.placed;
    const Vec3 across = box.axis_x * box.half_extent.x;
    const Vec3 along = box.axis_y * box.half_extent.y;
    const Vec3 out = box.axis_z * box.half_extent.z;
    const Vec3 corners[4] = {across + along, along - across, (across + along) * -1.0F,
                             across - along};
    for (usize at = 0; at < 4; ++at) {
        const Vec3 one = box.center + corners[at];
        const Vec3 next = box.center + corners[(at + 1U) % 4U];
        ends.insert(ends.end(),
                    {one + out, next + out, one - out, next - out, one + out, one - out});
    }
    // An arrow down the middle.
    const f32 barb = math::min(box.half_extent.x, box.half_extent.z) * 0.3F;
    const Vec3 tip = box.center - out;
    const Vec3 side = box.axis_x * barb;
    const Vec3 back = box.axis_z * barb;
    ends.insert(ends.end(),
                {box.center + out, tip, tip, tip + back + side, tip, tip + back - side});
}

void AuthoredDecals::read(const World& world) {
    authored_ = read_drawn_decals(world, {hidden_.data(), hidden_.size()});
}

void AuthoredDecals::add(const AuthoredDecal& look, DecalInstance placed,
                         const DecalImages& images) {
    rendering::decals::DecalMaterial paint = look.paint;
    if (look.image_unknown || !look.image.is_nil()) {
        paint.mask_texture =
            look.image_unknown ? kNoMaterialTexture : images.slot(images.user, look.image);
        paint.mask_is_image = true;
        // One whose image cannot be had is not a plain patch in its place.
        if (paint.mask_texture == kNoMaterialTexture) {
            if (std::ranges::find(without_image_, look.identity) == without_image_.end()) {
                without_image_.push_back(look.identity);
            }
            return;
        }
    }
    placed.weights = look.placed.weights;
    placed.channels = look.placed.channels;
    placed.material_index = static_cast<u32>(paints_.size());
    placed.id = instances_.size() + 1U;
    instances_.push_back(placed);
    paints_.push_back(paint);
}

void AuthoredDecals::gather(const DecalImages& images) {
    instances_.clear();
    paints_.clear();
    without_image_.clear();
    for (const AuthoredDecal& decal : authored_) {
        if (decal.shown) {
            add(decal, decal.placed, images);
        }
    }
    for (const PlacedDecal& decal : placed_) {
        const auto like = std::ranges::find(authored_, decal.like, &AuthoredDecal::identity);
        if (like != authored_.end()) {
            add(*like, decal.placed, images);
        }
    }
}

Status AuthoredDecals::prepare(const DecalImages& images) noexcept {
    gather(images);
    if (instances_.empty()) {
        return ok();
    }
    if (!initialized_) {
        table_.initialize(*device_, *allocator_);
        initialized_ = true;
    }
    const usize words = rendering::decals::kDecalHeaderWords +
                        (instances_.size() * rendering::decals::kDecalRecordWords);
    const u32 rows = rendering::decals::decal_table_rows(words);
    // Twice what is asked for, so that a game's decals do not make a texture each few frames.
    return table_.rows() >= rows ? ok() : table_.reserve(rows * 2U);
}

void AuthoredDecals::append_to(std::vector<f32>& said) const {
    for (const AuthoredDecal& decal : authored_) {
        if (!decal.shown) {
            continue;
        }
        said.insert(said.end(), {3.0F, decal.paint.albedo.x, decal.paint.albedo.y,
                                 decal.paint.albedo.z, decal.paint.roughness,
                                 decal.placed.weights.albedo, decal.placed.fade_angle_radians,
                                 decal.placed.fade_end, static_cast<f32>(decal.placed.sort_order)});
        append_identity(decal.image, said);
    }
}

Status AuthoredDecals::attach(rendering::RenderGraph& graph,
                              rendering::assembly::AssemblyView& view, Vec3 eye) noexcept {
    near_.clear();
    if (slot_ != kNoMaterialTexture) {
        std::ranges::copy_if(instances_, std::back_inserter(near_), [eye](const auto& decal) {
            return length(decal.center - eye) < decal.fade_end + length(decal.half_extent);
        });
    }
    active_ = !near_.empty();
    if (!active_) {
        return ok();
    }
    const Span<const DecalInstance> decals(near_.data(), near_.size());
    if (Status sized = order_.resize(decals.size()); !sized) {
        return sized;
    }
    (void)rendering::decal_application_order(decals, order_.span());
    rendering::decals::DecalTableInput input;
    input.decals = decals;
    input.order = order_.span();
    input.materials = {paints_.data(), paints_.size()};
    input.origin = eye;
    if (Status packed = rendering::decals::pack_decal_table(input, words_); !packed) {
        return packed;
    }
    const Expected<rendering::ResourceId, Error> declared = table_.declare_upload(graph);
    if (!declared) {
        return make_unexpected(declared.error());
    }
    resource_ = *declared;
    view.decals = decals;
    return table_.stage(words_.span());
}

void AuthoredDecals::declare(rendering::assembly::FrameSinks& sinks) {
    if (!active_) {
        return;
    }
    rendering::FramePassCallback& opaque =
        sinks.passes[static_cast<usize>(rendering::FramePassKind::Opaque)];
    reads_.assign(opaque.reads.begin(), opaque.reads.end());
    reads_.push_back(rendering::FrameResourceRead{resource_, rhi::Access::FragmentSampledRead});
    opaque.reads = {reads_.data(), reads_.size()};
}

void AuthoredDecals::settle(rendering::pipeline::FrameViewData& data) const noexcept {
    if (active_) {
        rendering::decals::write_decal_frame(slot_, table_.rows(), 0, data);
    }
}

}  // namespace cy::sample::effects
