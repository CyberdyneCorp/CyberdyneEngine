// SPDX-License-Identifier: MIT
#pragma once
// The fog of an authored world: what its objects say, and the engine's volumetric fog drawing it.
//
// Two components, read from the world every frame, so that a change to one is seen in the next:
//
//   VolumetricFog  enabled (bool); visibility_metres, base_height_metres, falloff_height_metres,
//                  albedo.r/.g/.b, anisotropy, max_distance_metres (float); quality (text): low,
//                  medium, high or ultra. A world has one: the first shown is it, and while that is
//                  not enabled there is no fog at all, local or not.
//                  noise_strength, noise_scale_metres, noise_speed (float): below.
//   FogVolume      enabled (bool); shape (text): box, sphere, cylinder or cone; visibility_metres,
//                  edge_metres, albedo.r/.g/.b, emission.r/.g/.b, anisotropy (float). Its node's
//                  Transform places it, turns it, and by its scale sizes it: `fog_volume_at`.
//                  noise_strength, noise_scale_metres, noise_speed (float) of its own.
//
// MIST. `noise_strength`, 0 to 1, gathers a fog into banks `noise_scale_metres` wide, and the
// world's wind (`authored_wind.h`) carries them at `noise_speed` times its own speed. Zero
// strength, which is also what a world without the field has, is the even fog. The banks are the
// world's: a volume that is moved goes through them. How far they are is the frame's time and
// nothing else, so that a picture of a moment is the same picture however the moment was come to.
//
// BOUNCED LIGHT. Where the GI lights the frame's surfaces, a grid of its radiance cache's light is
// the fog's in the place of the flat ambient (`AuthoredFog::light_by`). Every other world's fog has
// the ambient, as its surfaces do.
//
// A world with neither draws the frame it always drew, byte for byte.

#include "authored_wind.h"

#include <cy/backends/rhi/device.h>
#include <cy/core/base/expected.h>
#include <cy/core/math/transform.h>
#include <cy/core/memory/allocator.h>
#include <cy/rendering/fog/fog_backdrop.h>
#include <cy/rendering/fog/fog_pass.h>
#include <cy/rendering/gi/media_volume.h>
#include <cy/rendering/post/quality.h>
#include <cy/scene/serialization/worldfile.h>

#include <memory>
#include <vector>

#include "authored_gi.h"

namespace cy::rendering::assembly {
class FrameAssembly;
}

namespace cy::sample::editor_window {

struct AuthoredFogVolume {
    u64 identity = 0;
    rendering::fog::FogVolume volume;
    /// Of the wind's speed, its banks'.
    f32 noise_speed = 1.0F;
};

/// Everything a world says about its fog.
struct AuthoredFogSettings {
    rendering::QualityLevel quality = rendering::QualityLevel::Medium;
    f32 max_distance = 500.0F;
    /// Zero extinction without a `VolumetricFog`: the volumes stand in clear air.
    rendering::fog::HeightFog height;
    f32 noise_speed = 1.0F;
    std::vector<AuthoredFogVolume> volumes;

    [[nodiscard]] bool present() const noexcept {
        return height.extinction > 0.0F || !volumes.empty();
    }
    /// The settings as numbers alone, for telling one frame's from the last one's. How far the wind
    /// has carried the mist is not among them: that is no change of what was authored.
    void append_to(std::vector<f32>& out) const;
};

[[nodiscard]] AuthoredFogSettings read_fog(const scene::serialization::World& world);

/// Carry every bank to where `wind` has it `seconds` into the frame's time.
void drift_fog(AuthoredFogSettings& settings, f64 seconds, const WorldWind& wind = {}) noexcept;

/// `shape` where `stands` puts it. The scale is the volume's full size in metres and the
/// translation is its middle, a cone's too: its base is half its height below. What is round is as
/// wide as the scale's x.
void fog_volume_at(const Transform& stands, rendering::fog::FogVolume& shape) noexcept;

/// A volume's outline in the world, two ends to a line.
void outline_fog_volume(const rendering::fog::FogVolume& volume, std::vector<Vec3>& out);

/// The volumes that can be seen from `eye` along `forward`, nearest first, at most
/// `kMaxFogVolumes`. Answers how many more there were.
[[nodiscard]] u32 choose_fog_volumes(const AuthoredFogSettings& settings, Vec3 eye, Vec3 forward,
                                     rendering::fog::FogMedium& out);

class AuthoredFog {
public:
    AuthoredFog(Allocator& allocator, rhi::Device& device) noexcept
        : allocator_(&allocator), device_(&device) {}

