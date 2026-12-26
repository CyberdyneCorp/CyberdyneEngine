// SPDX-License-Identifier: MIT
// A graph baked into the rig a game loads. See cy/editor/animation_rig.h.

#include <cy/editor/animation_rig.h>

#include <cy/animation/cooked.h>
#include <cy/core/assets/cooked.h>

#include <algorithm>
#include <cstdio>

namespace cy::editor {
namespace {

namespace animation = cy::animation;

constexpr std::string_view kProgramFile = "program.cyasset";

[[nodiscard]] Status put(Array<char>& out, std::string_view text) noexcept {
    return out.append({text.data(), text.size()});
}

/// A cooked record wrapped as a cooked asset of kind animation, as the file a bake writes.
[[nodiscard]] Status add_file(Allocator& allocator, AnimationBakeResult& out, std::string_view path,
                              const Array<u8>& record) noexcept {
    AnimationBakedFile file(allocator);
    if (Status named = put(file.path, path); !named) {
        return named;
    }
    if (Status wrapped = assets::write_cooked_asset(
            assets::AssetKind::Animation, assets::VariantKey{}, record.span(), file.bytes);
        !wrapped) {
        return wrapped;
    }
    return out.files.push_back(std::move(file));
}

[[nodiscard]] animation::Clip* find(Array<animation::Clip>& clips, Name name) noexcept {
    for (animation::Clip& clip : clips) {
        if (clip.name() == name) {
            return &clip;
        }
    }
    return nullptr;
}

}  // namespace

Status AnimationRigBaker::bake(const AnimationBakeRequest& request,
                               AnimationBakeResult& out) noexcept {
    out.baked = false;
    out.files.clear();
    AnimationCharacter character(*allocator_);
    if (Status loaded = character.load(request.character, *source_); !loaded) {
        return loaded;
    }
    AnimationCompilation compilation(*allocator_);
    if (Status compiled = compile_animation_graph(&character, request.source, compilation);
        !compiled) {
        return compiled;
    }
    for (const graph::Diagnostic& diagnostic : compilation.sink.entries()) {
        out.sink.report(diagnostic);
    }
    if (!compilation.compiled) {
        return ok();
    }
    Array<animation::Clip> clips(*allocator_);
    if (Status built = character.build_clips(compilation.events.span(), clips); !built) {
        return built;
    }
    AnimationRigManifest manifest(*allocator_);
    manifest.rig = Name::intern(request.rig);
    manifest.model = Name::intern(request.character.model);
    manifest.skeleton = request.character.skeleton;
    manifest.mesh = request.character.mesh;
    manifest.program = Name::intern(kProgramFile);
    Array<u8> record(*allocator_);
    // The compiler keeps one `ClipRef` per clip name, so a clip two nodes sample is baked once.
    for (const graph::pose::ClipRef& reference : compilation.program.clips()) {
        animation::Clip* clip = find(clips, reference.name);
        if (clip == nullptr) {
            return fail(ErrorCode::NotFound, "the program names a clip the character lacks");
        }
        clip->set_loop_mode(reference.looping ? animation::LoopMode::Loop
                                              : animation::LoopMode::None);
        record.clear();
        if (Status encoded = animation::encode_clip(*clip, character.joint_names(), record);
            !encoded) {
            return encoded;
        }
        char path[32] = {};
        (void)std::snprintf(path, sizeof(path), "clips/%u.cyasset",
                            static_cast<u32>(manifest.clips.size()));
        if (Status added = add_file(*allocator_, out, path, record); !added) {
            return added;
        }
        if (Status listed =
                manifest.clips.push_back(AnimationRigClip{reference.name, Name::intern(path)});
            !listed) {
            return listed;
        }
    }
    record.clear();
    if (Status encoded = animation::encode_program(compilation.program, record); !encoded) {
        return encoded;
    }
    if (Status added = add_file(*allocator_, out, kProgramFile, record); !added) {
        return added;
    }
    Array<char> text(*allocator_);
    if (Status written = animation::write_rig_manifest(manifest, text); !written) {
        return written;
    }
    AnimationBakedFile file(*allocator_);
    if (Status named = put(file.path, animation::kRigManifestFile); !named) {
        return named;
    }
    if (Status copied = file.bytes.append({reinterpret_cast<const u8*>(text.data()), text.size()});
        !copied) {
        return copied;
    }
    if (Status added = out.files.push_back(std::move(file)); !added) {
        return added;
    }
    out.baked = true;
    return ok();
}

}  // namespace cy::editor
