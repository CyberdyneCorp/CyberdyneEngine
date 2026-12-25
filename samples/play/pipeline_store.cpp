// SPDX-License-Identifier: MIT
#include "pipeline_store.h"

#include <filesystem>
#include <system_error>

namespace cy::play {
namespace files = std::filesystem;

Status load_pipelines(rhi::Device& device, const std::string& path) noexcept {
    std::error_code absent;
    const std::uintmax_t bytes = files::file_size(path, absent);
    if (path.empty() || absent || bytes > kMaxPipelineStoreBytes) {
        return ok();
    }
    return device.load_pipeline_cache(path.c_str());
}

Status save_pipelines(rhi::Device& device, const std::string& path) noexcept {
    if (path.empty()) {
        return ok();
    }
    const std::string writing = path + ".writing";
    std::error_code failed;
    files::create_directories(files::path(path).parent_path(), failed);
    if (Status written = device.save_pipeline_cache(writing.c_str()); !written) {
        files::remove(writing, failed);
        return written;
    }
    files::rename(writing, path, failed);
    return failed ? fail(ErrorCode::Io, "the compiled pipelines could not be kept") : ok();
}

}  // namespace cy::play
