// SPDX-License-Identifier: MIT
// Compiled pipelines between sessions: a first session has none, what is kept is
// whole, and a store that cannot be used never stops a game or the viewport.

#include <cy/test/test.h>

#include <cy/backends/rhi/backend.h>
#include <cy/backends/rhi/null/null_device.h>
#include <cy/core/memory/system_allocator.h>

#include <filesystem>
#include <fstream>
#include <string>

#include "pipeline_store.h"

namespace files = std::filesystem;
using namespace cy;
using namespace cy::play;

namespace {

struct Device {
    Allocator& allocator = system_allocator(MemoryDomain::Renderer);
    rhi::Device* device = nullptr;

    Device() {
        (void)rhi::null::register_null_backend();
        rhi::DeviceDescription description;
        rhi::BackendSelection selection;
        const auto made = rhi::create_device(allocator, "null", description, selection);
        CY_REQUIRE(made.has_value());
        device = *made;
    }
    ~Device() { rhi::destroy_device(allocator, device); }
    Device(const Device&) = delete;
    Device& operator=(const Device&) = delete;
};

/// A directory of the case's own that is not there yet.
[[nodiscard]] files::path place(const char* name) {
    const files::path path = files::path(CY_TEST_BINARY_DIR) / "pipeline-store" / name;
    files::remove_all(path);
    return path;
}

}  // namespace

CY_TEST_CASE("a first session has nothing to load, and keeps what it made") {
    const Device made;
    const files::path file = place("first") / "cache" / "pipelines.bin";
    CY_CHECK(load_pipelines(*made.device, file.string()).has_value());
    CY_CHECK_FALSE(files::exists(file));
    CY_CHECK(save_pipelines(*made.device, file.string()).has_value());
    CY_CHECK(files::exists(file));
    CY_CHECK_FALSE(files::exists(file.string() + ".writing"));
    CY_CHECK(load_pipelines(*made.device, file.string()).has_value());
}

CY_TEST_CASE("a store that cannot be written says so and leaves nothing half written") {
    const Device made;
    const files::path root = place("blocked");
    files::create_directories(root);
    std::ofstream(root / "file") << "not a directory";
    const files::path under = root / "file" / "pipelines.bin";
    CY_CHECK_FALSE(save_pipelines(*made.device, under.string()).has_value());

    // A directory stands where the file goes: the new one is written, and cannot take its place.
    files::create_directories(root / "pipelines.bin" / "kept");
    CY_CHECK_FALSE(save_pipelines(*made.device, (root / "pipelines.bin").string()).has_value());
    CY_CHECK(files::exists(root / "pipelines.bin" / "kept"));
}

CY_TEST_CASE("a write that fails leaves the pipelines already kept") {
    const Device made;
    const files::path root = place("interrupted");
    files::create_directories(root);
    const files::path file = root / "pipelines.bin";
    std::ofstream(file) << "kept";
    // Something stands where the new file is written, so writing it cannot succeed.
    files::create_directories(root / "pipelines.bin.writing" / "in the way");
    CY_CHECK_FALSE(save_pipelines(*made.device, file.string()).has_value());
    std::string held;
    std::ifstream(file) >> held;
    CY_CHECK_EQ(held, std::string("kept"));
}

CY_TEST_CASE("nowhere to keep them is not an error") {
    const Device made;
    CY_CHECK(load_pipelines(*made.device, {}).has_value());
    CY_CHECK(save_pipelines(*made.device, {}).has_value());
}
