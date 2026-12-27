// SPDX-License-Identifier: MIT
#include "script_runtime.h"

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
#if defined(CY_EDITOR_WINDOW_HAS_VFX)
    vfx_parameters_.bind(scene_vfx_, &play, &authored);
    running_.host().bind_vfx_effects(scene_vfx_ != nullptr ? &vfx_parameters_ : nullptr);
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
    remote_.set_picture(picture_);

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

void ScriptRuntime::set_picture(u32 width, u32 height) noexcept {
    picture_ = Vec2{static_cast<f32>(width), static_cast<f32>(height)};
    remote_.set_picture(picture_);
    running_.set_viewport(width, height);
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

}  // namespace cy::sample::editor_window
