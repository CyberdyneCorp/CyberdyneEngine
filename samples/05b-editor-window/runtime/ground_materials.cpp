// SPDX-License-Identifier: MIT
#include "ground_materials.h"

#include <cy/core/assets/file.h>
#include <cy/core/memory/array.h>
#include <cy/core/memory/system_allocator.h>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <sstream>
#include <system_error>

namespace cy::sample::editor_window {
namespace {

constexpr std::string_view kScheme = "engine:ground/";
constexpr const char* kFolder = "/content/terrain/textures/";

/// The rows of `materials.txt`. One that does not parse is left out.
std::vector<GroundMaterial> parse(std::string_view text) {
    std::vector<GroundMaterial> materials;
    std::istringstream lines{std::string(text)};
    for (std::string line; std::getline(lines, line);) {
        std::istringstream words(line);
        GroundMaterial material;
        std::string pattern;
        if (line.starts_with('#') ||
            !(words >> material.name >> material.colour.x >> material.colour.y >>
              material.colour.z >> material.metres >> pattern) ||
            !(material.metres > 0.0F)) {
            continue;
        }
        material.keeps_pattern = pattern == "rows";
        materials.push_back(std::move(material));
    }
    return materials;
}

GroundMaterials find_installed() {
    if (const char* named = std::getenv("CY_ENGINE_CONTENT_ROOT"); named != nullptr) {
        return GroundMaterials::above(named);
    }
    // Linux, where the layered ground is drawn; elsewhere there is no such link.
    std::error_code none;
    const std::filesystem::path program = std::filesystem::read_symlink("/proc/self/exe", none);
    GroundMaterials found = GroundMaterials::above(program.string());
    return found.root().empty() ? GroundMaterials::above(CY_EDITOR_ENGINE_ROOT) : found;
}

}  // namespace

const GroundMaterials& GroundMaterials::installed() noexcept {
    static const GroundMaterials kFound = find_installed();
    return kFound;
}

GroundMaterials GroundMaterials::above(std::string start) noexcept {
    GroundMaterials found;
    while (!start.empty()) {
        Array<u8> bytes(system_allocator(MemoryDomain::Assets));
        if (assets::fs::read_whole((start + kFolder + "materials.txt").c_str(), bytes)) {
            found.root_ = start;
            found.materials_ = parse({reinterpret_cast<const char*>(bytes.data()), bytes.size()});
            break;
        }
        const usize parent = start.rfind('/');
        start.resize(parent == std::string::npos ? 0 : parent);
    }
    return found;
}

const GroundMaterial* GroundMaterials::named(std::string_view reference) const noexcept {
    if (!names_shipped_ground(reference)) {
        return nullptr;
    }
    const auto found = std::ranges::find(
        materials_, reference.substr(kScheme.size()),
        [](const GroundMaterial& known) -> std::string_view { return known.name; });
    return found != materials_.end() ? &*found : nullptr;
}

std::string GroundMaterials::albedo(const GroundMaterial& material) const {
    return root_ + kFolder + material.name + "_albedo.png";
}

bool names_shipped_ground(std::string_view reference) noexcept {
    return reference.starts_with(kScheme);
}

}  // namespace cy::sample::editor_window
