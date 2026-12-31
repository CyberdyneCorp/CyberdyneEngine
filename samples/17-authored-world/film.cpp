// SPDX-License-Identifier: MIT
#include "film.h"

#include <cy/backends/rhi/vulkan/vulkan_backend.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/rendering/gi_gpu/gpu_frame.h>

#include <algorithm>
#include <chrono>
#include <cstdio>

#include "golden.h"

namespace sample::authored {

using cy::f64;
using cy::Status;
using cy::u32;
using cy::u64;
using cy::usize;

OffscreenDevice::OffscreenDevice(cy::Allocator& allocator, const char* application,
                                 bool validation) noexcept
    : allocator_(&allocator), made_(cy::ok()) {
    (void)cy::rhi::vulkan::register_vulkan_backend();
    cy::rhi::DeviceDescription description;
    description.application_name = application;
    description.enable_validation = validation;
    cy::rhi::BackendSelection selection;
    const auto device = cy::rhi::create_device(allocator, "vulkan", description, selection);
    if (device) {
        device_ = *device;
    } else {
        made_ = cy::make_unexpected(device.error());
    }
}

OffscreenDevice::~OffscreenDevice() {
    if (device_ != nullptr) {
        cy::rhi::destroy_device(*allocator_, device_);
    }
}

u64 OffscreenDevice::validation_errors() const noexcept {
    return device_ != nullptr ? device_->statistics().validation_errors : 0U;
}

void FrameCost::add(const WorldView& view, f64 milliseconds) {
    const auto put = [](std::vector<Series>& into, usize at, const char* name, f64 value) {
        if (at == into.size()) {
            into.push_back({name, {}});
        }
        into[at].values.push_back(value);
    };
    put(frame_, 0, "device", view.frame().frame_device_ms());
    put(frame_, 1, "frame", milliseconds);
    const cy::rendering::gi_gpu::GpuGiFrame* const gi = view.frame().gi_frame();
    if (gi == nullptr) {
        return;
    }
    const cy::rendering::gi_gpu::GpuResolveTimes screen = gi->last_times();
    const cy::rendering::gi_gpu::GpuGiCost whole = gi->last_cost();
    const std::pair<const char*, f64> stages[] = {
        {"follow", view.gi_follow_ms()},    {"update", view.gi_update_ms()},
        {"device", whole.total_ms()},       {"cards", whole.cards_ms},
        {"gather", whole.gather_ms},        {"unpack", screen.unpack_ms},
        {"reproject", screen.reproject_ms}, {"place", screen.probe_place_ms},
        {"trace", screen.probe_trace_ms},   {"probe_filter", screen.probe_filter_ms},
        {"integrate", screen.integrate_ms}, {"accumulate", screen.accumulate_ms},
        {"variance", screen.variance_ms},   {"filter", screen.filter_ms},
        {"publish", screen.publish_ms}};
    usize at = 0;
    for (const auto& [name, value] : stages) {
        put(gi_, at++, name, value);
    }
}

void FrameCost::say(Series& of) {
    std::ranges::sort(of.values);
    std::printf(" %s_median_ms=%.3f %s_p99_ms=%.3f", of.name, of.values[of.values.size() / 2],
                of.name, of.values[of.values.size() * 99 / 100]);
}

void FrameCost::print() {
    for (auto& [title, many] : {std::pair<const char*, std::vector<Series>*>{"world cost", &frame_},
                                std::pair<const char*, std::vector<Series>*>{"gi cost", &gi_}}) {
        if (many->empty()) {
            continue;
        }
        std::printf("%s frames=%zu", title, many->front().values.size());
        std::ranges::for_each(*many, &FrameCost::say);
        std::putchar('\n');
    }
}

Status FilmedGame::frame(const cy::play::FrameClock& clock) noexcept {
    const auto began = std::chrono::steady_clock::now();
    if (Status played = WorldGame::frame(clock); !played) {
        return played;
    }
    const u64 number = ++frames_;
    const bool kept = film_.every != 0 && number % film_.every == 0;
    // Reading a picture back is no part of what a frame costs.
    seen_->keep_pixels(kept);
    seen_->time_frames(number >= film_.timed_from);
    const auto drawn = draw();
    if (!drawn) {
        return cy::make_unexpected(drawn.error());
    }
    if (number >= film_.timed_from && !kept) {
        cost_.add(*seen_,
                  std::chrono::duration<f64, std::milli>(std::chrono::steady_clock::now() - began)
                      .count());
    }
    return kept ? keep_frame(film_.directory, number, seen_->frame().pixels(), drawn->width,
                             drawn->height)
                : cy::ok();
}

Status keep_frame(const std::string& directory, u64 frame, cy::Span<const u32> pixels, u32 width,
                  u32 height) noexcept {
    cy::render_test::Image image(cy::system_allocator(cy::MemoryDomain::Engine));
    image.width = width;
    image.height = height;
    char name[32] = {};
    (void)std::snprintf(name, sizeof(name), "/frame_%05llu.png",
                        static_cast<unsigned long long>(frame));
    const Status copied = image.texels.append(pixels);
    return copied ? cy::render_test::write_png((directory + name).c_str(), image) : copied;
}

}  // namespace sample::authored
