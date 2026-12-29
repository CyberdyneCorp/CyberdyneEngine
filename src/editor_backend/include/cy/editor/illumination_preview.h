// SPDX-License-Identifier: MIT
#pragma once
// The editor's global illumination: the authored world lit by CyberGI, for the lighting panel's GI
// settings, volumes, classes and emitter overrides, the GI debug views in the viewport and the
// diagnostics report. Issue #35, the tooling half.
//
// ================================================================================================
// WHO DOES WHAT
// ================================================================================================
//
// The editor computes no illumination. Its `gi.*` commands write the world's document; the runtime
// host reads that document into an `IlluminationScene` (meshes, materials, lights, GI volumes, the
// world's GI settings, each object's class override and each material's emitter rule) and hands it
// here. `gi_world::IlluminationWorld`, which a packaged game is lit by too, turns it into a
// `gi::IlluminationSystem`: geometry decides a rebuild, and everything else is applied in place. So
// an author changing a volume or putting a lamp out sees what the game would see.
//
// The views are `gi::render_gi_debug_view` over a surface buffer this class traces itself: one
// primary ray a pixel through `lightmap_bake::MeshSceneTracer` over the same triangles, so a view
// shows the GI's state on the geometry the author placed. The report is `IlluminationSystem`'s own
// diagnostics — `profile()`, the emitter records, and `explain()` at a picked point.

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/math/matrix.h>
#include <cy/core/math/shapes.h>
#include <cy/core/math/vec.h>
#include <cy/core/memory/array.h>
#include <cy/rendering/gi/debug_views.h>
#include <cy/rendering/gi/mesh_cards.h>
#include <cy/rendering/gi/system.h>
#include <cy/rendering/gi_world/illumination_world.h>
#include <cy/rendering/lightmap_bake/scene.h>

#include <memory>
#include <string>
#include <vector>

namespace cy::editor {

using rendering::gi_world::illumination_object_id;
using rendering::gi_world::IlluminationEmission;
using rendering::gi_world::IlluminationMaterial;
using rendering::gi_world::IlluminationMesh;
using rendering::gi_world::IlluminationObject;
using rendering::gi_world::IlluminationScene;

/// A camera a view is drawn for.
struct IlluminationViewCamera {
    u32 width = 0;
    u32 height = 0;
    Vec3 eye{0.0F, 0.0F, 0.0F};
    /// World to clip, and its inverse: a pixel's ray is the inverse applied to the near and far
    /// planes of its clip-space column.
    Mat4 world_to_clip = Mat4::identity();
    Mat4 clip_to_world = Mat4::identity();
    /// Radiance is drawn as `x / (1 + x)` after this multiplier. Zero is automatic: the multiplier
    /// that draws the view's mean indirect diffuse at a third of white, whatever units the world's
    /// lights are in.
    f32 exposure = 0.0F;
};

/// One emitter as the report gives it.
struct IlluminationEmitterEntry {
    u64 node = 0;
    std::string material;
    rendering::gi::EmitterClass classification = rendering::gi::EmitterClass::CacheOnly;
    rendering::gi::EmitterOverride override_mode = rendering::gi::EmitterOverride::Automatic;
    u32 cards = 0;
    f32 area_m2 = 0.0F;
    f32 power = 0.0F;
};

/// One object's class as the report gives it.
struct IlluminationObjectEntry {
    u64 node = 0;
    rendering::gi::IlluminationClass klass = rendering::gi::IlluminationClass::Static;
    bool overridden = false;
};

/// What the editor's GI diagnostics show: the system's own report, never a second computation.
struct IlluminationReport {
    rendering::gi::GiRuntimeSettings settings{};
    rendering::gi::RadianceSource world_tier = rendering::gi::RadianceSource::None;
    f32 convergence = 0.0F;
    u32 cards = 0;
    u32 probes = 0;
    u32 volumes = 0;
    u32 lights = 0;
    /// Rebuilds since the preview was made, and in-place applications.
    u64 rebuilds = 0;
    u64 applications = 0;
    rendering::gi::GiProfile profile{};
    rendering::gi::EmissiveReport emissive{};
    std::vector<IlluminationEmitterEntry> emitters;
    std::vector<IlluminationObjectEntry> objects;
    /// The explained point, when a pick met the world.
    bool explained = false;
    Vec3 point{0.0F, 0.0F, 0.0F};
    Vec3 normal{0.0F, 1.0F, 0.0F};
    rendering::gi::IlluminationQuery query{};
};

/// The authored world lit by CyberGI for the editor: synced from the document, drawn as any of the
/// GI debug views and reported on with `explain()`.
class IlluminationPreview final : public rendering::gi_world::IlluminationWorld {
public:
    explicit IlluminationPreview(Allocator& allocator) noexcept;
    ~IlluminationPreview() override;

    /// One debug view for `camera`, `camera.width * camera.height` `Rgba8Unorm` texels from the
    /// top-left into `out`; alpha zero where the view draws nothing.
    [[nodiscard]] Status render_view(rendering::gi::GiDebugView view,
                                     const IlluminationViewCamera& camera,
                                     Array<u32>& out) noexcept;

    /// The nearest surface along a ray, on the GI's own triangles. False when it meets nothing.
    [[nodiscard]] bool pick(const Ray& ray, Vec3& point, Vec3& normal) const noexcept;

    /// The diagnostics, explaining the surface `pick` (when given) meets.
    [[nodiscard]] IlluminationReport report(const Ray* pick_ray) const noexcept;

    /// Where the distance-field view slices the world: half way up it at the last rebuild.
    [[nodiscard]] f32 field_slice_height() const noexcept { return bounds().center().y; }

protected:
    /// The triangles the views and a pick trace.
    [[nodiscard]] Status rebuilding(const IlluminationScene& scene) noexcept override;

private:
    [[nodiscard]] f32 automatic_exposure(
        Span<const rendering::gi::GiViewPixel> pixels) const noexcept;

    std::unique_ptr<rendering::lightmap_bake::MeshSceneTracer> tracer_;
    std::vector<rendering::lightmap_bake::BakeMesh> bake_meshes_;
    std::vector<rendering::lightmap_bake::BakeMaterial> bake_materials_;
    std::vector<rendering::lightmap_bake::BakeInstance> bake_instances_;
};

}  // namespace cy::editor
