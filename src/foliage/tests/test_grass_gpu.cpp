// SPDX-License-Identifier: MIT
// Grass on the device: the compute pass's blades against `GrassField::expand`'s, and the blades in
// the engine's own forward frame, drawn over `pipeline_test::FrameScene`'s floor.

#include <cy/test/test.h>

#include <cy/core/memory/system_allocator.h>
#include <cy/foliage/grass_renderer.h>
#include <cy/rendering/pipeline/frame_bindings.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "frame_scene.h"
#include "golden.h"
#include "skin_fixture.h"

using namespace cy;
using namespace cy::foliage;
using cy::pipeline_test::FrameScene;
using cy::pipeline_test::FrameSceneHooks;
using cy::pipeline_test::kHeight;
using cy::pipeline_test::kWidth;
using cy::pipeline_test::RecordMode;

namespace {

[[nodiscard]] world::WorldVec3d wide(const Vec3& at) noexcept {
    return {static_cast<f64>(at.x), static_cast<f64>(at.y), static_cast<f64>(at.z)};
}

constexpr u32 kPixels = kWidth * kHeight;
constexpr u32 kGroundSlot = 100;
constexpr u32 kShadowSlot = 101;
constexpr u32 kTexels = 32;
constexpr f64 kFloorTop = -1.775;

#define CY_GRASS_DEVICE(fixture)                                          \
    skin_test::DeviceFixture fixture("cy_test_render_foliage_grass_gpu"); \
    if (!(fixture).has_gpu()) {                                           \
        (fixture).report_skip();                                          \
        return;                                                           \
    }

[[nodiscard]] Allocator& memory() noexcept {
    return system_allocator(MemoryDomain::Gpu);
}

[[nodiscard]] f32 half_to_float(u32 bits) noexcept {
    const u32 exponent = (bits >> 10U) & 0x1FU;
    const auto mantissa = static_cast<f32>(bits & 0x3FFU);
    const f32 magnitude = exponent == 0
                              ? std::ldexp(mantissa, -24)
                              : std::ldexp(1024.0F + mantissa, static_cast<int>(exponent) - 25);
    return (bits & 0x8000U) != 0 ? -magnitude : magnitude;
}

struct Pair {
    f32 first = 0.0F;
    f32 second = 0.0F;
};
[[nodiscard]] Pair halves(u32 packed) noexcept {
    return {half_to_float(packed & 0xFFFFU), half_to_float(packed >> 16U)};
}

struct GrassOptions {
    bool grass = true;
    /// Put an occluder nearer the sun than anything over the half of the floor left of the eye.
    bool shadowed = false;
};

/// One frame scene with a meadow on its floor.
class GrassRun {
public:
    GrassRun(rhi::Device& device, GrassOptions options)
        : device_(&device),
          options_(options),
          scene_(memory()),
          grass_(memory()),
          field_(memory()),
          interaction_(memory(), interaction_bounds()) {
        FrameSceneHooks hooks;
        hooks.user = this;
        hooks.before_assemble = &before_assemble;
        hooks.before_upload = &before_upload;
        hooks.after_assemble = &after_assemble;
        // Only the floor: the boxes go behind the camera.
        hooks.place_box = [](u32, Vec3& centre, f32&, void*) noexcept { centre.z = 40.0F; };
        scene_.set_hooks(hooks);
        scene_.set_read_back(true);
        GrassRendererDescription description;
        description.max_blades = 120'000;
        description.read_back = true;
        ready_ = scene_.build(device).has_value() && create_textures() &&
                 grass_.create(device, scene_.pipelines(), description).has_value();
        input.field = &field_;
        input.interaction = &interaction_;
        input.tier = grass_tier_settings(GrassTier::High);
        input.ground.slot = kGroundSlot;
        input.ground.corner_x = -8.0;
        input.ground.corner_z = -16.0;
        input.ground.metres = 16.0F;
        input.pixel_at_one_metre = 2.0F * std::tan(scene_.fov() * 0.5F) / static_cast<f32>(kHeight);
    }

    ~GrassRun() {
        (void)device_->wait_idle();
        grass_.destroy();
        scene_.release();
        for (const rhi::TextureViewHandle view : {ground_view_, shadow_view_}) {
            if (!view.is_null()) {
                device_->destroy_texture_view(view);
            }
        }
        for (const rhi::TextureHandle texture : {ground_, shadow_}) {
            if (!texture.is_null()) {
                device_->destroy_texture(texture);
            }
        }
        for (const rhi::BufferHandle buffer : {texels_, velocity_copy_}) {
            if (!buffer.is_null()) {
                device_->destroy_buffer(buffer);
            }
        }
    }
    GrassRun(const GrassRun&) = delete;
    GrassRun& operator=(const GrassRun&) = delete;

    [[nodiscard]] bool ready() const { return ready_; }

    /// A square of patches, a metre each, level at `y`.
    [[nodiscard]] bool plant(f64 x, f64 y, f64 z, u32 side, u8 density) {
        ClusterBounds bounds;
        bounds.min_x = x;
        bounds.min_z = z;
        bounds.max_x = x + side;
        bounds.max_z = z + side;
        bounds.min_y = static_cast<f32>(y) - 1.0F;
        bounds.max_y = static_cast<f32>(y) + 4.0F;
        for (u32 index = 0; index < side * side; ++index) {
            FoliageInstance anchor;
            const u32 column = index % side;
            const u32 row = index / side;
            bounds.encode(world::WorldVec3d{x + column, y, z + row}, anchor);
            GrassPatch patch;
            patch.seed = 0xC0FFEEULL * (index + 1U);
            patch.qx = anchor.qx;
            patch.qz = anchor.qz;
            patch.edge_decimetres = 10;
            patch.density = density;
            patch.height_cm = 34;
            patch.height_variance_cm = 8;
            patch.orientation = static_cast<u8>(index * 37U);
            patch.spread_degrees = 255;
            patch.base_height = static_cast<f32>(y);
            patch.height_dx = slope;
            if (!field_.add(ClusterId{1}, bounds, patch).has_value()) {
                return false;
            }
        }
        return true;
    }
    [[nodiscard]] bool plant_floor(u8 density) {
        return plant(-5.5, kFloorTop, -13.0, 11, density);
    }

