// SPDX-License-Identifier: MIT
// See authored_upscale.h.

#include "authored_upscale.h"

#include "authored_fields.h"

#include <new>

namespace cy::sample::effects {
namespace {

using rendering::assembly::AssemblyDescription;
using rendering::assembly::FrameAssembly;
using rendering::upscale::Extent2D;
using rendering::upscale::TemporalUpscalePass;

constexpr FieldRange kScales{kLeastScale, 1.0F};

[[nodiscard]] f32 held(f32 value, f32 fallback, FieldRange range) noexcept {
    return std::isfinite(value) ? math::clamp(value, range.low, range.high) : fallback;
}

}  // namespace

AuthoredUpscaleSettings read_upscale(const World& world) {
    AuthoredUpscaleSettings out;
    read_each(world, "Upscaling", [&out](const WorldNode& /*node*/, const ComponentReader& from) {
        if (!from.flag("enabled", true)) {
            return true;
        }
        out.scale = number(from, "scale", out.scale, kScales);
        out.sharpness = number(from, "sharpness", out.sharpness, {});
        return true;
    });
    return out;
}

AuthoredUpscaleSettings chosen(AuthoredUpscaleSettings world,
                               const UpscaleChoice& choice) noexcept {
    world.scale = held(choice.scale.value_or(world.scale), world.scale, kScales);
    world.sharpness = held(choice.sharpness.value_or(world.sharpness), world.sharpness, {});
    return world;
}

AuthoredUpscale::~AuthoredUpscale() {
    if (!sampler_.is_null()) {
        device_->destroy_sampler(sampler_);
    }
}

Status AuthoredUpscale::prepare(FrameAssembly& assembly,
                                const rhi::SamplerDescription& material) noexcept {
    const AssemblyDescription& frame = assembly.description();
    const Extent2D output{frame.width, frame.height};
    const Extent2D render = rendering::upscale::render_extent_for(output, settings_.scale);
    const bool wanted = !(render == output) && frame.post.temporal_antialiasing &&
                        TemporalUpscalePass::supported(*device_);
    if (!wanted) {
        const bool stopped = active_;
        active_ = false;
        return stopped ? assembly.set_temporal_producer(false, native_jitter_) : ok();
    }
    if (active_ && assembly.render_width() == render.width &&
        assembly.render_height() == render.height) {
        return ok();
    }
    if (Status started = start(assembly, output); !started) {
        return started;
    }
    if (Status sampled =
            sample_at(material, rendering::upscale::texture_lod_bias(render.width, output.width));
        !sampled) {
        return sampled;
    }
    if (Status produced = assembly.set_temporal_producer(
            true, rendering::upscale::jitter_config_for(output, render));
        !produced) {
        return produced;
    }
    active_ = true;
    return assembly.set_render_extent(render.width, render.height);
}

Status AuthoredUpscale::start(FrameAssembly& assembly, Extent2D output) noexcept {
    if (pass_ != nullptr) {
        return ok();
    }
    std::unique_ptr<TemporalUpscalePass> made(new (std::nothrow) TemporalUpscalePass());
    if (made == nullptr) {
        return fail(ErrorCode::OutOfMemory, "cannot allocate the upscaler of an authored world");
    }
    rendering::upscale::UpscalePassDescription description;
    description.output = output;
    description.depth_format = assembly.description().depth_format;
    if (Status created = made->create(*allocator_, *device_, description); !created) {
        return created;
    }
    if (Status bound = made->bind_temporal(assembly.temporal()); !bound) {
        return bound;
    }
    native_jitter_ = assembly.description().temporal.jitter;
    pass_ = std::move(made);
    return ok();
}

Status AuthoredUpscale::sample_at(const rhi::SamplerDescription& material, f32 bias) noexcept {
    if (!sampler_.is_null() && sampler_bias_ == bias) {
        return ok();
    }
    rhi::SamplerDescription description = material;
    description.name = "upscaled world's materials";
    description.mip_lod_bias = bias;
    auto made = device_->create_sampler(description);
    if (!made) {
        return make_unexpected(made.error());
    }
    if (!sampler_.is_null()) {
        device_->destroy_sampler(sampler_);
    }
    sampler_ = *made;
    sampler_bias_ = bias;
    return ok();
}

void AuthoredUpscale::declare(rendering::assembly::FrameSinks& sinks, f32 stops) noexcept {
    if (!active_) {
        return;
    }
    rendering::upscale::UpscaleSettings settings;
    settings.sharpness = settings_.sharpness;
    settings.exposure = std::exp2(stops);
    pass_->set_settings(settings);
    // The golden ratio's steps, which fill the range evenly however many of them count.
    noise_turn_ += 0.618034F;
    noise_turn_ -= std::floor(noise_turn_);
    sinks.temporal = rendering::upscale::stage_of(*pass_);
    sinks.opaque_copy = pass_->opaque_copy_stage();
}

}  // namespace cy::sample::effects
