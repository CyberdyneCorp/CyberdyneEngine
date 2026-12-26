// SPDX-License-Identifier: MIT
#include "script_runtime.h"

#if defined(CY_EDITOR_WINDOW_HAS_VFX)
#    include "scene_vfx_runtime.h"
#endif

#include <cy/abi/errors.h>
#include <cy/abi/var.h>
#include <cy/core/base/diagnostic_sink.h>
#include <cy/game_backend/gameplay_input.h>
#include <cy/import/project_input.h>

#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string_view>
#include <vector>

namespace cy::sample::editor_window {
namespace {

namespace ser = scene::serialization;

abi::ModuleManifest project_manifest() {
    abi::ModuleManifest manifest;
    manifest.name = "editor-project";
    manifest.entry_symbol = "cy_module_entry";
    manifest.min_abi_major = CY_ABI_MAJOR;
    manifest.min_abi_minor = 0;
    manifest.hot_reload = true;
    return manifest;
}

std::string latest_module(const std::string& project) {
    const std::filesystem::path directory =
        std::filesystem::path(project) / "build/script-module/out";
    std::error_code error;
    std::filesystem::directory_iterator files(directory, error);
    if (error) {
        return {};
    }
    constexpr std::string_view extension = ".so";
    u32 latest = 0;
    std::string chosen;
    for (const std::filesystem::directory_iterator end; files != end && !error;
         files.increment(error)) {
        const std::filesystem::directory_entry& file = *files;
        const std::string name = file.path().filename().string();
        constexpr std::string_view prefix = "libCyGame_g";
        if (!name.starts_with(prefix) || !name.ends_with(extension)) {
            continue;
        }
        const std::string digits =
            name.substr(prefix.size(), name.size() - prefix.size() - extension.size());
        if (digits.empty() || digits.find_first_not_of("0123456789") != std::string::npos) {
            continue;
        }
        const u32 generation = static_cast<u32>(std::strtoul(digits.c_str(), nullptr, 10));
        if (chosen.empty() || generation > latest) {
            latest = generation;
            chosen = file.path().string();
        }
    }
    return chosen;
}

#if defined(CY_EDITOR_WINDOW_HAS_VFX)
/// The vector `CyVar` type for a VFX parameter's type name; anything not vec2 or vec3 is vec4.
[[nodiscard]] u32 vector_var_type(std::string_view type) noexcept {
    if (type == "vec2") {
        return CY_VAR_VEC2;
    }
    return type == "vec3" ? CY_VAR_VEC3 : CY_VAR_VEC4;
}

/// How many float lanes a vector `CyVar` type carries.
[[nodiscard]] u32 vector_lane_count(u32 type) noexcept {
    switch (type) {
        case CY_VAR_VEC2:
            return 2U;
        case CY_VAR_VEC3:
            return 3U;
        default:
            return 4U;
    }
}
#endif

}  // namespace

ScriptRuntime::ScriptRuntime(Allocator& allocator, const char* project,
                             const char* module_path) noexcept
    : allocator_(&allocator),
      project_(project == nullptr ? "" : project),
      module_path_(module_path == nullptr ? "" : module_path),
      input_(allocator),
      running_(allocator, input_),
      catalogue_host_(allocator) {}

Status ScriptRuntime::start(gameplay::PlaySession& play, const ser::World& authored,
                            const terrain::RegionSnapshot* ground,
                            const game_backend::TrunkStand* trunks) noexcept {
    stop();
    if (Status ready = start_input(); !ready) {
        return ready;
    }
    // The describing runtime holds the same image; Play's host is the one that initialises it now.
    catalogue_.reset();
    catalogue_library_.clear();

    game_backend::AuthoredPlayStart what;
    what.library = module_library();
    what.manifest = project_manifest();
    what.ground = ground;
    what.trunks = trunks;
    what.navigation = project_;
    play_ = &play;
    authored_ = &authored;
#if defined(CY_EDITOR_WINDOW_HAS_VFX)
    running_.host().bind_vfx_effects(scene_vfx_ != nullptr ? this : nullptr);
#endif
    running_.host().game.audio = audio_;
    running_.host().game.animation = animation_;
    running_.host().game.illumination = illumination_;
    if (Status started = running_.start(play, authored, what); !started) {
        stop();
        return started;
    }
    active_library_ = what.library;
    return ok();
}

Status ScriptRuntime::start_input() noexcept {
    input_refused_.clear();
    input_ready_ = false;
    // A server's actions are declared once, and `running_` and a host hold this one's address.
    std::destroy_at(&input_);
    std::construct_at(&input_, *allocator_);
    remote_ = game_backend::RemoteInput(input_);

    Array<u8> cooked(*allocator_);
    std::string detail;
    Status ready = import::cook_project_input(project_, cooked, detail);
    ready = ready ? game_backend::start_gameplay_input(input_, *allocator_, cooked.span()) : ready;
    if (!ready) {
        input_refused_ = (detail.empty() ? "the game's input" : detail) + ": ";
        input_refused_ += ready.error().message;
        return ready;
    }
    input_ready_ = true;
    return ok();
}

std::string ScriptRuntime::module_library() const {
    return module_path_.empty() ? latest_module(project_) : module_path_;
}

Expected<Span<const CyExportDesc>, Error> ScriptRuntime::exports(std::string_view name) noexcept {
    const std::string type(name);
    if (abi::BehaviourRuntime* playing = running_.runtime(); playing != nullptr) {
        return playing->exports(type.c_str());
    }
    const std::string library = module_library();
    if (library.empty()) {
        return fail(ErrorCode::Unavailable, "no Swift module is built; run project.build first");
    }
    if (!catalogue_ || catalogue_library_ != library) {
        catalogue_.reset();
        catalogue_library_.clear();
        Expected<UniquePtr<abi::BehaviourRuntime>, Error> made =
            make_unique<abi::BehaviourRuntime>(*allocator_, *allocator_, catalogue_host_);
        if (!made) {
            return make_unexpected(made.error());
        }
        const abi::ModuleManifest manifest = project_manifest();
        if (Expected<abi::ReloadReport, Error> loaded = (*made)->load(manifest, library.c_str());
            !loaded) {
            return make_unexpected(loaded.error());
        }
        catalogue_ = std::move(*made);
        catalogue_library_ = library;
    }
    return catalogue_->exports(type.c_str());
}

void ScriptRuntime::bind_illumination(abi::game::IlluminationBackend* illumination) noexcept {
    illumination_ = illumination;
    if (active()) {
        running_.host().game.illumination = illumination;
    }
}

Status ScriptRuntime::receive_input(u32 schema_version, Span<const u8> batch) noexcept {
    if (!input_ready_) {
        return fail(ErrorCode::Unavailable, "no game is taking input");
    }
    return remote_.accept(schema_version, batch, now_);
}

void ScriptRuntime::stop() noexcept {
    if (input_ready_) {
        // Resolved here, or a key held as Play stopped would be the next session's first press.
        remote_.release(now_);
        input_.resolve_tick(input_.tick(), now_, 0.0F);
    }
    now_ = 0;
    running_.stop();
    active_library_.clear();
    play_ = nullptr;
    authored_ = nullptr;
}

Expected<abi::ReloadReport, Error> ScriptRuntime::reload(const char* library) noexcept {
    abi::BehaviourRuntime* playing = running_.runtime();
    if (playing == nullptr) {
        return fail(ErrorCode::Unavailable, "start Play before reloading a Swift module");
    }
    if (active_library_ == library) {
        return fail(ErrorCode::InvalidArgument, "this Swift module generation is already active");
    }
    Expected<abi::ReloadReport, Error> report = playing->reload(library);
    if (report && report->failure == abi::ReloadFailure::None) {
        active_library_ = library;
    }
    return report;
}

Status ScriptRuntime::tick(gameplay::PlaySession& play, f32 dt) noexcept {
    // Play has no wall clock of its own: an event is stamped with the tick it is for.
    const f64 now = static_cast<f64>(play.clock().tick()) * static_cast<f64>(dt) * 1.0e9;
    now_ = static_cast<Nanoseconds>(now);
    running_.resolve_input(now_, dt);
    return running_.tick(dt);
}

void ScriptRuntime::frame(f32 dt) noexcept {
    if (Status framed = running_.frame({dt, 0.0, false}); !framed) {
        emit_diagnostic(DiagnosticSeverity::Warning, "play", framed.error().message);
    }
}

u64 ScriptRuntime::scene_node(CyEntity entity) const noexcept {
    if (play_ == nullptr || authored_ == nullptr || entity == CY_ENTITY_NULL) {
        return 0;
    }
    for (const ser::WorldNode& node : authored_->nodes()) {
        if (node.live && play_->entity_for(node.identity).bits() == entity) {
            return node.identity;
        }
    }
    return 0;
}

CyResult ScriptRuntime::get(CyEntity entity, const char* emitter, const char* parameter,
                            CyVar& out_value) noexcept {
#if defined(CY_EDITOR_WINDOW_HAS_VFX)
    const u64 node = scene_node(entity);
    if (node == 0 || scene_vfx_ == nullptr) {
        return abi::report(CY_RESULT_NOT_FOUND, "Play entity has no scene VFX effect");
    }
    auto current = scene_vfx_->get_parameter(node, Name::intern(emitter), Name::intern(parameter));
    if (!current) {
        return abi::report(current.error());
    }
    out_value = abi::var_nil();
    const std::string_view type = current->type.text();
    if (type == "float") {
        out_value.type = CY_VAR_F32;
        out_value.payload.as_f32 = current->lanes[0];
    } else if (type == "int") {
        out_value.type = CY_VAR_I64;
        out_value.payload.as_i64 = static_cast<i64>(current->lanes[0]);
    } else if (type == "bool") {
        out_value.type = CY_VAR_BOOL;
        out_value.payload.as_bool = current->lanes[0] != 0.0F;
    } else {
        out_value.type = vector_var_type(type);
        for (u32 lane = 0; lane < current->count; ++lane) {
            out_value.payload.as_f32x4[lane] = current->lanes[lane];
        }
    }
    abi::clear_last_error();
    return CY_RESULT_OK;
#else
    (void)entity;
    (void)emitter;
    (void)parameter;
    (void)out_value;
    return abi::report(CY_RESULT_UNAVAILABLE, "VFX is disabled in this build");
#endif
}

CyResult ScriptRuntime::set(CyEntity entity, const char* emitter, const char* parameter,
                            const CyVar& value) noexcept {
#if defined(CY_EDITOR_WINDOW_HAS_VFX)
    CyVar current{};
    if (const CyResult read = get(entity, emitter, parameter, current); read != CY_RESULT_OK) {
        return read;
    }
    if (value.type != current.type) {
        return abi::report(CY_RESULT_INVALID_ARGUMENT,
                           "VFX parameter value type differs from its declaration");
    }
    f32 lanes[4] = {};
    u32 count = 1;
    switch (value.type) {
        case CY_VAR_F32:
            lanes[0] = value.payload.as_f32;
            break;
        case CY_VAR_I64:
            if (value.payload.as_i64 < -16'777'216 || value.payload.as_i64 > 16'777'216) {
                return abi::report(CY_RESULT_OUT_OF_RANGE,
                                   "VFX integer exceeds the exact runtime parameter range");
            }
            lanes[0] = static_cast<f32>(value.payload.as_i64);
            break;
        case CY_VAR_BOOL:
            lanes[0] = value.payload.as_bool ? 1.0F : 0.0F;
            break;
        case CY_VAR_VEC2:
        case CY_VAR_VEC3:
        case CY_VAR_VEC4:
            count = vector_lane_count(value.type);
            for (u32 lane = 0; lane < count; ++lane) {
                lanes[lane] = value.payload.as_f32x4[lane];
            }
            break;
        default:
            return abi::report(CY_RESULT_INVALID_ARGUMENT, "unsupported VFX parameter value type");
    }
    const u64 node = scene_node(entity);
    return abi::unwrap(scene_vfx_->set_parameter(node, Name::intern(emitter),
                                                 Name::intern(parameter), {lanes, count}));
#else
    (void)entity;
    (void)emitter;
    (void)parameter;
    (void)value;
    return abi::report(CY_RESULT_UNAVAILABLE, "VFX is disabled in this build");
#endif
}

}  // namespace cy::sample::editor_window
