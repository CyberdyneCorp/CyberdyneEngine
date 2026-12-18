// SPDX-License-Identifier: MIT
#include "script_runtime.h"

#if defined(CY_EDITOR_WINDOW_HAS_VFX)
#    include "scene_vfx_runtime.h"
#endif

#include <cy/abi/errors.h>
#include <cy/abi/var.h>
#include <cy/scene/node.h>

#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string_view>
#include <vector>

namespace cy::sample::editor_window {
namespace {

namespace ser = scene::serialization;

struct ScriptedNode {
    u64 identity;
    std::string type;
    const ser::WorldNode* authored;
};

/// The node's `ScriptBehaviour` component and its declaration, or nulls.
struct ScriptComponent {
    const ser::WorldTypeDecl* type = nullptr;
    const ser::WorldComponent* component = nullptr;
};

ScriptComponent script_component(const ser::World& world, const ser::WorldNode& node) {
    for (const ser::WorldTypeDecl& type : world.types()) {
        if (world.text(type.name) == "ScriptBehaviour") {
            return ScriptComponent{&type, node.find(type.file_type)};
        }
    }
    return {};
}

/// An authored override as the `CyVar` it crosses as; false for a kind no export has. Text is
/// BORROWED from the world, which outlives the call it is passed to.
bool authored_value(const ser::World& world, const ser::WorldValue& value, CyVar& out) {
    out = CyVar{};
    switch (value.kind) {
        case ser::WorldValueKind::Bool:
            out.type = CY_VAR_BOOL;
            out.payload.as_bool = value.integer != 0;
            return true;
        case ser::WorldValueKind::Int:
            out.type = CY_VAR_I64;
            out.payload.as_i64 = value.integer;
            return true;
        case ser::WorldValueKind::Float:
            out.type = CY_VAR_F32;
            out.payload.as_f32 = value.lanes[0];
            return true;
        case ser::WorldValueKind::Double:
            out.type = CY_VAR_F64;
            out.payload.as_f64 = value.real;
            return true;
        case ser::WorldValueKind::Text: {
            const Span<const u8> text = world.blob(value);
            out.type = CY_VAR_STRING;
            out.length = text.size();
            out.payload.as_bytes = text.data();
            return true;
        }
        default:
            return false;
    }
}

std::string script_type(const ser::World& world, const ser::WorldNode& node) {
    for (const ser::WorldTypeDecl& declared : world.types()) {
        if (world.text(declared.name) != "ScriptBehaviour") {
            continue;
        }
        const ser::WorldComponent* component = node.find(declared.file_type);
        if (component == nullptr) {
            return {};
        }
        for (const ser::WorldFieldDecl& field : declared.fields()) {
            if (world.text(field.name) != "class") {
                continue;
            }
            const ser::WorldField* held = component->find(field.file_field);
            if (held == nullptr || held->value.kind != ser::WorldValueKind::Text) {
                return {};
            }
            const Span<const u8> bytes = world.blob(held->value);
            return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
        }
    }
    return {};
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
      host_(allocator),
      catalogue_host_(allocator) {}

Status ScriptRuntime::start(gameplay::PlaySession& play, const ser::World& authored) noexcept {
    stop();
    std::vector<ScriptedNode> nodes;
    for (const ser::WorldNode& node : authored.nodes()) {
        if (!node.live) {
            continue;
        }
        std::string type = script_type(authored, node);
        if (!type.empty()) {
            nodes.push_back(ScriptedNode{node.identity, std::move(type), &node});
        }
    }
    if (nodes.empty()) {
        return ok();
    }
    const std::string library = module_library();
    // The describing runtime holds the same image; Play's host is the one that initialises it now.
    catalogue_.reset();
    catalogue_library_.clear();
    if (library.empty()) {
        return fail(ErrorCode::Unavailable,
                    "scene scripts need a built Swift module; run project.build first");
    }
    Expected<UniquePtr<abi::World>, Error> binding =
        make_unique<abi::World>(*allocator_, *allocator_, *play.world());
    if (!binding) {
        return make_unexpected(binding.error());
    }
    binding_ = std::move(*binding);
    host_.bind_world(binding_.get());
    play_ = &play;
    authored_ = &authored;
#if defined(CY_EDITOR_WINDOW_HAS_VFX)
    host_.bind_vfx_effects(scene_vfx_ != nullptr ? this : nullptr);
#endif
    host_.game.audio = audio_;
    host_.game.animation = animation_;
    host_.game.illumination = illumination_;
    Expected<UniquePtr<abi::BehaviourRuntime>, Error> runtime =
        make_unique<abi::BehaviourRuntime>(*allocator_, *allocator_, host_);
    if (!runtime) {
        stop();
        return make_unexpected(runtime.error());
    }
    runtime_ = std::move(*runtime);
    manifest_.name = "editor-project";
    manifest_.entry_symbol = "cy_module_entry";
    manifest_.min_abi_major = CY_ABI_MAJOR;
    manifest_.min_abi_minor = 0;
    manifest_.hot_reload = true;
    if (Expected<abi::ReloadReport, Error> loaded = runtime_->load(manifest_, library.c_str());
        !loaded) {
        stop();
        return make_unexpected(loaded.error());
    }
    active_library_ = library;
    for (const ScriptedNode& node : nodes) {
        if (Status attached = attach(play, node.identity, node.type, *node.authored); !attached) {
            stop();
            return attached;
        }
    }
    return ok();
}

// One scripted node's instance, created on its Play entity and given its authored overrides.
Status ScriptRuntime::attach(gameplay::PlaySession& play, u64 identity, const std::string& type,
                             const ser::WorldNode& authored) noexcept {
    const ecs::Entity entity = play.entity_for(identity);
    if (!entity.valid()) {
        return fail(ErrorCode::NotFound, "scripted scene node has no Play entity");
    }
    Expected<u32, Error> created = runtime_->create(type.c_str(), entity.bits());
    if (!created) {
        return make_unexpected(created.error());
    }
    if (Status applied = apply_overrides(*created, authored); !applied) {
        return applied;
    }
    slots_.push_back(*created);
    identities_.push_back(identity);
    return ok();
}

std::string ScriptRuntime::module_library() const {
    return module_path_.empty() ? latest_module(project_) : module_path_;
}

// Every field of the node's ScriptBehaviour but `class` is an override of the export it is named
// for, applied through the engine's export path: converted to the declared kind and checked
// against the declared range BEFORE the instance sees it, so a stale or hand-edited world is
// refused by name rather than half-applied. A field the behaviour no longer exports is refused the
// same way, which is how a renamed property surfaces instead of silently reverting.
Status ScriptRuntime::apply_overrides(u32 slot, const ser::WorldNode& node) noexcept {
    refused_override_.clear();
    const ScriptComponent script = script_component(*authored_, node);
    if (script.component == nullptr) {
        return ok();
    }
    for (const ser::WorldFieldDecl& field : script.type->fields()) {
        const std::string name(authored_->text(field.name));
        const ser::WorldField* held = script.component->find(field.file_field);
        if (held == nullptr || name == "class" || name.empty()) {
            continue;
        }
        CyVar value{};
        if (!authored_value(*authored_, held->value, value)) {
            refused_override_ = name;
            return fail(ErrorCode::InvalidArgument,
                        "a ScriptBehaviour override is of a kind no export has");
        }
        if (Status set = runtime_->set_export(slot, name.c_str(), value); !set) {
            refused_override_ = name;
            return set;
        }
    }
    return ok();
}

Expected<Span<const CyExportDesc>, Error> ScriptRuntime::exports(std::string_view name) noexcept {
    const std::string type(name);
    if (runtime_) {
        return runtime_->exports(type.c_str());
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
        abi::ModuleManifest manifest;
        manifest.name = "editor-project";
        manifest.entry_symbol = "cy_module_entry";
        manifest.min_abi_major = CY_ABI_MAJOR;
        manifest.min_abi_minor = 0;
        if (Expected<abi::ReloadReport, Error> loaded = (*made)->load(manifest, library.c_str());
            !loaded) {
            return make_unexpected(loaded.error());
        }
        catalogue_ = std::move(*made);
        catalogue_library_ = library;
    }
    return catalogue_->exports(type.c_str());
}

Expected<CyVar, Error> ScriptRuntime::read_export(u64 identity, const char* name) noexcept {
    for (usize index = 0; index < identities_.size() && runtime_; ++index) {
        if (identities_[index] == identity) {
            return runtime_->get_export(slots_[index], name);
        }
    }
    return fail(ErrorCode::NotFound, "no scripted node with that identity is playing");
}

void ScriptRuntime::bind_illumination(abi::game::IlluminationBackend* illumination) noexcept {
    illumination_ = illumination;
    if (runtime_) {
        host_.game.illumination = illumination;
    }
}

void ScriptRuntime::stop() noexcept {
    identities_.clear();
    slots_.clear();
    active_library_.clear();
    runtime_.reset();
    host_.bind_world(nullptr);
    host_.bind_vfx_effects(nullptr);
    host_.game.audio = nullptr;
    host_.game.animation = nullptr;
    host_.game.illumination = nullptr;
    play_ = nullptr;
    authored_ = nullptr;
    binding_.reset();
}

Expected<abi::ReloadReport, Error> ScriptRuntime::reload(const char* library) noexcept {
    if (!runtime_) {
        return fail(ErrorCode::Unavailable, "start Play before reloading a Swift module");
    }
    if (active_library_ == library) {
        return fail(ErrorCode::InvalidArgument, "this Swift module generation is already active");
    }
    Expected<abi::ReloadReport, Error> report = runtime_->reload(library);
    if (report && report->failure == abi::ReloadFailure::None) {
        active_library_ = library;
    }
    return report;
}

Status ScriptRuntime::tick(gameplay::PlaySession& play, f32 dt) noexcept {
    if (!runtime_) {
        return ok();
    }
    runtime_->fixed_update(dt);
    for (const u64 identity : identities_) {
        const ecs::Entity entity = play.entity_for(identity);
        if (Status changed = play.tree()->node(entity).mark_transform_changed(); !changed) {
            return changed;
        }
    }
    return ok();
}

void ScriptRuntime::frame(f32 dt) noexcept {
    if (runtime_) {
        runtime_->frame_update(dt);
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