    void look_from(Vec3 eye) { scene_.set_eye(eye); }
    /// Cull by the scene's own frustum, or by nothing.
    void see_everything() { frustum_ = false; }

    [[nodiscard]] bool render() {
        input.view = CullView{};
        const Vec3 eye = scene_.eye();
        input.view.eye = wide(eye);
        if (frustum_) {
            const Frustum frustum =
                Frustum::from_view_projection(scene_.projection() * scene_.view());
            input.view.plane_count = 6;
            for (u32 plane = 0; plane < 6U; ++plane) {
                const Plane& from = frustum.planes[plane];
                input.view.planes[plane][0] = static_cast<f64>(from.normal.x);
                input.view.planes[plane][1] = static_cast<f64>(from.normal.y);
                input.view.planes[plane][2] = static_cast<f64>(from.normal.z);
                input.view.planes[plane][3] = static_cast<f64>(from.d);
            }
        }
        rendering::assembly::AssemblyReport report;
        const Status drawn = scene_.render(RecordMode::Callbacks, report);
        if (!drawn.has_value()) {
            std::fprintf(stderr, "render: %s\n", drawn.error().message);
            return false;
        }
        const auto* words = static_cast<const u16*>(device_->buffer_mapped_pointer(velocity_copy_));
        velocity.resize(kPixels);
        for (u32 pixel = 0; pixel < kPixels; ++pixel) {
            const f32 x = half_to_float(words[static_cast<size_t>(pixel) * 2U]) * kWidth;
            const f32 y = half_to_float(words[(static_cast<size_t>(pixel) * 2U) + 1U]) * kHeight;
            velocity[pixel] = std::hypot(x, y);
        }
        const Span<const u32> image = scene_.pixels();
        pixels.assign(image.begin(), image.end());
        return true;
    }

    [[nodiscard]] InteractionField& interaction() { return interaction_; }
    [[nodiscard]] GrassRenderer& grass() { return grass_; }
    [[nodiscard]] GrassField& field() { return field_; }
    [[nodiscard]] std::vector<GpuGrassBlade> blades() {
        Array<GpuGrassBlade> read(memory());
        if (!grass_.read_blades(read).has_value()) {
            return {};
        }
        return {read.begin(), read.end()};
    }

    GrassFrameInput input;
    /// `input` was planned before the frame, so the frame only uploads it.
    bool planned_ahead = false;
    f32 slope = 0.0F;
    std::vector<u32> pixels;
    /// Motion a pixel, in pixels.
    std::vector<f32> velocity;

private:
    [[nodiscard]] static InteractionBounds interaction_bounds() noexcept {
        InteractionBounds bounds;
        bounds.extent_metres = 16.0F;
        bounds.trail_cells = 64;
        return bounds;
    }

    [[nodiscard]] bool create_texture(const char* name, rhi::Format format,
                                      rhi::TextureHandle& texture, rhi::TextureViewHandle& view) {
        rhi::TextureDescription description;
        description.name = name;
        description.format = format;
        description.extent = rhi::Extent3D{kTexels, kTexels, 1};
        description.usage = rhi::TextureUsage::Sampled | rhi::TextureUsage::TransferDestination;
        const auto made = device_->create_texture(description);
        if (!made.has_value()) {
            return false;
        }
        texture = *made;
        rhi::TextureViewDescription viewed;
        viewed.name = name;
        viewed.texture = texture;
        const auto seen = device_->create_texture_view(viewed);
        view = seen.has_value() ? *seen : rhi::TextureViewHandle{};
        return seen.has_value();
    }

    [[nodiscard]] bool create_textures() {
        rhi::BufferDescription description;
        description.name = "grass test texels";
        description.size = u64{kTexels} * kTexels * 8U;
        description.usage = rhi::BufferUsage::TransferSource;
        description.memory = rhi::MemoryUse::Upload;
        const auto texels = device_->create_buffer(description);
        description.name = "grass test velocity";
        description.size = u64{kPixels} * 4U;
        description.usage = rhi::BufferUsage::TransferDestination;
        description.memory = rhi::MemoryUse::Readback;
        const auto velocity_buffer = device_->create_buffer(description);
        if (!texels.has_value() || !velocity_buffer.has_value()) {
            return false;
        }
        texels_ = *texels;
        velocity_copy_ = *velocity_buffer;
        u32 values[kTexels * kTexels * 2U];
        // Depth is reversed, so a stored two is an occluder in front of every receiver and a stored
        // minus one is none.
        for (u32 texel = 0; texel < kTexels * kTexels; ++texel) {
            values[texel] = 0xFF2030D0U;  // red ground, linear
            const bool left = texel % kTexels < kTexels / 2U;
            const f32 stored = options_.shadowed && left ? 2.0F : -1.0F;
            std::memcpy(&values[(kTexels * kTexels) + texel], &stored, sizeof(stored));
        }
        std::memcpy(device_->buffer_mapped_pointer(texels_), values, sizeof(values));
        return create_texture("grass test ground", rhi::Format::Rgba8Unorm, ground_,
                              ground_view_) &&
               create_texture("grass test shadow", rhi::Format::R32Sfloat, shadow_, shadow_view_);
    }

