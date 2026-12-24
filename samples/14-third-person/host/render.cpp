// SPDX-License-Identifier: MIT
// render.cpp — the third-person run drawn by the engine's frame. See render.h.

#include "render.h"

#include <cy/backends/rhi/backend.h>
#include <cy/backends/rhi/null/null_device.h>
#include <cy/backends/rhi/vulkan/vulkan_backend.h>
#include <cy/core/math/matrix.h>
#include <cy/core/math/projection.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/rendering/assembly/frame_assembly.h>
#include <cy/rendering/foliage_surface/coverage_mips.h>
#include <cy/rendering/foliage_surface/foliage_surface.h>
#include <cy/rendering/foliage_surface/level_fade.h>
#include <cy/rendering/gi_gpu/gpu_frame.h>
#include <cy/rendering/graph/executor.h>
#include <cy/rendering/graph/frame_timestamps.h>
#include <cy/rendering/graph/pass_clock.h>
#include <cy/rendering/layered_ground/layered_ground.h>
#include <cy/rendering/lighting/soft_shadows.h>
#include <cy/rendering/material/standard.h>
#include <cy/rendering/occlusion/occlusion_pass.h>
#include <cy/rendering/pipeline/frame_recorder.h>
#include <cy/rendering/pipeline/material_textures.h>
#include <cy/rendering/skinning/frame_skinning.h>
#include <cy/rendering/skinning/skinned_scene.h>
#include <cy/rendering/upscale/upscale_pass.h>
#include <cy/servers/render/geometry/skin_dispatch.h>
#include <cy/servers/render/mesh.h>
#include <cy/servers/render/server.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <iterator>
#include <utility>
#include <vector>

#include "breeze.h"
#include "clouds.h"
#include "golden.h"
#include "grass.h"
#include "hero_rig.h"
#include "level.h"
#include "map_blocks.h"
#include "map_format.h"
#include "map_layers.h"
#include "plant_set.h"
#include "thread_time.h"
#include "tps_host.h"

namespace sample::tps {
namespace {

namespace rendering = cy::rendering;
namespace pipeline = cy::rendering::pipeline;
namespace gi_gpu = cy::rendering::gi_gpu;
namespace upscale = cy::rendering::upscale;
namespace foliage = cy::rendering::foliage;
namespace rhi = cy::rhi;
namespace map = sample::rts::map;
namespace layered = cy::rendering::layered;
using cy::Aabb;
using cy::f32;
using cy::f64;
using cy::i32;
using cy::Mat4;
using cy::Status;
using cy::u16;
using cy::u32;
using cy::u64;
using cy::u8;
using cy::usize;
using cy::Vec2;
using cy::Vec3;
using cy::Vec4;

/// The frame-texture slots the frame's own targets are bound at; the material textures take the
/// low slots the device's table hands out.
constexpr u32 kFirstFrameTextureSlot = 118;
constexpr u32 kGiDiffuseSlot = kFirstFrameTextureSlot;
constexpr u32 kGiSpecularSlot = 119;
constexpr u32 kOcclusionSlot = 120;
constexpr u32 kShadowSlot = 121;
/// Texels a side: 17 mm each. 4096 looks no different here, and drawing the plants into it costs
/// the hillside about 0.8 ms more.
constexpr u32 kShadowExtent = 3072;
/// The sun's map: a square this many metres round the hero, so the shadows near the camera are
/// sharp; what is further off is lit by the GI.
constexpr f32 kShadowRadius = 26.0F;
constexpr f32 kNear = 0.1F;
constexpr f32 kFar = 400.0F;
constexpr rhi::Format kOutputFormat = rhi::Format::Rgba8Unorm;
/// Exposure for a frame in physical units under the map's 26 000 lux sun.
constexpr f32 kExposureStops = -11.2F;
/// The stills, at the frames the script makes worth a picture: the courtyard ahead, on the stairs,
/// the jump on the platform, the camera pulled in by the north wall, running down the ramp, the
/// jump onto the hill, and looking back down from it.
constexpr u64 kStills[] = {120, 270, 410, 630, 880, 990, 1190};
constexpr u64 kWarmFrames = 10;
/// THE SKY: a dome round the eye, far inside the far plane and outside everything else, in bands
/// of elevation each glowing with its own colour — the frame's materials carry one emission each —
/// from the haze below the horizon to the zenith's blue, and the sun's disc.
constexpr u32 kSkyBands = 64;
/// The hero's visor, nits where its picture is white: bright beside a sunlit wall, not a lamp.
constexpr f32 kVisorGlow = 4500.0F;
constexpr u32 kSkySegments = 48;
constexpr f32 kSkyRadius = 320.0F;
constexpr f32 kSkyLowest = -0.3F;
constexpr f32 kSunDisc = 0.022F;
/// Tints a plant's variation byte is bucketed into, so a batch shares one.
constexpr u32 kTintBuckets = 3;
/// The square the foliage is batched in, metres.
constexpr f32 kBatchMetres = 32.0F;

/// WHAT EACH OF THE LEVEL'S SPECIES IS DRAWN AS, and how it stands in the wind. A species that is
/// not here — the boulders — keeps the map kit's mesh, batched.
struct PlantKind {
    const char* species;
    const char* plant;
    Vec3 leaf_colour;
    /// The light a leaf lets through, a channel at a time.
    Vec3 transmission;
    foliage::WindResponse wind;
};
constexpr PlantKind kPlantKinds[] = {
    {"pine", "fir", Vec3{1.7F, 1.7F, 1.7F}, Vec3{0.30F, 0.42F, 0.12F}, {0.035F, 0.35F, 4U}},
    {"oak", "broadleaf", Vec3{1.7F, 1.7F, 1.7F}, Vec3{0.55F, 0.70F, 0.20F}, {0.030F, 0.25F, 4U}},
    {"bush", "shrub", Vec3{1.7F, 1.7F, 1.7F}, Vec3{0.50F, 0.65F, 0.20F}, {0.020F, 0.20F, 4U}},
    {"fern", "fern", Vec3{1.7F, 1.7F, 1.7F}, Vec3{0.50F, 0.70F, 0.20F}, {0.012F, 0.10F, 4U}},
};
constexpr f32 kLeafRoughness = 0.85F;
constexpr f32 kWoodRoughness = 0.90F;
/// The share of the screen's height a plant's bounding sphere covers while each level is drawn,
/// finest first; the last is whatever is smaller.
constexpr f32 kLevelCoverage[] = {0.45F, 0.11F};
/// The width of a cross-fade as a share of its threshold: a metre or two of the hero's walk.
constexpr f32 kLevelFadeBand = 0.18F;
/// The set the instance table and the draw list are sized for.
constexpr u32 kMaxInstances = 4096;
constexpr u32 kMaxDraws = 16384;

[[nodiscard]] f64 since_ms(std::chrono::steady_clock::time_point start) noexcept {
    return std::chrono::duration<f64, std::milli>(std::chrono::steady_clock::now() - start).count();
}

void count_validation(rhi::ValidationSeverity severity, const char* message, void* user) noexcept {
    if (severity == rhi::ValidationSeverity::Error && user != nullptr) {
        ++*static_cast<u32*>(user);
        std::fprintf(stderr, "graphics validation error: %s\n", message != nullptr ? message : "");
    }
}

/// A rotation about +Y by `yaw`: +z goes to (sin, cos), as the map's kit is turned.
[[nodiscard]] Mat4 yaw_matrix(f32 yaw) noexcept {
    const f32 c = std::cos(yaw);
    const f32 s = std::sin(yaw);
    return Mat4::from_columns(Vec4{c, 0.0F, -s, 0.0F}, Vec4{0.0F, 1.0F, 0.0F, 0.0F},
                              Vec4{s, 0.0F, c, 0.0F}, Vec4{0.0F, 0.0F, 0.0F, 1.0F});
}

/// Tilts about the x and z axes: how a plant leans with the ground it stands on.
[[nodiscard]] Mat4 tilt_matrix(f32 about_x, f32 about_z) noexcept {
    const f32 cx = std::cos(about_x);
    const f32 sx = std::sin(about_x);
    const f32 cz = std::cos(about_z);
    const f32 sz = std::sin(about_z);
    const Mat4 x = Mat4::from_columns(Vec4{1.0F, 0.0F, 0.0F, 0.0F}, Vec4{0.0F, cx, sx, 0.0F},
                                      Vec4{0.0F, -sx, cx, 0.0F}, Vec4{0.0F, 0.0F, 0.0F, 1.0F});
    const Mat4 z = Mat4::from_columns(Vec4{cz, sz, 0.0F, 0.0F}, Vec4{-sz, cz, 0.0F, 0.0F},
                                      Vec4{0.0F, 0.0F, 1.0F, 0.0F}, Vec4{0.0F, 0.0F, 0.0F, 1.0F});
    return x * z;
}

[[nodiscard]] Mat4 placement_matrix(Vec3 position, f32 yaw, Vec3 scale) noexcept {
    return Mat4::from_translation(position) * yaw_matrix(yaw) * Mat4::from_scale(scale);
}

[[nodiscard]] Vec3 apply_point(const Mat4& m, Vec3 p) noexcept {
    const Vec4 r = m * Vec4{p.x, p.y, p.z, 1.0F};
    return Vec3{r.x, r.y, r.z};
}

[[nodiscard]] Vec3 apply_direction(const Mat4& m, Vec3 d) noexcept {
    const Vec4 r = m * Vec4{d.x, d.y, d.z, 0.0F};
    return cy::normalize(Vec3{r.x, r.y, r.z});
}

/// A box with room for what moves inside it: a plant's sway, the hero's reach.
[[nodiscard]] Aabb padded(Aabb box) noexcept {
    constexpr Vec3 kRoom{0.5F, 0.5F, 0.5F};
    return Aabb{box.min - kRoom, box.max + kRoom};
}

[[nodiscard]] Aabb transform_box(const Mat4& m, Vec3 low, Vec3 high) noexcept {
    Aabb out = Aabb::empty();
    for (u32 corner = 0; corner < 8U; ++corner) {
        const Vec3 p{(corner & 1U) != 0U ? high.x : low.x, (corner & 2U) != 0U ? high.y : low.y,
                     (corner & 4U) != 0U ? high.z : low.z};
        const Vec3 w = apply_point(m, p);
        out = Aabb::from_min_max(cy::cwise_min(out.min, w), cy::cwise_max(out.max, w));
    }
    return out;
}

/// Any unit vector perpendicular to `normal`: these materials sample no normal map.
[[nodiscard]] Vec3 any_tangent(Vec3 normal) noexcept {
    const Vec3 axis = std::fabs(normal.y) < 0.9F ? Vec3{0.0F, 1.0F, 0.0F} : Vec3{1.0F, 0.0F, 0.0F};
    return cy::normalize(cy::cross(axis, normal));
}

/// One drawable mesh in the frame's streams: where its vertices and its parts' indices are. A
/// part's material is a slot in the frame's material table.
struct DrawPart {
    u32 first_index = 0;
    u32 index_count = 0;
    u32 material = 0;
    bool translucent = false;
    /// A plant's leaf: cut out, and seen from both sides.
    bool leaf = false;
    /// Its material says that it stands on the terrain, and takes on the ground's look.
    bool meets_ground = false;
};

struct DrawMesh {
    i32 vertex_offset = 0;
    std::vector<DrawPart> parts;
    Vec3 low{0.0F, 0.0F, 0.0F};
    Vec3 high{0.0F, 0.0F, 0.0F};
    /// A PLANT'S LEVELS: `parts` holds every level's, a level after another, and `level_parts` is
    /// where each begins, with the end after the last. Empty for anything that is not a plant.
    std::vector<u32> level_parts;
    std::vector<cy::render::MeshLod> chain;
    /// A plant's first draw identity, one for each of its parts and then one for each as a caster.
    /// The draws of one part of one shape
    /// are then neighbours in the sorted list, and the recorder draws them instanced.
    u32 first_identity = 0;

    [[nodiscard]] bool plant() const noexcept { return !chain.empty(); }
};

/// The frame's four streams and its indices, built on the host and uploaded once.
struct Streams {
    std::vector<Vec3> positions;
    std::vector<u16> normals;
    std::vector<Vec2> uvs;
    /// A plant's height and radius; nothing else in this level reads it.
    std::vector<Vec2> places;
    std::vector<u32> indices;

    void vertex(Vec3 position, Vec3 normal, Vec2 uv) {
        positions.push_back(position);
        u16 packed[4];
        pipeline::pack_normal_stream(normal, any_tangent(normal), packed);
        normals.insert(normals.end(), packed, packed + 4);
        uvs.push_back(uv);
        places.push_back(Vec2{0.0F, 0.0F});
    }

    void vertex(const plants::Vertex& from) {
        positions.push_back(from.position);
        u16 packed[4];
        Vec2 place;
        foliage::pack_place(from.normal, from.place, packed, place);
        normals.insert(normals.end(), packed, packed + 4);
        uvs.push_back(from.uv);
        places.push_back(place);
    }
};

[[nodiscard]] const PlantKind* plant_kind(const std::string& species) noexcept {
    const auto* found = std::ranges::find_if(
        kPlantKinds, [&species](const PlantKind& kind) { return species == kind.species; });
    return found == std::end(kPlantKinds) ? nullptr : found;
}

}  // namespace

// --- The state -----------------------------------------------------------------------------------

struct Renderer::State {
    explicit State(cy::Allocator& memory) noexcept
        : allocator(&memory),
          assembly(memory),
          index(memory),
          graph(memory),
          program(memory),
          server(cy::system_allocator(cy::MemoryDomain::Gpu)),
          skins(memory),
          grass(memory),
          lights(memory) {}

