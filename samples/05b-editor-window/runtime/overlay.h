#pragma once
// The gizmo, drawn into the frame the engine publishes. M7 task 5b.3.
//
// ================================================================================================
// WHY THE RUNTIME DRAWS IT AND THE EDITOR DOES NOT
// ================================================================================================
//
// `editor-viewport-and-gizmos` assigns "gizmo geometry generation, depth behaviour, occlusion
// handling, and screen-constant sizing" to the engine, and names "editor-side picking that does not
// match what the engine rendered" as a forbidden pattern. The editor's own viewport panel says the
// same thing from its side: "Not drawn here: the transform gizmo … the gizmo appears when a runtime
// draws it into the frame it publishes."
//
// So the pixels a person aims at and the layout the editor hit-tests come from ONE computation:
// `cy::render::build_gizmo_layout` produces the handles, this file draws exactly those handles, and
// `encode_gizmo_layout` sends exactly those handles. A handle that is drawn and not published, or
// published and not drawn, is not expressible here — which is the property the division exists for.
//
// ================================================================================================
// IT IS A SOFTWARE RASTERISER, AND THAT IS A STATED COST
// ================================================================================================
//
// The frame already passes through host memory on its way to the shared image — see
// `cy/backends/viewport/publisher.h` for why, and for what it would take to remove that. Given that
// it does, compositing the overlay there costs one pass over a few thousand pixels and needs no
// pipeline, no shader and no second render pass.
//
// What that costs is stated rather than hidden: the overlay is not depth-tested against the scene,
// so a handle is drawn over geometry that is in front of it. `editor-viewport-and-gizmos` requires
// depth behaviour to be the engine's, and this is the engine deciding "always on top" — which is
// what a transform gizmo does in every editor — but it is a decision made by drawing order rather
// than by a depth test, and a gizmo pass in the render graph is where it belongs once there is one.

#include <cy/core/base/types.h>
#include <cy/servers/render/gizmo.h>
#include <cy/servers/render/model.h>

namespace cy::sample::editor_window {

/// The frame's pixels: 8-bit RGBA, row-major from the top-left, tightly packed.
///
/// The layout an image copy produces and the layout the publisher's staging buffer wants, so
/// nothing in this file flips anything.
struct Canvas {
    u8* pixels = nullptr;
    u32 width = 0;
    u32 height = 0;
};

/// Draw a gizmo layout into a frame.
///
/// Every handle in `layout` is drawn and nothing else is: there is no case here for a handle the
/// layout does not carry, which is what makes "what is drawn is what is published" structural.
void draw_gizmo(const Canvas& canvas, const render::GizmoLayout& layout,
                render::GizmoHandle hovered) noexcept;

/// Draw a small marker at the selected object's screen position, under the gizmo.
///
/// Not decoration: a gizmo with nothing under it is a gizmo a reader cannot tell is attached to
/// anything, and the exit criterion is a SCREENSHOT. One ring, in the interface's selection colour.
void draw_selection_marker(const Canvas& canvas, f32 x, f32 y, f32 radius) noexcept;

/// Draw the engine-owned editor handle for an authored light. Game frames omit this call.
void draw_light_marker(const Canvas& canvas, f32 x, f32 y, render::LightKind kind) noexcept;

/// Show an authored direction in screen space. The endpoint comes from projecting the actor's
/// transformed local -Z axis through the same view that rendered the frame.
void draw_direction_marker(const Canvas& canvas, f32 x, f32 y, f32 tip_x, f32 tip_y,
                           bool camera) noexcept;

/// The camera body remains visible when its direction points straight into the editor camera.
void draw_camera_marker(const Canvas& canvas, f32 x, f32 y) noexcept;

/// Where a decal is, which paints a surface and has none of its own to be seen or clicked.
void draw_decal_marker(const Canvas& canvas, f32 x, f32 y) noexcept;

/// A thin line of one colour (0xRRGGBB), the stroke every debug overlay is drawn with. Thin and
/// opaque, per `editor-visual-language`: no glow, no halo, one pixel and a soft edge.
void draw_thin_line(const Canvas& canvas, f32 from_x, f32 from_y, f32 to_x, f32 to_y,
                    u32 colour) noexcept;

/// How many pixels a sphere of `radius` metres centred `offset` from the camera spans on screen,
/// measured along the camera's `right` so the ring is the sphere's silhouette at its centre rather
/// than a projection that stretches toward the frame's edge. Zero when the centre is behind the
/// camera. `offset` is camera-relative, as every position the renderer draws is.
[[nodiscard]] f32 projected_radius(const render::View& view, Vec3 offset, Vec3 right,
                                   f32 radius) noexcept;

/// Draw an authored audio source: a speaker, a SOLID ring where its attenuation begins
/// (`min_distance`) and a DASHED ring where it falls silent (`max_distance`). The radii are screen
/// pixels the caller projected with the frame's own view; a radius of zero or less is not drawn.
/// Solid against dashed rather than two colours, because colour is never the sole encoding.
void draw_audio_source_marker(const Canvas& canvas, f32 x, f32 y, f32 inner_radius,
                              f32 outer_radius) noexcept;

}  // namespace cy::sample::editor_window
