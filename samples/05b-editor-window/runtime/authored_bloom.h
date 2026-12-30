// SPDX-License-Identifier: MIT
#pragma once
// The bloom of an authored world: the glow around what is far brighter than the picture shows.
//
// One component, `Bloom`, read from the world every frame. A world has one: the first shown is it.
//
//   enabled          (bool)
//   intensity        (float) how much of the light above the threshold is spread, 0 to 1. It is
//                    moved and not added: what glows gives it
//   threshold_stops  (float) how many stops above the picture's white something must be to glow,
//                    -8 to 8. The line is soft: a faint glow starts a stop below it. It follows the
//                    exposure, automatic or not, so one number does by day and by night
//   scatter          (float) how far the glow reaches, 0 to 1
//
// A world without one, or with one that is off, draws the frame it always drew, byte for byte.
//
// The chain is the engine's own (`rendering::pipeline::BloomRenderer`), where the engine's frame
// has it: on linear colour with the fog and the history in it, after what automatic exposure
// meters, before the exposure and the tone curve. Selection marks and interfaces are drawn later.

#include <cy/backends/rhi/device.h>
#include <cy/core/base/expected.h>
#include <cy/rendering/assembly/frame_assembly.h>
#include <cy/rendering/graph/frame_timestamps.h>
#include <cy/rendering/pipeline/bloom_renderer.h>
#include <cy/rendering/pipeline/frame_pipelines.h>
#include <cy/rendering/pipeline/frame_recorder.h>
#include <cy/rendering/post/effects.h>
#include <cy/scene/serialization/worldfile.h>

#include <memory>

namespace cy::sample::editor_window {

struct AuthoredBloomSettings {
    /// Whether the world has a bloom that does something.
    bool authored = false;
    f32 intensity = 0.3F;
    f32 threshold_stops = 0.0F;
    f32 scatter = 0.7F;

    /// What the chain takes for a picture `height` texels high, drawn at `exposure_stops`.
    [[nodiscard]] rendering::BloomSettings chain(f32 exposure_stops, u32 height) const noexcept;
};

[[nodiscard]] AuthoredBloomSettings read_bloom(const scene::serialization::World& world);

/// How many levels make the widest glow the same share of a picture of any height: six at 1080.
[[nodiscard]] u32 bloom_levels_for(u32 height) noexcept;

class AuthoredBloom {
public:
    explicit AuthoredBloom(rhi::Device& device) noexcept : device_(&device) {}
    ~AuthoredBloom();
    AuthoredBloom(const AuthoredBloom&) = delete;
    AuthoredBloom& operator=(const AuthoredBloom&) = delete;

    void read(const scene::serialization::World& world) { settings_ = read_bloom(world); }
    /// Make what a bloom needs of the device. Outside a frame.
    [[nodiscard]] Status prepare(const rendering::pipeline::FramePipelines& pipelines, u32 width,
                                 u32 height) noexcept;
    /// Turn it on or off in the next assembled frame, which is drawn at `exposure_stops`. Not
    /// `shown` is a frame whose colours are no light of the scene's. Before the recorder is bound.
    void attach(rendering::assembly::FrameAssembly& assembly,
                rendering::pipeline::FrameRecorder& recorder, rendering::RenderGraph& graph,
                rendering::assembly::AssemblyView& view, f32 exposure_stops, bool shown) noexcept;
    /// Whether the last frame was of the same place: a cut starts the glow afresh. After `attach`.
    void follow(bool same_view) noexcept {
        if (active_) {
            renderer_->set_history_valid(same_view);
        }
    }
    /// The frame ran.
    void executed() noexcept;
    /// Time the passes `attach` turned on. With the frame's sinks, once they are the recorder's.
    void time(rendering::FramePassCallback& bloom) noexcept;

    [[nodiscard]] const AuthoredBloomSettings& settings() const noexcept { return settings_; }
    /// Whether the last frame had it.
    [[nodiscard]] bool active() const noexcept { return active_; }
    /// Device time of its passes in the newest frame, milliseconds; 0 without one.
    [[nodiscard]] f64 device_ms() const noexcept;

private:
    static void record(const rendering::PassContext& context, void* user) noexcept;

    rhi::Device* device_;
    AuthoredBloomSettings settings_;
    std::unique_ptr<rendering::pipeline::BloomRenderer> renderer_;
    rendering::FrameTimestamps timer_;
    const rendering::BloomChain* chain_ = nullptr;
    rendering::FramePassCallback passes_;
    bool active_ = false;
};

}  // namespace cy::sample::editor_window