    struct Instance {
        u32 mesh = 0;
        Mat4 world = Mat4::identity();
        Vec3 tint{1.0F, 1.0F, 1.0F};
        u32 index_slot = 0;
        rendering::skinning::SkinnedInstance skinned;
        std::vector<rendering::DrawSurface> surfaces;
        /// Where it is, with room for a plant's sway.
        Aabb bounds;
        /// A plant's own place in the sway, and the level it was drawn at last.
        f32 wind_phase = 1.0F;
        u32 level = 0;
    };

    cy::Allocator* allocator;
    RenderOptions options;
    rhi::Device* device = nullptr;
    rhi::BackendSelection selection{};
    u32 validation_errors = 0;
    ThirdPersonHost* host = nullptr;
    upscale::Extent2D render{};

    rendering::assembly::FrameAssembly assembly;
    rendering::SpatialIndex index;
    rendering::RenderGraph graph;
    rendering::MaterialProgram program;
    pipeline::FramePipelines pipelines;
    pipeline::FrameBindings bindings;
    pipeline::FrameRecorder recorder;
    cy::render::RenderServer server;
    pipeline::MaterialTextureTable textures;
    plants::PlantSet plant_set;
    foliage::FoliageSurface plant_surface;
    rendering::skinning::SkinnedScene skins;
    rendering::occlusion::AmbientOcclusionPass occlusion;
    gi_gpu::GpuGiFrame gi;
    upscale::TemporalUpscalePass upscaler;
    HillsideGrass grass;

    std::vector<DrawMesh> meshes;
    /// Past every index into `meshes`, which is every other draw's identity.
    u32 next_plant_identity = 0x4000U;
    std::vector<Instance> instances;
    std::vector<pipeline::InstanceTransform> rows;
    rhi::BufferHandle positions;
    rhi::BufferHandle normals;
    rhi::BufferHandle uvs;
    rhi::BufferHandle places;
    rhi::BufferHandle indices;
    rhi::BufferHandle readback;
    rhi::TextureHandle output;
    rhi::TextureHandle shadow_color;
    rhi::TextureHandle shadow_depth;
    rhi::TextureViewHandle shadow_view;

    u32 material_offsets[4] = {};
    u32 material_texture_offsets[4] = {pipeline::kNoMaterialTexture, pipeline::kNoMaterialTexture,
                                       pipeline::kNoMaterialTexture, pipeline::kNoMaterialTexture};
    /// The map's materials, by index, as slots in the frame's table.
    std::vector<u32> material_slots;
    std::vector<bool> material_translucent;
    std::vector<bool> material_meets_ground;
    const map::MapLayout* layout = nullptr;
    std::vector<pipeline::MaterialTextureSlot> resident;
    cy::Array<cy::render::LightDescription> lights;

    u32 hero = 0;
    /// The engine's clouds over a clear day; null on a device that cannot fill their volume, which
    /// draws a dome of bands instead.
    std::unique_ptr<CloudSky> clouds;
    layered::LayeredGround ground;
    Vec2 ground_corner;
    u32 sky = 0;
    Vec3 hero_feet{0.0F, 0.0F, 0.0F};
    /// The sky's materials: one a band, then the sun's.
    u32 first_sky_material = 0;
    /// Each of `kPlantKinds`' first material, as an index into `material_slots`.
    u32 first_plant_material[std::size(kPlantKinds)] = {};
    i32 hero_uv_base = 0;
    std::vector<Mat4> pose;
    HeroLook hero_look;
    /// The hero's own material, as an index into `material_slots`.
    u32 hero_material = 0;

    Mat4 view = Mat4::identity();
    Mat4 relative_view = Mat4::identity();
    Mat4 projection = Mat4::identity();
    Vec3 eye{0.0F, 0.0F, 0.0F};
    Vec3 forward{0.0F, 0.0F, -1.0F};
    f32 fov = 1.08F;
    Mat4 shadow_to_clip = Mat4::identity();
    /// What the picture sees and what the sun's map catches: which passes an instance is drawn in.
    cy::Frustum seen;
    cy::Frustum lit;
    std::vector<rendering::FrameResourceRead> opaque_reads;
    Vec3 sun_travel{-0.45F, -0.68F, -0.58F};
    f32 sun_lux = 26000.0F;

    RenderReport report;
    /// Every timed frame's milliseconds, the game's part and the draw's.
    std::vector<f64> frame_times;
    /// The device's clock where the frame begins and where it ends.
    rendering::FrameTimestamps device_clock;
    /// Every pass's device time (`--pass-log`), and the rows it is written as.
    rendering::PassClock pass_clock;
    std::string pass_rows = "frame,pass,ms\n";
    f64 last_device_ms = 0.0;
    /// The recording thread's own time in the last frame (thread_time.h).
    ThreadTime last_thread;
    f64 last_frame_ms = 0.0;
    f64 last_record_ms = 0.0;
    f64 last_wait_ms = 0.0;
    /// The rest of the last frame, milliseconds: the scene placed (camera, hero, sky, rows), the
    /// frame assembled and uploaded before it is recorded, and the graph released after.
    f64 last_place_ms = 0.0;
    f64 last_assemble_ms = 0.0;
    f64 last_release_ms = 0.0;
    std::vector<u32> pixels;
    u64 frame = 0;

    /// A FRAME IS SUBMITTED AND LEFT: the next one's game step and its grass plan run beside it.
    /// `settle` waits for it before anything the device reads is written — the GI's update first —
    /// so no two frames are ever on the device together.
    f64 settled_wait_ms = 0.0;

    [[nodiscard]] Status settle() noexcept {
        const auto started = std::chrono::steady_clock::now();
        Status idle = device->wait_idle();
        settled_wait_ms += since_ms(started);
        return idle;
    }
    /// What the last frame cost the device, once settled.
    void read_device_clocks() noexcept {
        u64 stamps[2] = {};
        if (device_clock.read(stamps)) {
            last_device_ms = static_cast<f64>(stamps[1] - stamps[0]) * 1e-6;
        }
        log_passes();
    }

    // --- Building
    // ----------------------------------------------------------------------------------

    [[nodiscard]] Status create_device() noexcept {
        if (options.device != nullptr) {
            device = options.device;  // the play host's: its swapchain presents what is drawn
            return cy::ok();
        }
        (void)rhi::vulkan::register_vulkan_backend();
        (void)rhi::null::register_null_backend();
        rhi::DeviceDescription description;
        description.application_name = "cy_sample_third-person";
        description.enable_validation = options.validation;
        cy::Allocator& gpu = cy::system_allocator(cy::MemoryDomain::Gpu);
        cy::Expected<rhi::Device*, cy::Error> made =
            rhi::create_device(gpu, "vulkan", description, selection);
        if (!made || made.value()->capabilities().backend() != rhi::BackendKind::Vulkan) {
            if (made) {
                rhi::destroy_device(gpu, made.value());
            }
            return cy::fail(cy::ErrorCode::Unavailable,
                            "no requested graphics device on this machine");
        }
        device = made.value();
        device->set_validation_callback(&count_validation, &validation_errors);
        return cy::ok();
    }

    [[nodiscard]] Status create_frame(u32 material_count) noexcept {
        const upscale::Extent2D extent{options.width, options.height};
        render = options.upscale ? upscale::render_extent_for(
                                       extent, upscale::upscale_mode_scale(options.upscale_mode))
                                 : extent;
        rendering::assembly::AssemblyDescription description;
        description.width = options.width;
        description.height = options.height;
        description.near_plane = kNear;
        description.far_plane = kFar;
        description.clusters = rendering::ClusterGridConfig{32, 18, 32};
        description.material_capacity = material_count;
        description.max_draws = kMaxDraws;
        description.max_instances = kMaxInstances;
        description.gpu_culling = false;
        description.post.ambient_occlusion = options.ambient_occlusion;
        description.global_illumination = options.gi;
        if (options.upscale) {
            // THE TEMPORAL UPSCALER: every scene pass at the render extent, reconstructed to the
            // output by the pass at the frame's temporal stage.
            description.post.temporal_upscaling = true;
            description.produced_temporal_stage = true;
            description.render_width = render.width;
            description.render_height = render.height;
            description.temporal.jitter = upscale::jitter_config_for(extent, render);
        } else {
            description.post.temporal_antialiasing = true;
        }
        if (Status made = assembly.initialize(description); !made) {
            return made;
        }
        if (Status attached = assembly.attach_device(*device); !attached) {
            return attached;
        }
        pipeline::PipelineSetup setup;
        setup.material_anisotropy = layered::ground_anisotropy(
            options.layered_ground ? layered::GroundTier::High : layered::GroundTier::Baked);
        setup.color_format = description.color_format;
        setup.depth_format = description.depth_format;
        setup.output_format = kOutputFormat;
        setup.prepass_normal = true;
        setup.prepass_velocity = true;
        setup.skinned = true;
        if (Status made = pipelines.initialize(*device, setup); !made) {
            return made;
        }
        cy::Expected<rendering::ClusterGrid, cy::Error> grid =
            rendering::make_cluster_grid(description.clusters, options.width, options.height,
                                         description.near_plane, description.far_plane);
        if (!grid) {
            return cy::make_unexpected(grid.error());
        }
        const pipeline::BindingCapacity capacity = pipeline::BindingCapacity::for_grid(
            *grid, description.max_draws, description.max_instances, description.material_capacity,
            16);
        if (Status made = bindings.initialize(*device, pipelines, capacity); !made) {
            return made;
        }
        if (Status made = recorder.initialize(pipelines, bindings); !made) {
            return made;
        }
        if (!options.upscale) {
            return cy::ok();
        }
        upscale::UpscalePassDescription pass;
        pass.output = extent;
        pass.depth_format = description.depth_format;
        if (Status made = upscaler.create(*allocator, *device, pass); !made) {
            return made;
        }
        upscale::UpscaleSettings settings;
        settings.mode = options.upscale_mode;
        settings.exposure = std::exp2(kExposureStops);
        upscaler.set_settings(settings);
        return upscaler.bind_temporal(assembly.temporal());
    }

    [[nodiscard]] Status upload_buffer(const char* name, const void* data, u64 bytes,
                                       rhi::BufferUsage usage,
                                       rhi::BufferHandle& out) const noexcept {
        rhi::BufferDescription description;
        description.name = name;
        description.size = std::max<u64>(bytes, 16U);
        description.usage = usage;
        description.memory = rhi::MemoryUse::Upload;
        cy::Expected<rhi::BufferHandle, cy::Error> made = device->create_buffer(description);
        if (!made) {
            return cy::make_unexpected(made.error());
        }
        out = *made;
        void* mapped = device->buffer_mapped_pointer(out);
        if (mapped == nullptr) {
            return cy::fail(cy::ErrorCode::Internal, "a level buffer is not mapped");
        }
        std::memcpy(mapped, data, bytes);
        return cy::ok();
    }

    /// A picture to make resident, whoever cooked it.
    struct SourceImage {
        const char* name = "";
        u32 width = 0;
        u32 height = 0;
        u32 mips = 0;
        cy::render::TextureFormat format = cy::render::TextureFormat::Rgba8Unorm;
        cy::Span<const u8> pixels;
    };

    [[nodiscard]] static cy::render::TextureFormat texture_format(
        const map::TextureData& texture) noexcept {
        using cy::render::TextureFormat;
        switch (texture.format) {
            case map::PixelFormat::Bc7:
                return texture.srgb ? TextureFormat::Bc7Srgb : TextureFormat::Bc7Unorm;
            case map::PixelFormat::Bc5:
                return TextureFormat::Bc5Unorm;
            case map::PixelFormat::Rgba8:
                break;
        }
        return texture.srgb ? TextureFormat::Rgba8Srgb : TextureFormat::Rgba8Unorm;
    }

    /// One of the level's textures. On a device that samples no blocks it is decoded into `decoded`
    /// at half the edge, which is the memory the blocks took.
    [[nodiscard]] Status add_level_image(const map::TextureData& from,
                                         std::deque<map::TextureData>& decoded,
                                         std::vector<SourceImage>& out) const {
        const map::TextureData* texture = &from;
        if (from.format != map::PixelFormat::Rgba8 &&
            !layered::samples_layer_blocks(device->capabilities())) {
            decoded.push_back(from);
            if (Status made = map::uncompress_texture(1, decoded.back()); !made) {
                return made;
            }
            texture = &decoded.back();
        }
        out.push_back(
            SourceImage{"level texture", texture->width, texture->height, texture->mips,
                        texture_format(*texture),
                        cy::Span<const u8>(texture->pixels.data(), texture->pixels.size())});
        return cy::ok();
    }