    /// Read the world `seconds` into the frame's time and `wind`, and make what its fog needs of
    /// the device. Outside a frame. The fog's history is one of `temporal`'s, which outlives this.
    [[nodiscard]] Status update(const scene::serialization::World& world, f64 seconds,
                                const WorldWind& wind, rhi::Format color,
                                rendering::TemporalFramework& temporal) noexcept;
    /// Whether the frame being made has fog.
    [[nodiscard]] bool active() const noexcept { return active_; }
    [[nodiscard]] const AuthoredFogSettings& settings() const noexcept { return settings_; }
    /// The volume, for a slot of the frame's texture table.
    [[nodiscard]] rhi::TextureViewHandle view() const noexcept { return pass_->target_view(); }

    /// Give the frame its fog stage: what is seen from `view`, lit by `light` through `shadow`. The
    /// lamps' atlas is named here and the lamps themselves by `relight`.
    [[nodiscard]] Status attach(rendering::RenderGraph& graph, const rendering::fog::FogView& view,
                                const rendering::fog::FogLight& light,
                                const rendering::fog::FogShadow& shadow,
                                rendering::ResourceId shadow_map,
                                rendering::ResourceId lamp_shadows,
                                const rendering::assembly::FrameAssembly& assembly,
                                rendering::ResourceId& target,
                                rendering::FrameStageDeclaration& stage) noexcept;
    /// THE LIGHT THAT THE WORLD'S SURFACES THROW BACK. `gi` lights the frame's surfaces, one frame
    /// on from the last call, and from here on the fog too: a grid of its radiance cache's light
    /// (`gi::MediaVolume`) takes the ambient's place. Null for a frame that is lit without it, and
    /// nothing is kept of the light there was. After `update`, outside a frame.
    [[nodiscard]] Status light_by(const AuthoredGi* gi) noexcept;
    /// Whether the frame's fog has that grid.
    [[nodiscard]] bool lit_by_gi() const noexcept { return !bounced_.empty(); }
    /// The light as the assembled frame has it. `attach` came before its sky was worked out and
    /// its lamps were put in their clusters, whose buffers are `lamps`.
    [[nodiscard]] Status relight(const rendering::fog::FogLight& light,
                                 const rendering::fog::FogLampBuffers& lamps) noexcept;
    /// Draw the fog over the sky that `sky` draws, or over none. After whatever else sets `sky`.
    void cover(rendering::FramePassCallback& sky) noexcept;

    /// Whether the last frame's fog was built on the one before it.
    [[nodiscard]] bool history_kept() const noexcept { return active_ && pass_->history_kept(); }
    /// How many volumes the last frame had no room for.
    [[nodiscard]] u32 left_out() const noexcept { return left_out_; }
    /// The march's time on the device.
    [[nodiscard]] f64 device_ms() const noexcept { return active_ ? pass_->device_ms() : 0.0; }

private:
    [[nodiscard]] Status make_pass(rendering::TemporalFramework& temporal) noexcept;
    static void record_backdrop(const rendering::PassContext& context, void* user) noexcept;

    Allocator* allocator_;
    rhi::Device* device_;
    AuthoredFogSettings settings_;
    bool active_ = false;
    u32 left_out_ = 0;
    std::unique_ptr<rendering::fog::FogPass> pass_;
    rendering::ConsumerId consumer_{};
    rendering::QualityLevel made_for_ = rendering::QualityLevel::Count;
    rendering::fog::FogFrame frame_;
    rendering::ResourceId target_ = rendering::kInvalidResource;

    /// The GI's light through the fog, and which GI and which frame of it that is of.
    rendering::gi::MediaVolume bounced_;
    const rendering::gi::IlluminationSystem* gi_system_ = nullptr;
    u64 gi_generation_ = 0;
    u64 gi_frame_ = 0;
    Aabb gi_bounds_;

    std::unique_ptr<rendering::fog::FogBackdrop> backdrop_;
    const rendering::assembly::FrameAssembly* assembly_ = nullptr;
    rendering::FramePassCallback sky_;
    std::vector<rendering::FrameResourceRead> sky_reads_;
};

}  // namespace cy::sample::editor_window
