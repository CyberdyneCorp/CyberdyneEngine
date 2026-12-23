// SPDX-License-Identifier: MIT
#include <cy/rendering/gi_gpu/gpu_caches.h>

namespace cy::rendering::gi_gpu {

GpuGiCaches::~GpuGiCaches() {
    destroy();
}

Status GpuGiCaches::create(rhi::Device& device, GpuGiScene& scene, GpuRadianceCache& radiance,
                           gi::IlluminationSystem& system) noexcept {
    if (device_ != nullptr) {
        return fail(ErrorCode::InvalidArgument, "the device GI caches are already created");
    }
    device_ = &device;
    system_ = &system;
    radiance_ = &radiance;
    shading_.bind(scene, system.field(), system.surfaces().lookup_radius());
    system.set_surface_shading(&shading_);
    system.set_probe_gather(&radiance);
    timer_.create(device, "gi caches timestamps", 3, radiance.frames_ahead());
    return ok();
}

void GpuGiCaches::destroy() noexcept {
    if (system_ != nullptr) {
        system_->set_surface_shading(nullptr);
        system_->set_probe_gather(nullptr);
    }
    timer_.destroy();
    shading_declared_ = ~u64{0};
    gather_declared_ = ~u64{0};
    system_ = nullptr;
    radiance_ = nullptr;
    device_ = nullptr;
}

Status GpuGiCaches::declare(RenderGraph& graph) noexcept {
    if (device_ == nullptr || system_ == nullptr) {
        return fail(ErrorCode::InvalidArgument, "the device GI caches are not created");
    }
    // WHAT THE HOST'S UPDATE SUBMITTED, run in this frame before the resolve reads the caches;
    // the next update applies what comes back. A submission is declared once.
    gi::CardGatherSettings card_gather = system_->settings().card_gather;
    card_gather.sky = system_->sky_term();
    shading_.set_gather(card_gather);
    const GpuSurfaceSubmission& shaded = shading_.last_submission();
    const GpuProbeSubmission& gathered = radiance_->last_submission();
    const bool shade = shaded.pages != 0 && shaded.frame != shading_declared_;
    const bool gather = gathered.probes != 0 && gathered.frame != gather_declared_;
    // Every frame, so a frame in which nothing runs on the caches reads as one.
    timer_.advance();
    timed_[timer_.slot()] = Timed{shade, gather};
    if (!shade && !gather) {
        return ok();
    }
    if (timer_.created()) {
        declare_stamp(graph, 0);
    }
    if (shade) {
        if (Status declared = shading_.declare(graph); !declared) {
            return declared;
        }
        shading_declared_ = shaded.frame;
    }
    if (timer_.created()) {
        declare_stamp(graph, 1);
    }
    if (gather) {
        if (Status declared = radiance_->declare(graph); !declared) {
            return declared;
        }
        gather_declared_ = gathered.frame;
    }
    if (timer_.created()) {
        declare_stamp(graph, 2);
    }
    return ok();
}

void GpuGiCaches::declare_stamp(RenderGraph& graph, u32 index) noexcept {
    stamps_[index] = Stamp{this, index};
    // A pass with no resource is a root only by its side effect: the graph would cull it.
    graph.add_pass("gi caches timestamp", rhi::QueueKind::Graphics)
        .side_effect()
        .record(&record_stamp, &stamps_[index]);
}

void GpuGiCaches::record_stamp(const PassContext& context, void* user) noexcept {
    const auto* stamp = static_cast<const Stamp*>(user);
    GpuGiCaches& self = *stamp->self;
    if (stamp->index == 0) {
        self.timer_.reset(*context.commands);
    }
    self.timer_.stamp(*context.commands, stamp->index);
    if (stamp->index == 2) {
        self.timer_.complete();
    }
}

GpuGiCost GpuGiCaches::cost(GpuGiCost base) const noexcept {
    GpuGiCost cost = base;
    u64 stamps[3] = {};
    if (!timer_.read(Span<u64>(stamps, 3)) || stamps[1] < stamps[0] || stamps[2] < stamps[1]) {
        return cost;
    }
    const Timed& timed = timed_[timer_.readable_slot()];
    cost.cards_ms = static_cast<f64>(stamps[1] - stamps[0]) / 1.0e6;
    cost.cards_valid = timed.shading;
    cost.gather_ms = static_cast<f64>(stamps[2] - stamps[1]) / 1.0e6;
    cost.gather_valid = timed.gather;
    return cost;
}

}  // namespace cy::rendering::gi_gpu
