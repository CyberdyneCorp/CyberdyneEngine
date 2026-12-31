// SPDX-License-Identifier: MIT
// The runtime host's GI seam. See gi_runtime.h.

#include "gi_runtime.h"

#include <cy/core/math/matrix.h>
#include <cy/rendering/gi/debug_views.h>
#include <cy/servers/render/picking.h>

#include <algorithm>
#include <utility>

namespace cy::sample::editor_window {

namespace gi = rendering::gi;

namespace {

constexpr usize kFramesKept = 64;

}  // namespace

AuthoredIllumination::AuthoredIllumination(Allocator& allocator, std::string project) noexcept
    : AuthoredIllumination(allocator, std::move(project),
                           std::make_unique<editor::IlluminationPreview>(allocator).release()) {}

AuthoredIllumination::AuthoredIllumination(Allocator& allocator, std::string project,
                                           editor::IlluminationPreview* made) noexcept
    : AuthoredGiWorld(allocator, std::move(project),
                      std::unique_ptr<rendering::gi_world::IlluminationWorld>(made)),
      preview_(made) {}

AuthoredIllumination::~AuthoredIllumination() = default;

editor::IlluminationPreview* AuthoredIllumination::preview() noexcept {
    return lit() != nullptr ? preview_ : nullptr;
}

void AuthoredIllumination::record_frame(u64 frame, const render::View& view, Vec3 eye) {
    frames_.push_back(Frame{frame, view, eye});
    if (frames_.size() > kFramesKept) {
        frames_.pop_front();
    }
}

Expected<Ray, Error> AuthoredIllumination::pick_ray(u32, u64 frame, f32 x, f32 y) noexcept {
    for (const Frame& held : frames_) {
        if (held.identity == frame || (frame == 0 && &held == &frames_.back())) {
            Ray ray = render::ray_through_pixel(held.view, x, y);
            ray.origin = ray.origin + held.eye;
            return ray;
        }
    }
    return make_unexpected(
        Error{ErrorCode::Unavailable, "the runtime no longer holds that frame's view"});
}

Status AuthoredIllumination::render_view(render::DebugViewMode mode, const render::View& view,
                                         Vec3 eye, u32 width, u32 height, u32 divisor,
                                         Array<u32>& out) noexcept {
    const gi::GiDebugView which = gi::gi_debug_view_from_name(render::debug_view_mode_name(mode));
    if (which == gi::GiDebugView::Count) {
        return fail(ErrorCode::InvalidArgument, "the view mode is not a GI view");
    }
    editor::IlluminationPreview* lit = preview();
    if (lit == nullptr) {
        return fail(ErrorCode::Unavailable, "the world has nothing for the GI to light");
    }
    lit->update(eye, 1);
    const u32 step = std::max(divisor, 1U);
    editor::IlluminationViewCamera camera;
    camera.width = std::max(width / step, 1U);
    camera.height = std::max(height / step, 1U);
    camera.eye = eye;
    // Automatic: the world's lights may be in any units, and a view drawn at the frame's exposure
    // would be black in most of them.
    camera.exposure = 0.0F;
    camera.world_to_clip = view.view_projection * Mat4::from_translation(-eye);
    Expected<Mat4, Error> inverse_clip = inverse(camera.world_to_clip);
    if (!inverse_clip) {
        return make_unexpected(inverse_clip.error());
    }
    camera.clip_to_world = inverse_clip.value();
    Array<u32> small(allocator());
    if (Status drawn = lit->render_view(which, camera, small); !drawn) {
        return drawn;
    }
    if (Status sized = out.resize(static_cast<usize>(width) * height); !sized) {
        return sized;
    }
    // Repeated up to the frame's size: each drawn texel covers a `step`-square of pixels.
    for (u32 y = 0; y < height; ++y) {
        const u32 source_y = std::min(y / step, camera.height - 1U);
        for (u32 x = 0; x < width; ++x) {
            const u32 source_x = std::min(x / step, camera.width - 1U);
            out[(static_cast<usize>(y) * width) + x] =
                small[(static_cast<usize>(source_y) * camera.width) + source_x];
        }
    }
    return ok();
}

namespace {

/// Every object of the world by its Play entity, those the picture leaves out included, and every
/// material by its authored name.
void bind_names(game_backend::IlluminationAdapter& adapter, const editor::IlluminationPreview& lit,
                const std::vector<NamedObject>& objects,
                Span<const rendering::gi_world::IlluminationMaterial> materials,
                const gameplay::PlaySession& play) noexcept {
    for (const NamedObject& object : objects) {
        const ecs::Entity entity = play.entity_at(object.row);
        if (!entity.valid()) {
            continue;
        }
        if (object.instance == 0U) {
            (void)adapter.bind_absent(entity.bits(), object.klass);
        } else {
            (void)adapter.bind_object(entity.bits(), editor::illumination_object_id(object.node),
                                      object.instance);
        }
    }
    const Span<const std::string> drawn = lit.material_names();
    for (u32 index = 0; index < drawn.size(); ++index) {
        (void)adapter.add_material(drawn[index].c_str(), index + 1U);
    }
    for (const auto& material : materials) {
        (void)adapter.add_material(material.name.c_str(), 0U);  // Refused for one named above.
    }
}

}  // namespace

std::unique_ptr<game_backend::IlluminationAdapter> AuthoredIllumination::bind_play(
    const gameplay::PlaySession& play) noexcept {
    editor::IlluminationPreview* lit = preview();
    if (lit == nullptr) {
        return nullptr;
    }
    auto adapter = std::make_unique<game_backend::IlluminationAdapter>(allocator(), lit->system());
    bind_names(*adapter, *lit, named_objects(), scene().materials, play);
    adapter->begin_frame(lit->frame());
    return adapter;
}

Status AuthoredIllumination::rebind_play(game_backend::IlluminationAdapter& adapter,
                                         const gameplay::PlaySession& play) noexcept {
    editor::IlluminationPreview* lit = preview();
    if (lit == nullptr) {
        return fail(ErrorCode::Unavailable, "the world has nothing for the GI to light");
    }
    adapter.rebind(lit->system());
    bind_names(adapter, *lit, named_objects(), scene().materials, play);
    adapter.begin_frame(lit->frame());
    return adapter.restore();
}

Status AuthoredIllumination::name_play(game_backend::IlluminationAdapter& adapter,
                                       const gameplay::PlaySession& play) noexcept {
    editor::IlluminationPreview* lit = preview();
    if (lit == nullptr) {
        return ok();
    }
    adapter.rebind(lit->system());
    bind_names(adapter, *lit, named_objects(), scene().materials, play);
    adapter.begin_frame(lit->frame());
    return adapter.renew();
}

void draw_gi_volumes(const Canvas& canvas, const render::View& view, Vec3 eye,
                     Span<const GiVolumeBox> boxes) noexcept {
    // The GI's colour in the interface: a cool cyan, distinct from the navigation overlay's teal
    // and the physics layers' greens and oranges.
    constexpr u32 kVolumeColour = 0x52C7F0;
    constexpr u32 kEdges[12][2] = {{0, 1}, {1, 3}, {3, 2}, {2, 0}, {4, 5}, {5, 7},
                                   {7, 6}, {6, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
    for (const GiVolumeBox& box : boxes) {
        Vec2 corners[8];
        bool seen[8] = {};
        for (u32 index = 0; index < 8; ++index) {
            const Vec3 corner{(index & 1U) != 0U ? box.bounds.max.x : box.bounds.min.x,
                              (index & 2U) != 0U ? box.bounds.max.y : box.bounds.min.y,
                              (index & 4U) != 0U ? box.bounds.max.z : box.bounds.min.z};
            seen[index] = render::project_to_pixel(view, corner - eye, corners[index]);
        }
        for (const auto& edge : kEdges) {
            // An edge with a corner behind the camera is left out rather than drawn wrapped.
            if (seen[edge[0]] && seen[edge[1]]) {
                draw_thin_line(canvas, corners[edge[0]].x, corners[edge[0]].y, corners[edge[1]].x,
                               corners[edge[1]].y, kVolumeColour);
            }
        }
    }
}

}  // namespace cy::sample::editor_window
