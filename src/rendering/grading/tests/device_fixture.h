// SPDX-License-Identifier: MIT
#pragma once
// The device render.grading's two sources share, and render.grading_metal's one: validation and
// synchronisation validation on, and every validation error counted.

#include <cy/backends/rhi/backend.h>
#include <cy/backends/rhi/null/null_device.h>
#if defined(CY_TEST_GRADING_METAL)
#    include <cy/backends/rhi-metal/backend.h>
#else
#    include <cy/backends/rhi/vulkan/vulkan_backend.h>
#endif
#include <cy/core/memory/system_allocator.h>

#include <cstdio>

namespace cy::grading_test {

#if defined(CY_TEST_GRADING_METAL)
inline constexpr const char* kBackend = rhi::metal::kMetalBackendName;
inline constexpr rhi::BackendKind kBackendKind = rhi::BackendKind::Metal;
[[nodiscard]] inline Status register_backend() noexcept {
    return rhi::metal::register_metal_backend();
}
#else
inline constexpr const char* kBackend = "vulkan";
inline constexpr rhi::BackendKind kBackendKind = rhi::BackendKind::Vulkan;
[[nodiscard]] inline Status register_backend() noexcept {
    return rhi::vulkan::register_vulkan_backend();
}
#endif

inline Allocator& allocator() noexcept {
    return system_allocator(MemoryDomain::Renderer);
}

inline void count_validation(rhi::ValidationSeverity severity, const char* message,
                             void* user) noexcept {
    if (severity == rhi::ValidationSeverity::Error && user != nullptr) {
        ++*static_cast<u32*>(user);
    }
    std::fprintf(stderr, "graphics validation %s: %s\n",
                 severity == rhi::ValidationSeverity::Error ? "error" : "warning",
                 message != nullptr ? message : "");
}

class DeviceFixture {
public:
    DeviceFixture() noexcept : allocator_(system_allocator(MemoryDomain::Gpu)) {
        (void)register_backend();
        (void)rhi::null::register_null_backend();
        rhi::DeviceDescription description;
        description.application_name = "cy_test_render_grading";
        description.enable_validation = true;
        description.enable_synchronisation_validation = true;
        device_ = rhi::create_device(allocator_, kBackend, description, selection_);
        if (device_.has_value()) {
            device_.value()->set_validation_callback(&count_validation, &errors_);
        }
    }
    ~DeviceFixture() {
        if (device_.has_value()) {
            (void)device_.value()->wait_idle();
            rhi::destroy_device(allocator_, device_.value());
        }
    }
    DeviceFixture(const DeviceFixture&) = delete;
    DeviceFixture& operator=(const DeviceFixture&) = delete;

    [[nodiscard]] bool has_gpu() const noexcept {
        return device_.has_value() && device_.value()->capabilities().backend() == kBackendKind;
    }
    [[nodiscard]] rhi::Device& device() const noexcept { return *device_.value(); }
    [[nodiscard]] u32 validation_errors() const noexcept { return errors_; }
    void report_skip() const noexcept {
        std::fprintf(stderr,
                     "no requested graphics device on this machine; the backend selected was '%s' "
                     "because %s\n",
                     selection_.selected != nullptr ? selection_.selected : "(none)",
                     selection_.reason != nullptr ? selection_.reason : "(no reason given)");
    }

private:
    Allocator& allocator_;
    rhi::BackendSelection selection_{};
    u32 errors_ = 0;
    Expected<rhi::Device*, Error> device_ = fail(ErrorCode::Unavailable, "not created");
};

}  // namespace cy::grading_test