    static void record_textures(const rendering::PassContext& context, void* user) noexcept {
        const auto* run = static_cast<const GrassRun*>(user);
        rhi::BufferTextureCopy region;
        region.texture_extent = rhi::Extent3D{kTexels, kTexels, 1};
        context.commands->copy_buffer_to_texture(run->texels_, run->ground_,
                                                 Span<const rhi::BufferTextureCopy>(&region, 1));
        region.buffer_offset = u64{kTexels} * kTexels * 4U;
        context.commands->copy_buffer_to_texture(run->texels_, run->shadow_,
                                                 Span<const rhi::BufferTextureCopy>(&region, 1));
    }

    static Status before_assemble(rendering::RenderGraph& graph,
                                  rendering::assembly::AssemblyView& /*view*/,
                                  rendering::assembly::FrameSinks& sinks, void* user) noexcept {
        GrassRun& run = *static_cast<GrassRun*>(user);
        rendering::TextureRequest request;
        request.name = "grass test ground";
        request.format = rhi::Format::Rgba8Unorm;
        request.width = kTexels;
        request.height = kTexels;
        const auto ground = graph.import_texture(request, run.ground_, rhi::ImageUse::Undefined);
        request.name = "grass test shadow";
        request.format = rhi::Format::R32Sfloat;
        const auto shadow = graph.import_texture(request, run.shadow_, rhi::ImageUse::Undefined);
        graph.add_pass("grass test textures", rhi::QueueKind::Graphics)
            .write(ground, rhi::Access::TransferWrite)
            .write(shadow, rhi::Access::TransferWrite)
            .record(&record_textures, &run);
        const u32 slot = run.device_->frame_slot();
        Status prepared = run.planned_ahead ? run.grass_.upload(slot, run.input)
                                            : run.grass_.prepare(slot, run.input);
        if (!prepared) {
            return prepared;
        }
        if (run.options_.grass) {
            if (Status declared = run.grass_.declare(graph); !declared) {
                return declared;
            }
        }
        const Span<const rendering::FrameResourceRead> reads = run.grass_.reads();
        run.opaque_reads_.assign(reads.begin(), reads.end());
        run.opaque_reads_.push_back({ground, rhi::Access::FragmentSampledRead});
        run.opaque_reads_.push_back({shadow, rhi::Access::FragmentSampledRead});
        sinks.passes[static_cast<usize>(rendering::FramePassKind::DepthPrepass)].reads = reads;
        sinks.passes[static_cast<usize>(rendering::FramePassKind::Opaque)].reads =
            Span<const rendering::FrameResourceRead>(run.opaque_reads_.data(),
                                                     run.opaque_reads_.size());
        return run.grass_.extend(run.scene_.recorder());
    }

    static Status before_upload(rendering::pipeline::FrameUpload& upload, void* user) noexcept {
        GrassRun& run = *static_cast<GrassRun*>(user);
        u32 sun = 0;
        for (usize index = 0; index < upload.lights.size(); ++index) {
            if (upload.lights[index].kind == rendering::kGpuLightDirectional) {
                sun = static_cast<u32>(index);
            }
        }
        // Across the map runs the world's x, ten metres either side of the eye.
        upload.view.shadow_to_clip[0] = 0.1F;
        upload.view.shadow_to_clip[15] = 1.0F;
        upload.view.shadow_control[0] = kShadowSlot;
        upload.view.shadow_control[1] = sun;
        upload.view.shadow_control[2] = kTexels;
        upload.view.shadow_control[3] = 1U;
        run.grass_.set_receiver(0);
        const rendering::pipeline::MaterialTextureSlot slots[] = {{kGroundSlot, run.ground_view_},
                                                                  {kShadowSlot, run.shadow_view_}};
        return run.scene_.set_frame_textures(slots);
    }

    static void record_velocity(const rendering::PassContext& context, void* user) noexcept {
        const auto* run = static_cast<const GrassRun*>(user);
        rhi::BufferTextureCopy region;
        region.texture_extent = rhi::Extent3D{kWidth, kHeight, 1};
        context.commands->copy_texture_to_buffer(context.executor->texture(run->velocity_id_),
                                                 run->velocity_copy_,
                                                 Span<const rhi::BufferTextureCopy>(&region, 1));
    }

    static Status after_assemble(rendering::RenderGraph& graph,
                                 const rendering::FrameResources& resources, void* user) noexcept {
        GrassRun& run = *static_cast<GrassRun*>(user);
        run.velocity_id_ = resources.velocity;
        rendering::BufferRequest request;
        request.name = "grass velocity capture";
        request.size = u64{kPixels} * 4U;
        request.extra_usage = rhi::BufferUsage::TransferDestination;
        const auto copied = graph.import_buffer(request, run.velocity_copy_);
        graph.add_pass("grass velocity capture", rhi::QueueKind::Graphics)
            .read(resources.velocity, rhi::Access::TransferRead)
            .write(copied, rhi::Access::TransferWrite)
            .record(&record_velocity, &run);
        graph.add_pass("grass velocity host", rhi::QueueKind::Graphics)
            .read(copied, rhi::Access::HostRead)
            .side_effect();
        return ok();
    }