    /// The level's textures, the plants' and, last, the baked albedo, resident in the device's
    /// table.
    [[nodiscard]] Status create_textures(const map::MapContent& content,
                                         std::vector<u32>& slot_of_texture) noexcept {
        cy::render::RenderServerConfig config;
        config.debug_primitive_capacity = 16;
        config.debug_label_capacity = 4;
        if (Status configured = server.configure(config); !configured) {
            return configured;
        }
        if (Status initialized = server.initialize(); !initialized) {
            return initialized;
        }
        rhi::SamplerDescription sampler;
        sampler.name = "level material sampler";
        sampler.max_anisotropy = 8.0F;
        if (options.upscale) {
            // A texture as sharp at the render extent as it would be at the output's.
            sampler.mip_lod_bias = upscale::texture_lod_bias(render.width, options.width);
        }
        if (Status made = textures.initialize(*device, *allocator, sampler); !made) {
            return made;
        }
        std::deque<map::TextureData> decoded;
        std::vector<SourceImage> sources;
        sources.reserve(content.textures.size() + plant_set.images.size() + 1U);
        for (const map::TextureData& texture : content.textures) {
            if (Status added = add_level_image(texture, decoded, sources); !added) {
                return added;
            }
        }
        for (const plants::Image& image : plant_set.images) {
            SourceImage source;
            source.name = "plant texture";
            source.width = image.width;
            source.height = image.height;
            source.mips = foliage::mip_count(image.width, image.height);
            source.format = image.srgb ? cy::render::TextureFormat::Rgba8Srgb
                                       : cy::render::TextureFormat::Rgba8Unorm;
            source.pixels = cy::Span<const u8>(image.mips.data(), image.mips.size());
            sources.push_back(source);
        }
        if (Status added = add_level_image(content.albedo, decoded, sources); !added) {
            return added;
        }
        const usize first_layer = sources.size();
        if (options.layered_ground) {
            std::vector<const map::TextureData*> ground_images;
            ground_images.reserve(content.layers.textures.size() + 2U);
            for (const map::TextureData& texture : content.layers.textures) {
                ground_images.push_back(&texture);
            }
            ground_images.push_back(&content.layers.indices);
            ground_images.push_back(&content.layers.weights);
            for (const map::TextureData* texture : ground_images) {
                if (Status added = add_level_image(*texture, decoded, sources); !added) {
                    return added;
                }
            }
        }
        std::vector<pipeline::TextureUpload> uploads;
        std::vector<cy::render::TextureHandle> handles;
        for (const SourceImage& texture : sources) {
            cy::render::TextureRecord record;
            record.name = cy::Name::intern(texture.name);
            record.format = texture.format;
            record.usage_class = cy::render::TextureUsageClass::Color;
            record.width = texture.width;
            record.height = texture.height;
            record.mip_levels = static_cast<u8>(texture.mips);
            cy::Expected<cy::render::TextureHandle, cy::Error> handle =
                server.create_texture(record);
            if (!handle) {
                return cy::make_unexpected(handle.error());
            }
            handles.push_back(*handle);
            uploads.push_back(pipeline::TextureUpload{*handle, texture.pixels});
        }
        if (Status uploaded = textures.upload(
                server, cy::Span<const pipeline::TextureUpload>(uploads.data(), uploads.size()));
            !uploaded) {
            return uploaded;
        }
        for (const cy::render::TextureHandle handle : handles) {
            slot_of_texture.push_back(textures.slot_of(handle));
        }
        resident.resize(textures.resident());
        (void)textures.slots(
            cy::Span<pipeline::MaterialTextureSlot>(resident.data(), resident.size()));
        const std::vector<u32> layer_slots(
            slot_of_texture.begin() + static_cast<std::ptrdiff_t>(first_layer),
            slot_of_texture.end());
        slot_of_texture.resize(first_layer);
        return create_ground(content.layers, content.terrain, layer_slots);
    }

    /// The terrain shaded from its layers' photographs rather than the albedo the cook baked, as
    /// the RTS map's is. `slots` are the layers'
    /// textures, then the layer map's indices and weights. A device that cannot bind the ground's
    /// set keeps the bake.
    [[nodiscard]] Status create_ground(const map::LayerSet& layers, const map::TerrainData& terrain,
                                       const std::vector<u32>& slots) noexcept {
        if (slots.empty()) {
            return cy::ok();
        }
        const layered::GroundChoice choice = layered::choose_ground(
            layered::GroundTier::High, static_cast<u32>(slots.size()),
            kFirstFrameTextureSlot - std::min(slots.front(), kFirstFrameTextureSlot),
            device->capabilities().limits().max_bound_descriptor_sets);
        if (choice.tier == layered::GroundTier::Baked) {
            std::fprintf(stderr, "tps ground: drawn baked: %s\n", choice.reason);
            return cy::ok();
        }
        map::LayerSlots placed;
        placed.first_texture = slots.front();
        placed.indices = slots[slots.size() - 2U];
        placed.weights = slots.back();
        cy::Array<u32> table(*allocator);
        if (Status packed =
                map::pack_layers(layers, placed, layered::ground_tier_features(choice.tier),
                                 layered::ShoreLook{}, terrain, table);
            !packed) {
            return packed;
        }
        ground_corner = Vec2{layers.origin_x, layers.origin_z};
        if (Status made = ground.create(*device, pipelines, table.span()); !made) {
            return made;
        }
        return cy::ok();
    }

    [[nodiscard]] Status set_material(u32 slot, const map::MapMaterial& material,
                                      u32 texture) noexcept {
        const rendering::StandardParameters ids;
        rendering::MaterialTable& table = assembly.materials();
        if (Status defaults = rendering::apply_standard_defaults(program, table, slot, ids);
            !defaults) {
            return defaults;
        }
        const Vec3 colour = material.base_colour;
        const Vec3 emission = material.emission;
        if (Status set = table.set_color(program, slot, ids.base_color_factor,
                                         Vec4{colour.x, colour.y, colour.z, 1.0F});
            !set) {
            return set;
        }
        if (Status set = table.set_float(program, slot, ids.roughness_factor, material.roughness);
            !set) {
            return set;
        }
        if (Status set = table.set_float(program, slot, ids.metallic_factor, material.metallic);
            !set) {
            return set;
        }
        if (Status set = table.set_color(program, slot, ids.emission_color,
                                         Vec4{emission.x, emission.y, emission.z, 1.0F});
            !set) {
            return set;
        }
        return table.set_texture(program, slot, ids.base_color_texture, texture);
    }

    /// A material's normals, and its occlusion, roughness and metalness.
    [[nodiscard]] Status set_relief(u32 slot, u32 normal, u32 data) noexcept {
        const rendering::StandardParameters ids;
        rendering::MaterialTable& table = assembly.materials();
        if (Status set = table.set_texture(program, slot, ids.normal_texture, normal); !set) {
            return set;
        }
        return table.set_texture(program, slot, ids.orm_texture, data);
    }

    [[nodiscard]] Status create_materials(const map::MapContent& content,
                                          const std::vector<u32>& slot_of_texture) noexcept {
        if (Status described = rendering::describe_standard_material(
                program, cy::Name::intern("standard"), cy::render::ShadingModel::Lit,
                cy::render::BlendMode::Opaque);
            !described) {
            return described;
        }
        const rendering::StandardParameters ids;
        const rendering::ParameterId wanted[4] = {ids.base_color_factor, ids.roughness_factor,
                                                  ids.metallic_factor, ids.emission_color};
        for (u32 word = 0; word < 4U; ++word) {
            const rendering::MaterialParameter* parameter = program.find(wanted[word]);
            if (parameter == nullptr) {
                return cy::fail(cy::ErrorCode::NotFound,
                                "the standard material lacks a parameter the frame reads");
            }
            material_offsets[word] = parameter->offset / 4U;
        }
        const rendering::MaterialParameter* texture = program.find(ids.base_color_texture);
        if (texture == nullptr) {
            return cy::fail(cy::ErrorCode::NotFound, "the standard material has no texture slot");
        }
        material_texture_offsets[0] = texture->offset / 4U;
        const rendering::ParameterId maps[] = {ids.normal_texture, ids.orm_texture,
                                               ids.emission_texture};
        for (u32 word = 0; word < std::size(maps); ++word) {
            const rendering::MaterialParameter* parameter = program.find(maps[word]);
            if (parameter == nullptr) {
                return cy::fail(cy::ErrorCode::NotFound,
                                "the standard material lacks a texture the level has");
            }
            material_texture_offsets[word + 1U] = parameter->offset / 4U;
        }

        rendering::MaterialTable& table = assembly.materials();
        const auto texture_slot = [&](u32 which) -> u32 {
            if (which == map::kNoTexture) {
                return pipeline::kNoMaterialTexture;
            }
            if (which == map::kAlbedoTexture) {
                return slot_of_texture.back();
            }
            return which < content.textures.size() ? slot_of_texture[which]
                                                   : pipeline::kNoMaterialTexture;
        };
        for (const map::MapMaterial& material : content.layout.materials) {
            cy::Expected<u32, cy::Error> slot = table.allocate();
            if (!slot) {
                return cy::make_unexpected(slot.error());
            }
            material_slots.push_back(*slot);
            material_translucent.push_back(material.blend == map::Blend::Transparent);
            material_meets_ground.push_back(material.meets_ground);
            if (Status set = set_material(*slot, material, texture_slot(material.texture)); !set) {
                return set;
            }
            if (Status set =
                    set_relief(*slot, texture_slot(material.normal), texture_slot(material.data));
                !set) {
                return set;
            }
        }
        if (!clouds) {
            if (Status set = create_sky_materials(); !set) {
                return set;
            }
        }
        const cy::Span<const u32> images(slot_of_texture.data() + content.textures.size(),
                                         plant_set.images.size());
        return create_plant_materials(images);
    }

    [[nodiscard]] Status set_plant_material(u32 slot, const PlantKind& kind,
                                            const plants::Material& material,
                                            cy::Span<const u32> images) noexcept {
        map::MapMaterial surface;
        surface.base_colour = material.leaf ? kind.leaf_colour : Vec3{1.0F, 1.0F, 1.0F};
        surface.roughness = material.leaf ? kLeafRoughness : kWoodRoughness;
        surface.metallic = 0.0F;
        surface.emission = Vec3{0.0F, 0.0F, 0.0F};
        if (Status set = set_material(slot, surface, images[material.colour]); !set) {
            return set;
        }
        if (!material.leaf) {
            return cy::ok();
        }
        const rendering::StandardParameters ids;
        rendering::MaterialTable& table = assembly.materials();
        if (Status set = table.set_float(program, slot, ids.alpha_cutoff, plants::kLeafCutoff);
            !set) {
            return set;
        }
        const Vec3 through = kind.transmission;
        if (Status set = table.set_color(program, slot, ids.subsurface_color,
                                         Vec4{through.x, through.y, through.z, 1.0F});
            !set) {
            return set;
        }
        return table.set_texture(program, slot, ids.normal_texture, images[material.detail]);
    }

    /// The plants' materials, a species after another, and the pipelines that draw them.
    [[nodiscard]] Status create_plant_materials(cy::Span<const u32> images) noexcept {
        std::vector<foliage::WindResponse> responses(assembly.materials().capacity());
        for (const PlantKind& kind : kPlantKinds) {
            const plants::Species* species = plant_set.find(kind.plant);
            if (species == nullptr) {
                continue;
            }
            first_plant_material[&kind - kPlantKinds] = static_cast<u32>(material_slots.size());
            for (const plants::Material& material : species->materials) {
                cy::Expected<u32, cy::Error> slot = assembly.materials().allocate();
                if (!slot) {
                    return cy::make_unexpected(slot.error());
                }
                material_slots.push_back(*slot);
                material_translucent.push_back(false);
                responses[*slot] = kind.wind;
                if (Status set = set_plant_material(*slot, kind, material, images); !set) {
                    return set;
                }
            }
        }
        if (plant_set.species.empty()) {
            return cy::ok();
        }
        const rendering::StandardParameters ids;
        const rendering::MaterialParameter* cutoff = program.find(ids.alpha_cutoff);
        const rendering::MaterialParameter* through = program.find(ids.subsurface_color);
        const rendering::MaterialParameter* detail = program.find(ids.normal_texture);
        if (cutoff == nullptr || through == nullptr || detail == nullptr) {
            return cy::fail(cy::ErrorCode::NotFound,
                            "the standard material lacks a parameter a plant reads");
        }
        const foliage::MaterialWords words{cutoff->offset / 4U, through->offset / 4U,
                                           detail->offset / 4U};
        if (Status made = plant_surface.create(
                *device, pipelines, words,
                cy::Span<const foliage::WindResponse>(responses.data(), responses.size()));
            !made) {
            return made;
        }
        return cy::ok();
    }

    /// The radiance of the sky `elevation` radians above the horizon, in the frame's units.
    [[nodiscard]] static Vec3 sky_radiance(f32 elevation) noexcept {
        const Vec3 haze{0.66F, 0.72F, 0.80F};
        const Vec3 horizon{0.70F, 0.82F, 0.97F};
        const Vec3 zenith{0.16F, 0.36F, 0.84F};
        if (elevation < 0.0F) {
            return haze * 2600.0F;
        }
        const f32 t = std::fmin(elevation / 1.5707963F, 1.0F);
        const f32 blend = std::pow(t, 0.45F);
        const Vec3 colour = horizon + ((zenith - horizon) * blend);
        return colour * (3400.0F - (1700.0F * t));
    }

    [[nodiscard]] Status create_sky_materials() noexcept {
        first_sky_material = static_cast<u32>(material_slots.size());
        rendering::MaterialTable& table = assembly.materials();
        for (u32 band = 0; band <= kSkyBands; ++band) {
            map::MapMaterial glow;
            glow.base_colour = Vec3{0.0F, 0.0F, 0.0F};
            glow.roughness = 1.0F;
            glow.metallic = 0.0F;
            glow.emission = band < kSkyBands
                                ? sky_radiance(kSkyLowest + ((static_cast<f32>(band) + 0.5F) *
                                                             (1.5707963F - kSkyLowest) /
                                                             static_cast<f32>(kSkyBands)))
                                : Vec3{1.6e6F, 1.5e6F, 1.3e6F};
            cy::Expected<u32, cy::Error> slot = table.allocate();
            if (!slot) {
                return cy::make_unexpected(slot.error());
            }
            material_slots.push_back(*slot);
            material_translucent.push_back(false);
            if (Status set = set_material(*slot, glow, pipeline::kNoMaterialTexture); !set) {
                return set;
            }
        }
        return cy::ok();
    }

