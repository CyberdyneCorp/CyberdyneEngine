// SPDX-License-Identifier: MIT
#pragma once
// The compiled graphs a scene draws with.
//
// ONE PROGRAM PER DISTINCT GRAPH TEXT, however many objects use it: what differs between two
// objects is their parameter block, which the frame owns. A compile takes long enough to be seen,
// so a host that is already drawing can have it done on a thread of its own and go on drawing the
// object as it was.

#include "scene_materials.h"

#include <cy/backends/rhi/device.h>
#include <cy/rendering/pipeline/frame_pipelines.h>

#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>

namespace cy::sample::editor_window {

class SurfacePrograms {
public:
    enum class State : u8 { Compiling, Ready, Failed };

    struct Program {
        explicit Program(Allocator& allocator) noexcept : compiled(allocator) {}

        std::string source;
        State state = State::Compiling;
        /// Why it failed. The message is a literal, as every `Error`'s is.
        Error error;
        SceneProgram compiled;
        rhi::ShaderModuleHandle depth_shader;
        rhi::ShaderModuleHandle visible_shader;
        rhi::ShaderModuleHandle shadow_shader;
        rhi::ShaderModuleHandle fragment_shader;
        /// Null for a graph that moves no vertex: the frame's own depth and shadow pipelines draw
        /// it.
        rhi::GraphicsPipelineHandle depth_pipeline;
        rhi::GraphicsPipelineHandle shadow_pipeline;
        rhi::GraphicsPipelineHandle visible_pipeline;
        /// Asked for since the last `release_unused`.
        bool used = true;
    };

    SurfacePrograms(Allocator& allocator, rhi::Device& device,
                    const rendering::pipeline::FramePipelines& pipelines) noexcept;
    ~SurfacePrograms();
    SurfacePrograms(const SurfacePrograms&) = delete;
    SurfacePrograms& operator=(const SurfacePrograms&) = delete;

    /// The layout every program's pipelines are made with. Before the first `find`.
    void set_layout(rhi::PipelineLayoutHandle layout) noexcept { layout_ = layout; }
    /// Where the graphs are read from. Before the first `find`.
    void set_project(std::string project) noexcept { project_ = std::move(project); }
    /// Compile on a thread from now on. Off by default: `find` then answers with a finished
    /// program.
    void set_background(bool background) noexcept { background_ = background; }

    /// The program for a graph's canonical text, compiled or being compiled.
    [[nodiscard]] std::shared_ptr<const Program> find(std::string_view source) noexcept;
    /// Take in what the thread finished. Once a frame, outside one.
    void collect() noexcept;
    /// Destroy the programs nothing holds and nobody has asked for since the last call.
    void release_unused() noexcept;
    /// Wait for every compile begun.
    void finish() noexcept;
    [[nodiscard]] bool compiling() const noexcept { return outstanding_ != 0; }
    /// Graphs compiled so far, which is what sharing keeps down.
    [[nodiscard]] u32 compiles() const noexcept { return compiles_; }

private:
    struct Finished {
        std::shared_ptr<Program> program;
        Expected<SceneProgram, Error> compiled;
    };

    [[nodiscard]] shader::Target target() const noexcept;
    void adopt(Program& program, Expected<SceneProgram, Error> compiled) noexcept;
    [[nodiscard]] Status create(Program& program) noexcept;
    [[nodiscard]] Status create_shader(const char* name, const char* entry, rhi::ShaderStage stage,
                                       const shader::TargetArtefact& artefact,
                                       rhi::ShaderModuleHandle& out) noexcept;
    void release(Program& program) noexcept;
    void work() noexcept;

    Allocator* allocator_;
    rhi::Device* device_;
    const rendering::pipeline::FramePipelines* pipelines_;
    rhi::PipelineLayoutHandle layout_;
    std::string project_;
    std::vector<std::shared_ptr<Program>> programs_;
    bool background_ = false;
    u32 outstanding_ = 0;
    u32 compiles_ = 0;

    std::mutex mutex_;
    std::condition_variable wake_;
    std::condition_variable finished_one_;
    std::deque<std::shared_ptr<Program>> queue_;
    std::vector<Finished> finished_;
    bool stopping_ = false;
    std::thread thread_;
};

/// Slang's Metal text for one scene stage, bound where the Metal RHI binds it. Fails when Slang's
/// text is not the text these edits were written for.
[[nodiscard]] Status bind_scene_metal(std::string& source, rhi::ShaderStage stage) noexcept;

}  // namespace cy::sample::editor_window
