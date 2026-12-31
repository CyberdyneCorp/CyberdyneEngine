// SPDX-License-Identifier: MIT
// See authored_effects.h.

#include "authored_effects.h"

namespace cy::sample::effects {

using rendering::pipeline::kNoMaterialTexture;

Status AuthoredEffects::update(const scene::serialization::World& world,
                               rendering::assembly::FrameAssembly& assembly,
                               const rhi::SamplerDescription& material, const DecalImages& images,
                               const std::string& project) noexcept {
    upscale_.read(world);
    if (Status scaled = upscale_.prepare(assembly, material); !scaled) {
        return scaled;
    }
    shade_.read(world);
    decals_.read(world);
    said_.clear();
    shade_.append_to(said_);
    decals_.append_to(said_);
    if (Status made = decals_.prepare(images); !made) {
        return made;
    }
    grade_.read(world);
    if (Status baked = grade_.prepare(project); !baked) {
        return baked;
    }
    lens_.read(world);
    const rendering::assembly::AssemblyDescription& frame = assembly.description();
    if (Status made = lens_.prepare({frame.width, frame.height}, frame.post.temporal_antialiasing);
        !made) {
        return made;
    }
    return shade_.prepare({assembly.render_width(), assembly.render_height()});
}

usize AuthoredEffects::bind(Span<rendering::pipeline::MaterialTextureSlot> table,
                            usize bound) noexcept {
    FrameSlots slots(table, bound);
    const rhi::BindlessIndex occlusion =
        shade_.wants_occlusion() ? slots.put(shade_.occlusion_view()) : kNoMaterialTexture;
    const rhi::BindlessIndex contact =
        shade_.wants_contact() ? slots.put(shade_.contact_view()) : kNoMaterialTexture;
    shade_.place(occlusion, contact);
    decals_.put(decals_.wanted() ? slots.put(decals_.view()) : kNoMaterialTexture);
    return slots.bound();
}

Status AuthoredEffects::attach(rendering::assembly::FrameAssembly& assembly,
                               rendering::RenderGraph& graph,
                               rendering::assembly::AssemblyView& view,
                               const EffectView& seen) noexcept {
    if (Status decals = decals_.attach(graph, view, seen.eye); !decals) {
        return decals;
    }
    if (Status lens = lens_.attach(assembly, graph, view, seen); !lens) {
        return lens;
    }
    return shade_.attach(assembly, graph, view, seen);
}

}  // namespace cy::sample::effects
