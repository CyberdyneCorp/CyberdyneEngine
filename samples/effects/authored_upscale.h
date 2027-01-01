// SPDX-License-Identifier: MIT
#pragma once
// An authored world drawn smaller than it is shown, and rebuilt to the picture's size.
//
//   Upscaling
//     enabled     (bool)
//     scale       (float) 0.5 to 1: how much of each side of the picture is drawn. 1 is all of it
//     sharpness   (float) 0 to 1: how much the rebuilt picture is sharpened
//
// A world has one: the first shown. Without it, or with a scale of 1, it draws the frame it always
// drew, byte for byte. A player's choice (`UpscaleChoice`) goes before the world's.
//
// ONLY THE SCENE IS SMALLER. The temporal upscaler (`cy/rendering/upscale/`) stands where temporal
// anti-aliasing does, so the bloom, the exposure, the colours, the fog of war, the outlines, the
// markers and the interface are drawn after it, at the picture's own size, and a click finds what
// is under it. A frame that keeps no history is never upscaled.

#include <cy/backends/rhi/device.h>
#include <cy/backends/rhi/resources.h>
#include <cy/core/base/expected.h>
#include <cy/core/memory/allocator.h>
#include <cy/rendering/assembly/frame_assembly.h>
#include <cy/rendering/upscale/upscale_pass.h>
#include <cy/scene/serialization/worldfile.h>

#include <memory>
#include <optional>

namespace cy::sample::effects {

/// The least that a side of the picture is drawn at.
inline constexpr f32 kLeastScale = 0.5F;

struct AuthoredUpscaleSettings {
    f32 scale = 1.0F;
    f32 sharpness = 0.3F;

    [[nodiscard]] bool operator==(const AuthoredUpscaleSettings&) const = default;
};

/// What a player set, each in place of the world's.
struct UpscaleChoice {
    std::optional<f32> scale;
    std::optional<f32> sharpness;
};

[[nodiscard]] AuthoredUpscaleSettings read_upscale(const scene::serialization::World& world);
/// `world`'s settings with `choice` in place of them, held to their ranges.
[[nodiscard]] AuthoredUpscaleSettings chosen(AuthoredUpscaleSettings world,
                                             const UpscaleChoice& choice) noexcept;

class AuthoredUpscale {
public:
    AuthoredUpscale(Allocator& allocator, rhi::Device& device) noexcept
        : allocator_(&allocator), device_(&device) {}
    ~AuthoredUpscale();
    AuthoredUpscale(const AuthoredUpscale&) = delete;
    AuthoredUpscale& operator=(const AuthoredUpscale&) = delete;

    void prefer(const UpscaleChoice& choice) noexcept { choice_ = choice; }
    void read(const scene::serialization::World& world) {
        settings_ = chosen(read_upscale(world), choice_);
    }
    /// Give the assembly the extent the scene is drawn at from its next frame on, and the stage
    /// that rebuilds the picture from it. `material` is the sampler of the materials' textures.
    /// Outside a frame.
    [[nodiscard]] Status prepare(rendering::assembly::FrameAssembly& assembly,
                                 const rhi::SamplerDescription& material) noexcept;
    /// Whether the next frame is rebuilt from a smaller one.
    [[nodiscard]] bool active() const noexcept { return active_; }
    /// The materials' sampler for the detail of the picture and not of the smaller scene. Null
    /// while nothing is upscaled.
    [[nodiscard]] rhi::SamplerHandle material_sampler() const noexcept {
        return active_ ? sampler_ : rhi::SamplerHandle{};
    }
    /// In [0, 1): what a pass that leaves noise in the scene adds to its pattern, so that it is
    /// another in each frame and the rebuilt picture has none. Zero while nothing is upscaled.
    [[nodiscard]] f32 noise_turn() const noexcept { return active_ ? noise_turn_ : 0.0F; }
    /// `stops` is the exposure the frame is shown at.
    void declare(rendering::assembly::FrameSinks& sinks, f32 stops) noexcept;

    [[nodiscard]] const AuthoredUpscaleSettings& settings() const noexcept { return settings_; }
    /// What the last upscaled frame was rebuilt from; nothing before there was one.
    [[nodiscard]] rendering::upscale::UpscaleReport report() const noexcept {
        return pass_ != nullptr ? pass_->report() : rendering::upscale::UpscaleReport{};
    }

private:
    [[nodiscard]] Status start(rendering::assembly::FrameAssembly& assembly,
                               rendering::upscale::Extent2D output) noexcept;
    [[nodiscard]] Status sample_at(const rhi::SamplerDescription& material, f32 bias) noexcept;

    Allocator* allocator_;
    rhi::Device* device_;
    UpscaleChoice choice_;
    AuthoredUpscaleSettings settings_;
    std::unique_ptr<rendering::upscale::TemporalUpscalePass> pass_;
    rhi::SamplerHandle sampler_;
    f32 sampler_bias_ = 0.0F;
    f32 noise_turn_ = 0.0F;
    /// The jitter the assembly was made with.
    rendering::JitterConfig native_jitter_;
    bool active_ = false;
};

}  // namespace cy::sample::effects
