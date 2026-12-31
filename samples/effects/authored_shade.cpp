// SPDX-License-Identifier: MIT
// See authored_shade.h.

#include "authored_shade.h"

#include "authored_fields.h"

#include <cy/rendering/lighting/soft_shadows.h>

#include <new>

namespace cy::sample::effects {
namespace {

using rendering::pipeline::kNoMaterialTexture;

/// `cy-editor-services`' `ENGINE_FIELDS` has the same.
constexpr FieldRange kRadius{0.05F, 10.0F};
constexpr FieldRange kStrength{0.0F, 4.0F};
constexpr FieldRange kLength{0.01F, 2.0F};

/// The share of the traced distance over which a contact shadow fades: from twelve metres to forty,
/// where a blade of grass is less than a pixel and its shadow would be a speckle.
constexpr f32 kContactFade = 0.7F;

template <class Pass, class Description>
[[nodiscard]] Status make(std::unique_ptr<Pass>& pass, Allocator& allocator, rhi::Device& device,
                          const Description& description) noexcept {
    auto made = std::unique_ptr<Pass>(new (std::nothrow) Pass());
    if (made == nullptr) {
        return fail(ErrorCode::OutOfMemory, "cannot allocate a screen-space shadow");
    }
    if (Status ready = made->create(allocator, device, description); !ready) {
        return ready;
    }
    pass = std::move(made);
    return ok();
}

}  // namespace

f32 AuthoredOcclusionSettings::radius_under_gi(f32 gi_cell) const noexcept {
    return gi_cell > 0.0F ? math::min(radius, gi_cell) : radius;
}

rendering::contact_shadows::ContactShadowSettings AuthoredContactSettings::trace() const noexcept {
    rendering::contact_shadows::ContactShadowSettings out;
    out.length = length;
    // At sixteen the shadow of a blade of grass a few metres off falls between the steps.
    out.steps = 40;
    // Behind a blade of grass or a strap there is light again.
    out.thickness = math::max(length * 0.35F, 0.05F);
    out.strength = strength;
    out.distance_fade = kContactFade;
    out.skip_seen_from_behind = true;
    return out;
}

AuthoredOcclusionSettings read_occlusion(const World& world) {
    AuthoredOcclusionSettings out;
    read_first(world, "AmbientOcclusion", [&out](const ComponentReader& from) {
        out.radius = number(from, "radius", out.radius, kRadius);
        out.strength = number(from, "strength", out.strength, kStrength);
        out.authored = from.flag("enabled", true) && out.strength > 0.0F;
    });
    return out;
}

AuthoredContactSettings read_contact(const World& world) {
    AuthoredContactSettings out;
    read_first(world, "ContactShadows", [&out](const ComponentReader& from) {
        out.length = number(from, "length", out.length, kLength);
        out.strength = number(from, "strength", out.strength, FieldRange{});
        out.authored = from.flag("enabled", true) && out.strength > 0.0F;
    });
    return out;
}

AuthoredShade::~AuthoredShade() = default;

void AuthoredShade::read(const World& world) {
    occlusion_ = read_occlusion(world);
    contact_ = read_contact(world);
}

Status AuthoredShade::prepare(EffectExtent extent) noexcept {
    if (occlusion_.authored && rendering::occlusion::AmbientOcclusionPass::supported(*device_) &&
        (occlusion_pass_ == nullptr || !(occlusion_extent_ == extent))) {
        rendering::occlusion::AmbientOcclusionPassDescription description;
        description.width = extent.width;
        description.height = extent.height;
        if (Status made = make(occlusion_pass_, *allocator_, *device_, description); !made) {
            return made;
        }
        occlusion_extent_ = extent;
    }
    if (contact_.authored && rendering::contact_shadows::ContactShadowPass::supported(*device_) &&
        (contact_pass_ == nullptr || !(contact_extent_ == extent))) {
        rendering::contact_shadows::ContactShadowPassDescription description;
        description.width = extent.width;
        description.height = extent.height;
        if (Status made = make(contact_pass_, *allocator_, *device_, description); !made) {
            return made;
        }
        contact_extent_ = extent;
    }
    return ok();
}

void AuthoredShade::append_to(std::vector<f32>& said) const {
    if (occlusion_.authored) {
        said.insert(said.end(), {1.0F, occlusion_.radius, occlusion_.strength});
    }
    if (contact_.authored) {
        said.insert(said.end(), {2.0F, contact_.length, contact_.strength});
    }
}

bool AuthoredShade::wants_occlusion() const noexcept {
    return occlusion_.authored && occlusion_pass_ != nullptr;
}

bool AuthoredShade::wants_contact() const noexcept {
    return contact_.authored && contact_pass_ != nullptr;
}

rhi::TextureViewHandle AuthoredShade::occlusion_view() const noexcept {
    return occlusion_pass_->target_view();
}

rhi::TextureViewHandle AuthoredShade::contact_view() const noexcept {
    return contact_pass_->target_view();
}

void AuthoredShade::place(rhi::BindlessIndex occlusion_slot,
                          rhi::BindlessIndex contact_slot) noexcept {
    occlusion_slot_ = occlusion_slot;
    contact_slot_ = contact_slot;
}

Status AuthoredShade::look(Vec2 jitter) noexcept {
    if (occlusion_active_) {
        rendering::occlusion::GtaoView view;
        view.projection = seen_.projection;
        view.relative_to_view = seen_.relative_to_view;
        view.width = occlusion_extent_.width;
        view.height = occlusion_extent_.height;
        view.jitter = jitter;
        if (Status set = occlusion_pass_->set_view(view); !set) {
            return set;
        }
    }
    if (contact_active_) {
        rendering::contact_shadows::ContactShadowView view;
        view.projection = seen_.projection;
        view.relative_to_view = seen_.relative_to_view;
        view.to_light = seen_.to_sun;
        view.width = contact_extent_.width;
        view.height = contact_extent_.height;
        view.jitter = jitter;
        return contact_pass_->set_view(view);
    }
    return ok();
}

Status AuthoredShade::attach(rendering::assembly::FrameAssembly& assembly,
                             rendering::RenderGraph& graph, rendering::assembly::AssemblyView& view,
                             const EffectView& seen) noexcept {
    seen_ = seen;
    occlusion_active_ = wants_occlusion() && occlusion_slot_ != kNoMaterialTexture;
    contact_active_ = wants_contact() && contact_slot_ != kNoMaterialTexture && seen.sun_shadows;
    assembly.set_ambient_occlusion(occlusion_active_);
    assembly.set_contact_shadows(contact_active_);
    if (occlusion_active_) {
        rendering::occlusion::GtaoSettings settings;
        settings.shared.radius = occlusion_.radius_under_gi(seen.gi_cell);
        settings.shared.power = occlusion_.strength;
        settings.slices = 2;
        occlusion_pass_->set_settings(settings);
        view.ambient_occlusion = occlusion_pass_->import_target(graph);
    }
    if (contact_active_) {
        contact_pass_->set_settings(contact_.trace());
        view.contact_shadows = contact_pass_->import_target(graph);
    }
    return look(Vec2{0.0F, 0.0F});
}

void AuthoredShade::declare(rendering::assembly::FrameSinks& sinks) noexcept {
    if (occlusion_active_) {
        sinks.ambient_occlusion = occlusion_pass_->stage();
    }
    if (contact_active_) {
        sinks.contact_shadows = contact_pass_->stage();
    }
}

Status AuthoredShade::settle(rendering::pipeline::FrameViewData& data) noexcept {
    if (occlusion_active_) {
        rendering::occlusion::write_occlusion_control(
            occlusion_slot_, occlusion_pass_->settings().shared, data.occlusion_control);
    }
    if (contact_active_) {
        rendering::write_soft_shadow_words(rendering::pipeline::kSoftShadowContact, contact_slot_,
                                           rendering::PcssShape{}, data.soft_shadow_control,
                                           data.soft_shadow_shape);
    }
    return look(Vec2{data.temporal_jitter[0], data.temporal_jitter[1]});
}

}  // namespace cy::sample::effects
