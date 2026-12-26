// SPDX-License-Identifier: MIT
#include "scene_vfx_runtime.h"

#if defined(CY_EDITOR_WINDOW_HAS_VFX)

#    include <algorithm>
#    include <filesystem>
#    include <utility>

namespace cy::sample::editor_window {

SceneVfxRuntime::SceneVfxRuntime(Allocator& allocator, std::string project,
                                 EffectSource source) noexcept
    : allocator_(&allocator),
      project_(std::move(project)),
      source_(source),
      simulation_(allocator),
      effects_(allocator) {}

Status SceneVfxRuntime::initialize() noexcept {
    vfx::WorldDescription description;
    description.pool_bytes = 64ULL * 1024ULL * 1024ULL;
    description.max_instances = 512;
    if (Status initialized = simulation_.initialize(description); !initialized) {
        return initialized;
    }
    ready_ = true;
    return ok();
}

Status check_effect_path(std::string_view asset) noexcept {
    const std::filesystem::path relative(asset);
    if (asset.empty() || relative.is_absolute() ||
        !std::ranges::all_of(
            relative,
            [](const std::filesystem::path& part) { return part != "." && part != ".."; }) ||
        asset.find_first_of("\\:") != std::string_view::npos) {
        return fail(ErrorCode::InvalidArgument,
                    "scene VFX asset path must stay inside the project");
    }
    return ok();
}

Expected<const vfx::CompiledSystem*, Error> SceneVfxRuntime::resolve(std::string_view path,
                                                                     void* context) noexcept {
    return static_cast<SceneVfxRuntime*>(context)->system(path);
}

Expected<const vfx::CompiledSystem*, Error> SceneVfxRuntime::system(
    std::string_view path) noexcept {
    for (const System& existing : systems_) {
        if (existing.path == path) {
            return &existing.compiled;
        }
    }
    if (!path.ends_with(".cyvfxdoc")) {
        return fail(ErrorCode::InvalidArgument, "scene effect needs a .cyvfxdoc asset");
    }
    if (Status inside = check_effect_path(path); !inside) {
        return make_unexpected(inside.error());
    }
    auto compiled = source_(path, project_, *allocator_);
    if (!compiled) {
        return make_unexpected(compiled.error());
    }
    systems_.push_back({std::string(path), std::move(*compiled)});
    return &systems_.back().compiled;
}

void SceneVfxRuntime::clear() noexcept {
    effects_.clear(simulation_);
    systems_.clear();
}

Status SceneVfxRuntime::load(const scene::serialization::World& scene) noexcept {
    if (!ready_) {
        return fail(ErrorCode::Unavailable, "scene VFX runtime was not initialized");
    }
    if (effects_.same_instances(scene)) {
        return effects_.refresh(scene, simulation_);
    }
    clear();
    return effects_.load(scene, simulation_, &SceneVfxRuntime::resolve, this);
}

Status SceneVfxRuntime::step(const scene::serialization::World& scene, f32 seconds) noexcept {
    if (effects_.size() == 0) {
        return ok();
    }
    if (Status moved = effects_.update_transforms(scene, simulation_); !moved) {
        return moved;
    }
    vfx::StepReport report;
    return simulation_.step(seconds, report);
}

Status SceneVfxRuntime::set_parameter(u64 node, Name emitter, Name parameter,
                                      Span<const f32> value) noexcept {
    const vfx::EffectHandle effect = effects_.find(node);
    if (effect == vfx::kInvalidEffect) {
        return fail(ErrorCode::NotFound, "scene VFX entity has no playing effect");
    }
    return simulation_.set_parameter(effect, emitter, parameter, value);
}

Expected<vfx::EffectParameterValue, Error> SceneVfxRuntime::get_parameter(
    u64 node, Name emitter, Name parameter) const noexcept {
    const vfx::EffectHandle effect = effects_.find(node);
    if (effect == vfx::kInvalidEffect) {
        return fail(ErrorCode::NotFound, "scene VFX entity has no playing effect");
    }
    return simulation_.get_parameter(effect, emitter, parameter);
}

}  // namespace cy::sample::editor_window

#endif
