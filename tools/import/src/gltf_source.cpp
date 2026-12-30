// SPDX-License-Identifier: MIT
#include "gltf_source.h"

#include <utility>

namespace cy::import {
namespace {

/// Base64, for a glTF that embeds its bytes in a data URI. Rejects a wrong length or a stray
/// character rather than decoding as much as it can: a truncated buffer produces a mesh with a
/// plausible shape and missing triangles, which is far harder to diagnose than a refusal.
[[nodiscard]] Expected<std::vector<u8>, Error> decode_base64(std::string_view text) noexcept {
    const auto value_of = [](char character) noexcept -> i32 {
        if (character >= 'A' && character <= 'Z') {
            return character - 'A';
        }
        if (character >= 'a' && character <= 'z') {
            return (character - 'a') + 26;
        }
        if (character >= '0' && character <= '9') {
            return (character - '0') + 52;
        }
        if (character == '+') {
            return 62;
        }
        if (character == '/') {
            return 63;
        }
        return -1;
    };

    std::vector<u8> bytes;
    if (text.size() % 4 != 0) {
        return fail(ErrorCode::InvalidArgument,
                    "a base64 payload whose length is not a multiple of four");
    }
    bytes.reserve((text.size() / 4) * 3);
    for (usize index = 0; index < text.size(); index += 4) {
        i32 quad[4] = {0, 0, 0, 0};
        u32 padding = 0;
        for (u32 slot = 0; slot < 4; ++slot) {
            const char character = text[index + slot];
            if (character == '=') {
                quad[slot] = 0;
                ++padding;
                continue;
            }
            quad[slot] = value_of(character);
            if (quad[slot] < 0) {
                return fail(ErrorCode::InvalidArgument, "a character base64 does not use");
            }
        }
        const u32 packed = (static_cast<u32>(quad[0]) << 18U) | (static_cast<u32>(quad[1]) << 12U) |
                           (static_cast<u32>(quad[2]) << 6U) | static_cast<u32>(quad[3]);
        bytes.push_back(static_cast<u8>((packed >> 16U) & 0xFFU));
        if (padding < 2) {
            bytes.push_back(static_cast<u8>((packed >> 8U) & 0xFFU));
        }
        if (padding < 1) {
            bytes.push_back(static_cast<u8>(packed & 0xFFU));
        }
    }
    return bytes;
}

/// What a hexadecimal digit stands for, or -1.
[[nodiscard]] i32 hexadecimal(char character) noexcept {
    if (character >= '0' && character <= '9') {
        return character - '0';
    }
    const char lower = static_cast<char>(character | 0x20);
    return lower >= 'a' && lower <= 'f' ? (lower - 'a') + 10 : -1;
}

[[nodiscard]] Expected<std::string, Error> percent_decoded(std::string_view uri) noexcept {
    std::string text;
    text.reserve(uri.size());
    for (usize index = 0; index < uri.size(); ++index) {
        if (uri[index] != '%') {
            text.push_back(uri[index]);
            continue;
        }
        const i32 high = index + 2 < uri.size() ? hexadecimal(uri[index + 1]) : -1;
        const i32 low = index + 2 < uri.size() ? hexadecimal(uri[index + 2]) : -1;
        if (high < 0 || low < 0) {
            return fail(ErrorCode::InvalidArgument, "a uri with a broken percent escape");
        }
        text.push_back(static_cast<char>((high * 16) + low));
        index += 2;
    }
    return text;
}

[[nodiscard]] Expected<std::vector<u8>, Error> data_uri_bytes(std::string_view uri) noexcept {
    const usize comma = uri.find(',');
    if (comma == std::string_view::npos) {
        return fail(ErrorCode::InvalidArgument, "a data uri with no comma");
    }
    if (!uri.substr(0, comma).ends_with(";base64")) {
        return fail(ErrorCode::Unsupported, "a data uri that is not base64");
    }
    return decode_base64(uri.substr(comma + 1));
}

}  // namespace

Expected<Span<const u8>, Error> gltf_buffer_view(const JsonDocument& json,
                                                 const std::vector<Span<const u8>>& buffers,
                                                 i64 index) noexcept {
    const JsonRef views = json.member(json.root(), "bufferViews");
    const JsonRef view =
        index < 0 ? JsonDocument::kNone : json.at(views, static_cast<usize>(index));
    if (view == JsonDocument::kNone) {
        return fail(ErrorCode::InvalidArgument, "a buffer view that is not there");
    }
    const i64 buffer = json.integer_or(json.member(view, "buffer"), -1);
    if (buffer < 0 || std::cmp_greater_equal(buffer, buffers.size())) {
        return fail(ErrorCode::InvalidArgument, "a buffer view naming a buffer that is not there");
    }
    const Span<const u8> bytes = buffers[static_cast<usize>(buffer)];
    const i64 offset = json.integer_or(json.member(view, "byteOffset"), 0);
    const i64 length = json.integer_or(json.member(view, "byteLength"), 0);
    if (offset < 0 || length < 0 || std::cmp_greater(offset, bytes.size()) ||
        std::cmp_greater(length, bytes.size() - static_cast<usize>(offset))) {
        return fail(ErrorCode::OutOfRange, "a buffer view past the end of its buffer");
    }
    return Span<const u8>(bytes.data() + static_cast<usize>(offset), static_cast<usize>(length));
}

Expected<std::string, Error> gltf_relative_path(const assets::VirtualPath& source,
                                                std::string_view uri) noexcept {
    Expected<std::string, Error> decoded = percent_decoded(uri);
    if (!decoded) {
        return decoded;
    }
    const std::string_view path = decoded.value();
    if (path.starts_with('/') || path.starts_with('\\')) {
        return fail(ErrorCode::PermissionDenied,
                    "an absolute path; only files of the project are read");
    }
    if (path.substr(0, path.find('/')).find(':') != std::string_view::npos) {
        return fail(ErrorCode::PermissionDenied,
                    "a uri with a scheme; only files of the project are read");
    }
    if (Expected<assets::VirtualPath, Error> inside = gltf_project_path(source, path); !inside) {
        return make_unexpected(inside.error());
    }
    return decoded;
}

Expected<assets::VirtualPath, Error> gltf_project_path(const assets::VirtualPath& source,
                                                       std::string_view relative) noexcept {
    if (source.parent().empty()) {
        return assets::VirtualPath::normalise(relative);
    }
    Expected<assets::VirtualPath, Error> folder = assets::VirtualPath::normalise(source.parent());
    return folder ? folder.value().join(relative) : folder;
}

Expected<std::vector<u8>, Error> gltf_uri_bytes(const ImportRequest& request,
                                                std::string_view uri) noexcept {
    if (uri.starts_with("data:")) {
        return data_uri_bytes(uri);
    }
    Expected<std::string, Error> path = gltf_relative_path(request.source, uri);
    if (!path) {
        return make_unexpected(path.error());
    }
    if (request.resolver == nullptr) {
        return fail(ErrorCode::Unsupported, "an external file and no resolver to read it through");
    }
    Expected<Span<const u8>, Error> bytes = request.resolver->read(path.value());
    if (bytes) {
        return std::vector<u8>(bytes.value().begin(), bytes.value().end());
    }
    const Error missing = bytes.error();
    if (Expected<assets::VirtualPath, Error> wanted =
            gltf_project_path(request.source, path.value());
        wanted) {
        if (Status recorded = request.resolver->observe(wanted.value().view(), {}); !recorded) {
            return make_unexpected(recorded.error());
        }
    }
    return make_unexpected(missing);
}

}  // namespace cy::import