    /// The dome, unit-sized round the origin, seen from inside: one part a band, and the sun's
    /// disc a cap round the direction its light comes from.
    [[nodiscard]] Status add_sky(Streams& streams) noexcept {
        DrawMesh dome;
        dome.vertex_offset = static_cast<i32>(streams.positions.size());
        dome.low = Vec3{-1.0F, kSkyLowest, -1.0F};
        dome.high = Vec3{1.0F, 1.0F, 1.0F};
        const f32 step = (1.5707963F - kSkyLowest) / static_cast<f32>(kSkyBands);
        const auto point = [](f32 elevation, f32 azimuth) noexcept {
            return Vec3{std::cos(elevation) * std::cos(azimuth), std::sin(elevation),
                        std::cos(elevation) * std::sin(azimuth)};
        };
        u32 local = 0;
        for (u32 band = 0; band < kSkyBands; ++band) {
            const f32 low = kSkyLowest + (static_cast<f32>(band) * step);
            const f32 high = low + step;
            const u32 first = static_cast<u32>(streams.indices.size());
            for (u32 segment = 0; segment < kSkySegments; ++segment) {
                const f32 a0 =
                    6.2831853F * static_cast<f32>(segment) / static_cast<f32>(kSkySegments);
                const f32 a1 =
                    6.2831853F * static_cast<f32>(segment + 1U) / static_cast<f32>(kSkySegments);
                const Vec3 corners[4] = {point(low, a0), point(low, a1), point(high, a1),
                                         point(high, a0)};
                for (const Vec3& corner : corners) {
                    streams.vertex(corner, corner * -1.0F, Vec2{0.0F, 0.0F});
                }
                // Wound to face the eye inside: clockwise seen from outside.
                streams.indices.insert(streams.indices.end(), {local, local + 1U, local + 2U, local,
                                                               local + 2U, local + 3U});
                local += 4U;
            }
            dome.parts.push_back(DrawPart{first, static_cast<u32>(streams.indices.size()) - first,
                                          first_sky_material + band, false});
        }
        // The sun's disc, a little inside the dome so it is drawn over it.
        const Vec3 toward = cy::normalize(sun_travel * -1.0F);
        const Vec3 side = any_tangent(toward);
        const Vec3 up = cy::cross(toward, side);
        const u32 first = static_cast<u32>(streams.indices.size());
        const u32 centre = local;
        streams.vertex(toward * 0.99F, toward * -1.0F, Vec2{0.0F, 0.0F});
        ++local;
        constexpr u32 kRim = 16;
        for (u32 rim = 0; rim < kRim; ++rim) {
            const f32 angle = 6.2831853F * static_cast<f32>(rim) / static_cast<f32>(kRim);
            const Vec3 at = cy::normalize(toward + (side * (std::cos(angle) * kSunDisc)) +
                                          (up * (std::sin(angle) * kSunDisc))) *
                            0.99F;
            streams.vertex(at, toward * -1.0F, Vec2{0.0F, 0.0F});
        }
        for (u32 rim = 0; rim < kRim; ++rim) {
            streams.indices.insert(streams.indices.end(),
                                   {centre, centre + 1U + ((rim + 1U) % kRim), centre + 1U + rim});
        }
        dome.parts.push_back(DrawPart{first, static_cast<u32>(streams.indices.size()) - first,
                                      first_sky_material + kSkyBands, false});
        meshes.push_back(std::move(dome));
        sky = static_cast<u32>(instances.size());
        return add_instance(static_cast<u32>(meshes.size() - 1U), Mat4::identity(),
                            Vec3{1.0F, 1.0F, 1.0F});
    }

    /// The frame's slot for the level's material `name`.
    [[nodiscard]] cy::Expected<u32, cy::Error> material_named(const char* name) const noexcept {
        const u32 found = layout->material(name);
        if (found == map::kNoMaterial) {
            return cy::fail(cy::ErrorCode::NotFound,
                            "the level declares no material the frame names");
        }
        return found;
    }

    /// The draws of a mesh's parts `first` to `end`. A plant's casters have identities of their
    /// own, past its parts', so that neither they nor the draws on screen break the other's runs.
    void add_surfaces(Instance& instance, u32 first, u32 end, u32 fade, u32 set_flags = 0) {
        const DrawMesh& mesh = meshes[instance.mesh];
        for (u32 part = first; part < end; ++part) {
            rendering::DrawSurface surface;
            surface.material = material_slots[mesh.parts[part].material];
            surface.mesh = mesh.plant() ? mesh.first_identity + part : instance.mesh;
            if (mesh.plant() && set_flags != 0U) {
                surface.mesh += static_cast<u32>(mesh.parts.size());
            }
            surface.set_flags = set_flags;
            surface.surface = part;
            surface.parameter_offset = fade;
            surface.blend = mesh.parts[part].translucent ? cy::render::BlendMode::Translucent
                                                         : cy::render::BlendMode::Opaque;
            instance.surfaces.push_back(surface);
        }
    }

    [[nodiscard]] Status add_instance(u32 mesh, const Mat4& world, Vec3 tint) noexcept {
        Instance instance;
        instance.mesh = mesh;
        instance.world = world;
        instance.tint = tint;
        if (!meshes[mesh].plant()) {
            add_surfaces(instance, 0, static_cast<u32>(meshes[mesh].parts.size()), 0);
        }
        rendering::SpatialEntry entry;
        entry.bounds = transform_box(world, meshes[mesh].low, meshes[mesh].high);
        entry.stable_id = 5000U + instances.size();
        instance.bounds = padded(entry.bounds);
        entry.gpu_slot = static_cast<u32>(instances.size());
        entry.radius = cy::length(entry.bounds.max - entry.bounds.min) * 0.5F;
        cy::Expected<u32, cy::Error> slot = index.insert(entry);
        if (!slot) {
            return cy::make_unexpected(slot.error());
        }
        instance.index_slot = *slot;
        instances.push_back(std::move(instance));
        return cy::ok();
    }

    /// Every mesh of `library`, each a `DrawMesh`, in the library's order.
    void add_library(Streams& streams, const map::MeshLibrary& library) {
        const auto vertex_base = static_cast<i32>(streams.positions.size());
        const auto index_base = static_cast<u32>(streams.indices.size());
        for (usize vertex = 0; vertex < library.positions.size(); ++vertex) {
            streams.vertex(library.positions[vertex], library.normals[vertex], library.uvs[vertex]);
        }
        streams.indices.insert(streams.indices.end(), library.indices.begin(),
                               library.indices.end());
        for (const map::MeshRange& range : library.meshes) {
            DrawMesh mesh;
            mesh.vertex_offset = vertex_base + static_cast<i32>(range.first_vertex);
            for (u32 part = range.first_part; part < range.first_part + range.part_count; ++part) {
                const map::MeshPart& source = library.parts[part];
                mesh.parts.push_back(DrawPart{source.first_index + index_base, source.index_count,
                                              source.material,
                                              material_translucent[source.material], false,
                                              material_meets_ground[source.material]});
            }
            mesh.low = range.min;
            mesh.high = range.max;
            meshes.push_back(std::move(mesh));
        }
    }

    /// The scatter that is not a plant, merged a 32 m square, a species and a tint at a time: one
    /// draw a material.
    [[nodiscard]] Status add_foliage(Streams& streams, const map::MapContent& content,
                                     u32 kit) noexcept {
        const map::FoliageData& scatter = content.foliage;
        const map::MeshLibrary& library = content.props;
        const auto squares = static_cast<u32>(std::ceil(content.layout.size / kBatchMetres));
        for (u32 square = 0; square < squares * squares; ++square) {
            const u32 column = square % squares;
            const u32 row = square / squares;
            const f32 min_x = content.layout.origin_x + (static_cast<f32>(column) * kBatchMetres);
            const f32 min_z = content.layout.origin_z + (static_cast<f32>(row) * kBatchMetres);
            const Vec3 origin{min_x + (kBatchMetres * 0.5F), 0.0F, min_z + (kBatchMetres * 0.5F)};
            for (u32 species = 0; species < scatter.species.size(); ++species) {
                if (drawn_as_plant(scatter.species[species].name)) {
                    continue;
                }
                const map::MeshRange& range = library.meshes[scatter.species[species].mesh];
                for (u32 bucket = 0; bucket < kTintBuckets; ++bucket) {
                    DrawMesh batch;
                    batch.vertex_offset = static_cast<i32>(streams.positions.size());
                    batch.low = Vec3{1e9F, 1e9F, 1e9F};
                    batch.high = Vec3{-1e9F, -1e9F, -1e9F};
                    std::vector<std::vector<u32>> part_indices(range.part_count);
                    u32 local = 0;
                    for (const map::FoliagePlant& plant : scatter.plants) {
                        if (plant.species != species ||
                            (static_cast<u32>(plant.variation) % kTintBuckets) != bucket ||
                            plant.position.x < min_x || plant.position.x >= min_x + kBatchMetres ||
                            plant.position.z < min_z || plant.position.z >= min_z + kBatchMetres) {
                            continue;
                        }
                        const Vec3 at{plant.position.x - origin.x, plant.position.y,
                                      plant.position.z - origin.z};
                        const Mat4 place =
                            Mat4::from_translation(at) * tilt_matrix(plant.tilt_x, plant.tilt_z) *
                            yaw_matrix(plant.yaw) *
                            Mat4::from_scale(Vec3{plant.scale, plant.scale, plant.scale});
                        for (u32 vertex = 0; vertex < range.vertex_count; ++vertex) {
                            const u32 from = range.first_vertex + vertex;
                            const Vec3 p = apply_point(place, library.positions[from]);
                            streams.vertex(p, apply_direction(place, library.normals[from]),
                                           library.uvs[from]);
                            batch.low = cy::cwise_min(batch.low, p);
                            batch.high = cy::cwise_max(batch.high, p);
                        }
                        for (u32 part = 0; part < range.part_count; ++part) {
                            const map::MeshPart& source = library.parts[range.first_part + part];
                            for (u32 corner = 0; corner < source.index_count; ++corner) {
                                part_indices[part].push_back(
                                    local + library.indices[source.first_index + corner]);
                            }
                        }
                        local += range.vertex_count;
                    }
                    if (local == 0) {
                        continue;
                    }
                    for (u32 part = 0; part < range.part_count; ++part) {
                        const map::MeshPart& source = library.parts[range.first_part + part];
                        batch.parts.push_back(DrawPart{static_cast<u32>(streams.indices.size()),
                                                       static_cast<u32>(part_indices[part].size()),
                                                       source.material,
                                                       material_translucent[source.material], false,
                                                       material_meets_ground[source.material]});
                        streams.indices.insert(streams.indices.end(), part_indices[part].begin(),
                                               part_indices[part].end());
                    }
                    const map::FoliageSpecies& kind = scatter.species[species];
                    const f32 t =
                        (static_cast<f32>(bucket) + 0.5F) / static_cast<f32>(kTintBuckets);
                    meshes.push_back(std::move(batch));
                    if (Status placed = add_instance(
                            static_cast<u32>(meshes.size() - 1U), Mat4::from_translation(origin),
                            kind.tint_a + ((kind.tint_b - kind.tint_a) * t));
                        !placed) {
                        return placed;
                    }
                }
            }
        }
        (void)kit;
        return cy::ok();
    }

    /// One shape of a species, all its levels one mesh.
    [[nodiscard]] DrawMesh plant_mesh(Streams& streams, const plants::Species& species,
                                      const plants::Shape& shape, u32 first_material,
                                      i32 vertex_offset) {
        DrawMesh mesh;
        mesh.vertex_offset = vertex_offset;
        mesh.low = Vec3{1e9F, 1e9F, 1e9F};
        mesh.high = Vec3{-1e9F, -1e9F, -1e9F};
        for (usize level = 0; level < shape.levels.size(); ++level) {
            const plants::Level& from = shape.levels[level];
            cy::render::MeshLod lod;
            lod.first_surface = static_cast<u32>(mesh.parts.size());
            lod.surface_count = static_cast<u32>(from.parts.size());
            lod.screen_coverage_threshold = level + 1U < shape.levels.size()
                                                ? level_coverage(level, shape.levels.size())
                                                : 0.0F;
            lod.triangle_count = from.triangles();
            mesh.level_parts.push_back(lod.first_surface);
            mesh.chain.push_back(lod);
            for (const plants::Part& part : from.parts) {
                mesh.parts.push_back(DrawPart{static_cast<u32>(streams.indices.size()),
                                              part.index_count, first_material + part.material,
                                              false, species.materials[part.material].leaf});
                for (u32 corner = 0; corner < part.index_count; ++corner) {
                    const u32 vertex = species.indices[part.first_index + corner];
                    streams.indices.push_back(vertex);
                    mesh.low = cy::cwise_min(mesh.low, species.vertices[vertex].position);
                    mesh.high = cy::cwise_max(mesh.high, species.vertices[vertex].position);
                }
            }
        }
        mesh.level_parts.push_back(static_cast<u32>(mesh.parts.size()));
        mesh.first_identity = next_plant_identity;
        next_plant_identity += 2U * static_cast<u32>(mesh.parts.size());
        return mesh;
    }

    /// A short chain — a fern's — goes from its finest straight to its card.
    [[nodiscard]] static f32 level_coverage(usize level, usize levels) noexcept {
        const usize last = std::size(kLevelCoverage) - 1U;
        return kLevelCoverage[std::min(level + (std::size(kLevelCoverage) + 1U - levels), last)];
    }

    /// Whether the level's species `name` is drawn as one of the cooked plants.
    [[nodiscard]] bool drawn_as_plant(const std::string& name) const noexcept {
        const PlantKind* kind = plant_kind(name);
        return kind != nullptr && plant_set.find(kind->plant) != nullptr;
    }

