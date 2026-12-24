// SPDX-License-Identifier: MIT
#include "pipeline_store.h"

#include <cstdlib>
#include <filesystem>
#include <system_error>

namespace cy::sample::editor_window {
namespace {

namespace files = std::filesystem;

[[nodiscard]] files::path cache_directory() {
    if (const char* named = std::getenv("XDG_CACHE_HOME"); named != nullptr && *named != '\0') {
        return named;
    }
    const char* home = std::getenv("HOME");
    if (home == nullptr || *home == '\0') {
        return {};
    }
#if defined(__APPLE__)
    return files::path(home) / "Library" / "Caches";
#else
    return files::path(home) / ".cache";
#endif
}

}  // namespace

std::string pipeline_store_path() {
    if (const char* named = std::getenv("CY_EDITOR_PIPELINE_CACHE"); named != nullptr) {
        return named;
    }
    const files::path directory = cache_directory();
    return directory.empty() ? std::string{}
                             : (directory / "cyberdyne-engine" / "viewport-pipelines.bin").string();
}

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

}  // namespace cy::sample::editor_window
