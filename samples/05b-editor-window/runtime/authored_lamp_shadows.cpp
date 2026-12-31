// SPDX-License-Identifier: MIT
#include "authored_lamp_shadows.h"

#include <algorithm>

namespace cy::sample::editor_window {

using namespace rendering::pipeline;

namespace {

/// A spot's soft edge needs what the lamps' atlas has beside it, and the spots' own has not.
[[nodiscard]] bool soft_spot(const render::LightDescription& light) noexcept {
    return light.kind == render::LightKind::Spot && light.casts_shadow && light.source_width > 0.0F;
}

}  // namespace

void AuthoredLampShadows::follow(rhi::Device& device,
                                 Span<const render::LightDescription> lights) noexcept {
    const auto casting = static_cast<u32>(std::ranges::count_if(lights, casts_lamp_shadow));
    active_ = casting != 0U || std::ranges::any_of(lights, soft_spot);
    if (!active_) {
        return;
    }
    // It never shrinks: a lamp that goes out for a moment does not make every other's map again.
    const u32 cells = std::max(lamp_cells_for(casting), maps_.cells());
    const Expected<bool, Error> made = atlas_.make_room(device, cells);
    if (!made || !blocks_.make_room(device, kLampAtlasWidth, atlas_.height())) {
        // Without its maps a frame is lit through what stands in the way, and is still a frame.
        active_ = false;
        maps_.forget();
        return;
    }
    if (*made) {
        maps_.forget();
        blocks_.forget();
    }
    maps_.set_cells(cells);
}

rendering::ResourceId AuthoredLampShadows::declare(
    rendering::RenderGraph& graph, FrameRecorder& recorder,
    Span<const rendering::ResourceId> reads) noexcept {
    blocks_target_ = rendering::kInvalidResource;
    const rendering::ResourceId atlas = atlas_.declare(graph, recorder, maps_, reads);
    if (atlas != rendering::kInvalidResource) {
        blocks_target_ = blocks_.import_into(graph);
        blocks_.declare(graph, atlas, maps_.tiles());
    }
    return atlas;
}

Status AuthoredLampShadows::plan(Span<const render::LightDescription> lights,
                                 Span<const SpotShadow> spots, const ShadowMoment& moment,
                                 rendering::assembly::AssemblyView& view) noexcept {
    if (Status compared = watch_.finish(); !compared) {
        return compared;
    }
    if (Status planned = maps_.plan(lights, spots, watch_.changed(), watch_.restless(), moment);
        !planned) {
        return planned;
    }
    view.spot_shadow_casters = maps_.casters();
    return ok();
}

void AuthoredLampShadows::apply(rhi::BindlessIndex slot,
                                rendering::assembly::FrameAssembly& assembly,
                                FrameUpload& upload) const noexcept {
    for (const LampShadow& lamp : maps_.lamps()) {
        assembly.set_light_shadow_slot(lamp.light, lamp.cell);
    }
    upload.spot_shadows = maps_.clips();
    write_lamp_shadows(slot, maps_, upload.view);
}

void AuthoredLampShadows::light_fog(rendering::fog::FogLamps& lamps) const noexcept {
    static_assert(rendering::fog::kMaxFogPointShadows == kMaxLampShadows);
    for (const LampShadow& lamp : maps_.lamps()) {
        const LampCell cell = lamp_cell(lamp.cell);
        lamps.points[lamp.cell] = {cell.x, cell.y, cell.side, lamp.strength};
    }
    lamps.point_count = maps_.cells();
}

void AuthoredLampShadows::ended(bool drawn) noexcept {
    if (!drawn && active_) {
        maps_.forget();
        atlas_.forget();
        blocks_.forget();
    }
}

}  // namespace cy::sample::editor_window