    /// The trees and bushes, an instance each so that each has its own level and its own sway.
    [[nodiscard]] Status add_plants(Streams& streams, const map::FoliageData& level) noexcept {
        for (u32 which = 0; which < level.species.size(); ++which) {
            const map::FoliageSpecies& kind = level.species[which];
            if (!drawn_as_plant(kind.name)) {
                continue;
            }
            const PlantKind* drawn = plant_kind(kind.name);
            const plants::Species& species = *plant_set.find(drawn->plant);
            const auto vertex_offset = static_cast<i32>(streams.positions.size());
            for (const plants::Vertex& vertex : species.vertices) {
                streams.vertex(vertex);
            }
            const auto first_mesh = static_cast<u32>(meshes.size());
            for (const plants::Shape& shape : species.shapes) {
                meshes.push_back(plant_mesh(streams, species, shape,
                                            first_plant_material[drawn - kPlantKinds],
                                            vertex_offset));
            }
            for (const map::FoliagePlant& plant : level.plants) {
                if (plant.species != which) {
                    continue;
                }
                const u32 shape = plant.variation % static_cast<u32>(species.shapes.size());
                const f32 shade = static_cast<f32>(plant.variation) / 255.0F;
                const Mat4 world = Mat4::from_translation(plant.position) *
                                   tilt_matrix(plant.tilt_x, plant.tilt_z) * yaw_matrix(plant.yaw) *
                                   Mat4::from_scale(Vec3{plant.scale, plant.scale, plant.scale});
                if (Status placed =
                        add_instance(first_mesh + shape, world,
                                     kind.tint_a + ((kind.tint_b - kind.tint_a) * shade));
                    !placed) {
                    return placed;
                }
                instances.back().wind_phase = foliage::instance_phase(plant.yaw);
            }
        }
        return cy::ok();
    }

    /// The courtyard's pieces: a box each, its UVs a metre a repeat on every face, turned by its
    /// slope, in the world already.
    [[nodiscard]] Status add_pieces(Streams& streams) noexcept {
        for (const LevelPiece& piece : level_pieces()) {
            if (piece.material[0] == '\0') {
                continue;
            }
            const cy::Expected<u32, cy::Error> material = material_named(piece.material);
            if (!material) {
                return cy::make_unexpected(material.error());
            }
            const cy::Expected<u32, cy::Error> sides =
                piece.sides[0] == '\0' ? material : material_named(piece.sides);
            if (!sides) {
                return cy::make_unexpected(sides.error());
            }
            const Mat4 place =
                Mat4::from_translation(piece.centre) *
                Mat4::from_quat(cy::Quat::from_axis_angle(Vec3{0.0F, 0.0F, 1.0F}, piece.roll));
            DrawMesh mesh;
            mesh.vertex_offset = static_cast<i32>(streams.positions.size());
            mesh.low = Vec3{1e9F, 1e9F, 1e9F};
            mesh.high = Vec3{-1e9F, -1e9F, -1e9F};
            const Vec3 h = piece.half;
            // Each face: its normal, and its two in-plane axes with their half lengths. The top and
            // bottom first: a piece may be built of one stone and floored with another.
            const struct {
                Vec3 normal;
                Vec3 u;
                Vec3 v;
                f32 hu{};
                f32 hv{};
                f32 hn{};
            } faces[] = {
                {Vec3{0, 1, 0}, Vec3{1, 0, 0}, Vec3{0, 0, -1}, h.x, h.z, h.y},
                {Vec3{0, -1, 0}, Vec3{1, 0, 0}, Vec3{0, 0, 1}, h.x, h.z, h.y},
                {Vec3{1, 0, 0}, Vec3{0, 0, -1}, Vec3{0, 1, 0}, h.z, h.y, h.x},
                {Vec3{-1, 0, 0}, Vec3{0, 0, 1}, Vec3{0, 1, 0}, h.z, h.y, h.x},
                {Vec3{0, 0, 1}, Vec3{1, 0, 0}, Vec3{0, 1, 0}, h.x, h.y, h.z},
                {Vec3{0, 0, -1}, Vec3{-1, 0, 0}, Vec3{0, 1, 0}, h.x, h.y, h.z},
            };
            const auto first_index = static_cast<u32>(streams.indices.size());
            constexpr u32 kLevelIndices = 12;  // The two level faces' triangles.
            u32 local = 0;
            for (const auto& face : faces) {
                const Vec3 normal = apply_direction(place, face.normal);
                for (u32 corner = 0; corner < 4U; ++corner) {
                    const f32 su = (corner == 1U || corner == 2U) ? 1.0F : -1.0F;
                    const f32 sv = corner >= 2U ? 1.0F : -1.0F;
                    const Vec3 model = (face.normal * face.hn) + (face.u * (su * face.hu)) +
                                       (face.v * (sv * face.hv));
                    const Vec3 world = apply_point(place, model);
                    // A metre of stone a repeat, measured on the face itself.
                    const Vec2 uv{(su * face.hu) * 0.5F, (sv * face.hv) * 0.5F};
                    streams.vertex(world, normal, uv);
                    mesh.low = cy::cwise_min(mesh.low, world);
                    mesh.high = cy::cwise_max(mesh.high, world);
                }
                streams.indices.insert(streams.indices.end(), {local, local + 1U, local + 2U, local,
                                                               local + 2U, local + 3U});
                local += 4U;
            }
            mesh.parts.push_back(DrawPart{first_index, kLevelIndices, *material, false});
            mesh.parts.push_back(
                DrawPart{first_index + kLevelIndices,
                         static_cast<u32>(streams.indices.size()) - first_index - kLevelIndices,
                         *sides, false});
            meshes.push_back(std::move(mesh));
            if (Status placed = add_instance(static_cast<u32>(meshes.size() - 1U), Mat4::identity(),
                                             Vec3{1.0F, 1.0F, 1.0F});
                !placed) {
                return placed;
            }
        }
        return cy::ok();
    }

    /// The hero's pictures made resident, and its material: the one surface in the level whose
    /// normal, roughness, metalness and glow are painted rather than one number each.
    [[nodiscard]] Status create_hero_material() noexcept {
        constexpr const char* kNames[kHeroPictures] = {"hero albedo", "hero normal", "hero orm",
                                                       "hero emission"};
        std::vector<pipeline::TextureUpload> uploads;
        for (u32 which = 0; which < kHeroPictures; ++which) {
            const map::TextureData& picture = hero_look.pictures[which];
            cy::render::TextureRecord record;
            record.name = cy::Name::intern(kNames[which]);
            record.format = picture.srgb ? cy::render::TextureFormat::Rgba8Srgb
                                         : cy::render::TextureFormat::Rgba8Unorm;
            record.usage_class = cy::render::TextureUsageClass::Color;
            record.width = picture.width;
            record.height = picture.height;
            record.mip_levels = static_cast<u8>(picture.mips);
            cy::Expected<cy::render::TextureHandle, cy::Error> handle =
                server.create_texture(record);
            if (!handle) {
                return cy::make_unexpected(handle.error());
            }
            uploads.push_back(pipeline::TextureUpload{
                *handle, cy::Span<const u8>(picture.pixels.data(), picture.pixels.size())});
        }
        if (Status uploaded = textures.upload(
                server, cy::Span<const pipeline::TextureUpload>(uploads.data(), uploads.size()));
            !uploaded) {
            return uploaded;
        }
        resident.resize(textures.resident());
        (void)textures.slots(
            cy::Span<pipeline::MaterialTextureSlot>(resident.data(), resident.size()));

        cy::Expected<u32, cy::Error> slot = assembly.materials().allocate();
        if (!slot) {
            return cy::make_unexpected(slot.error());
        }
        hero_material = static_cast<u32>(material_slots.size());
        material_slots.push_back(*slot);
        material_translucent.push_back(false);
        // The pictures hold the numbers; the factors leave them as they are.
        map::MapMaterial armour;
        armour.base_colour = Vec3{1.0F, 1.0F, 1.0F};
        armour.roughness = 1.0F;
        armour.metallic = 1.0F;
        armour.emission = Vec3{kVisorGlow, kVisorGlow, kVisorGlow};
        if (Status set = set_material(*slot, armour, textures.slot_of(uploads[kAlbedo].texture));
            !set) {
            return set;
        }
        return set_hero_maps(*slot, uploads);
    }

    /// The maps besides the base colour.
    [[nodiscard]] Status set_hero_maps(u32 slot,
                                       const std::vector<pipeline::TextureUpload>& pictures) {
        const rendering::StandardParameters ids;
        const std::pair<rendering::ParameterId, HeroPicture> maps[] = {
            {ids.normal_texture, kNormal},
            {ids.orm_texture, kOrm},
            {ids.emission_texture, kEmission}};
        for (const auto& [id, picture] : maps) {
            if (Status set = assembly.materials().set_texture(
                    program, slot, id, textures.slot_of(pictures[picture].texture));
                !set) {
                return set;
            }
        }
        return cy::ok();
    }

    /// The hero: its UVs and indices in the frame's streams, its positions and frames the skinning
    /// pass's own.
    [[nodiscard]] Status add_hero(Streams& streams) noexcept {
        const HeroMesh& mesh = hero_look.mesh;
        hero_uv_base = static_cast<i32>(streams.positions.size());
        std::vector<Vec3> bind;
        std::vector<cy::render::PackedNormalTangent> frames;
        std::vector<cy::render::geometry::GpuSkinInfluence> influences;
        for (const HeroVertex& vertex : mesh.vertices) {
            streams.vertex(vertex.position, vertex.normal, vertex.uv);
            bind.push_back(vertex.position);
            frames.push_back(
                cy::render::pack_normal_tangent(vertex.normal, any_tangent(vertex.normal), 1.0F));
            influences.push_back(
                cy::render::geometry::skin_influence(vertex.joints, vertex.weights));
        }
        const auto first_index = static_cast<u32>(streams.indices.size());
        streams.indices.insert(streams.indices.end(), mesh.indices.begin(), mesh.indices.end());
        DrawMesh figure;
        figure.parts.push_back(
            DrawPart{first_index, static_cast<u32>(mesh.indices.size()), hero_material, false});
        // A posed hero stays inside this box round its feet.
        figure.low = Vec3{-1.0F, -0.5F, -1.0F};
        figure.high = Vec3{1.0F, 2.3F, 1.0F};
        meshes.push_back(figure);

        const auto vertices = static_cast<u32>(mesh.vertices.size());
        rendering::skinning::SkinnedSceneDescription description;
        description.max_mesh_vertices = vertices;
        description.max_instance_vertices = vertices;
        description.max_pose_matrices = mesh.joint_count * 2U;
        description.max_meshes = 1;
        description.max_instances = 1;
        if (Status made = skins.create(*device, description); !made) {
            return made;
        }
        rendering::skinning::SkinnedMeshDescription skinned;
        skinned.positions = cy::Span<const Vec3>(bind.data(), bind.size());
        skinned.frames =
            cy::Span<const cy::render::PackedNormalTangent>(frames.data(), frames.size());
        skinned.influences = cy::Span<const cy::render::geometry::GpuSkinInfluence>(
            influences.data(), influences.size());
        skinned.bone_count = mesh.joint_count;
        cy::Expected<rendering::skinning::SkinnedMeshId, cy::Error> added = skins.add_mesh(skinned);
        if (!added) {
            return cy::make_unexpected(added.error());
        }
        hero = static_cast<u32>(instances.size());
        if (Status placed = add_instance(static_cast<u32>(meshes.size() - 1U), Mat4::identity(),
                                         Vec3{1.0F, 1.0F, 1.0F});
            !placed) {
            return placed;
        }
        cy::Expected<rendering::skinning::SkinnedInstance, cy::Error> instance =
            skins.add_instance(*added);
        if (!instance) {
            return cy::make_unexpected(instance.error());
        }
        instances.back().skinned = *instance;
        pose.assign(mesh.joint_count, Mat4::identity());
        return cy::ok();
    }

    [[nodiscard]] Status create_geometry(const map::MapContent& content) noexcept {
        Streams streams;
        // The ground, then the kit: mesh 0.. is the terrain and the kit follows in its own order.
        add_library(streams, content.ground);
        const auto kit = static_cast<u32>(meshes.size());
        add_library(streams, content.props);
        for (u32 mesh = 0; mesh < kit; ++mesh) {
            if (Status placed = add_instance(mesh, Mat4::identity(), Vec3{1.0F, 1.0F, 1.0F});
                !placed) {
                return placed;
            }
        }
        for (const map::Placement& placement : content.layout.placements) {
            if (Status placed = add_instance(
                    kit + placement.mesh,
                    placement_matrix(placement.position, placement.yaw, placement.scale),
                    placement.tint);
                !placed) {
                return placed;
            }
        }
        if (Status planted = add_foliage(streams, content, kit); !planted) {
            return planted;
        }
        if (Status planted = add_plants(streams, content.foliage); !planted) {
            return planted;
        }
        if (Status built = add_pieces(streams); !built) {
            return built;
        }
        if (!clouds) {
            if (Status built = add_sky(streams); !built) {
                return built;
            }
        }
        if (Status built = add_hero(streams); !built) {
            return built;
        }
        if (Status made = upload_buffer("level positions", streams.positions.data(),
                                        streams.positions.size() * sizeof(Vec3),
                                        rhi::BufferUsage::Vertex, positions);
            !made) {
            return made;
        }
        if (Status made = upload_buffer("level normals", streams.normals.data(),
                                        streams.normals.size() * sizeof(u16),
                                        rhi::BufferUsage::Vertex, normals);
            !made) {
            return made;
        }
        if (Status made =
                upload_buffer("level uvs", streams.uvs.data(), streams.uvs.size() * sizeof(Vec2),
                              rhi::BufferUsage::Vertex, uvs);
            !made) {
            return made;
        }
        if (Status made = upload_buffer("level places", streams.places.data(),
                                        streams.places.size() * sizeof(Vec2),
                                        rhi::BufferUsage::Vertex, places);
            !made) {
            return made;
        }
        if (Status made = upload_buffer("level indices", streams.indices.data(),
                                        streams.indices.size() * sizeof(u32),
                                        rhi::BufferUsage::Index, indices);
            !made) {
            return made;
        }
        report.triangles = static_cast<u32>(streams.indices.size() / 3U);
        report.plants = static_cast<u32>(content.foliage.plants.size());
        report.instances = static_cast<u32>(instances.size());
        rows.resize(instances.size());

        pipeline::GeometrySource source;
        source.streams[pipeline::kPositionStream] = positions;
        source.streams[pipeline::kNormalStream] = normals;
        source.streams[pipeline::kUvStream] = uvs;
        source.lightmap_uvs = places;
        source.geometry = &State::geometry;
        source.user = this;
        recorder.set_geometry(source);
        recorder.set_draw_pipeline(&State::draw_pipeline, this);
        return cy::ok();
    }

