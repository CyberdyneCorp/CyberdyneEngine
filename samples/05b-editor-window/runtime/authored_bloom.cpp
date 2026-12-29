// SPDX-License-Identifier: MIT
// See authored_bloom.h.

#include "authored_bloom.h"

#include <cy/core/math/scalar.h>
#include <cy/scene/serialization/component_reader.h>

#include <cmath>
#include <new>
#include <string_view>

namespace cy::sample::editor_window {
namespace {

namespace ser = cy::scene::serialization;
using ser::ComponentReader;

constexpr std::string_view kType = "Bloom";
/// `cy-editor-services`' `ENGINE_FIELDS` has the same.
constexpr f32 kMostStops = 8.0F;
/// The rows of a chain's coarsest level: 1080 halved six times.
constexpr u32 kCoarsestRows = 16;

/// The number a component gives, held to a range, or `fallback` where it gives none that is one.
[[nodiscard]] f32 number(const ComponentReader& from, std::string_view name, f32 fallback, f32 low,
                         f32 high) noexcept {
    const f32 value = from.real(name, fallback);
    return std::isfinite(value) ? math::clamp(value, low, high) : fallback;
}

}  // namespace

u32 bloom_levels_for(u32 height) noexcept {
    u32 levels = 1;
    while (levels < rendering::kMaxBloomLevels && (height >> levels) > kCoarsestRows) {
        ++levels;
    }
    return levels;
}

rendering::BloomSettings AuthoredBloomSettings::chain(f32 exposure_stops,
                                                      u32 height) const noexcept {
    rendering::BloomSettings out;
    out.threshold = rendering::bloom_threshold_for_exposure(exposure_stops, threshold_stops);
    out.intensity = intensity;
    out.scatter = scatter;
    out.mip_count = bloom_levels_for(height);
    return out;
}

AuthoredBloomSettings read_bloom(const ser::World& world) {
    AuthoredBloomSettings out;
    for (const ser::WorldNode& node : world.nodes()) {
        const ComponentReader from(world, node, kType);
        if (!node.shown() || !from.present()) {
            continue;
        }
        out.intensity = number(from, "intensity", out.intensity, 0.0F, 1.0F);
        out.threshold_stops =
            number(from, "threshold_stops", out.threshold_stops, -kMostStops, kMostStops);
        out.scatter = number(from, "scatter", out.scatter, 0.0F, 1.0F);
        out.authored = from.flag("enabled", true) && out.intensity > 0.0F;
        break;
    }
    return out;
}

AuthoredBloom::~AuthoredBloom() {
    timer_.destroy();
}

Status AuthoredBloom::prepare(const rendering::pipeline::FramePipelines& pipelines, u32 width,
                              u32 height) noexcept {
    const rhi::ShaderFormat format = device_->capabilities().native_shader_format();
    const bool supported = format == rhi::ShaderFormat::Spirv || format == rhi::ShaderFormat::Msl;
    if (!settings_.authored || !supported || renderer_ != nullptr) {
        return ok();
    }
    auto made = std::unique_ptr<rendering::pipeline::BloomRenderer>(
        new (std::nothrow) rendering::pipeline::BloomRenderer());
    if (made == nullptr) {
        return fail(ErrorCode::OutOfMemory, "cannot allocate the bloom");
    }
    if (Status ready = made->initialize(*device_, pipelines); !ready) {
        return ready;
    }
    if (Status kept = made->keep_history(width, height); !kept) {
        return kept;
    }
    renderer_ = std::move(made);
    timer_.create(*device_, "editor bloom timestamps", 2, 0);
    return ok();
}

void AuthoredBloom::attach(rendering::assembly::FrameAssembly& assembly,
                           rendering::pipeline::FrameRecorder& recorder,
                           rendering::RenderGraph& graph, rendering::assembly::AssemblyView& view,
                           f32 exposure_stops, bool shown) noexcept {
    active_ = shown && settings_.authored && renderer_ != nullptr;
    if (active_) {
        const rendering::BloomHistory history = renderer_->import_history(graph);
        view.bloom_previous = history.previous;
        view.bloom_current = history.current;
    } else if (renderer_ != nullptr) {
        renderer_->forget_history();
    }
    chain_ = &assembly.frame().bloom();
    assembly.set_bloom(active_, settings_.chain(exposure_stops, assembly.description().height));
    recorder.set_bloom(active_ ? renderer_.get() : nullptr);
}

void AuthoredBloom::executed() noexcept {
    if (active_) {
        renderer_->history_executed();
    }
}

void AuthoredBloom::time(rendering::FramePassCallback& bloom) noexcept {
    if (!active_ || !timer_.created() || bloom.record == nullptr) {
        return;
    }
    timer_.advance();
    passes_ = bloom;
    bloom.record = &AuthoredBloom::record;
    bloom.user = this;
}

void AuthoredBloom::record(const rendering::PassContext& context, void* user) noexcept {
    auto& bloom = *static_cast<AuthoredBloom*>(user);
    const rendering::BloomStep* step = bloom.chain_->step_of(context.pass);
    const bool first = step != nullptr && step->kind == rendering::BloomStepKind::Prefilter;
    const bool last = step != nullptr && step->kind == rendering::BloomStepKind::Composite;
    if (first) {
        bloom.timer_.reset(*context.commands);
        bloom.timer_.stamp(*context.commands, 0);
    }
    bloom.passes_.record(context, bloom.passes_.user);
    if (last) {
        bloom.timer_.stamp(*context.commands, 1);
        bloom.timer_.complete();
    }
}

f64 AuthoredBloom::device_ms() const noexcept {
    u64 stamps[2] = {};
    const bool timed = active_ && timer_.read(Span<u64>(stamps)) && stamps[1] >= stamps[0];
    return timed ? static_cast<f64>(stamps[1] - stamps[0]) / 1.0e6 : 0.0;
}

}  // namespace cy::sample::editor_window
