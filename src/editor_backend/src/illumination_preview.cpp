// SPDX-License-Identifier: MIT
// The editor's global illumination. See cy/editor/illumination_preview.h.

#include <cy/editor/illumination_preview.h>

#include <cy/rendering/gi/emissive.h>

#include <algorithm>
#include <utility>

namespace cy::editor {

namespace {

namespace gi = rendering::gi;
namespace bake = rendering::lightmap_bake;

/// A pixel's ray: from the eye through the pixel's point at clip depth one half, which is finite
/// under a conventional, a reversed-Z and an infinite projection alike.
[[nodiscard]] Ray pixel_ray(const IlluminationViewCamera& camera, u32 x, u32 y) noexcept {
    const f32 ndc_x =
        (((static_cast<f32>(x) + 0.5F) / static_cast<f32>(camera.width)) * 2.0F) - 1.0F;
    const f32 ndc_y =
        1.0F - (((static_cast<f32>(y) + 0.5F) / static_cast<f32>(camera.height)) * 2.0F);
    const Vec4 through = camera.clip_to_world * Vec4{ndc_x, ndc_y, 0.5F, 1.0F};
    const Vec3 point = Vec3{through.x, through.y, through.z} * (1.0F / through.w);
    return Ray{camera.eye, normalized_or(point - camera.eye, Vec3{0.0F, 0.0F, -1.0F})};
}

}  // namespace

IlluminationPreview::IlluminationPreview(Allocator& allocator) noexcept
    : IlluminationWorld(allocator), tracer_(std::make_unique<bake::MeshSceneTracer>()) {}

IlluminationPreview::~IlluminationPreview() = default;

Status IlluminationPreview::rebuilding(const IlluminationScene& scene) noexcept {
    bake_meshes_.clear();
    bake_materials_.clear();
    bake_instances_.clear();
    for (const IlluminationMesh& mesh : scene.meshes) {
        bake::BakeMesh entry;
        entry.positions = mesh.positions;
        entry.indices = mesh.indices;
        bake_meshes_.push_back(entry);
    }
    for (const IlluminationMaterial& material : scene.materials) {
        bake::BakeMaterial entry;
        entry.albedo = material.albedo;
        entry.emission = material.emission;
        bake_materials_.push_back(entry);
    }
    for (const IlluminationObject& object : scene.objects) {
        bake::BakeInstance entry;
        entry.mesh = object.mesh;
        entry.material = object.material;
        entry.transform = object.transform;
        entry.receives_lightmap = false;
        entry.id = object.node;
        bake_instances_.push_back(entry);
    }
    bake::LightmapScene traced;
    traced.meshes = {bake_meshes_.data(), bake_meshes_.size()};
    traced.materials = {bake_materials_.data(), bake_materials_.size()};
    traced.instances = {bake_instances_.data(), bake_instances_.size()};
    tracer_ = std::make_unique<bake::MeshSceneTracer>();
    return tracer_->build(traced);
}

bool IlluminationPreview::pick(const Ray& ray, Vec3& point, Vec3& normal) const noexcept {
    if (!ready()) {
        return false;
    }
    gi::SceneHit hit;
    if (!tracer_->trace(ray.origin, normalized_or(ray.direction, Vec3{0.0F, 0.0F, -1.0F}), 1.0e4F,
                        hit)) {
        return false;
    }
    point = hit.position;
    normal = hit.normal;
    return true;
}

Status IlluminationPreview::render_view(gi::GiDebugView view, const IlluminationViewCamera& camera,
                                        Array<u32>& out) noexcept {
    if (!ready()) {
        return fail(ErrorCode::Unavailable, "the GI preview has no world yet");
    }
    if (camera.width == 0 || camera.height == 0 || view >= gi::GiDebugView::Count) {
        return fail(ErrorCode::InvalidArgument, "a GI view needs a size and a view");
    }
    const usize count = static_cast<usize>(camera.width) * camera.height;
    Array<gi::GiViewPixel> pixels(allocator());
    if (Status sized = pixels.resize(count); !sized) {
        return sized;
    }
    const Vec3 forward =
        normalized_or(pixel_ray(camera, camera.width / 2U, camera.height / 2U).direction,
                      Vec3{0.0F, 0.0F, -1.0F});
    for (u32 y = 0; y < camera.height; ++y) {
        for (u32 x = 0; x < camera.width; ++x) {
            const Ray ray = pixel_ray(camera, x, y);
            gi::GiViewPixel& pixel = pixels[(static_cast<usize>(y) * camera.width) + x];
            f32 t = 0.0F;
            u32 triangle = 0;
            bool back_face = false;
            if (!tracer_->trace_triangle(ray.origin, ray.direction, 1.0e4F, t, triangle,
                                         back_face)) {
                pixel.depth = 0.0F;  // sky: the view draws nothing here
                continue;
            }
            const bake::WorldTriangle& hit = tracer_->triangles()[triangle];
            pixel.position = ray.at(t);
            pixel.normal = back_face ? -hit.normal : hit.normal;
            pixel.depth = t * std::max(dot(ray.direction, forward), 1.0e-3F);
            if (hit.material < bake_materials_.size()) {
                pixel.emission = bake_materials_[hit.material].emission;
            }
        }
    }
    gi::GiViewCamera view_camera;
    view_camera.width = camera.width;
    view_camera.height = camera.height;
    view_camera.position = camera.eye;
    view_camera.world_to_clip = camera.world_to_clip;
    gi::GiDebugInputs inputs;
    inputs.pixels = pixels.span();
    inputs.frame = frame();
    inputs.field_slice_height = bounds().center().y;
    inputs.exposure = camera.exposure > 0.0F ? camera.exposure : automatic_exposure(pixels.span());
    if (Status sized = out.resize(count); !sized) {
        return sized;
    }
    return gi::render_gi_debug_view(system(), view, view_camera, inputs, out.span());
}

f32 IlluminationPreview::automatic_exposure(Span<const gi::GiViewPixel> pixels) const noexcept {
    // The mean indirect diffuse over every eighth surface pixel, drawn at a third of white: x/(1+x)
    // is a third where x is a half.
    constexpr usize kStride = 8;
    f32 sum = 0.0F;
    u32 count = 0;
    for (usize index = 0; index < pixels.size(); index += kStride) {
        const gi::GiViewPixel& pixel = pixels[index];
        if (pixel.depth <= 0.0F) {
            continue;
        }
        const Vec3 light =
            system()
                .indirect_diffuse(pixel.position, pixel.normal, gi::SurfaceProperties{})
                .radiance;
        sum += gi::emission_luminance(light);
        count += 1;
    }
    const f32 mean = count == 0 ? 0.0F : sum / static_cast<f32>(count);
    return mean > 1.0e-12F ? 0.5F / mean : 1.0F;
}

IlluminationReport IlluminationPreview::report(const Ray* pick_ray) const noexcept {
    IlluminationReport out;
    out.rebuilds = rebuilds();
    out.applications = applications();
    if (!ready()) {
        return out;
    }
    const gi::IlluminationSystem& lit = system();
    out.settings = lit.runtime_settings();
    out.world_tier = lit.world_tracer().tier();
    out.convergence = lit.convergence().worst_convergence();
    out.cards = lit.surfaces().page_count();
    out.probes = lit.radiance().probe_count();
    out.volumes = static_cast<u32>(lit.volumes().size());
    out.lights = static_cast<u32>(lights().size());
    out.profile = lit.profile();
    out.emissive = lit.emitters().report();
    for (const gi::EmitterRecord& record : lit.emitters().records()) {
        IlluminationEmitterEntry entry;
        entry.node = record.instance_id >= 1U && record.instance_id <= object_nodes().size()
                         ? object_nodes()[record.instance_id - 1U]
                         : 0U;
        entry.material = record.material_id >= 1U && record.material_id <= material_names().size()
                             ? material_names()[record.material_id - 1U]
                             : std::string{};
        entry.classification = record.classification;
        entry.override_mode = record.override_mode;
        entry.cards = record.cards;
        entry.area_m2 = record.area_m2;
        entry.power = record.power;
        out.emitters.push_back(std::move(entry));
    }
    for (const u64 node : object_nodes()) {
        // 0 is the place of an object that has gone.
        const gi::GiObject* object = node != 0 ? lit.object(illumination_object_id(node)) : nullptr;
        if (object != nullptr) {
            out.objects.push_back(
                IlluminationObjectEntry{node, object->klass, object->has_class_override});
        }
    }
    if (pick_ray != nullptr && pick(*pick_ray, out.point, out.normal)) {
        gi::ExplainSettings settings;
        settings.frame = frame();
        out.query = lit.explain(out.point, out.normal, gi::SurfaceProperties{}, settings);
        out.explained = true;
    }
    return out;
}

}  // namespace cy::editor