    [[nodiscard]] Status create_texture(const char* name, rhi::Format format, u32 width, u32 height,
                                        rhi::TextureUsage usage,
                                        rhi::TextureHandle& out) const noexcept {
        rhi::TextureDescription description;
        description.name = name;
        description.format = format;
        description.extent = rhi::Extent3D{width, height, 1};
        description.usage = usage;
        cy::Expected<rhi::TextureHandle, cy::Error> made = device->create_texture(description);
        if (!made) {
            return cy::make_unexpected(made.error());
        }
        out = *made;
        return cy::ok();
    }

    [[nodiscard]] Status create_targets() noexcept {
        rhi::BufferDescription host_copy;
        host_copy.name = "third-person readback";
        host_copy.size = u64{options.width} * options.height * 4U;
        host_copy.usage = rhi::BufferUsage::TransferDestination;
        host_copy.memory = rhi::MemoryUse::Readback;
        cy::Expected<rhi::BufferHandle, cy::Error> buffer = device->create_buffer(host_copy);
        if (!buffer) {
            return cy::make_unexpected(buffer.error());
        }
        readback = *buffer;
        if (Status made =
                create_texture("third-person output", kOutputFormat, options.width, options.height,
                               rhi::TextureUsage::ColorAttachment |
                                   rhi::TextureUsage::TransferSource | rhi::TextureUsage::Sampled,
                               output);
            !made) {
            return made;
        }
        if (!options.shadows) {
            return cy::ok();
        }
        if (Status made = create_texture(
                "third-person shadow map", rhi::Format::R32Sfloat, kShadowExtent, kShadowExtent,
                rhi::TextureUsage::ColorAttachment | rhi::TextureUsage::Sampled, shadow_color);
            !made) {
            return made;
        }
        if (Status made = create_texture("third-person shadow depth", rhi::Format::D32Sfloat,
                                         kShadowExtent, kShadowExtent,
                                         rhi::TextureUsage::DepthStencilAttachment, shadow_depth);
            !made) {
            return made;
        }
        rhi::TextureViewDescription view_description;
        view_description.texture = shadow_color;
        cy::Expected<rhi::TextureViewHandle, cy::Error> made_view =
            device->create_texture_view(view_description);
        if (!made_view) {
            return cy::make_unexpected(made_view.error());
        }
        shadow_view = *made_view;
        return cy::ok();
    }

    // --- The frame's lookups
    // -------------------------------------------------------------------------

    /// A plant on screen at the level it covers the screen for, and in the sun's map at one
    /// coarser: a texel of the map is wider than what the two levels differ by.
    void plant_surfaces(Instance& instance, const DrawMesh& mesh, f32 coverage, bool on_screen,
                        bool casts) {
        rendering::LodSettings settings;
        settings.cross_fade_band = kLevelFadeBand;
        const foliage::LevelChoice choice = foliage::choose_levels(
            cy::Span<const cy::render::MeshLod>(mesh.chain.data(), mesh.chain.size()), coverage,
            settings, instance.level);
        instance.surfaces.clear();
        for (u32 draw = 0; on_screen && draw < choice.count; ++draw) {
            const foliage::LevelDraw& level = choice.draws[draw];
            add_surfaces(instance, mesh.level_parts[level.level],
                         mesh.level_parts[level.level + 1U], level.fade);
        }
        for (rendering::DrawSurface& surface : instance.surfaces) {
            surface.clear_flags = cy::render::kInstanceCastsShadow;
        }
        // One level coarser casts the same shadow, and fades with the level on screen.
        const u32 last = static_cast<u32>(mesh.chain.size()) - 1U;
        for (u32 draw = 0; casts && draw < choice.count; ++draw) {
            const u32 level = std::min(choice.draws[draw].level + 1U, last);
            add_surfaces(instance, mesh.level_parts[level], mesh.level_parts[level + 1U],
                         choice.draws[draw].fade, cy::render::kInstanceShadowOnly);
        }
    }

    static cy::Span<const rendering::DrawSurface> surfaces(
        const rendering::VisibleInstance& visible, void* user) noexcept {
        auto* self = static_cast<State*>(user);
        if (visible.gpu_slot >= self->instances.size()) {
            return {};
        }
        Instance& instance = self->instances[visible.gpu_slot];
        const DrawMesh& mesh = self->meshes[instance.mesh];
        const bool seen = self->seen.intersects(instance.bounds);
        const bool casts = self->options.shadows && self->lit.intersects(instance.bounds);
        if (mesh.plant()) {
            self->plant_surfaces(instance, mesh, visible.coverage, seen, casts);
        } else {
            for (rendering::DrawSurface& surface : instance.surfaces) {
                surface.set_flags = seen ? 0U : u32{cy::render::kInstanceShadowOnly};
                surface.clear_flags = casts ? 0U : u32{cy::render::kInstanceCastsShadow};
            }
        }
        if (!seen && !casts) {
            return {};
        }
        return {instance.surfaces.data(), instance.surfaces.size()};
    }

    /// The layered ground's pipeline for the terrain — the first instance placed — and its standing
    /// one for a part that meets it, a plant's for a plant, and the frame's own for everything
    /// else.
    static bool draw_pipeline(pipeline::FramePipelineKind kind, const cy::render::DrawItem& item,
                              const rendering::GpuDrawInstance& draw, void* user,
                              pipeline::DrawPipelineSelection& out) noexcept {
        const auto* self = static_cast<const State*>(user);
        if (draw.instance_slot == 0U) {
            if (kind != pipeline::FramePipelineKind::Opaque || !self->ground.ready()) {
                return false;
            }
            self->ground.select(out);
            return true;
        }
        const DrawMesh& mesh = self->meshes[self->instances[draw.instance_slot].mesh];
        if (mesh.parts[item.surface].meets_ground) {
            return kind == pipeline::FramePipelineKind::Opaque && self->ground.select_standing(out);
        }
        return mesh.plant() && self->plant_surface.select(kind, mesh.parts[item.surface].leaf, out);
    }

    /// The air for the frame `slot` records.
    void place_wind(u32 slot) noexcept {
        if (!plant_surface.ready()) {
            return;
        }
        foliage::WindFrame wind;
        const Breeze breeze = breeze_at(frame);
        wind.seconds = breeze.seconds;
        wind.wind = breeze.wind;
        plant_surface.place(slot, wind);
    }

    static bool geometry(const cy::render::DrawItem& item, const rendering::GpuDrawInstance& draw,
                         void* user, pipeline::DrawGeometry& out) noexcept {
        auto* self = static_cast<State*>(user);
        if (draw.instance_slot >= self->instances.size()) {
            return false;
        }
        const Instance& instance = self->instances[draw.instance_slot];
        const DrawMesh& mesh = self->meshes[instance.mesh];
        if (item.surface >= mesh.parts.size()) {
            return false;
        }
        const DrawPart& part = mesh.parts[item.surface];
        if (instance.skinned.valid()) {
            rendering::skinning::SkinnedDrawMesh skinned;
            skinned.indices = self->indices;
            skinned.wide_indices = true;
            skinned.index_count = part.index_count;
            skinned.first_index = part.first_index;
            skinned.static_vertex_offset = self->hero_uv_base;
            return rendering::skinning::skinned_draw_geometry(self->skins, instance.skinned,
                                                              skinned, out);
        }
        out.indices = self->indices;
        out.wide_indices = true;
        out.index_count = part.index_count;
        out.first_index = part.first_index;
        out.vertex_offset = mesh.vertex_offset;
        return true;
    }

    // --- One frame
    // -----------------------------------------------------------------------------------

    void set_camera(const ThirdPersonHost& from) noexcept {
        const f32 aspect = static_cast<f32>(options.width) / static_cast<f32>(options.height);
        eye = from.camera_position();
        forward = cy::normalize(from.camera_forward());
        fov = from.camera_fov();
        view = cy::look_at(eye, eye + forward, Vec3{0.0F, 1.0F, 0.0F});
        relative_view = cy::look_at(Vec3{0.0F, 0.0F, 0.0F}, forward, Vec3{0.0F, 1.0F, 0.0F});
        projection = cy::perspective_reversed_z(fov, aspect, kNear, kFar);
        // THE SUN'S MAP follows the hero: an orthographic box round it, camera-relative as the
        // frame's rows are.
        const Vec3 travel = cy::normalize(sun_travel);
        // It moves a whole texel at a time, or every shadow's edge would crawl as the hero walks.
        const Vec3 stands = from.drawn_hero().translation;
        const Vec3 across = cy::normalize(cy::cross(travel, Vec3{0.0F, 1.0F, 0.0F}));
        const Vec3 along = cy::cross(across, travel);
        constexpr f32 kTexel = kShadowRadius * 2.0F / static_cast<f32>(kShadowExtent);
        const auto past_texel = [&](Vec3 axis) {
            const f32 texels = cy::dot(stands, axis) / kTexel;
            return axis * ((texels - std::floor(texels)) * kTexel);
        };
        const Vec3 centre = stands - past_texel(across) - past_texel(along) - eye;
        const Vec3 light_eye = centre - (travel * (kShadowRadius * 2.5F));
        const Mat4 light_view = cy::look_at(light_eye, centre, Vec3{0.0F, 1.0F, 0.0F});
        const Mat4 light_projection =
            cy::orthographic_reversed_z(-kShadowRadius, kShadowRadius, -kShadowRadius,
                                        kShadowRadius, 0.5F, kShadowRadius * 5.0F);
        shadow_to_clip = light_projection * light_view;
        seen = cy::Frustum::from_view_projection(projection * view);
        lit =
            cy::Frustum::from_view_projection(shadow_to_clip * Mat4::from_translation(eye * -1.0F));
    }

    void place_rows() noexcept {
        for (usize slot = 0; slot < instances.size(); ++slot) {
            const Instance& instance = instances[slot];
            pipeline::InstanceTransform& row = rows[slot];
            for (u32 column = 0; column < 4U; ++column) {
                row.row0[column] = instance.world.at(0, column);
                row.row1[column] = instance.world.at(1, column);
                row.row2[column] = instance.world.at(2, column);
            }
            row.row0[3] -= eye.x;
            row.row1[3] -= eye.y;
            row.row2[3] -= eye.z;
            row.tint[0] = instance.tint.x;
            row.tint[1] = instance.tint.y;
            row.tint[2] = instance.tint.z;
            row.tint[3] = instance.wind_phase;
        }
    }

    [[nodiscard]] GrassView grass_view() const noexcept {
        GrassView grown;
        grown.eye = eye;
        grown.relative_to_clip = projection * relative_view;
        grown.fov_y_radians = fov;
        grown.render_height = render.height;
        grown.frame = frame;
        grown.hero_feet = hero_feet;
        return grown;
    }

    /// The host's fence: what of this frame needs no device, then the wait for the last one.
    [[nodiscard]] Status finish_last_frame() noexcept {
        set_camera(*host);
        frame = host->frames() + 1U;
        hero_feet = host->drawn_hero().translation;
        if (Status planned = grass.plan(grass_view()); !planned) {
            return planned;
        }
        return settle();
    }

    /// The sky round the eye: it has no parallax, whatever the camera does.
    [[nodiscard]] Status place_sky() noexcept {
        if (clouds) {
            return cy::ok();
        }
        Instance& dome = instances[sky];
        dome.world = Mat4::from_translation(eye) *
                     Mat4::from_scale(Vec3{kSkyRadius, kSkyRadius, kSkyRadius});
        const DrawMesh& mesh = meshes[dome.mesh];
        const Aabb box = transform_box(dome.world, mesh.low, mesh.high);
        dome.bounds = box;
        return index.update(dome.index_slot, box);
    }

    /// The hero where its node is, posed as the animation system published it.
    [[nodiscard]] Status place_hero(const ThirdPersonHost& from) noexcept {
        Instance& figure = instances[hero];
        figure.world = from.drawn_hero().to_matrix();
        hero_feet = from.drawn_hero().translation;
        const DrawMesh& mesh = meshes[figure.mesh];
        const Aabb box = transform_box(figure.world, mesh.low, mesh.high);
        figure.bounds = padded(box);
        if (Status moved = index.update(figure.index_slot, box); !moved) {
            return moved;
        }
        const cy::Span<const Mat4> published = from.hero_pose();
        if (published.size() == pose.size()) {
            std::ranges::copy(published, pose.begin());
        }
        if (Status uploaded = skins.upload_poses(cy::Span<const Mat4>(pose.data(), pose.size()), 0,
                                                 static_cast<u32>(pose.size()));
            !uploaded) {
            return uploaded;
        }
        return skins.set_pose(figure.skinned, 0);
    }

    /// The grass's expansion before the frame, and its blades read by the two passes that draw
    /// them.
    [[nodiscard]] Status declare_grass(rendering::assembly::FrameSinks& sinks) noexcept {
        if (!grass.on()) {
            return cy::ok();
        }
        if (Status prepared = grass.prepare(graph, device->frame_slot()); !prepared) {
            return prepared;
        }
        const cy::Span<const rendering::FrameResourceRead> reads = grass.renderer().reads();
        sinks.passes[static_cast<usize>(rendering::FramePassKind::DepthPrepass)].reads = reads;
        opaque_reads.insert(opaque_reads.end(), reads.begin(), reads.end());
        return cy::ok();
    }

    /// The grass is lit as the ground it stands on: by the record of any draw of the terrain's.
    void light_grass_as_ground() noexcept {
        const auto draws = assembly.draws().instances.span();
        for (u32 draw = 0; draw < draws.size() && grass.on(); ++draw) {
            if (draws[draw].instance_slot == 0U) {
                grass.renderer().set_receiver(draw);
                return;
            }
        }
    }

