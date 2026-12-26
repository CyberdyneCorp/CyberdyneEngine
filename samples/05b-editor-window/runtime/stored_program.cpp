// SPDX-License-Identifier: MIT
#include "stored_program.h"

#include "scene_shader_sources.h"

#include <cy/backends/shader/library.h>
#include <cy/core/assets/file.h>
#include <cy/core/assets/hash.h>
#include <cy/core/serialize/record.h>

#include <cstring>

namespace cy::sample::editor_window {
namespace {

using assets::ContentHash;

/// "CYSM"
constexpr u32 kMagic = 0x4D53'5943;
constexpr const char* kDamaged = "its stored shaders are damaged";

struct StoredStage {
    const char* entry;
    rhi::ShaderStage stage;
    shader::TargetArtefact SceneMaterialArtefacts::* artefact;
    bool vertex;
};

constexpr StoredStage kStages[] = {
    {"depth", rhi::ShaderStage::Vertex, &SceneMaterialArtefacts::depth, true},
    {"visible", rhi::ShaderStage::Vertex, &SceneMaterialArtefacts::visible, true},
    {"shadow", rhi::ShaderStage::Vertex, &SceneMaterialArtefacts::shadow, true},
    {"surface", rhi::ShaderStage::Fragment, &SceneMaterialArtefacts::fragment, false},
};

[[nodiscard]] shader::VariantKey key_of(const StoredStage& stage) noexcept {
    return {Name::intern("scene_material"), Name::intern(stage.entry), stage.stage, {}};
}

[[nodiscard]] ContentHash hash_of(std::string_view text) noexcept {
    return assets::content_hash(text.data(), text.size());
}

[[nodiscard]] std::string_view text_of(const ContentHash& hash) noexcept {
    return {reinterpret_cast<const char*>(hash.bytes), sizeof(hash.bytes)};
}

[[nodiscard]] std::string_view text_of(Span<const u8> bytes) noexcept {
    return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

[[nodiscard]] Status add_stage(shader::ShaderLibrary& library, const StoredStage& stage,
                               const shader::TargetArtefact& artefact,
                               Allocator& allocator) noexcept {
    const Span<const u8> bytes = artefact.bytes();
    if (artefact.target() != shader::Target::SpirV || bytes.empty() ||
        bytes.size() % sizeof(u32) != 0) {
        return fail(ErrorCode::InvalidArgument, "only SPIR-V shaders are stored");
    }
    Array<u32> words(allocator);
    if (Status sized = words.resize(bytes.size() / sizeof(u32)); !sized) {
        return sized;
    }
    std::memcpy(words.data(), bytes.data(), bytes.size());
    shader::DiagnosticLog diagnostics(allocator);
    shader::CompiledShader compiled(allocator);
    if (Status adopted =
            compiled.adopt(std::move(words), Name::intern("main"), stage.stage, diagnostics);
        !adopted) {
        return adopted;
    }
    auto added = library.insert(key_of(stage), std::move(compiled));
    return added ? ok() : Status{make_unexpected(added.error())};
}

[[nodiscard]] Status take_stage(const shader::ShaderLibrary& library, const StoredStage& stage,
                                shader::TargetArtefact& out, Allocator& allocator) noexcept {
    const shader::CompiledShader* stored = library.shader_at(library.find(key_of(stage)));
    if (stored == nullptr) {
        return fail(ErrorCode::InvalidArgument, "its stored shaders lack a stage");
    }
    const Span<const u32> words = stored->spirv();
    Array<u8> bytes(allocator);
    if (Status copied =
            bytes.append({reinterpret_cast<const u8*>(words.data()), words.size() * sizeof(u32)});
        !copied) {
        return copied;
    }
    const u32 no_group[3] = {};
    return out.adopt(shader::Target::SpirV, std::move(bytes), stored->entry_point(), stage.stage,
                     Array<shader::TargetParameter>(allocator), no_group);
}

void put_layout(serialize::RecordWriter& writer, const SceneProgram& program) noexcept {
    writer.put_u8(program.stages.standard_vertex ? 1 : 0).put_u8(program.has_wind ? 1 : 0);
    writer.put_u32(static_cast<u32>(program.parameters.size()));
    for (const SceneProgramParameter& each : program.parameters) {
        writer.put_text(each.name).put_u32(static_cast<u32>(each.kind)).put_u32(each.offset);
        writer.put_f32(each.value.x).put_f32(each.value.y).put_f32(each.value.z);
        writer.put_f32(each.value.w).put_u32(each.value.mask);
    }
    writer.put_u32(static_cast<u32>(program.textures.size()));
    for (const SceneProgramTexture& each : program.textures) {
        writer.put_text(each.name).put_text(each.asset).put_u32(each.offset);
    }
}

/// The frame copies a value of `size` to `offset` of the material block.
[[nodiscard]] bool fits(u32 offset, u32 size) noexcept {
    return size <= rendering::kMaterialBlockBytes &&
           offset <= rendering::kMaterialBlockBytes - size;
}

[[nodiscard]] bool take_layout(serialize::RecordReader& reader, SceneProgram& out) {
    out.stages.standard_vertex = reader.take_u8() != 0;
    out.has_wind = reader.take_u8() != 0;
    const u32 parameters = reader.take_u32();
    for (u32 index = 0; index < parameters && !reader.failed(); ++index) {
        SceneProgramParameter each;
        each.name = reader.take_text();
        const u32 kind = reader.take_u32();
        each.offset = reader.take_u32();
        each.value.x = reader.take_f32();
        each.value.y = reader.take_f32();
        each.value.z = reader.take_f32();
        each.value.w = reader.take_f32();
        each.value.mask = reader.take_u32();
        each.kind = static_cast<rendering::ParameterKind>(kind);
        if (kind > static_cast<u32>(rendering::ParameterKind::Bool) ||
            !fits(each.offset, rendering::parameter_byte_size(each.kind))) {
            return false;
        }
        out.parameters.push_back(std::move(each));
    }
    const u32 textures = reader.take_u32();
    for (u32 index = 0; index < textures && !reader.failed(); ++index) {
        SceneProgramTexture each;
        each.name = reader.take_text();
        each.asset = reader.take_text();
        each.offset = reader.take_u32();
        if (!fits(each.offset, sizeof(u32))) {
            return false;
        }
        out.textures.push_back(std::move(each));
    }
    return !reader.failed();
}

}  // namespace

std::string stored_program_path(std::string_view source) {
    constexpr char kDigits[] = "0123456789abcdef";
    std::string path = ".cy/cooked/surfaces/";
    for (const u8 byte : hash_of(source).bytes) {
        path.push_back(kDigits[byte >> 4U]);
        path.push_back(kDigits[byte & 15U]);
    }
    return path + ".cysurface";
}

std::string_view scene_shader_sources() noexcept {
    return kSceneShaderSources;
}

Status write_stored_program(std::string_view source, const SceneProgram& program,
                            Array<u8>& out) noexcept {
    Allocator& allocator = out.allocator();
    shader::ShaderLibrary library(allocator);
    for (const StoredStage& stage : kStages) {
        if (stage.vertex && program.stages.standard_vertex) {
            continue;
        }
        if (Status added = add_stage(library, stage, program.stages.*stage.artefact, allocator);
            !added) {
            return added;
        }
    }
    Array<u8> shaders(allocator);
    if (Status stored = library.serialize(shaders); !stored) {
        return stored;
    }
    Array<u8> body(allocator);
    serialize::RecordWriter content(body);
    content.put_text(text_of(hash_of(source)));
    put_layout(content, program);
    if (Status written = content.put_text(text_of(shaders.span())).status(); !written) {
        return written;
    }
    out.clear();
    serialize::RecordWriter writer(out);
    return writer.put_u32(kMagic)
        .put_u32(kStoredProgramVersion)
        .put_text(scene_shader_sources())
        .put_text(text_of(assets::content_hash(body.data(), body.size())))
        .put_text(text_of(body.span()))
        .status();
}

Expected<SceneProgram, Error> read_stored_program(std::string_view source, Span<const u8> bytes,
                                                  Allocator& allocator) noexcept {
    serialize::RecordReader file(bytes);
    if (file.take_u32() != kMagic) {
        return fail(ErrorCode::InvalidArgument, "its stored shaders are not in this format");
    }
    if (file.take_u32() != kStoredProgramVersion) {
        return fail(ErrorCode::Unsupported,
                    "its stored shaders are of another version; package the world again");
    }
    const std::string_view sources = file.take_text();
    if (!file.failed() && sources != scene_shader_sources()) {
        return fail(ErrorCode::Unsupported,
                    "its stored shaders were compiled from other shader sources than this game's; "
                    "package the world again");
    }
    const std::string_view recorded = file.take_text();
    const std::string_view body = file.take_text();
    if (!file.complete() || recorded != text_of(hash_of(body))) {
        return fail(ErrorCode::InvalidArgument, kDamaged);
    }
    serialize::RecordReader reader({reinterpret_cast<const u8*>(body.data()), body.size()});
    if (reader.take_text() != text_of(hash_of(source))) {
        return fail(ErrorCode::InvalidArgument, "its stored shaders are another graph's");
    }
    SceneProgram program(allocator);
    if (!take_layout(reader, program)) {
        return fail(ErrorCode::InvalidArgument, kDamaged);
    }
    const std::string_view shaders = reader.take_text();
    if (!reader.complete()) {
        return fail(ErrorCode::InvalidArgument, kDamaged);
    }
    auto library = shader::ShaderLibrary::parse(
        allocator, {reinterpret_cast<const u8*>(shaders.data()), shaders.size()});
    if (!library) {
        return make_unexpected(library.error());
    }
    for (const StoredStage& stage : kStages) {
        if (stage.vertex && program.stages.standard_vertex) {
            continue;
        }
        if (Status taken = take_stage(*library, stage, program.stages.*stage.artefact, allocator);
            !taken) {
            return make_unexpected(taken.error());
        }
    }
    return program;
}

Expected<SceneProgram, Error> load_stored_program(std::string_view source, std::string_view project,
                                                  Allocator& allocator) noexcept {
    const std::string path = std::string(project) + "/" + stored_program_path(source);
    Array<u8> bytes(allocator);
    if (Status read = assets::fs::read_whole(path.c_str(), bytes); !read) {
        return fail(read.error().code, "the package holds no shaders for this graph");
    }
    return read_stored_program(source, bytes.span(), allocator);
}

}  // namespace cy::sample::editor_window
