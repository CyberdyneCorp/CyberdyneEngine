// SPDX-License-Identifier: MIT
// See cy/rendering/graph/upload.h.

#include <cy/rendering/graph/upload.h>

#include <cy/rendering/graph/executor.h>

namespace cy::rendering {

Status execute_between_frames(RenderGraph& graph, Allocator& allocator,
                              rhi::Device& device) noexcept {
    GraphExecutor executor(allocator, device);
    const auto submitted = executor.execute(graph, CompileOptions{}, ExecuteOptions{});
    // Waited for whatever `execute` answered: a graph that failed half way may have submitted.
    const Status idle = device.wait_idle();
    executor.release();
    return submitted ? idle : make_unexpected(submitted.error());
}

}  // namespace cy::rendering