    [[nodiscard]] Status create_clouds() noexcept {
        if (!options.clouds || !CloudSky::supported(*device)) {
            return cy::ok();
        }
        clouds = std::make_unique<CloudSky>(*allocator);
        return clouds->create(*device, assembly.description().color_format);
    }

    [[nodiscard]] Status declare_clouds(rendering::assembly::FrameSinks& sinks) noexcept {
        if (!clouds) {
            return cy::ok();
        }
        SkyView from;
        from.eye = eye;
        from.forward = forward;
        from.to_sun = cy::normalize(sun_travel * -1.0F);
        from.fov_y = fov;
        from.aspect = static_cast<f32>(options.width) / static_cast<f32>(options.height);
        from.seconds = static_cast<f64>(frame) / 60.0;
        return clouds->declare(graph, assembly, from, sinks);
    }

    [[nodiscard]] Status before_assemble(rendering::assembly::AssemblyView& assembly_view,
                                         rendering::assembly::FrameSinks& sinks) noexcept {
        if (Status declared = skins.declare(graph, frame); !declared) {
            return declared;
        }
        opaque_reads.clear();
        const cy::Span<const rendering::ResourceId> reads = skins.vertex_reads();
        for (const rendering::FramePassKind kind :
             {rendering::FramePassKind::DepthPrepass, rendering::FramePassKind::Shadow,
              rendering::FramePassKind::Opaque, rendering::FramePassKind::Transparent}) {
            sinks.passes[static_cast<usize>(kind)].vertex_reads = reads;
        }
        if (options.shadows) {
            rendering::TextureRequest request;
            request.name = "third-person shadow map";
            request.format = rhi::Format::R32Sfloat;
            request.width = kShadowExtent;
            request.height = kShadowExtent;
            assembly_view.shadow_color =
                graph.import_texture(request, shadow_color, rhi::ImageUse::Undefined);
            request.name = "third-person shadow depth";
            request.format = rhi::Format::D32Sfloat;
            assembly_view.shadow_depth =
                graph.import_texture(request, shadow_depth, rhi::ImageUse::Undefined);
            recorder.set_shadow_targets(assembly_view.shadow_color, assembly_view.shadow_depth,
                                        kShadowExtent);
            const auto shadow = static_cast<usize>(rendering::FramePassKind::Shadow);
            sinks.passes[shadow] = recorder.sinks().passes[shadow];
            sinks.passes[shadow].vertex_reads = reads;
            opaque_reads.push_back(rendering::FrameResourceRead{assembly_view.shadow_color,
                                                                rhi::Access::FragmentSampledRead});
        }
        if (Status grown = declare_grass(sinks); !grown) {
            return grown;
        }
        sinks.passes[static_cast<usize>(rendering::FramePassKind::Opaque)].reads =
            cy::Span<const rendering::FrameResourceRead>(opaque_reads.data(), opaque_reads.size());
        if (Status declared = declare_clouds(sinks); !declared) {
            return declared;
        }
        if (options.ambient_occlusion) {
            rendering::occlusion::GtaoView gtao;
            gtao.projection = projection;
            gtao.relative_to_view = relative_view;
            gtao.width = render.width;
            gtao.height = render.height;
            if (Status set = occlusion.set_view(gtao); !set) {
                return set;
            }
            assembly_view.ambient_occlusion = occlusion.import_target(graph);
            sinks.ambient_occlusion = occlusion.stage();
        }
        if (options.upscale) {
            sinks.temporal = upscale::stage_of(upscaler);
        }
        if (!options.gi) {
            return cy::ok();
        }
        gi_gpu::GpuGiFrameView gi_view;
        gi_view.eye = eye;
        gi_view.world_to_clip = projection * view;
        gi_view.projection = projection;
        gi_view.relative_to_view = relative_view;
        gi_gpu::GpuGiFrameTargets targets;
        if (Status prepared = gi.prepare(graph, gi_view, host->illumination().frame(), targets);
            !prepared) {
            return prepared;
        }
        assembly_view.screen_space_gi = targets.diffuse;
        assembly_view.screen_space_gi_specular = targets.specular;
        sinks.screen_space_gi = gi.stage();
        return cy::ok();
    }

    [[nodiscard]] Status before_upload(pipeline::FrameUpload& upload) noexcept {
        std::vector<pipeline::MaterialTextureSlot> slots = resident;
        if (options.ambient_occlusion) {
            rendering::occlusion::GtaoView gtao;
            gtao.projection = projection;
            gtao.relative_to_view = relative_view;
            gtao.width = render.width;
            gtao.height = render.height;
            gtao.jitter = Vec2{upload.view.temporal_jitter[0], upload.view.temporal_jitter[1]};
            if (Status set = occlusion.set_view(gtao); !set) {
                return set;
            }
            slots.push_back(pipeline::MaterialTextureSlot{kOcclusionSlot, occlusion.target_view()});
            rendering::occlusion::write_occlusion_control(
                kOcclusionSlot, occlusion.settings().shared, upload.view.occlusion_control);
        }
        if (options.shadows) {
            u32 sun = static_cast<u32>(upload.lights.size());
            for (usize light = 0; light < upload.lights.size(); ++light) {
                if (upload.lights[light].kind == rendering::kGpuLightDirectional) {
                    sun = static_cast<u32>(light);
                }
            }
            for (u32 row = 0; row < 4U; ++row) {
                for (u32 column = 0; column < 4U; ++column) {
                    upload.view.shadow_to_clip[(row * 4U) + column] =
                        shadow_to_clip.at(row, column);
                }
            }
            upload.view.shadow_control[0] = kShadowSlot;
            upload.view.shadow_control[1] = sun;
            upload.view.shadow_control[2] = kShadowExtent;
            upload.view.shadow_control[3] = 1U;
            rendering::SoftShadowSettings soft;
            soft.quality = rendering::ShadowQuality::Ultra;
            soft.max_radius_texels = 6.0F;
            rendering::DirectionalShadowFootprint footprint;
            footprint.depth_range_metres = (kShadowRadius * 5.0F) - 0.5F;
            footprint.width_metres = kShadowRadius * 2.0F;
            footprint.extent = kShadowExtent;
            rendering::write_soft_shadow_words(
                pipeline::kSoftShadowPcss, pipeline::kNoMaterialTexture,
                rendering::make_pcss_shape(soft, footprint), upload.view.soft_shadow_control,
                upload.view.soft_shadow_shape);
            slots.push_back(pipeline::MaterialTextureSlot{kShadowSlot, shadow_view});
        }
        if (options.gi) {
            gi.set_jitter(Vec2{upload.view.temporal_jitter[0], upload.view.temporal_jitter[1]});
            slots.push_back(pipeline::MaterialTextureSlot{kGiDiffuseSlot, gi.diffuse_view()});
            slots.push_back(pipeline::MaterialTextureSlot{kGiSpecularSlot, gi.specular_view()});
            if (gi.composites()) {
                gi.write_control(kGiDiffuseSlot, kGiSpecularSlot, upload.view.gi_control);
            }
        }
        return bindings.set_material_textures(
            cy::Span<const pipeline::MaterialTextureSlot>(slots.data(), slots.size()));
    }

    struct Capture {
        rendering::ResourceId output = rendering::kInvalidResource;
        rhi::BufferHandle buffer;
        u32 width = 0;
        u32 height = 0;
    };
    Capture capture;

    static void record_capture(const rendering::PassContext& context, void* user) noexcept {
        auto* copy = static_cast<Capture*>(user);
        rhi::BufferTextureCopy region;
        region.texture_extent = rhi::Extent3D{copy->width, copy->height, 1};
        context.commands->copy_texture_to_buffer(
            context.executor->texture(copy->output), copy->buffer,
            cy::Span<const rhi::BufferTextureCopy>(&region, 1));
    }

    static void stamp_start(const rendering::PassContext& context, void* user) noexcept {
        const auto* self = static_cast<const State*>(user);
        self->device_clock.reset(*context.commands);
        self->device_clock.stamp(*context.commands, 0);
    }

    static void stamp_end(const rendering::PassContext& context, void* user) noexcept {
        auto* self = static_cast<State*>(user);
        self->device_clock.stamp(*context.commands, 1);
        self->device_clock.complete();
    }

    void log_passes() noexcept {
        rendering::PassCost times[rendering::PassClock::kMostPasses];
        const u32 count = pass_clock.read(times);
        char row[160];
        for (u32 pass = 0; pass < count; ++pass) {
            (void)std::snprintf(row, sizeof(row), "%llu,%s,%.4f\n",
                                static_cast<unsigned long long>(frame - 1U), times[pass].name,
                                times[pass].milliseconds);
            pass_rows += row;
        }
    }

    void write_pass_log() const noexcept {
        if (options.pass_log.empty()) {
            return;
        }
        std::FILE* file = std::fopen(options.pass_log.c_str(), "w");
        if (file == nullptr) {
            std::fprintf(stderr, "could not write %s\n", options.pass_log.c_str());
            return;
        }
        (void)std::fwrite(pass_rows.data(), 1, pass_rows.size(), file);
        (void)std::fclose(file);
    }

    [[nodiscard]] Status render_frame(bool read_back,
                                      rendering::assembly::AssemblyReport& out) noexcept {
        const auto began_at = std::chrono::steady_clock::now();
        cy::Expected<u32, cy::Error> began = device->begin_frame();
        if (!began) {
            return cy::make_unexpected(began.error());
        }
        const u32 slot = *began;
        place_wind(slot);
        if (ground.ready()) {
            ground.place(slot, layered::eye_from_corner(eye, static_cast<f64>(ground_corner.x),
                                                        static_cast<f64>(ground_corner.y)));
        }
        graph.reset();
        if (device_clock.created()) {
            device_clock.advance();
            graph.add_pass("third-person clock starts", rhi::QueueKind::Graphics)
                .side_effect()
                .record(&State::stamp_start, this);
        }
        rendering::assembly::AssemblyView frame_view;
        frame_view.fov_y_radians = fov;
        frame_view.view = view;
        frame_view.projection = projection;
        // THE CULL LOOKS WIDER THAN THE PICTURE, so what stands just off screen still casts its
        // shadow into it: the shadow pass draws the opaque list the cull produced.
        const f32 aspect = static_cast<f32>(options.width) / static_cast<f32>(options.height);
        const Mat4 wide =
            cy::perspective_reversed_z(std::min(fov * 1.8F, 2.8F), aspect, kNear, kFar);
        frame_view.cull.frustum = cy::Frustum::from_view_projection(wide * view);
        frame_view.cull.camera_position = eye;
        frame_view.cull.camera_forward = forward;
        frame_view.cull.fov_y_radians = fov;
        frame_view.lights = lights.span();
        frame_view.sun_direction = cy::normalize(sun_travel * -1.0F);
        rendering::TextureRequest request;
        request.name = "third-person output";
        request.format = kOutputFormat;
        request.width = options.width;
        request.height = options.height;
        request.extra_usage = rhi::TextureUsage::TransferSource | rhi::TextureUsage::Sampled;
        frame_view.output = graph.import_texture(request, output, rhi::ImageUse::Undefined);

        if (Status bound = recorder.bind(assembly); !bound) {
            return bound;
        }
        rendering::assembly::FrameSinks sinks = recorder.sinks();
        sinks.surfaces = &State::surfaces;
        sinks.surfaces_user = this;
        if (Status hooked = before_assemble(frame_view, sinks); !hooked) {
            return hooked;
        }
        if (Status assembled = assembly.assemble(index, frame_view, sinks, graph, out);
            !assembled) {
            return assembled;
        }
        light_grass_as_ground();
        pipeline::GlobalsData globals;
        globals.exposure_stops = kExposureStops;
        pipeline::FrameUpload upload = pipeline::upload_for(
            assembly, out, projection * relative_view, relative_view,
            cy::Span<const pipeline::InstanceTransform>(rows.data(), rows.size()), globals,
            material_offsets);
        for (u32 word = 0; word < 4U; ++word) {
            upload.view.material_textures[word] = material_texture_offsets[word];
        }
        if (Status hooked = before_upload(upload); !hooked) {
            return hooked;
        }
        if (Status uploaded = bindings.upload(slot, upload); !uploaded) {
            return uploaded;
        }
        capture = Capture{assembly.resources().output, readback, options.width, options.height};
        if (read_back && capture.output != rendering::kInvalidResource) {
            rendering::BufferRequest capture_request;
            capture_request.name = "third-person capture";
            capture_request.size = u64{options.width} * options.height * 4U;
            capture_request.extra_usage = rhi::BufferUsage::TransferDestination;
            const rendering::ResourceId destination =
                graph.import_buffer(capture_request, readback);
            graph.add_pass("third-person capture", rhi::QueueKind::Graphics)
                .read(capture.output, rhi::Access::TransferRead)
                .write(destination, rhi::Access::TransferWrite)
                .record(&State::record_capture, &capture);
            graph.add_pass("third-person capture host", rhi::QueueKind::Graphics)
                .read(destination, rhi::Access::HostRead)
                .side_effect();
        }
        if (options.device != nullptr && capture.output != rendering::kInvalidResource) {
            // HANDED TO THE PRESENTER: the output left as a fragment shader samples it, which is
            // the use the play host imports it in.
            graph.add_pass("third-person hand off", rhi::QueueKind::Graphics)
                .read(capture.output, rhi::Access::FragmentSampledRead)
                .side_effect();
        }
        if (device_clock.created()) {
            graph.add_pass("third-person clock stops", rhi::QueueKind::Graphics)
                .read(capture.output, rhi::Access::FragmentSampledRead)
                .side_effect()
                .record(&State::stamp_end, this);
        }
        rendering::GraphExecutor executor(*allocator, *device);
        const auto submitted = std::chrono::steady_clock::now();
        last_assemble_ms = std::chrono::duration<f64, std::milli>(submitted - began_at).count();
        rendering::ExecuteOptions ordered;
        ordered.pass_clock = &pass_clock;
        Status executed = assembly.execute(executor, graph, out, ordered);
        last_record_ms = since_ms(submitted);
        if (executed && read_back) {
            executed = settle();
        }
        if (executed && read_back) {
            const auto* mapped = static_cast<const u32*>(device->buffer_mapped_pointer(readback));
            if (mapped == nullptr) {
                executed = cy::fail(cy::ErrorCode::Internal, "the readback is not mapped");
            } else {
                pixels.assign(mapped,
                              mapped + (static_cast<usize>(options.width) * options.height));
            }
        }
        const auto released = std::chrono::steady_clock::now();
        executor.release();
        Status ended = device->end_frame();
        last_release_ms = since_ms(released);
        if (!ended && executed) {
            return ended;
        }
        return executed;
    }

