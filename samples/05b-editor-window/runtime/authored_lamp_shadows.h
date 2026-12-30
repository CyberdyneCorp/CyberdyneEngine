// SPDX-License-Identifier: MIT
#pragma once
// The shadows of a world's point lamps, as the viewport, Play and a packaged game draw them.
//
// A lamp casts when its light says `casts_shadow` and it has a size (`source_width`); worlds made
// before lamps cast have no size on a point light, and get nothing of this: no atlas, no pass, no
// comparison of what stands where. While a world has such a lamp the spots' maps are in the same
// atlas, and are kept from frame to frame with the lamps'.
//
//     lamps.follow(device, lights);                 // before the textures are bound: `view()`
//     lamps.begin(); for (each that casts) lamps.watch(caster);
//     lamps.plan(lights, spots, moment, view);      // the views of the assembly
//     map = lamps.declare(graph, recorder, reads);  // instead of the spots' own atlas
//     lamps.apply(slot, assembly, upload);          // after the frame is assembled
//     lamps.ended(whether it was drawn);

#include <cy/core/memory/allocator.h>
#include <cy/rendering/assembly/frame_assembly.h>
#include <cy/rendering/fog/lamps.h>
#include <cy/rendering/pipeline/lamp_shadows.h>
#include <cy/rendering/pipeline/shadow_blocks.h>

namespace cy::sample::editor_window {

class AuthoredLampShadows {
public:
    explicit AuthoredLampShadows(Allocator& allocator) noexcept
        : watch_(allocator), maps_(allocator) {}

    /// With the device idle.
    void destroy() noexcept {
        atlas_.destroy();
        blocks_.destroy();
    }
    /// Have an atlas for the world's casting lamps, when it has any, or a spot that has a size.
    /// With no frame in flight.
    void follow(rhi::Device& device, Span<const render::LightDescription> lights) noexcept;
    /// Whether this frame's lamps and spots are shadowed from here.
    [[nodiscard]] bool active() const noexcept { return active_; }
    [[nodiscard]] rhi::TextureViewHandle view() const noexcept { return atlas_.view(); }
    [[nodiscard]] rhi::TextureViewHandle blocks_view() const noexcept { return blocks_.view(); }

    void begin() noexcept { watch_.begin(); }
    [[nodiscard]] Status watch(const rendering::pipeline::Caster& caster) noexcept {
        return watch_.add(caster);
    }
    /// Which maps the frame draws, into the view it is assembled from.
    [[nodiscard]] Status plan(Span<const render::LightDescription> lights,
                              Span<const rendering::pipeline::SpotShadow> spots,
                              const rendering::pipeline::ShadowMoment& moment,
                              rendering::assembly::AssemblyView& view) noexcept;
    [[nodiscard]] rendering::ResourceId declare(rendering::RenderGraph& graph,
                                                rendering::pipeline::FrameRecorder& recorder,
                                                Span<const rendering::ResourceId> reads) noexcept;
    /// What `declare` made beside the atlas: the frame that reads the one reads the other.
    [[nodiscard]] rendering::ResourceId blocks() const noexcept { return blocks_target_; }
    /// The lamps' records for the surfaces, and for the fog.
    void apply(rhi::BindlessIndex slot, rendering::assembly::FrameAssembly& assembly,
               rendering::pipeline::FrameUpload& upload) const noexcept;
    void light_fog(rendering::fog::FogLamps& lamps) const noexcept;
    /// How the frame ended. What a failed one drew is not kept.
    void ended(bool drawn) noexcept;

    /// The lamps that have maps, as the last plan gave them.
    [[nodiscard]] Span<const rendering::pipeline::LampShadow> lamps() const noexcept {
        return maps_.lamps();
    }
    [[nodiscard]] u32 tiles_drawn() const noexcept {
        return active_ ? static_cast<u32>(maps_.tiles().size()) : 0U;
    }
    [[nodiscard]] f64 device_ms() const noexcept {
        return active_ ? atlas_.device_ms() + blocks_.device_ms() : 0.0;
    }
    [[nodiscard]] u64 bytes() const noexcept { return atlas_.bytes() + blocks_.bytes(); }

private:
    rendering::pipeline::LampShadowAtlas atlas_;
    rendering::pipeline::ShadowBlocks blocks_;
    rendering::ResourceId blocks_target_ = rendering::kInvalidResource;
    rendering::pipeline::CasterWatch watch_;
    rendering::pipeline::LampShadowMaps maps_;
    bool active_ = false;
};

}  // namespace cy::sample::editor_window
