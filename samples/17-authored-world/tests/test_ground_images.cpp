// SPDX-License-Identifier: MIT
// A terrain layer's images: what a packaged game reads is what the editor makes of the same PNGs,
// and a record that is not whole is refused.

#include <cy/core/memory/system_allocator.h>
#include <cy/test/test.h>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include "ground_cook.h"
#include "ground_images.h"
#include "shared_workers.h"

// Both readers, in one program: a game links the second and the cook the first.
#define load_ground_images load_cooked_ground_images
#include "ground_images_cooked.cpp"  // NOLINT(bugprone-suspicious-include): renamed above
#undef load_ground_images

namespace {

namespace files = std::filesystem;
using namespace cy::sample::editor_window;
using cy::Array;
using cy::u8;
using cy::usize;

[[nodiscard]] cy::Allocator& allocator() noexcept {
    return cy::system_allocator(cy::MemoryDomain::Assets);
}

[[nodiscard]] std::shared_ptr<cy::jobs::JobSystem> workers() {
    // Held for the whole program: starting threads costs more than a case has.
    static const auto kRunning = shared_workers();
    CY_REQUIRE(kRunning.has_value());
    return *kRunning;
}

/// A set of 128 and 64 texels a side.
const std::string kTurf =
    std::string(CY_TEST_ENGINE_ROOT) + "/samples/13-rts-api/tests/small_map/turf_albedo.png";

struct Images {
    GroundImages made{allocator()};

    [[nodiscard]] cy::Status load(bool blocks, bool grain = false) {
        return load_ground_images(allocator(), *workers(),
                                  {.path = kTurf, .grain = grain, .blocks = blocks}, made);
    }
    [[nodiscard]] Array<u8> record() const {
        Array<u8> bytes(allocator());
        CY_REQUIRE(write_ground_images(made, bytes).has_value());
        return bytes;
    }
};

[[nodiscard]] bool same(const GroundPlane& a, const GroundPlane& b) {
    return a.width == b.width && a.height == b.height && a.mips == b.mips && a.format == b.format &&
           std::ranges::equal(a.bytes.span(), b.bytes.span());
}

/// The record at `path`, read as a game reads it.
struct Cooked {
    explicit Cooked(const Array<u8>& record)
        : path((files::path(CY_TEST_BINARY_DIR) / "ground-turf_albedo.png").string()) {
        const std::string file = path + std::string(kCookedGroundSuffix);
        CY_REQUIRE(std::ofstream(file, std::ios::binary)
                       .write(reinterpret_cast<const char*>(record.data()),
                              static_cast<std::streamsize>(record.size()))
                       .good());
    }
    ~Cooked() {
        std::error_code ignored;
        files::remove(path + std::string(kCookedGroundSuffix), ignored);
    }
    Cooked(const Cooked&) = delete;
    Cooked& operator=(const Cooked&) = delete;

    [[nodiscard]] cy::Status load(bool blocks) {
        return load_cooked_ground_images(allocator(), *workers(),
                                         {.path = path, .grain = false, .blocks = blocks}, made);
    }

    std::string path;
    GroundImages made{allocator()};
};

}  // namespace

CY_TEST_CASE("a cooked ground layer is the images the editor makes of the same files") {
    Images source;
    CY_REQUIRE(source.load(true).has_value());
    CY_CHECK_EQ(source.made.colour.width, 128U);
    CY_CHECK(source.made.colour.format == cy::render::TextureFormat::Bc7Srgb);
    CY_CHECK(source.made.normal.format == cy::render::TextureFormat::Bc5Unorm);
    Cooked game(source.record());
    CY_REQUIRE(game.load(true).has_value());
    CY_CHECK(same(game.made.colour, source.made.colour));
    CY_CHECK(same(game.made.normal, source.made.normal));
    CY_CHECK(same(game.made.data, source.made.data));
    CY_CHECK_EQ(game.made.mean.x, source.made.mean.x);
}

