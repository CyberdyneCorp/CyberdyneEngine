// SPDX-License-Identifier: MIT
// A program that loses its graphics device, so that the report is proved by reading one back.
//
//   cy_graph_loss_probe <report directory> <backend> <frames, or "hang">
//
// `hang` is the one loss that is not asked for: a software device's queue is given a wait nobody
// will ever signal, and the program must come back from it. Refused on a real card.
//
// Run by test_device_loss.py, which asks for the loss with CY_RHI_LOSE_DEVICE. It handles the error
// as a game does: it stops drawing, releases everything and ends. Exit 3 is a lost device; anything
// it does after the loss that does not return is the hang the test's timeout sees.

#include <cy/backends/rhi/backend.h>
#include <cy/backends/rhi/device_identity.h>
#include <cy/backends/rhi/null/null_device.h>
#include <cy/core/diagnostics/bridge.h>
#include <cy/core/diagnostics/crash.h>
#include <cy/core/memory/system_allocator.h>
#if defined(CY_LOSS_PROBE_VULKAN)
#    include <cy/backends/rhi/vulkan/vulkan_backend.h>
#endif

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "loss_frame.h"

namespace {

constexpr int kLost = 3;
constexpr int kNoDevice = 4;
constexpr unsigned long kHangFrames = 1000;

/// Put a submission on the graphics queue that waits for a value its timeline never reaches.
bool block_queue(cy::rhi::Device& device) {
    cy::rhi::TimelineWait never;
    never.value = 1'000'000;
    cy::rhi::SubmitInfo submit;
    submit.waits = cy::Span<const cy::rhi::TimelineWait>(&never, 1);
    return device.submit(submit).has_value();
}

bool is_software(const cy::rhi::Device& device) {
    const cy::rhi::DeviceCapabilities& capabilities = device.capabilities();
    return cy::rhi::classify_device_identity(capabilities.device_name(), capabilities.vendor_id(),
                                             capabilities.backend())
               .classification == cy::rhi::DeviceClass::Software;
}

int play(cy::Allocator& allocator, cy::rhi::Device& device, unsigned long frames, bool hang) {
    cy::rendering::test::LossFrame frame(allocator, device);
    if (cy::Status made = frame.create(); !made) {
        std::fprintf(stderr, "probe: %s\n", made.error().message);
        return 1;
    }
    cy::rendering::ExecuteOptions options;
    options.wait_previous_submissions = true;
    for (unsigned long index = 0; index < frames; ++index) {
        if (hang && index == 3 && !block_queue(device)) {
            return 1;
        }
        if (cy::Status drawn = frame.run(options); !drawn) {
            std::printf("error: %s\n", drawn.error().message);
            std::printf("report: %s\n", cy::diag::last_crash_report_path());
            // Everything a game calls on its way out. None may wait for the dead device.
            const bool refused = !device.wait_idle() && !device.begin_frame() &&
                                 !device.wait_timeline(cy::rhi::QueueKind::Graphics, 1000, 0);
            return device.is_lost() && refused ? kLost : 1;
        }
    }
    return device.wait_idle() ? 0 : 1;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 4) {
        std::fprintf(stderr, "usage: cy_graph_loss_probe <directory> <backend> <frames>\n");
        return 2;
    }
    cy::diag::CrashConfig config;
    config.directory = argv[1];
    config.engine_version = "0.0.0-probe";
    config.build_identity = "loss-probe";
    if (!cy::diag::install_crash_handler(config)) {
        return 1;
    }
    // As the runtime does, so the report's log tail holds what the device said.
    cy::diag::install_diagnostic_bridge();
    (void)cy::rhi::null::register_null_backend();
#if defined(CY_LOSS_PROBE_VULKAN)
    (void)cy::rhi::vulkan::register_vulkan_backend();
#endif
    cy::Allocator& allocator = cy::system_allocator(cy::MemoryDomain::Gpu);
    cy::rhi::BackendSelection selection;
    cy::rhi::DeviceDescription description;
    description.request_async_compute = true;
    const bool hang = std::strcmp(argv[3], "hang") == 0;
    description.hang_limit_ns = hang ? 1'000'000'000ULL : 0;
    const cy::Expected<cy::rhi::Device*, cy::Error> device =
        cy::rhi::create_device(allocator, argv[2], description, selection);
    if (!device || selection.fell_back || (hang && !is_software(**device))) {
        if (device) {
            cy::rhi::destroy_device(allocator, *device);
        }
        return kNoDevice;
    }
    std::printf("device: %s\n", (*device)->capabilities().device_name());
    const unsigned long frames = hang ? kHangFrames : std::strtoul(argv[3], nullptr, 10);
    const int status = play(allocator, **device, frames, hang);
    cy::rhi::destroy_device(allocator, *device);
    return status;
}