    rhi::Device* device_;
    GrassOptions options_;
    FrameScene scene_;
    GrassRenderer grass_;
    GrassField field_;
    InteractionField interaction_;
    rhi::TextureHandle ground_;
    rhi::TextureHandle shadow_;
    rhi::TextureViewHandle ground_view_;
    rhi::TextureViewHandle shadow_view_;
    rhi::BufferHandle texels_;
    rhi::BufferHandle velocity_copy_;
    rendering::ResourceId velocity_id_ = rendering::kInvalidResource;
    std::vector<rendering::FrameResourceRead> opaque_reads_;
    bool frustum_ = true;
    bool ready_ = false;
};

struct Colour {
    f64 red = 0.0;
    f64 green = 0.0;
    f64 blue = 0.0;
    [[nodiscard]] f64 sum() const { return red + green + blue; }
};

[[nodiscard]] Colour colour_of(u32 pixel) {
    return {static_cast<f64>(pixel & 0xFFU), static_cast<f64>((pixel >> 8U) & 0xFFU),
            static_cast<f64>((pixel >> 16U) & 0xFFU)};
}

/// Pixels a run's grass changed from the bare floor's picture.
[[nodiscard]] std::vector<u32> grown_pixels(const GrassRun& grass, const GrassRun& bare) {
    std::vector<u32> grown;
    for (u32 pixel = 0; pixel < kPixels; ++pixel) {
        const Colour a = colour_of(grass.pixels[pixel]);
        const Colour b = colour_of(bare.pixels[pixel]);
        if (std::fabs(a.red - b.red) + std::fabs(a.green - b.green) + std::fabs(a.blue - b.blue) >
            24.0) {
            grown.push_back(pixel);
        }
    }
    return grown;
}

/// The pixels left and right of the test occluder's edge, which falls down the middle of the
/// picture; a strip about it is left out.
[[nodiscard]] std::pair<std::vector<u32>, std::vector<u32>> halves_of(
    const std::vector<u32>& pixels) {
    std::pair<std::vector<u32>, std::vector<u32>> halves;
    for (const u32 pixel : pixels) {
        const u32 column = pixel % kWidth;
        if (column < kWidth * 2U / 5U) {
            halves.first.push_back(pixel);
        } else if (column > kWidth * 3U / 5U) {
            halves.second.push_back(pixel);
        }
    }
    return halves;
}

[[nodiscard]] Colour mean(const std::vector<u32>& image, const std::vector<u32>& which) {
    Colour total;
    for (const u32 pixel : which) {
        const Colour one = colour_of(image[pixel]);
        total.red += one.red;
        total.green += one.green;
        total.blue += one.blue;
    }
    const f64 count = std::fmax(1.0, static_cast<f64>(which.size()));
    return {total.red / count, total.green / count, total.blue / count};
}

void save(const char* name, const std::vector<u32>& pixels) {
    render_test::Image image(memory());
    image.width = kWidth;
    image.height = kHeight;
    if (!image.texels.resize(pixels.size()).has_value()) {
        return;
    }
    std::ranges::copy(pixels, image.texels.begin());
    const std::string path = std::string(CY_TEST_BINARY_DIR) + "/" + name;
    (void)render_test::write_png(path.c_str(), image);
}

/// The CPU statement's blades by the centimetre cell they stand in.
class BladeIndex {
public:
    BladeIndex(const Array<GrassBlade>& blades, const world::WorldVec3d& eye) : blades_(&blades) {
        for (u32 index = 0; index < blades.size(); ++index) {
            const world::WorldVec3d& at = blades[index].position;
            cells_.emplace(key(cell(at.x - eye.x), cell(at.z - eye.z)), index);
        }
        eye_ = eye;
    }
    /// The nearest blade to a place, or null when none is within `reach`.
    [[nodiscard]] const GrassBlade* nearest(const f32 (&root)[3], f64 reach) const {
        const GrassBlade* found = nullptr;
        f64 best = reach;
        for (i64 dx = -1; dx <= 1; ++dx) {
            for (i64 dz = -1; dz <= 1; ++dz) {
                const auto range = cells_.equal_range(key(cell(static_cast<f64>(root[0])) + dx,
                                                          cell(static_cast<f64>(root[2])) + dz));
                for (auto at = range.first; at != range.second; ++at) {
                    const GrassBlade& blade = (*blades_)[at->second];
                    const f64 apart =
                        std::hypot(blade.position.x - eye_.x - static_cast<f64>(root[0]),
                                   blade.position.z - eye_.z - static_cast<f64>(root[2]));
                    if (apart < best) {
                        best = apart;
                        found = &blade;
                    }
                }
            }
        }
        return found;
    }

private:
    [[nodiscard]] static i64 cell(f64 metres) {
        return static_cast<i64>(std::floor(metres * 100.0));
    }
    [[nodiscard]] static u64 key(i64 x, i64 z) {
        return (static_cast<u64>(x) << 32U) ^ (static_cast<u64>(z) & 0xFFFFFFFFULL);
    }
    const Array<GrassBlade>* blades_;
    world::WorldVec3d eye_;
    std::unordered_multimap<u64, u32> cells_;
};

/// What the two blades may differ by. A root is the patch's corner plus a 24-bit fraction of its
/// edge in f32, at most seventy metres from the eye; everything else crosses as a half.
constexpr f64 kRootTolerance = 5.0e-5;
constexpr f64 kHeightTolerance = 4.0e-4;
constexpr f64 kYawTolerance = 5.0e-3;
constexpr f64 kShareTolerance = 2.0e-3;

[[nodiscard]] bool same_blade(const GpuGrassBlade& gpu, const GrassBlade& cpu, f64 eye_y) {
    const Pair height_width = halves(gpu.height_width);
    const Pair yaw_lean = halves(gpu.yaw_lean);
    const Pair phase_flatten = halves(gpu.phase_flatten);
    const Pair push = halves(gpu.push);
    const auto near = [](auto a, auto b, f64 tolerance) {
        return std::fabs(static_cast<f64>(a) - static_cast<f64>(b)) <= tolerance;
    };
    return near(gpu.root[1], cpu.position.y - eye_y, kRootTolerance * 4.0) &&
           near(height_width.first, cpu.height_metres, kHeightTolerance) &&
           near(height_width.second, cpu.width_scale, kShareTolerance) &&
           near(yaw_lean.first, cpu.yaw, kYawTolerance) &&
           near(yaw_lean.second, cpu.lean, kShareTolerance) &&
           near(phase_flatten.first, cpu.phase, kShareTolerance) &&
           near(phase_flatten.second, cpu.flatten, kShareTolerance) &&
           near(push.first, cpu.push_x, kShareTolerance) &&
           near(push.second, cpu.push_z, kShareTolerance);
}

[[nodiscard]] InteractionPrimitive tread(f64 x, f64 y, f64 z, InteractionEffect effect) {
    InteractionPrimitive primitive;
    primitive.source = 7U + static_cast<u64>(effect);
    primitive.effect = effect;
    primitive.position = world::WorldVec3d{x, y, z};
    primitive.radius_metres = 1.6F;
    primitive.deposits_trail = effect == InteractionEffect::Flatten;
    return primitive;
}

}  // namespace