CY_TEST_CASE("a device that samples no blocks is given the cooked layer decoded") {
    Images source;
    CY_REQUIRE(source.load(true).has_value());
    Images plain;
    CY_REQUIRE(plain.load(false).has_value());
    Cooked game(source.record());
    CY_REQUIRE(game.load(false).has_value());
    CY_CHECK(game.made.colour.format == cy::render::TextureFormat::Rgba8Srgb);
    CY_REQUIRE_EQ(game.made.colour.bytes.size(), plain.made.colour.bytes.size());
    cy::u64 difference = 0;
    for (usize at = 0; at < plain.made.colour.bytes.size(); ++at) {
        difference += static_cast<cy::u64>(
            std::abs(int{plain.made.colour.bytes[at]} - int{game.made.colour.bytes[at]}));
    }
    // The compression's own error, over 255, on a noisy image: the same picture, not the same
    // bytes.
    CY_CHECK(difference < plain.made.colour.bytes.size() * 6U);
}

CY_TEST_CASE("a cooked ground layer that is not whole is refused") {
    Images source;
    CY_REQUIRE(source.load(true, true).has_value());
    const Array<u8> whole = source.record();
    GroundImages out{allocator()};
    CY_REQUIRE(read_ground_images(whole.span(), out).has_value());
    CY_CHECK(same(out.colour, source.made.colour));
    for (const usize kept : {usize{0}, usize{7}, usize{20}, whole.size() / 2, whole.size() - 1}) {
        CY_TEST_INFO(kept);
        CY_CHECK_FALSE(read_ground_images(whole.span().subspan(0, kept), out).has_value());
    }
    Array<u8> longer(allocator());
    CY_REQUIRE(longer.append(whole.span()).has_value());
    CY_REQUIRE(longer.push_back(0).has_value());
    CY_CHECK_FALSE(read_ground_images(longer.span(), out).has_value());
    // The version, then the colour's width: sizes that are not the bytes that follow.
    for (const usize at : {usize{4}, usize{24}}) {
        Array<u8> changed(allocator());
        CY_REQUIRE(changed.append(whole.span()).has_value());
        changed[at] ^= 0x10U;
        CY_CHECK_FALSE(read_ground_images(changed.span(), out).has_value());
    }
}

CY_TEST_CASE("a ground layer is compressed once for the same files, and again when one changes") {
    const files::path folder = files::path(CY_TEST_BINARY_DIR) / "ground-kept";
    files::remove_all(folder);
    files::create_directories(folder / "set");
    const files::path source = files::path(kTurf).parent_path();
    for (const char* name : {"turf_albedo.png", "turf_normal.png", "turf_data.png"}) {
        if (files::exists(source / name)) {
            files::copy_file(source / name, folder / "set" / name);
        }
    }
    const std::string kept = (folder / "kept").string();
    const auto records = [&] {
        return std::distance(files::directory_iterator(kept), files::directory_iterator());
    };
    const auto cook = [&](bool grain = false) {
        Array<u8> record(allocator());
        CY_REQUIRE(
            sample::authored::cook_ground(*workers(),
                                          {.path = (folder / "set" / "turf_albedo.png").string(),
                                           .grain = grain,
                                           .blocks = false},
                                          kept, record)
                .has_value());
        return record;
    };
    const Array<u8> made = cook();
    CY_CHECK_EQ(records(), 1);
    CY_CHECK(std::ranges::equal(cook().span(), made.span()));
    CY_CHECK_EQ(records(), 1);
    // A record cut short is made again, and is not what the game is given.
    const files::path only = files::directory_iterator(kept)->path();
    files::resize_file(only, files::file_size(only) / 2U);
    CY_CHECK(std::ranges::equal(cook().span(), made.span()));
    CY_CHECK_EQ(files::file_size(only), made.size());
    // The other answer to the same files is another record, and so are other files.
    CY_CHECK_FALSE(std::ranges::equal(cook(true).span(), made.span()));
    // One byte changed, and the file as long as it was. No image any more, so the layer is flat.
    {
        std::fstream normal(folder / "set" / "turf_normal.png",
                            std::ios::binary | std::ios::in | std::ios::out);
        normal.seekp(1);
        normal.put('?');
        CY_REQUIRE(normal.good());
    }
    CY_CHECK_FALSE(std::ranges::equal(cook().span(), made.span()));
    CY_CHECK_EQ(records(), 3);
    files::remove_all(folder);
}
