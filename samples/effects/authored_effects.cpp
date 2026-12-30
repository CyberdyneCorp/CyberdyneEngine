// SPDX-License-Identifier: MIT
// See authored_effects.h.

#include "authored_effects.h"

namespace cy::sample::effects {

using rendering::pipeline::kNoMaterialTexture;

Status AuthoredEffects::update(const scene::serialization::World& world,
                               EffectExtent extent) noexcept {
    shade_.read(world);
    said_.clear();
    shade_.append_to(said_);
    return shade_.prepare(extent);
}

usize AuthoredEffects::bind(Span<rendering::pipeline::MaterialTextureSlot> table,
                            usize bound) noexcept {
    FrameSlots slots(table, bound);
    const rhi::BindlessIndex occlusion =
        shade_.wants_occlusion() ? slots.put(shade_.occlusion_view()) : kNoMaterialTexture;
    const rhi::BindlessIndex contact =
        shade_.wants_contact() ? slots.put(shade_.contact_view()) : kNoMaterialTexture;
    shade_.place(occlusion, contact);
    return slots.bound();
}

}  // namespace cy::sample::effects