CY_TEST_CASE("(a) the compute pass expands the blades the CPU statement does") {
    CY_GRASS_DEVICE(fixture)
    GrassRun run(fixture.device(), GrassOptions{});
    CY_REQUIRE(run.ready());
    run.see_everything();
    run.slope = 0.2F;
    // Off the origin and off every patch's corner, so a rebase that lost precision would show.
    // Low enough that the blades beside it are held under it.
    const Vec3 eye{1203.37F, 39.5F, -877.61F};
    run.look_from(eye);
    CY_REQUIRE(run.plant(1190.0, 39.0, -890.0, 26, 120));
    CY_REQUIRE(run.interaction().recentre({1203.0, 39.0, -878.0}).has_value());
    CY_REQUIRE(run.interaction()
                   .register_primitive(tread(1201.0, 39.0, -880.0, InteractionEffect::Flatten))
                   .has_value());
    CY_REQUIRE(run.interaction()
                   .register_primitive(tread(1206.0, 39.0, -874.0, InteractionEffect::Bend))
                   .has_value());
    InteractionPrimitive box = tread(1196.0, 39.0, -884.0, InteractionEffect::Displace);
    box.shape = InteractionShape::Box;
    box.extent = Vec3{1.5F, 0.0F, 0.6F};
    box.source = 40;
    CY_REQUIRE(run.interaction().register_primitive(box).has_value());
    InteractionPrimitive wheel = tread(1209.0, 39.0, -884.0, InteractionEffect::Flatten);
    wheel.shape = InteractionShape::Capsule;
    wheel.extent = Vec3{2.0F, 0.0F, 1.0F};
    wheel.source = 41;
    CY_REQUIRE(run.interaction().register_primitive(wheel).has_value());
    CY_REQUIRE(run.interaction().resolve(0.1F).has_value());
    run.input.tier.budget.distance_metres = 14.0F;
    run.input.tier.budget.full_density_metres = 5.0F;
    run.input.tier.near_metres = 6.0F;
    CY_REQUIRE(run.render());

    Array<GrassBlade> expected(memory());
    const auto report =
        run.field().expand(run.input.tier.budget, run.input.view, &run.interaction(), expected);
    CY_REQUIRE(report.has_value());
    const std::vector<GpuGrassBlade> blades = run.blades();
    CY_CHECK_GT(expected.size(), 20'000U);
    // A blade standing on the very edge of the falloff can fall either side of it.
    CY_CHECK_LE(std::fabs(static_cast<f64>(blades.size()) - static_cast<f64>(expected.size())),
                4.0);

    const BladeIndex index(expected, run.input.view.eye);
    u32 unmatched = 0;
    u32 different = 0;
    u32 flattened = 0;
    u32 pushed = 0;
    for (const GpuGrassBlade& blade : blades) {
        const GrassBlade* match = index.nearest(blade.root, kRootTolerance);
        if (match == nullptr) {
            ++unmatched;
            continue;
        }
        different += same_blade(blade, *match, run.input.view.eye.y) ? 0U : 1U;
        flattened += halves(blade.phase_flatten).second > 0.5F ? 1U : 0U;
        pushed += std::fabs(halves(blade.push).first) > 0.05F ? 1U : 0U;
    }
    CY_CHECK_LE(unmatched, 4U);
    CY_CHECK_EQ(different, 0U);
    CY_CHECK_GT(flattened, 100U);
    CY_CHECK_GT(pushed, 100U);
    CY_CHECK_EQ(fixture.validation_errors(), 0U);
}

CY_TEST_CASE("(b) a blade outside the view is not drawn, and none inside it is missing") {
    CY_GRASS_DEVICE(fixture)
    GrassRun run(fixture.device(), GrassOptions{});
    CY_REQUIRE(run.ready());
    CY_REQUIRE(run.plant(-20.0, kFloorTop, -20.0, 40, 40));
    run.input.tier.budget.distance_metres = 26.0F;
    CY_REQUIRE(run.render());

    // The CPU statement culls by patch. Its blades, held to the frustum one at a time:
    Array<GrassBlade> expected(memory());
    CY_REQUIRE(
        run.field().expand(run.input.tier.budget, run.input.view, nullptr, expected).has_value());
    const auto inside = [&run](const world::WorldVec3d& at, f64 height) {
        for (u32 plane = 0; plane < run.input.view.plane_count; ++plane) {
            const f64(&edge)[4] = run.input.view.planes[plane];
            if ((edge[0] * at.x) + (edge[1] * at.y) + (edge[2] * at.z) + edge[3] < -height) {
                return false;
            }
        }
        return true;
    };
    u32 visible = 0;
    for (const GrassBlade& blade : expected) {
        visible += inside(blade.position, static_cast<f64>(blade.height_metres)) ? 1U : 0U;
    }
    const std::vector<GpuGrassBlade> blades = run.blades();
    CY_CHECK_GT(visible, 2000U);
    CY_CHECK_LT(visible, expected.size());
    CY_CHECK_LE(std::fabs(static_cast<f64>(blades.size()) - static_cast<f64>(visible)), 4.0);
    // Patches behind the eye never reached the device.
    CY_CHECK_GT(run.grass().planned().patches_outside_view, 700U);

    // Near and far split where the tier says, once the next frame of a slot has the count.
    const auto is_far = [&run](const GpuGrassBlade& blade) {
        return std::hypot(blade.root[0], blade.root[2]) >= run.input.tier.near_metres;
    };
    const auto far = static_cast<u32>(std::ranges::count_if(blades, is_far));
    CY_REQUIRE(run.render());
    CY_REQUIRE(run.render());
    CY_REQUIRE(run.render());
    CY_CHECK_GT(far, 100U);
    CY_CHECK_EQ(run.grass().device_report().far_blades, far);
    CY_CHECK_EQ(run.grass().device_report().near_blades, blades.size() - far);
    CY_CHECK_EQ(fixture.validation_errors(), 0U);
}

CY_TEST_CASE("(j) the blades are in one order in every run, so a picture repeats") {
    CY_GRASS_DEVICE(fixture)
    GrassRun run(fixture.device(), GrassOptions{});
    CY_REQUIRE(run.ready());
    CY_REQUIRE(run.plant(-20.0, kFloorTop, -20.0, 40, 40));
    CY_REQUIRE(run.render());
    const std::vector<GpuGrassBlade> first = run.blades();
    CY_REQUIRE(first.size() > 5000U);
    for (u32 again = 0; again < 4; ++again) {
        CY_REQUIRE(run.render());
        const std::vector<GpuGrassBlade> next = run.blades();
        CY_REQUIRE_EQ(next.size(), first.size());
        CY_CHECK_EQ(std::memcmp(next.data(), first.data(), first.size() * sizeof(GpuGrassBlade)),
                    0);
    }
    CY_CHECK_EQ(fixture.validation_errors(), 0U);
}

CY_TEST_CASE("(k) a view planned ahead of the frame draws the blades one planned in it does") {
    CY_GRASS_DEVICE(fixture)
    GrassRun run(fixture.device(), GrassOptions{});
    CY_REQUIRE(run.ready());
    CY_REQUIRE(run.plant(-20.0, kFloorTop, -20.0, 40, 40));
    CY_REQUIRE(run.render());
    const std::vector<GpuGrassBlade> in_the_frame = run.blades();
    CY_REQUIRE(in_the_frame.size() > 1'000U);

    CY_REQUIRE(run.grass().plan(run.input).has_value());
    run.planned_ahead = true;
    CY_REQUIRE(run.render());
    const std::vector<GpuGrassBlade> ahead = run.blades();
    CY_REQUIRE_EQ(ahead.size(), in_the_frame.size());
    CY_CHECK_EQ(
        std::memcmp(ahead.data(), in_the_frame.data(), ahead.size() * sizeof(GpuGrassBlade)), 0);
    CY_CHECK_EQ(fixture.validation_errors(), 0U);
}

CY_TEST_CASE("(c) the ceiling holds on the device and the report says what it cost") {
    CY_GRASS_DEVICE(fixture)
    GrassRun run(fixture.device(), GrassOptions{});
    CY_REQUIRE(run.ready());
    run.see_everything();
    CY_REQUIRE(run.plant(-20.0, kFloorTop, -20.0, 40, 200));
    run.input.tier.budget.max_blades = 30'000;
    CY_REQUIRE(run.render());
    const GrassReport& planned = run.grass().planned();
    CY_CHECK_LE(planned.blades_expanded, 30'000U);
    CY_CHECK_GT(planned.patches_over_budget, 0U);
    CY_CHECK_GT(planned.blades_at_full_density, 300'000U);
    const usize drawn = run.blades().size();
    CY_CHECK_LE(drawn, 30'000U);
    CY_CHECK_GT(drawn, 20'000U);

    // A budget above the buffer is held to the buffer.
    run.input.tier.budget.max_blades = 10'000'000;
    CY_REQUIRE(run.render());
    CY_CHECK_LE(run.grass().planned().blades_expanded, 120'000U);
    CY_CHECK_LE(run.blades().size(), 120'000U);

    // And the next frame of a slot reports what the device drew in it.
    CY_REQUIRE(run.render());
    CY_REQUIRE(run.render());
    const GrassDeviceReport& drew = run.grass().device_report();
    CY_CHECK_EQ(u64{drew.near_blades} + drew.far_blades, run.blades().size());
    CY_CHECK_EQ(fixture.validation_errors(), 0U);
}

CY_TEST_CASE("(d) grass is drawn, with no hole where the two passes disagree on depth") {
    CY_GRASS_DEVICE(fixture)
    GrassRun bare(fixture.device(), GrassOptions{false, false});
    GrassRun run(fixture.device(), GrassOptions{});
    CY_REQUIRE(bare.ready());
    CY_REQUIRE(run.ready());
    CY_REQUIRE(bare.plant_floor(200));
    CY_REQUIRE(run.plant_floor(200));
    run.input.wind = Vec3{4.0F, 0.0F, 1.0F};
    run.input.previous_wind = run.input.wind;
    run.input.time_seconds = 3.0F;
    run.input.previous_time_seconds = 2.98F;
    CY_REQUIRE(bare.render());
    CY_REQUIRE(run.render());
    save("grass_bare.png", bare.pixels);
    save("grass.png", run.pixels);
    const std::vector<u32> grown = grown_pixels(run, bare);
    CY_CHECK_GT(grown.size(), 20'000U);
    // Off, nothing is drawn or expanded.
    CY_CHECK(bare.grass().reads().empty());

    // Where the opaque pass's depth is not the prepass's, neither the blade nor the ground behind
    // it is shaded, and the pixel keeps the frame's clear colour. The top row shows that colour.
    const u32 clear = run.pixels[0];
    u32 holes = 0;
    for (const u32 pixel : grown) {
        holes += run.pixels[pixel] == clear && bare.pixels[pixel] != clear ? 1U : 0U;
    }
    CY_CHECK_LT(holes, 20U);
    CY_CHECK_EQ(fixture.validation_errors(), 0U);
}

CY_TEST_CASE("(d2) a camera moving through tall grass never sees a hole in a blade") {
    CY_GRASS_DEVICE(fixture)
    GrassRun bare(fixture.device(), GrassOptions{false, false});
    GrassRun run(fixture.device(), GrassOptions{});
    CY_REQUIRE(bare.ready());
    CY_REQUIRE(run.ready());
    CY_REQUIRE(run.plant_floor(200));
    run.input.wind = Vec3{4.0F, 0.0F, 1.0F};
    run.input.previous_wind = run.input.wind;
    // Close blades, seen from many places: whether two pipelines round one blade differently
    // depends on where it stands, so one view proves little.
    u32 holes = 0;
    u32 seen = 0;
    for (u32 step = 0; step < 40U; ++step) {
        const f32 along = static_cast<f32>(step);
        const Vec3 eye{(0.137F * along) - 2.7F, static_cast<f32>(kFloorTop) + 0.6F,
                       -3.0F - (0.071F * along)};
        bare.look_from(eye);
        run.look_from(eye);
        run.input.time_seconds = 3.0F + (0.31F * along);
        run.input.previous_time_seconds = run.input.time_seconds;
        CY_REQUIRE(bare.render());
        CY_REQUIRE(run.render());
        const u32 clear = run.pixels[0];
        for (const u32 pixel : grown_pixels(run, bare)) {
            ++seen;
            holes += run.pixels[pixel] == clear && bare.pixels[pixel] != clear ? 1U : 0U;
        }
    }
    save("grass_walk.png", run.pixels);
    CY_CHECK_GT(seen, 500'000U);
    CY_CHECK_EQ(holes, 0U);
    CY_CHECK_EQ(fixture.validation_errors(), 0U);
}

CY_TEST_CASE("(e) a blade the wind moves has motion vectors, and one it does not has none") {
    CY_GRASS_DEVICE(fixture)
    GrassRun bare(fixture.device(), GrassOptions{false, false});
    GrassRun run(fixture.device(), GrassOptions{});
    CY_REQUIRE(bare.ready());
    CY_REQUIRE(bare.render());
    CY_REQUIRE(run.ready());
    CY_REQUIRE(run.plant_floor(200));
    run.input.wind = Vec3{8.0F, 0.0F, 2.0F};
    run.input.previous_wind = run.input.wind;
    run.input.time_seconds = 5.0F;
    run.input.previous_time_seconds = 5.0F;
    // Two frames, so that last frame's camera is this one's.
    CY_REQUIRE(run.render());
    CY_REQUIRE(run.render());
    // Of the pixels that hold grass: what is behind the scene has whatever motion the frame clears
    // to. The picture is a temporal one, so a silhouette's pixel can hold what is behind it.
    constexpr u32 kSilhouettes = 500;
    const std::vector<u32> grown = grown_pixels(run, bare);
    const auto moving = [&run, &grown]() {
        u32 count = 0;
        for (const u32 pixel : grown) {
            count += run.velocity[pixel] > 0.1F ? 1U : 0U;
        }
        return count;
    };
    CY_CHECK_LT(moving(), kSilhouettes);
    run.input.time_seconds = 5.1F;
    CY_REQUIRE(run.render());
    CY_CHECK_GT(moving(), 5'000U);
    // A gust alone moves it: last frame's blade stood in last frame's wind.
    run.input.previous_time_seconds = 5.1F;
    run.input.previous_wind = Vec3{2.0F, 0.0F, 0.5F};
    CY_REQUIRE(run.render());
    CY_CHECK_GT(moving(), 5'000U);
    // No wind, and time alone moves nothing.
    run.input.wind = Vec3{0.0F, 0.0F, 0.0F};
    run.input.previous_wind = run.input.wind;
    run.input.previous_time_seconds = 4.0F;
    CY_REQUIRE(run.render());
    CY_CHECK_LT(moving(), kSilhouettes);
    CY_CHECK_EQ(fixture.validation_errors(), 0U);
}

CY_TEST_CASE("(f) trodden grass lies down, and the ground shows where it stood") {
    CY_GRASS_DEVICE(fixture)
    GrassRun bare(fixture.device(), GrassOptions{false, false});
    GrassRun standing(fixture.device(), GrassOptions{});
    GrassRun trodden(fixture.device(), GrassOptions{});
    for (GrassRun* run : {&bare, &standing, &trodden}) {
        CY_REQUIRE(run->ready());
        CY_REQUIRE(run->plant_floor(40));
    }
    CY_REQUIRE(trodden.interaction().recentre({0.0, 0.0, -7.0}).has_value());
    InteractionPrimitive foot = tread(0.0, kFloorTop, -7.0, InteractionEffect::Flatten);
    foot.radius_metres = 40.0F;
    foot.deposits_trail = false;
    CY_REQUIRE(trodden.interaction().register_primitive(foot).has_value());
    CY_REQUIRE(trodden.interaction().resolve(0.1F).has_value());
    for (GrassRun* run : {&bare, &standing, &trodden}) {
        CY_REQUIRE(run->render());
    }
    save("grass_standing.png", standing.pixels);
    save("grass_trodden.png", trodden.pixels);
    // The highest row a blade reaches is lower.
    const std::vector<u32> up = grown_pixels(standing, bare);
    const std::vector<u32> down = grown_pixels(trodden, bare);
    CY_REQUIRE(!up.empty());
    CY_REQUIRE(!down.empty());
    CY_CHECK_GT(down.front() / kWidth, (up.front() / kWidth) + 4U);
    CY_CHECK_EQ(fixture.validation_errors(), 0U);
}

CY_TEST_CASE("(g) blades take the sun's shadow the ground they stand on takes") {
    CY_GRASS_DEVICE(fixture)
    GrassRun bare(fixture.device(), GrassOptions{false, false});
    GrassRun lit(fixture.device(), GrassOptions{});
    GrassRun shadowed(fixture.device(), GrassOptions{true, true});
    for (GrassRun* run : {&bare, &lit, &shadowed}) {
        CY_REQUIRE(run->ready());
        CY_REQUIRE(run->plant_floor(200));
        CY_REQUIRE(run->render());
    }
    save("grass_shadowed.png", shadowed.pixels);
    const auto [left, right] = halves_of(grown_pixels(lit, bare));
    CY_CHECK_LT(mean(shadowed.pixels, left).sum(), mean(lit.pixels, left).sum() * 0.75);
    CY_CHECK_GT(mean(shadowed.pixels, right).sum(), mean(lit.pixels, right).sum() * 0.98);

    // Light through a blade is the sun's too: none of it in the shade, some of it out of it. The
    // sun is high here, so the blades are made to pass more than any would.
    GrassRun opaque(fixture.device(), GrassOptions{true, true});
    GrassRun clear(fixture.device(), GrassOptions{true, true});
    opaque.input.look.transmission = 0.0F;
    clear.input.look.transmission = 6.0F;
    for (GrassRun* run : {&opaque, &clear}) {
        CY_REQUIRE(run->ready());
        CY_REQUIRE(run->plant_floor(200));
        CY_REQUIRE(run->render());
    }
    CY_CHECK_LT(mean(clear.pixels, left).sum(), mean(opaque.pixels, left).sum() * 1.002);
    CY_CHECK_GT(mean(clear.pixels, right).sum(), mean(opaque.pixels, right).sum() * 1.02);
    CY_CHECK_EQ(fixture.validation_errors(), 0U);
}

CY_TEST_CASE("(h) a blade is the ground's colour at its root and far away") {
    CY_GRASS_DEVICE(fixture)
    // The ground texture is red and the tips are green.
    const auto greenness = [&fixture](f32 distance) {
        GrassRun bare(fixture.device(), GrassOptions{false, false});
        GrassRun run(fixture.device(), GrassOptions{});
        CY_REQUIRE(bare.ready());
        CY_REQUIRE(run.ready());
        CY_REQUIRE(run.plant_floor(200));
        // The same blades from the same place: only how far the fade reaches differs.
        run.input.tier.budget.distance_metres = distance;
        run.input.tier.budget.full_density_metres = 0.0F;
        run.input.look.transmission = 0.0F;
        run.input.look.tip = Vec3{0.02F, 0.5F, 0.02F};
        run.input.look.tip_share = 1.0F;
        CY_REQUIRE(bare.render());
        CY_REQUIRE(run.render());
        save(distance < 20.0F ? "grass_fading.png" : "grass_near.png", run.pixels);
        const Colour grass = mean(run.pixels, grown_pixels(run, bare));
        return grass.green / grass.red;
    };
    const f64 near = greenness(200.0F);
    const f64 far = greenness(14.0F);
    CY_CHECK_GT(near, 1.0);
    CY_CHECK_LT(far, near * 0.85);
    CY_CHECK_EQ(fixture.validation_errors(), 0U);
}

CY_TEST_CASE("(i) a tier names itself, and a device that cannot draw grass says why") {
    GrassTier tier = GrassTier::High;
    CY_CHECK(parse_grass_tier("off", tier));
    CY_CHECK_EQ(static_cast<u32>(tier), static_cast<u32>(GrassTier::Off));
    CY_CHECK_FALSE(parse_grass_tier("ultra", tier));
    u32 last = 0;
    for (const GrassTier each : {GrassTier::Low, GrassTier::Medium, GrassTier::High}) {
        const GrassTierSettings settings = grass_tier_settings(each);
        CY_CHECK(settings.budget.is_valid());
        CY_CHECK_GT(settings.budget.max_blades, last);
        last = settings.budget.max_blades;
        GrassTier parsed = GrassTier::Off;
        CY_CHECK(parse_grass_tier(grass_tier_name(each), parsed));
        CY_CHECK_EQ(static_cast<u32>(parsed), static_cast<u32>(each));
    }

    // What a device lacks, one thing at a time.
    rhi::DeviceCapabilities able;
    able.set(rhi::Capability::ComputeShaders, true);
    able.set_native_shader_format(rhi::ShaderFormat::Spirv);
    able.limits().max_bound_descriptor_sets = 4;
    rhi::DeviceCapabilities no_compute = able;
    no_compute.set(rhi::Capability::ComputeShaders, false);
    rhi::DeviceCapabilities metal = able;
    metal.set_native_shader_format(rhi::ShaderFormat::Msl);
    rhi::DeviceCapabilities few_sets = able;
    few_sets.limits().max_bound_descriptor_sets = 3;
    for (const rhi::DeviceCapabilities* lacking : {&no_compute, &metal, &few_sets}) {
        const GrassChoice refused = choose_grass(GrassTier::High, *lacking);
        CY_CHECK_EQ(static_cast<u32>(refused.tier), static_cast<u32>(GrassTier::Off));
        CY_CHECK(refused.reason != nullptr);
        // Off because it was asked for is not a fallback.
        CY_CHECK(choose_grass(GrassTier::Off, *lacking).reason == nullptr);
    }
    const GrassChoice taken = choose_grass(GrassTier::High, able);
    CY_CHECK_EQ(static_cast<u32>(taken.tier), static_cast<u32>(GrassTier::High));

    CY_GRASS_DEVICE(fixture)
    const GrassChoice chosen = choose_grass(GrassTier::Medium, fixture.device().capabilities());
    CY_CHECK_EQ(static_cast<u32>(chosen.tier), static_cast<u32>(GrassTier::Medium));
    CY_CHECK(chosen.reason == nullptr);
}
