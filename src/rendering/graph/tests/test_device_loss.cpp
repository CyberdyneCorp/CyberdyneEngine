// SPDX-License-Identifier: MIT
// A device lost in the middle of a frame, on the null device: what the graph's caller sees, and
// what the journal knows. The report itself is read back by `render_graph.device_loss`.

#include <cy/test/test.h>

#include <cy/backends/rhi/device_journal.h>
#include <cy/backends/rhi/device_loss.h>
#include <cy/backends/rhi/null/null_device.h>
#include <cy/core/memory/system_allocator.h>

#include <chrono>
#include <cstring>

#include "loss_frame.h"

namespace {

using cy::rendering::test::LossFrame;
using cy::rhi::MarkerLevel;
using cy::rhi::PassProgress;

class LossyDevice {
public:
    explicit LossyDevice(const cy::rhi::InjectedLoss& loss,
                         MarkerLevel level = MarkerLevel::DrawGroups) noexcept
        : device_(cy::rhi::null::create_null_device(allocator(), describe(loss, level))) {}
    ~LossyDevice() {
        if (device_) {
            cy::rhi::null::destroy_null_device(allocator(), *device_);
        }
    }
    LossyDevice(const LossyDevice&) = delete;
    LossyDevice& operator=(const LossyDevice&) = delete;
    LossyDevice(LossyDevice&&) = delete;
    LossyDevice& operator=(LossyDevice&&) = delete;

    [[nodiscard]] bool ok() const noexcept { return device_.has_value(); }
    [[nodiscard]] cy::rhi::Device& operator*() const noexcept { return **device_; }
    [[nodiscard]] cy::rhi::Device* operator->() const noexcept { return *device_; }
    [[nodiscard]] static cy::Allocator& allocator() noexcept {
        return cy::system_allocator(cy::MemoryDomain::Gpu);
    }

private:
    static cy::rhi::DeviceDescription describe(const cy::rhi::InjectedLoss& loss,
                                               MarkerLevel level) noexcept {
        cy::rhi::DeviceDescription description;
        description.injected_loss = loss;
        description.markers = level;
        return description;
    }

    cy::Expected<cy::rhi::Device*, cy::Error> device_;
};

/// Whether there is a record, a pass's or a pipeline's, and it has this name.
template <typename Record>
[[nodiscard]] bool is_named(const Record* record, const char* name) noexcept {
    return record != nullptr && std::strcmp(record->name.text, name) == 0;
}

}  // namespace

CY_TEST_CASE("the frame that loses the device fails, and so does every call after it, at once") {
    cy::rhi::InjectedLoss loss;
    loss.at_submission = 3;
    loss.completed_passes = 1;
    loss.running_group = 2;
    LossyDevice device(loss);
    CY_REQUIRE(device.ok());
    LossFrame frame(LossyDevice::allocator(), *device);
    CY_REQUIRE(frame.create().has_value());
    CY_CHECK(frame.run().has_value());
    CY_CHECK(frame.run().has_value());
    CY_CHECK_FALSE(device->is_lost());

    const cy::Status lost = frame.run();
    CY_REQUIRE_FALSE(lost.has_value());
    CY_CHECK_NE(std::strstr(lost.error().message, "graphics device was lost"), nullptr);
    CY_CHECK(device->is_lost());

    const auto began = std::chrono::steady_clock::now();
    CY_CHECK_FALSE(frame.run().has_value());
    CY_CHECK_FALSE(device->begin_frame().has_value());
    CY_CHECK_FALSE(device->wait_idle().has_value());
    CY_CHECK_FALSE(device->wait_timeline(cy::rhi::QueueKind::Graphics, 99, 0).has_value());
    CY_CHECK_LT(std::chrono::steady_clock::now() - began, std::chrono::seconds(1));

    // The frame's own passes, by name, in the states the loss left them.
    const cy::rhi::Suspect suspect = cy::rhi::find_suspect(*device->journal());
    CY_REQUIRE(suspect.pass != nullptr);
    CY_CHECK(is_named(suspect.pass, "light"));
    CY_CHECK_EQ(suspect.progress, PassProgress::Running);
    CY_CHECK_EQ(suspect.pass->frame, 2U);
    CY_CHECK_EQ(suspect.group, 2U);
    CY_REQUIRE(suspect.pipeline != nullptr);
    CY_CHECK(is_named(suspect.pipeline, LossFrame::kPrivateName));
}

CY_TEST_CASE("a device that is not lost has marked every pass it ran completed") {
    LossyDevice device(cy::rhi::InjectedLoss{});
    CY_REQUIRE(device.ok());
    LossFrame frame(LossyDevice::allocator(), *device);
    CY_REQUIRE(frame.create().has_value());
    CY_REQUIRE(frame.run().has_value());
    CY_REQUIRE(frame.run().has_value());
    cy::rhi::DeviceJournal& journal = *device->journal();
    const cy::Span<const cy::rhi::PassRecord* const> passes = journal.in_order();
    CY_REQUIRE_EQ(passes.size(), 6U);
    for (const cy::rhi::PassRecord* pass : passes) {
        CY_CHECK_EQ(cy::rhi::read_progress(*pass, journal.markers(pass->serial)),
                    PassProgress::Completed);
    }
}

CY_TEST_CASE("with marking off the loss is still seen, with no pass to name") {
    cy::rhi::InjectedLoss loss;
    loss.at_submission = 1;
    LossyDevice device(loss, MarkerLevel::Off);
    CY_REQUIRE(device.ok());
    LossFrame frame(LossyDevice::allocator(), *device);
    CY_REQUIRE(frame.create().has_value());
    CY_CHECK_FALSE(frame.run().has_value());
    CY_CHECK(device->is_lost());
    CY_CHECK_EQ(cy::rhi::find_suspect(*device->journal()).pass, nullptr);
}
