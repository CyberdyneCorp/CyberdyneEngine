// SPDX-License-Identifier: MIT
#pragma once

#include <cy/backends/rhi/device.h>
#include <cy/rendering/graph/graph.h>
#include <cy/rendering/sky/clouds.h>

namespace cy::rendering::sky {

struct CloudDensityDescription {
    u32 width = 129;  ///< Odd: the camera is the middle horizontal sample on both axes.
    u32 height = 56;
    u32 near_half_cells = 44;
    f32 near_radius = 20'000.0F;
    f32 far_radius = 60'000.0F;
    u32 weather_edge_capacity = 64;
    bool anchor_to_world = false;  ///< Snap the fine lattice to world cells as the view moves.
    bool readback = false;  ///< Allocate optional diagnostic staging; the volume stays GPU-local.
};

enum class CloudRenderTier : u8 { Performance, Balanced, Cinematic };

struct CloudRenderProfile {
    CloudDensityDescription volume;
    u32 max_view_steps = 64;
    [[nodiscard]] constexpr u32 voxel_count() const noexcept {
        return volume.width * volume.height * volume.width;
    }
};

/// Explicit quality/cost defaults. The engine does not silently rebuild a live view's volume.
[[nodiscard]] constexpr CloudRenderProfile cloud_render_profile(CloudRenderTier tier) noexcept {
    CloudRenderProfile profile;
    profile.volume.anchor_to_world = true;
    profile.volume.near_radius = 15'000.0F;
    if (tier == CloudRenderTier::Performance) {
        profile.volume.width = 97;
        profile.volume.height = 40;
        profile.volume.near_half_cells = 33;
        profile.max_view_steps = 48;
    } else if (tier == CloudRenderTier::Cinematic) {
        profile.volume.width = 193;
        profile.volume.height = 64;
        profile.volume.near_half_cells = 71;
        profile.max_view_steps = 112;
    }
    return profile;
}

struct CloudDensityTiming {
    rhi::QueryPoolHandle pool;
    u32 first = 0;
    u32 last = 0;
    /// Optional: this pass is the first timed work. Reset this many queries before writing.
    u32 reset_count = 0;
    u32 frame_begin = 0;
};

struct CloudDensityFrame {
    const CloudField* field =
        nullptr;  ///< A null field, disabled layers or absent map clears the sky.
    Vec3 eye{};   ///< Metres, in the coordinate frame of the weather map.
    f32 planet_radius = 6'360'000.0F;
    f64 time_seconds = 0.0;
    CloudQuality quality{};
};

struct CloudDensityAgreement {
    f32 worst_error = 0.0F;
    u32 occupied_probes = 0;
};

/// Device half of CyberSky, independent of ECS, scene geometry and presentation. Use one instance
/// per independent view and in-flight frame slot. Prepare after the previous use of that instance
/// has completed, then declare once. Bind volume() and declare a FragmentStorageRead on the
/// returned graph resource in each consumer. The device must outlive the pass.
class CloudDensityPass {
public:
    CloudDensityPass() = default;
    ~CloudDensityPass() { destroy(); }
    CloudDensityPass(const CloudDensityPass&) = delete;
    CloudDensityPass& operator=(const CloudDensityPass&) = delete;

    [[nodiscard]] static bool supported(const rhi::Device& device) noexcept;
    [[nodiscard]] Status create(rhi::Device& device, const CloudDensityDescription& desc) noexcept;
    void destroy() noexcept;
    [[nodiscard]] Status prepare(const CloudDensityFrame& frame) noexcept;
    [[nodiscard]] ResourceId declare(RenderGraph& graph, bool capture_readback = false,
                                     CloudDensityTiming timing = {}) noexcept;
    [[nodiscard]] rhi::BufferHandle volume() const noexcept { return volume_; }
    /// An empty field only dispatches the single group that clears the output header.
    [[nodiscard]] u32 prepared_workgroups() const noexcept {
        if (!prepared_) {
            return 0U;
        }
        return active_voxels_ == 0 ? 1U : (active_voxels_ + 63U) / 64U;
    }
    /// Diagnostic only. Match the frame passed to prepare() and call after that work is idle.
    [[nodiscard]] Expected<CloudDensityAgreement, Error> compare(
        const CloudDensityFrame& frame) const noexcept;

private:
    [[nodiscard]] Status create_resources() noexcept;
    static void record(const PassContext& context, void* user) noexcept;
    static void copy_to_host(const PassContext& context, void* user) noexcept;

    rhi::Device* device_ = nullptr;
    CloudDensityDescription desc_{};
    CloudDensityTiming timing_{};
    bool prepared_ = false;
    bool capturing_ = false;
    u32 active_voxels_ = 0;
    rhi::BufferHandle parameters_;
    rhi::BufferHandle volume_;
    rhi::BufferHandle readback_;
    rhi::ShaderModuleHandle shader_;
    rhi::DescriptorSetLayoutHandle set_layout_;
    rhi::PipelineLayoutHandle layout_;
    rhi::ComputePipelineHandle pipeline_;
    rhi::DescriptorSetHandle set_;
};

}  // namespace cy::rendering::sky