    [[nodiscard]] Status write_png(const std::string& path) noexcept {
        cy::render_test::Image image(cy::system_allocator(cy::MemoryDomain::Renderer));
        if (Status adopted =
                cy::render_test::adopt(image, cy::Span<const u32>(pixels.data(), pixels.size()),
                                       options.width, options.height);
            !adopted) {
            return adopted;
        }
        return cy::render_test::write_png(path.c_str(), image);
    }
};

// --- The renderer --------------------------------------------------------------------------------

Renderer::Renderer(cy::Allocator& allocator) noexcept : allocator_(&allocator) {}

Renderer::~Renderer() {
    if (state_ == nullptr) {
        return;
    }
    // THE DEVICE GOES LAST: everything that made a resource through it releases it first.
    rhi::Device* device = state_->device;
    state_->host->set_device_fence(nullptr, nullptr);
    if (device != nullptr) {
        (void)device->wait_idle();
        State& state = *state_;
        state.write_pass_log();
        state.pass_clock.destroy();
        state.device_clock.destroy();
        state.clouds.reset();
        state.ground.destroy();
        state.upscaler.destroy();
        state.grass.destroy();
        state.gi.destroy();
        state.occlusion.destroy();
        state.skins.destroy();
        state.textures.shutdown();
        state.plant_surface.destroy();
        state.bindings.shutdown();
        state.pipelines.shutdown();
        if (!state.shadow_view.is_null()) {
            device->destroy_texture_view(state.shadow_view);
        }
        for (rhi::TextureHandle* texture :
             {&state.output, &state.shadow_color, &state.shadow_depth}) {
            if (!texture->is_null()) {
                device->destroy_texture(*texture);
            }
        }
        for (rhi::BufferHandle* buffer : {&state.positions, &state.normals, &state.uvs,
                                          &state.places, &state.indices, &state.readback}) {
            if (!buffer->is_null()) {
                device->destroy_buffer(*buffer);
            }
        }
    }
    const bool owned = state_->options.device == nullptr;
    state_.reset();
    if (device != nullptr && owned) {
        rhi::destroy_device(cy::system_allocator(cy::MemoryDomain::Gpu), device);
    }
}

Status Renderer::start(ThirdPersonHost& host, const map::MapContent& content,
                       const RenderOptions& options) noexcept {
    state_ = std::make_unique<State>(*allocator_);
    State& state = *state_;
    state.options = options;
    state.host = &host;
    state.layout = &content.layout;
    state.sun_travel = content.layout.sun_travel;
    state.sun_lux = content.layout.sun_lux;
    if (Status made = state.create_device(); !made) {
        return made;
    }
    host.set_device_fence(
        [](void* user) noexcept { return static_cast<State*>(user)->finish_last_frame(); }, &state);
    if (!options.plants.empty()) {
        if (Status loaded = plants::load_plant_set(options.plants, state.plant_set); !loaded) {
            return loaded;
        }
    }
    usize materials = content.layout.materials.size() + kSkyBands + 2U;
    for (const plants::Species& species : state.plant_set.species) {
        materials += species.materials.size();
    }
    if (Status made = state.create_frame(static_cast<u32>(materials)); !made) {
        return made;
    }
    // The sky's integrals, in the frames that make them, go to the host's workers.
    state.assembly.set_jobs(&host.workers());
    state.device_clock.create(*state.device, "third-person frame", 2, 0);
    if (!options.pass_log.empty()) {
        state.pass_clock.create(*state.device, 0);
    }
    if (Status made = state.create_clouds(); !made) {
        return made;
    }
    std::vector<u32> slot_of_texture;
    if (Status made = state.create_textures(content, slot_of_texture); !made) {
        return made;
    }
    if (Status made = state.create_materials(content, slot_of_texture); !made) {
        return made;
    }
    if (Status loaded = host.load_hero_look(state.hero_look); !loaded) {
        return loaded;
    }
    if (Status made = state.create_hero_material(); !made) {
        return made;
    }
    if (Status made = state.create_geometry(content); !made) {
        return made;
    }
    if (Status made = state.create_targets(); !made) {
        return made;
    }
    if (Status made = state.grass.start(*state.device, state.pipelines, content,
                                        slot_of_texture.back(), options.grass);
        !made) {
        return made;
    }
    if (state.grass.on()) {
        if (Status added = state.grass.renderer().extend(state.recorder); !added) {
            return added;
        }
    }
    if (Status sized = state.lights.resize(1); !sized) {
        return sized;
    }
    state.lights[0].kind = cy::render::LightKind::Directional;
    state.lights[0].intensity = state.sun_lux;
    state.lights[0].transform.rotation =
        cy::Quat::look_rotation(cy::normalize(state.sun_travel), Vec3{0.0F, 1.0F, 0.0F});
    state.lights[0].color[0] = 1.0F;
    state.lights[0].color[1] = 0.95F;
    state.lights[0].color[2] = 0.86F;
    state.lights[0].stable_id = 1;
    state.report.render_width = state.render.width;
    state.report.render_height = state.render.height;

    if (options.ambient_occlusion) {
        rendering::occlusion::AmbientOcclusionPassDescription description;
        description.width = state.render.width;
        description.height = state.render.height;
        if (Status made = state.occlusion.create(*allocator_, *state.device, description); !made) {
            return made;
        }
        rendering::occlusion::GtaoSettings settings;
        settings.shared.radius = 1.2F;
        state.occlusion.set_settings(settings);
    }
    if (!options.gi) {
        return cy::ok();
    }
    if (!gi_gpu::GpuGiFrame::supported(*state.device)) {
        return cy::fail(cy::ErrorCode::Unsupported, "the device cannot run the GI");
    }
    gi_gpu::GpuGiFrameDescription gi;
    gi.width = state.render.width;
    gi.height = state.render.height;
    if (Status made = state.gi.create(*allocator_, *state.device, host.illumination().system(), gi);
        !made) {
        return made;
    }
    // NO PROBES BETWEEN THE GRID'S. One is added where depth breaks inside a tile, which over grass
    // is every tile: a third of the GI's time on the hillside, for a picture no different.
    cy::rendering::gi::ScreenResolveSettings resolve = state.gi.resolve().settings();
    resolve.probes.adaptive_threshold = 0.0F;
    state.gi.resolve().set_settings(resolve);
    return cy::ok();
}

Status Renderer::frame(ThirdPersonHost& host) noexcept {
    State& state = *state_;
    state.frame = host.frames();
    const ThreadTime thread_before = thread_time();
    if (Status settled = state.settle(); !settled) {
        return settled;
    }
    state.read_device_clocks();
    // The device's part of the frame that the host's did not cover: here, and at the GI's fence.
    const f64 waited = std::exchange(state.settled_wait_ms, 0.0);
    const auto started = std::chrono::steady_clock::now();
    state.set_camera(host);
    if (Status placed = state.place_hero(host); !placed) {
        return placed;
    }
    if (Status placed = state.place_sky(); !placed) {
        return placed;
    }
    state.place_rows();
    state.last_place_ms = since_ms(started);
    const bool played = state.options.device != nullptr;
    const bool still =
        !played && state.options.stills &&
        (std::ranges::find(kStills, state.frame) != std::end(kStills) ||
         (state.options.stills_every != 0U && state.frame % state.options.stills_every == 0U));
    const bool video = !state.options.video_directory.empty() &&
                       state.frame % std::max<u32>(state.options.video_every, 1U) == 0U;
    rendering::assembly::AssemblyReport assembled{};
    if (Status rendered = state.render_frame(still || video, assembled); !rendered) {
        return rendered;
    }
    const f64 elapsed = since_ms(started) + waited;
    state.last_wait_ms = waited + std::exchange(state.settled_wait_ms, 0.0);
    const ThreadTime thread_after = thread_time();
    state.last_thread = {thread_after.ran_ms - thread_before.ran_ms,
                         thread_after.queued_ms - thread_before.queued_ms};
    state.last_frame_ms = elapsed;
    RenderReport& report = state.report;
    report.frames = state.frame;
    report.draws = state.recorder.report().draws();
    report.skinned_draws = state.recorder.report().skinned_draws;
    if (state.frame > kWarmFrames && !still && !video) {
        report.timed += 1;
        report.frame_ms += elapsed;
        state.frame_times.push_back(elapsed + host.last_frame_ms());
        report.worst_ms = std::max(report.worst_ms, state.frame_times.back());
        report.game_ms += host.last_frame_ms();
        report.record_ms += state.last_record_ms;
        report.device_wait_ms += state.last_wait_ms;
        state.grass.count();
        const gi_gpu::GpuGiCost cost = state.gi.last_cost();
        if (state.options.gi && cost.any()) {
            report.gi_device_ms += cost.total_ms();
        }
    }
    if (video) {
        char name[64];
        (void)std::snprintf(name, sizeof(name), "/frame-%04llu.png",
                            static_cast<unsigned long long>(state.frame));
        if (Status written = state.write_png(state.options.video_directory + name); !written) {
            return written;
        }
    }
    if (still) {
        char name[64];
        (void)std::snprintf(name, sizeof(name), "/third-person-%04llu.png",
                            static_cast<unsigned long long>(state.frame));
        if (Status written = state.write_png(state.options.directory + name); !written) {
            return written;
        }
        std::fprintf(stderr, "wrote %s%s\n", state.options.directory.c_str(), name);
        report.stills += 1;
    }
    report.validation_errors = state.validation_errors;
    return cy::ok();
}

cy::rhi::TextureHandle Renderer::output() const noexcept {
    return state_ == nullptr ? cy::rhi::TextureHandle{} : state_->output;
}

cy::u32 Renderer::width() const noexcept {
    return state_ == nullptr ? 0U : state_->options.width;
}

cy::u32 Renderer::height() const noexcept {
    return state_ == nullptr ? 0U : state_->options.height;
}

const RenderReport& Renderer::report() const noexcept {
    static const RenderReport kNone{};
    return state_ == nullptr ? kNone : state_->report;
}

f64 Renderer::last_frame_ms() const noexcept {
    return state_ == nullptr ? 0.0 : state_->last_frame_ms;
}

cy::Span<const cy::play::FrameScope> Renderer::frame_scopes() noexcept {
    if (state_ == nullptr) {
        return {};
    }
    const State& state = *state_;
    const gi_gpu::GpuGiCost cost = state.gi.last_cost();
    scopes_[0] = {"place_ms", state.last_place_ms};
    scopes_[1] = {"assemble_ms", state.last_assemble_ms};
    scopes_[2] = {"record_ms", state.last_record_ms};
    // The device's time for a frame: the wait alone would leave out what the host covered.
    scopes_[3] = {"device_wait_ms", std::max(state.last_wait_ms, state.last_device_ms)};
    scopes_[4] = {"release_ms", state.last_release_ms};
    scopes_[5] = {"gi_device_ms", state.options.gi && cost.any() ? cost.total_ms() : 0.0};
    scopes_[6] = {"device_ms", state.last_device_ms};
    scopes_[7] = {"thread_ran_ms", state.last_thread.ran_ms};
    scopes_[8] = {"thread_queued_ms", state.last_thread.queued_ms};
    scopes_[9] = {"waited_ms", state.last_wait_ms};
    return {scopes_, std::size(scopes_)};
}

namespace {
/// The time that `share` of the frames took no longer than.
[[nodiscard]] f64 share_of(std::vector<f64> times, f64 share) noexcept {
    if (times.empty()) {
        return 0.0;
    }
    const auto at =
        times.begin() + static_cast<std::ptrdiff_t>(share * static_cast<f64>(times.size() - 1U));
    std::ranges::nth_element(times, at);
    return *at;
}
}  // namespace

void Renderer::print_report() const noexcept {
    if (state_ == nullptr) {
        return;
    }
    const RenderReport& report = state_->report;
    const RenderOptions& options = state_->options;
    const f64 timed = static_cast<f64>(std::max<u64>(report.timed, 1));
    std::printf(
        "tps render width=%u height=%u render_width=%u render_height=%u frames=%llu timed=%llu "
        "frame_ms=%.3f p50_ms=%.3f p99_ms=%.3f worst_ms=%.3f game_ms=%.3f record_ms=%.3f "
        "device_wait_ms=%.3f "
        "gi_device_ms=%.3f draws=%u skinned_draws=%u instances=%u triangles=%u plants=%u "
        "stills=%u validation_errors=%u gi=%d ao=%d shadows=%d upscale=%s\n",
        options.width, options.height, report.render_width, report.render_height,
        static_cast<unsigned long long>(report.frames),
        static_cast<unsigned long long>(report.timed), report.frame_ms / timed,
        share_of(state_->frame_times, 0.50), share_of(state_->frame_times, 0.99), report.worst_ms,
        report.game_ms / timed, report.record_ms / timed, report.device_wait_ms / timed,
        report.gi_device_ms / timed, report.draws, report.skinned_draws, report.instances,
        report.triangles, report.plants, report.stills, report.validation_errors,
        options.gi ? 1 : 0, options.ambient_occlusion ? 1 : 0, options.shadows ? 1 : 0,
        options.upscale ? upscale::upscale_mode_name(options.upscale_mode) : "off");
    state_->grass.print();
}

}  // namespace sample::tps
