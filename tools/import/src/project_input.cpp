// SPDX-License-Identifier: MIT
#include <cy/import/project_input.h>

#include <cy/core/assets/file.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/import/input_map.h>
#include <cy/servers/input/server.h>

#include <filesystem>
#include <string_view>
#include <system_error>

namespace cy::import {
namespace {

[[nodiscard]] Allocator& scratch() noexcept {
    return system_allocator(MemoryDomain::Assets);
}

[[nodiscard]] std::string at_line(const std::string& file, u32 line) {
    return line == 0 ? file : file + ":" + std::to_string(line);
}

[[nodiscard]] Expected<std::string, Error> read_text(const std::string& path) {
    Array<u8> bytes(scratch());
    if (Status read = assets::fs::read_whole(path.c_str(), bytes); !read) {
        return make_unexpected(read.error());
    }
    return std::string(reinterpret_cast<const char*>(bytes.data()), bytes.size());
}

/// The manifest is a name beside the source, so a project cannot be cooked with another's.
[[nodiscard]] bool is_file_name(std::string_view path) noexcept {
    return path.find_first_of("/\\:") == std::string_view::npos && path != "." && path != "..";
}

[[nodiscard]] Expected<InputIdentityManifest, Error> read_manifest(const std::string& project,
                                                                   std::string_view source,
                                                                   std::string& detail) {
    u32 line = 0;
    const auto name = input_identity_path(source, &line);
    if (!name) {
        detail = at_line(kProjectInput, line);
        return make_unexpected(name.error());
    }
    if (!is_file_name(*name)) {
        return fail(ErrorCode::InvalidArgument, "its identity manifest is not a file beside it");
    }
    const std::string path =
        (std::filesystem::path(kProjectInput).parent_path() / *name).generic_string();
    detail = path;
    const auto text = read_text(project + "/" + path);
    if (!text) {
        return fail(ErrorCode::NotFound,
                    "the identity manifest of the project's input could not be read");
    }
    line = 0;
    auto manifest = parse_input_identity(*text, &line);
    detail = manifest ? kProjectInput : at_line(path, line);
    return manifest;
}

/// Installed once here, so a table the input server would refuse is refused where it is written.
[[nodiscard]] Status check_installs(const input::InputTables& tables) {
    input::InputServer server(scratch());
    input::InstalledInput installed(scratch());
    Status ready = server.initialize();
    ready = ready ? input::install_input_tables(server, tables, scratch(), installed) : ready;
    return ready ? server.finalize_declarations() : ready;
}

}  // namespace

Status cook_project_input(const std::string& project, Array<u8>& out, std::string& detail) {
    out.clear();
    const std::string path = project + "/" + kProjectInput;
    std::error_code unknown;
    if (project.empty() || (!std::filesystem::exists(path, unknown) && !unknown)) {
        return ok();
    }
    detail = kProjectInput;
    const auto source = read_text(path);
    if (!source) {
        return make_unexpected(source.error());
    }
    const auto manifest = read_manifest(project, *source, detail);
    if (!manifest) {
        return make_unexpected(manifest.error());
    }
    input::InputTables tables(scratch());
    u32 line = 0;
    Status cooked = cook_input_source(*source, *manifest, tables, &line);
    cooked = cooked ? check_installs(tables) : cooked;
    if (!cooked) {
        detail = at_line(kProjectInput, line);
        return cooked;
    }
    if (Status encoded = input::encode_input_tables(tables, out); !encoded) {
        return encoded;
    }
    detail.clear();
    return ok();
}

}  // namespace cy::import
