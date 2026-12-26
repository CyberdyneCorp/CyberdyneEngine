// SPDX-License-Identifier: MIT
#include <cy/editor/foliage_service.h>

#include <cy/editor/terrain_service.h>

#include <cmath>
#include <string_view>
#include <utility>

#include "service_wire.h"

namespace cy::editor {
namespace {

using foliage::PaintDab;
using foliage::PaintOp;
using foliage::PaintSpecies;
using foliage::PaintStroke;

/// The enabled byte of a stroke still being made. It is placed like any other.
constexpr u8 kInProgress = 2;
constexpr usize kMaxKeyBytes = 64;

[[nodiscard]] Status refuse(const char* message) noexcept {
    return fail(ErrorCode::InvalidArgument, message);
}

[[nodiscard]] bool within(f32 value, f32 low, f32 high) noexcept {
    return std::isfinite(value) && value >= low && value <= high;
}

[[nodiscard]] Status read_species(wire::Reader& reader, Array<std::string>& keys,
                                  Array<PaintSpecies>& out) noexcept {
    const std::string_view key = reader.read_text();
    PaintSpecies species;
    species.grass = reader.read_u8() != 0;
    species.spacing_metres = reader.read_f32();
    species.scale_min = reader.read_f32();
    species.scale_max = reader.read_f32();
    species.max_lean_degrees = reader.read_f32();
    if (reader.failed()) {
        return refuse("foliage.evaluate: a species is truncated");
    }
    if (key.empty() || key.size() > kMaxKeyBytes) {
        return refuse("foliage.evaluate: a species' key is empty or longer than 64 bytes");
    }
    std::string named(key);
    species.id = foliage::species_id(named.c_str());
    if (Status pushed = keys.push_back(std::move(named)); !pushed) {
        return pushed;
    }
    return out.push_back(species);
}

[[nodiscard]] Status read_dabs(wire::Reader& reader, u32 count, Array<PaintDab>& out) noexcept {
    for (u32 index = 0; index < count; ++index) {
        PaintDab dab;
        dab.x = reader.read_f32();
        dab.z = reader.read_f32();
        dab.pressure = reader.read_f32();
        if (reader.failed()) {
            return refuse("foliage.evaluate: a stroke's dabs are truncated");
        }
        if (!within(dab.x, 0.0F, 1.0F) || !within(dab.z, 0.0F, 1.0F) ||
            !within(dab.pressure, 0.0F, 1.0F)) {
            return refuse("foliage.evaluate: a dab lies outside the terrain or its pressure is");
        }
        if (Status pushed = out.push_back(dab); !pushed) {
            return pushed;
        }
    }
    return ok();
}

[[nodiscard]] Status read_stroke(wire::Reader& reader, Array<PaintDab>& dabs,
                                 Array<PaintStroke>& out) noexcept {
    PaintStroke stroke;
    stroke.species = reader.read_u32();
    const u8 op = reader.read_u8();
    const u8 enabled = reader.read_u8();
    stroke.radius = reader.read_f32();
    stroke.falloff = reader.read_f32();
    stroke.density = reader.read_f32();
    stroke.limits.min_slope_degrees = reader.read_f32();
    stroke.limits.max_slope_degrees = reader.read_f32();
    stroke.limits.min_height = reader.read_f32();
    stroke.limits.max_height = reader.read_f32();
    stroke.dab_count = reader.read_u32();
    if (reader.failed()) {
        return refuse("foliage.evaluate: a stroke is truncated");
    }
    if (op > static_cast<u8>(PaintOp::Erase) || enabled > kInProgress) {
        return refuse("foliage.evaluate: a stroke's operation or its state is unknown");
    }
    if (!within(stroke.radius, 0.01F, 10000.0F)) {
        return refuse("foliage.evaluate: a stroke's radius is out of range");
    }
    if (stroke.dab_count == 0 || stroke.dab_count > kMaxFoliageDabs - dabs.size()) {
        return refuse("foliage.evaluate: a stroke has no dabs, or the stack has too many");
    }
    stroke.op = static_cast<PaintOp>(op);
    stroke.first_dab = static_cast<u32>(dabs.size());
    if (Status read = read_dabs(reader, stroke.dab_count, dabs); !read) {
        return read;
    }
    return enabled == 0 ? ok() : out.push_back(stroke);
}

}  // namespace

FoliagePreview::FoliagePreview(Allocator& allocator) noexcept
    : allocator_(&allocator), stack_(allocator), painted_(allocator) {}

Status FoliagePreview::decode(Span<const u8> request, Stack& out) noexcept {
    wire::Reader reader(request);
    if (reader.read_u32() != kFoliageRequestFormat) {
        return refuse("foliage.evaluate: the request format is not 1");
    }
    out.terrain_low = reader.read_u64();
    out.terrain_high = reader.read_u64();
    out.seed = reader.read_u64();
    const u32 species = reader.read_u32();
    if (reader.failed() || species > foliage::kMaxPaintSpecies) {
        return refuse("foliage.evaluate: the header is truncated or lists over sixteen species");
    }
    for (u32 index = 0; index < species; ++index) {
        if (Status read = read_species(reader, out.keys, out.species); !read) {
            return read;
        }
    }
    const u32 strokes = reader.read_u32();
    if (reader.failed() || strokes > kMaxFoliageStrokes) {
        return refuse("foliage.evaluate: the stack is truncated or has more than 4096 strokes");
    }
    for (u32 index = 0; index < strokes; ++index) {
        if (Status read = read_stroke(reader, out.dabs, out.strokes); !read) {
            return read;
        }
    }
    if (!reader.complete()) {
        return refuse("foliage.evaluate: bytes follow the last stroke");
    }
    return foliage::validate_paint(
        {out.seed, out.species.span(), out.strokes.span(), out.dabs.span()});
}

bool FoliagePreview::stands_on(const Stack& stack, const TerrainPreview& terrain) noexcept {
    return terrain.snapshot() != nullptr && terrain.terrain_low() == stack.terrain_low &&
           terrain.terrain_high() == stack.terrain_high;
}

foliage::PaintRequest FoliagePreview::strokes(const TerrainPreview& terrain) const noexcept {
    if (!stands_on(stack_, terrain)) {
        return {stack_.seed, stack_.species.span(), {}, {}};
    }
    return {stack_.seed, stack_.species.span(), stack_.strokes.span(), stack_.dabs.span()};
}

Status FoliagePreview::place(const Stack& stack, const TerrainPreview& terrain) noexcept {
    const foliage::RegionGround ground(terrain.region(), *terrain.snapshot());
    if (!stands_on(stack, terrain)) {
        return painted_.update({stack.seed, stack.species.span(), {}, {}}, ground);
    }
    Array<PaintDab> dabs(*allocator_);
    if (Status copied = dabs.append(stack.dabs.span()); !copied) {
        return copied;
    }
    for (PaintDab& dab : dabs.span()) {
        dab.x *= terrain.region().extent;
        dab.z *= terrain.region().extent;
    }
    return painted_.update({stack.seed, stack.species.span(), stack.strokes.span(), dabs.span()},
                           ground);
}

Status FoliagePreview::evaluate(Span<const u8> request, const TerrainPreview& terrain,
                                Array<u8>& reply) noexcept {
    Stack stack(*allocator_);
    if (Status decoded = decode(request, stack); !decoded) {
        return decoded;
    }
    const bool stands = stands_on(stack, terrain);
    if (terrain.snapshot() != nullptr) {
        if (Status placed = place(stack, terrain); !placed) {
            return placed;
        }
    }
    stack_ = std::move(stack);

    reply.clear();
    wire::Writer writer(reply);
    writer.u32v(kFoliageReplyFormat)
        .u64v(painted_.revision())
        .u64v(stands ? terrain.generation() : 0)
        .u32v(stands ? painted_.rebuilt() : 0)
        .u32v(static_cast<u32>(stack_.species.size()));
    for (usize index = 0; index < stack_.species.size(); ++index) {
        const foliage::PaintCounts counts =
            stands ? painted_.counts()[index] : foliage::PaintCounts{};
        writer.u32v(counts.grown)
            .u32v(counts.refused_slope)
            .u32v(counts.refused_height)
            .u32v(counts.refused_ground);
    }
    return writer.status();
}

void FoliagePreview::follow(const TerrainPreview& terrain) noexcept {
    if (terrain.snapshot() == nullptr || (stack_.strokes.empty() && painted_.clusters().empty())) {
        return;
    }
    if (place(stack_, terrain)) {
        return;
    }
    // The strokes cannot be placed on this terrain. The editor's next request is answered with why;
    // until then nothing stands on ground that has moved.
    const foliage::RegionGround ground(terrain.region(), *terrain.snapshot());
    (void)painted_.update({}, ground);
}

}  // namespace cy::editor
