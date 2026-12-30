// SPDX-License-Identifier: MIT
// render.model_surface — a card drawn by the engine's forward frame through this module's
// pipelines, with validation and synchronisation validation on.
//
// `pipeline_test::FrameScene` with its boxes moved out of view and box 1 reduced to ONE FACE of its
// cube, a card that faces the camera or turns its back to it.
//
//   (a) a cut-out is the frame without the card where the alpha is under the cutoff, in the shadow
//       map as on the screen, and the factor's alpha counts;
//   (b) a card with two sides is shaded from behind as the card turned round, and one side is not
//       drawn from behind at all;
//   (c) a texture that clamps does not mix its far edge in, and one that repeats does;
//   (d) a card with none of it selects nothing: it is the frame's own;
//   (e) a skinned card is drawn, and moves, as the frame's own skinned pipelines draw and move it,
//       and its cut-out is the rigid card's;
//   (f) a blended card is as solid as its alpha, from nothing to the solid card, casts where it is
//       half opaque, and is drawn from behind with two sides;
//   (g) glass takes from each colour behind it what its own colour does not let through, and adds
//       what it reflects.

#include "device.h"
#include "frame_scene.h"

#include <cy/core/memory/system_allocator.h>
#include <cy/rendering/graph/executor.h>
#include <cy/rendering/material/standard.h>
#include <cy/rendering/model_surface/model_surface.h>
#include <cy/rendering/pipeline/material_textures.h>
#include <cy/servers/render/mesh.h>
#include <cy/servers/render/server.h>
#include <cy/test/test.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <numbers>
#include <vector>

using namespace cy;
using cy::pipeline_test::FrameScene;
using cy::pipeline_test::FrameSceneHooks;
using cy::pipeline_test::kHeight;
using cy::pipeline_test::kWidth;
using cy::pipeline_test::RecordMode;
namespace model = cy::rendering::model;

namespace {

constexpr u32 kPixels = kWidth * kHeight;
constexpr u32 kModel = 1;
/// The cube's faces in `CubeMesh`'s order: the fifth looks along +z, at the camera.
constexpr u32 kFrontFace = 4;
constexpr u32 kBackFace = 5;
constexpr f32 kHalf = 0.8F;
constexpr Vec3 kCard{0.0F, 0.0F, -4.0F};
constexpr f32 kHoleRadius = 0.3F;
constexpr u32 kShadowExtent = 256;
/// How far the skinned card's last pose stood to one side.
constexpr f32 kMoved = 0.1F;

Allocator& allocator() noexcept {
    return system_allocator(MemoryDomain::Renderer);
}

/// The card's texture: white with a hole in the alpha, or red and green halves two texels wide.
enum class Image : u8 { Hole, Halves };

struct Card {
    bool drawn = true;
    u32 face = kFrontFace;
    bool skinned = false;
    /// The factor's alpha.
    f32 alpha = 1.0F;
    Vec3 colour{0.9F, 0.9F, 0.9F};
    f32 roughness = 0.5F;
    model::SurfaceTraits traits;
};

struct Frame {
    std::vector<u32> pixels;
    std::vector<Vec2> velocity;
    std::vector<f32> shadow;
};

struct Copy {
    rendering::ResourceId source = rendering::kInvalidResource;
    rhi::BufferHandle buffer;
    u32 width = 0;
    u32 height = 0;
    u32 texel_bytes = 4;
};

[[nodiscard]] f32 half_to_float(u16 half) noexcept {
    const u32 exponent = (half >> 10U) & 0x1FU;
    const u32 mantissa = half & 0x3FFU;
    const f32 magnitude = exponent == 0 ? std::ldexp(static_cast<f32>(mantissa), -24)
                                        : std::ldexp(static_cast<f32>(mantissa | 0x400U),
                                                     static_cast<i32>(exponent) - 25);
    return (half >> 15U) != 0U ? -magnitude : magnitude;
}

[[nodiscard]] Mat4 shadow_to_clip(Vec3 travel) noexcept {
    const Mat4 view = look_at(kCard - (travel * 4.0F), kCard, Vec3{0.0F, 1.0F, 0.0F});
    return orthographic_reversed_z(-2.0F, 2.0F, -2.0F, 2.0F, 0.1F, 9.0F) * view;
}

class ModelScene {
public:
    explicit ModelScene(render_test::DeviceFixture& fixture, Image image = Image::Hole)
        : device_(&fixture.device()),
          scene_(allocator()),
          server_(system_allocator(MemoryDomain::Gpu)) {
        FrameSceneHooks hooks;
        hooks.user = this;
        hooks.pipelines = [](rendering::pipeline::PipelineSetup& setup, void* /*user*/) noexcept {
            setup.skinned = true;
        };
        hooks.place_box = &place_box;
        hooks.geometry = &geometry;
        hooks.before_assemble = &before_assemble;
        hooks.before_upload = &before_upload;
        hooks.after_assemble = &after_assemble;
        scene_.set_hooks(hooks);
        if (!scene_.build(*device_)) {
            return;
        }
        scene_.set_read_back(true);
        ready_ =
            create_texture(image) && create_targets() && create_skinned() &&
            surface_
                .create(*device_, scene_.pipelines(), scene_.material_slots()[kModel] + 1U, true)
                .has_value();
        // The scene's first frame has no frame before it.
        Frame first;
        ready_ = ready_ && render(Card{}, first);
    }

    ~ModelScene() {
        (void)device_->wait_idle();
        surface_.destroy();
        textures_.shutdown();
        scene_.release();
        if (!shadow_view_.is_null()) {
            device_->destroy_texture_view(shadow_view_);
        }
        for (const rhi::TextureHandle texture : {shadow_color_, shadow_depth_}) {
            if (!texture.is_null()) {
                device_->destroy_texture(texture);
            }
        }
        for (const rhi::BufferHandle buffer :
             {velocity_buffer_, shadow_buffer_, positions_, frames_}) {
            if (!buffer.is_null()) {
                device_->destroy_buffer(buffer);
            }
        }
    }
    ModelScene(const ModelScene&) = delete;
    ModelScene& operator=(const ModelScene&) = delete;

    [[nodiscard]] bool ready() const noexcept { return ready_; }
    void surround(const model::Surroundings& about) noexcept { about_ = about; }
    [[nodiscard]] const FrameScene& scene() const noexcept { return scene_; }

    [[nodiscard]] bool render(const Card& card, Frame& out) {
        card_ = card;
        const u32 material = scene_.material_slots()[kModel];
        surface_.set(material, card.traits);
        // One slot is enough: `render` waits for the device.
        surface_.place(0);
        // The same offset in every frame, so one is compared with another to its edges.
        scene_.assembly().temporal().pin_jitter(0);
        rendering::assembly::AssemblyReport report;
        if (!scene_.assembly().materials().set_color(
                scene_.material_program(), material,
                rendering::StandardParameters{}.base_color_factor,
                Vec4{card.colour.x, card.colour.y, card.colour.z, card.alpha}) ||
            !scene_.assembly().materials().set_float(
                scene_.material_program(), material,
                rendering::StandardParameters{}.roughness_factor, card.roughness) ||
            !scene_.render(RecordMode::Callbacks, report)) {
            return false;
        }
        out.pixels.assign(scene_.pixels().begin(), scene_.pixels().end());
        const auto* halves =
            static_cast<const u16*>(device_->buffer_mapped_pointer(velocity_buffer_));
        out.velocity.resize(kPixels);
        for (usize pixel = 0; pixel < kPixels; ++pixel) {
            out.velocity[pixel] =
                Vec2{half_to_float(halves[pixel * 2U]), half_to_float(halves[(pixel * 2U) + 1U])};
        }
        const auto* texels =
            static_cast<const f32*>(device_->buffer_mapped_pointer(shadow_buffer_));
        out.shadow.assign(texels, texels + (static_cast<usize>(kShadowExtent) * kShadowExtent));
        return true;
    }

private:
    static void place_box(u32 which, Vec3& centre, f32& half, void* user) noexcept {
        const auto& self = *static_cast<ModelScene*>(user);
        if (which == kModel) {
            // The box whose drawn face lies in the card's plane.
            centre =
                Vec3{kCard.x, kCard.y, kCard.z + (self.card_.face == kFrontFace ? -kHalf : kHalf)};
            half = kHalf;
        } else {
            centre = Vec3{static_cast<f32>(which) * 3.0F, 0.0F, 60.0F};
        }
    }

    static bool geometry(u32 which, rendering::pipeline::DrawGeometry& out, void* user) noexcept {
        const auto& self = *static_cast<ModelScene*>(user);
        if (which != kModel) {
            return false;
        }
        out.indices = self.scene_.index_buffer();
        out.first_index = self.card_.face * 6U;
        out.index_count = self.card_.drawn ? 6U : 0U;
        if (self.card_.skinned) {
            out.skinned_positions = self.positions_;
            out.skinned_frames = self.frames_;
            out.has_previous_vertices = true;
            out.previous_vertex_offset = pipeline_test::kCubeVertices;
        }
        return true;
    }

    static bool pipeline(rendering::pipeline::FramePipelineKind kind,
                         const render::DrawItem& /*item*/,
                         const rendering::GpuDrawInstance& instance, void* user,
                         rendering::pipeline::DrawPipelineSelection& out) noexcept {
        auto& self = *static_cast<ModelScene*>(user);
        return self.surface_.select(kind, instance.material, self.card_.skinned, out);
    }

    /// The scene's one surface, or what a see-through card is drawn as.
    static Span<const rendering::DrawSurface> surfaces(const rendering::VisibleInstance& instance,
                                                       void* user) noexcept {
        auto& self = *static_cast<ModelScene*>(user);
        const Span<const rendering::DrawSurface> own =
            self.own_surfaces_(instance, self.own_surfaces_user_);
        self.surfaces_.assign(own.begin(), own.end());
        const usize count = self.surfaces_.size();
        for (usize index = 0; index < count; ++index) {
            const u32 material = self.surfaces_[index].material;
            if (self.surface_.see_through(material) == model::SeeThrough::None) {
                continue;
            }
            if (self.surface_.casts_when_opaque(material)) {
                self.surfaces_.push_back(self.surfaces_[index]);
                self.surfaces_.back().set_flags |= render::kInstanceShadowOnly;
            }
            self.surfaces_[index].blend = render::BlendMode::Translucent;
        }
        return {self.surfaces_.data(), self.surfaces_.size()};
    }

    static Status before_assemble(rendering::RenderGraph& graph,
                                  rendering::assembly::AssemblyView& view,
                                  rendering::assembly::FrameSinks& sinks, void* user) noexcept {
        auto& self = *static_cast<ModelScene*>(user);
        rendering::pipeline::FrameRecorder& recorder = self.scene_.recorder();
        recorder.set_draw_pipeline(&pipeline, user);
        self.own_surfaces_ = sinks.surfaces;
        self.own_surfaces_user_ = sinks.surfaces_user;
        sinks.surfaces = &surfaces;
        sinks.surfaces_user = user;
        self.surface_.surround(self.about_);
        // No history: each frame is its own, so two of them compare.
        view.cut = true;
        rendering::TextureRequest request;
        request.name = "model shadow map";
        request.format = rhi::Format::R32Sfloat;
        request.width = kShadowExtent;
        request.height = kShadowExtent;
        request.extra_usage = rhi::TextureUsage::TransferSource;
        view.shadow_color =
            graph.import_texture(request, self.shadow_color_, rhi::ImageUse::Undefined);
        request.name = "model shadow depth";
        request.format = rhi::Format::D32Sfloat;
        request.extra_usage = rhi::TextureUsage{};
        view.shadow_depth =
            graph.import_texture(request, self.shadow_depth_, rhi::ImageUse::Undefined);
        recorder.set_shadow_targets(view.shadow_color, view.shadow_depth, kShadowExtent);
        const auto shadow = static_cast<usize>(rendering::FramePassKind::Shadow);
        sinks.passes[shadow] = recorder.sinks().passes[shadow];
        self.shadow_resource_ = view.shadow_color;
        self.reads_[0] =
            rendering::FrameResourceRead{view.shadow_color, rhi::Access::FragmentSampledRead};
        sinks.passes[static_cast<usize>(rendering::FramePassKind::Opaque)].reads =
            Span<const rendering::FrameResourceRead>(self.reads_, 1);
        sinks.passes[static_cast<usize>(rendering::FramePassKind::Transparent)].reads =
            Span<const rendering::FrameResourceRead>(self.reads_, 1);
        return ok();
    }

    static Status before_upload(rendering::pipeline::FrameUpload& upload, void* user) noexcept {
        auto& self = *static_cast<ModelScene*>(user);
        self.lights_.assign(upload.lights.begin(), upload.lights.end());
        const Vec3 travel = normalize(Vec3{-0.28F, -0.30F, -0.90F});
        for (rendering::GpuLight& light : self.lights_) {
            if (light.kind == rendering::kGpuLightDirectional) {
                light.direction[0] = travel.x;
                light.direction[1] = travel.y;
                light.direction[2] = travel.z;
            } else {
                light.intensity = 0.0F;
            }
        }
        upload.lights = Span<const rendering::GpuLight>(self.lights_.data(), self.lights_.size());
        // Only the box's placement follows the face; it was placed when the scene was built.
        self.instances_.assign(upload.instances.begin(), upload.instances.end());
        self.instances_[kModel].row2[3] =
            kCard.z + (self.card_.face == kFrontFace ? -kHalf : kHalf);
        upload.instances = Span<const rendering::pipeline::InstanceTransform>(
            self.instances_.data(), self.instances_.size());
        const Mat4 to_clip = shadow_to_clip(travel);
        for (u32 row = 0; row < 4U; ++row) {
            for (u32 column = 0; column < 4U; ++column) {
                upload.view.shadow_to_clip[(row * 4U) + column] = to_clip.at(row, column);
            }
        }
        return self.scene_.set_frame_textures({&self.slot_, 1});
    }

    static void record_copy(const rendering::PassContext& context, void* user) noexcept {
        const auto& copy = *static_cast<const Copy*>(user);
        rhi::BufferTextureCopy region;
        region.texture_extent = rhi::Extent3D{copy.width, copy.height, 1};
        context.commands->copy_texture_to_buffer(context.executor->texture(copy.source),
                                                 copy.buffer,
                                                 Span<const rhi::BufferTextureCopy>(&region, 1));
    }

    static void declare_copy(rendering::RenderGraph& graph, Copy& copy, const char* name) {
        rendering::BufferRequest request;
        request.name = name;
        request.size = u64{copy.width} * copy.height * copy.texel_bytes;
        request.extra_usage = rhi::BufferUsage::TransferDestination;
        const rendering::ResourceId destination = graph.import_buffer(request, copy.buffer);
        graph.add_pass(name, rhi::QueueKind::Graphics)
            .read(copy.source, rhi::Access::TransferRead)
            .write(destination, rhi::Access::TransferWrite)
            .record(&record_copy, &copy);
        graph.add_pass(name, rhi::QueueKind::Graphics)
            .read(destination, rhi::Access::HostRead)
            .side_effect();
    }

    static Status after_assemble(rendering::RenderGraph& graph,
                                 const rendering::FrameResources& resources, void* user) noexcept {
        auto& self = *static_cast<ModelScene*>(user);
        self.velocity_copy_ = Copy{resources.velocity, self.velocity_buffer_, kWidth, kHeight};
        declare_copy(graph, self.velocity_copy_, "model velocity capture");
        self.shadow_copy_ =
            Copy{self.shadow_resource_, self.shadow_buffer_, kShadowExtent, kShadowExtent};
        declare_copy(graph, self.shadow_copy_, "model shadow capture");
        return ok();
    }

    [[nodiscard]] static std::vector<u8> texels_of(Image image, u32 edge) {
        std::vector<u8> texels(static_cast<usize>(edge) * edge * 4U, 255U);
        for (u32 y = 0; y < edge; ++y) {
            for (u32 x = 0; x < edge; ++x) {
                u8* texel = &texels[((static_cast<usize>(y) * edge) + x) * 4U];
                if (image == Image::Halves) {
                    texel[x == 0 ? 1 : 0] = 0U;
                    texel[2] = 0U;
                    continue;
                }
                const f32 dx = ((static_cast<f32>(x) + 0.5F) / static_cast<f32>(edge)) - 0.5F;
                const f32 dy = ((static_cast<f32>(y) + 0.5F) / static_cast<f32>(edge)) - 0.5F;
                texel[3] = std::hypot(dx, dy) >= kHoleRadius ? 255U : 0U;
            }
        }
        return texels;
    }

    [[nodiscard]] bool create_texture(Image image) {
        render::RenderServerConfig config;
        config.debug_primitive_capacity = 16;
        config.debug_label_capacity = 4;
        rhi::SamplerDescription sampler;
        sampler.name = "model test sampler";
        if (!server_.configure(config) || !server_.initialize() ||
            !textures_.initialize(*device_, system_allocator(MemoryDomain::Gpu), sampler)) {
            return false;
        }
        const u32 edge = image == Image::Hole ? 64U : 2U;
        const std::vector<u8> texels = texels_of(image, edge);
        render::TextureRecord record;
        record.format = render::TextureFormat::Rgba8Unorm;
        record.usage_class = render::TextureUsageClass::Data;
        record.width = edge;
        record.height = edge;
        record.mip_levels = 1;
        record.name = Name::intern("model test image");
        const auto texture = server_.create_texture(record);
        if (!texture) {
            return false;
        }
        const rendering::pipeline::TextureUpload upload{*texture, {texels.data(), texels.size()}};
        return textures_.upload(server_, {&upload, 1}) && textures_.slots({&slot_, 1}) == 1U &&
               scene_.bind_material_texture(textures_.slot_of(*texture), {&slot_, 1}).has_value();
    }

    /// The cube as the skinning pass would write it, then again `kMoved` to the left.
    [[nodiscard]] bool create_skinned() {
        const pipeline_test::CubeMesh cube;
        std::vector<Vec3> positions;
        std::vector<render::PackedNormalTangent> frames;
        constexpr Vec3 kNormals[] = {{1, 0, 0},  {-1, 0, 0}, {0, 1, 0},
                                     {0, -1, 0}, {0, 0, 1},  {0, 0, -1}};
        for (const f32 step : {0.0F, kMoved}) {
            for (u32 vertex = 0; vertex < pipeline_test::kCubeVertices; ++vertex) {
                const f32* at = &cube.positions[usize{vertex} * 3U];
                positions.push_back(Vec3{at[0] - step, at[1], at[2]});
                const Vec3 normal = kNormals[vertex / 4U];
                frames.push_back(
                    render::pack_normal_tangent(normal, Vec3{normal.y, normal.z, normal.x}, 1.0F));
            }
        }
        const auto upload = [this](const void* bytes, usize size, rhi::BufferHandle& out) {
            rhi::BufferDescription description;
            description.name = "model test skinned stream";
            description.size = size;
            description.usage = rhi::BufferUsage::Vertex;
            description.memory = rhi::MemoryUse::Upload;
            const auto made = device_->create_buffer(description);
            if (!made) {
                return false;
            }
            out = *made;
            void* mapped = device_->buffer_mapped_pointer(out);
            if (mapped != nullptr) {
                std::memcpy(mapped, bytes, size);
            }
            return mapped != nullptr;
        };
        return upload(positions.data(), positions.size() * sizeof(Vec3), positions_) &&
               upload(frames.data(), frames.size() * sizeof(frames[0]), frames_);
    }

    [[nodiscard]] bool create_targets() {
        const auto readback = [this](u64 texels, rhi::BufferHandle& out) {
            rhi::BufferDescription description;
            description.name = "model readback";
            description.size = texels * 4U;
            description.usage = rhi::BufferUsage::TransferDestination;
            description.memory = rhi::MemoryUse::Readback;
            const auto made = device_->create_buffer(description);
            out = made ? *made : rhi::BufferHandle{};
            return made.has_value();
        };
        const auto target = [this](rhi::Format format, rhi::TextureUsage usage,
                                   rhi::TextureHandle& out) {
            rhi::TextureDescription description;
            description.name = "model shadow map";
            description.format = format;
            description.extent = rhi::Extent3D{kShadowExtent, kShadowExtent, 1};
            description.usage = usage;
            const auto made = device_->create_texture(description);
            out = made ? *made : rhi::TextureHandle{};
            return made.has_value();
        };
        if (!readback(kPixels, velocity_buffer_) ||
            !readback(u64{kShadowExtent} * kShadowExtent, shadow_buffer_) ||
            !target(rhi::Format::R32Sfloat,
                    rhi::TextureUsage::ColorAttachment | rhi::TextureUsage::Sampled |
                        rhi::TextureUsage::TransferSource,
                    shadow_color_) ||
            !target(rhi::Format::D32Sfloat, rhi::TextureUsage::DepthStencilAttachment,
                    shadow_depth_)) {
            return false;
        }
        rhi::TextureViewDescription view;
        view.name = "model shadow map";
        view.texture = shadow_color_;
        const auto made = device_->create_texture_view(view);
        shadow_view_ = made ? *made : rhi::TextureViewHandle{};
        return made.has_value();
    }

    rhi::Device* device_ = nullptr;
    FrameScene scene_;
    render::RenderServer server_;
    rendering::pipeline::MaterialTextureTable textures_;
    model::ModelSurface surface_;
    Card card_;
    rendering::pipeline::MaterialTextureSlot slot_;
    rhi::BufferHandle velocity_buffer_;
    rhi::BufferHandle shadow_buffer_;
    rhi::BufferHandle positions_;
    rhi::BufferHandle frames_;
    rhi::TextureHandle shadow_color_;
    rhi::TextureHandle shadow_depth_;
    rhi::TextureViewHandle shadow_view_;
    rendering::ResourceId shadow_resource_ = rendering::kInvalidResource;
    rendering::FrameResourceRead reads_[1] = {};
    Copy velocity_copy_;
    Copy shadow_copy_;
    std::vector<rendering::GpuLight> lights_;
    decltype(rendering::assembly::FrameSinks::surfaces) own_surfaces_ = nullptr;
    void* own_surfaces_user_ = nullptr;
    std::vector<rendering::DrawSurface> surfaces_;
    model::Surroundings about_;
    std::vector<rendering::pipeline::InstanceTransform> instances_;
    bool ready_ = false;
};

[[nodiscard]] i32 channel(u32 texel, u32 index) noexcept {
    return static_cast<i32>((texel >> (index * 8U)) & 0xFFU);
}

/// The largest difference of any channel.
[[nodiscard]] i32 step_between(u32 a, u32 b) noexcept {
    i32 worst = 0;
    for (u32 index = 0; index < 3U; ++index) {
        worst = std::max(worst, std::abs(channel(a, index) - channel(b, index)));
    }
    return worst;
}

[[nodiscard]] usize differing(const std::vector<u32>& a, const std::vector<u32>& b) noexcept {
    usize count = 0;
    for (usize pixel = 0; pixel < a.size(); ++pixel) {
        count += step_between(a[pixel], b[pixel]) > 2 ? 1U : 0U;
    }
    return count;
}

/// The shadow map's texels the card stands in front of.
[[nodiscard]] usize raised(const std::vector<f32>& map, const std::vector<f32>& without) noexcept {
    usize count = 0;
    for (usize texel = 0; texel < map.size(); ++texel) {
        count += map[texel] > without[texel] ? 1U : 0U;
    }
    return count;
}

/// Where a texture coordinate of the front card is on the screen, in pixels: `u` runs up it.
[[nodiscard]] Vec2 on_screen(const FrameScene& scene, f32 u, f32 v) noexcept {
    const Vec4 clip =
        scene.projection() * Vec4{kCard.x + ((v - 0.5F) * 2.0F * kHalf),
                                  kCard.y + ((u - 0.5F) * 2.0F * kHalf), kCard.z, 1.0F};
    return Vec2{((clip.x / clip.w * 0.5F) + 0.5F) * kWidth,
                (0.5F - (clip.y / clip.w * 0.5F)) * kHeight};
}

[[nodiscard]] usize pixel_at(const FrameScene& scene, f32 u, f32 v) noexcept {
    const Vec2 at = on_screen(scene, u, v);
    return (static_cast<usize>(at.y) * kWidth) + static_cast<usize>(at.x);
}

struct Fixture {
    render_test::DeviceFixture device{"vulkan", "cy_model_surface"};
    [[nodiscard]] bool skip() const {
        if (device.is(rhi::BackendKind::Vulkan)) {
            return false;
        }
        device.report_skip();
        return true;
    }
};

[[nodiscard]] f32 share(usize part, usize all) noexcept {
    return static_cast<f32>(part) / static_cast<f32>(all);
}

}  // namespace

CY_TEST_CASE("(a) the frame and its shadow map cut the same texels out") {
    Fixture fixture;
    if (fixture.skip()) {
        return;
    }
    ModelScene scene(fixture.device);
    CY_REQUIRE(scene.ready());
    Card card;
    Frame none;
    Frame whole;
    Frame cut;
    Frame gone;
    card.drawn = false;
    CY_REQUIRE(scene.render(card, none));
    card.drawn = true;
    card.traits.two_sided = true;
    CY_REQUIRE(scene.render(card, whole));
    card.traits.cutoff = 0.5F;
    CY_REQUIRE(scene.render(card, cut));
    // Half the factor's alpha takes the solid texels under a cutoff over a half.
    card.alpha = 0.5F;
    card.traits.cutoff = 0.6F;
    CY_REQUIRE(scene.render(card, gone));

    const usize hole = pixel_at(scene.scene(), 0.5F, 0.5F);
    const usize solid = pixel_at(scene.scene(), 0.08F, 0.08F);
    CY_CHECK_GT(step_between(whole.pixels[hole], none.pixels[hole]), 20);
    CY_CHECK_LE(step_between(cut.pixels[hole], none.pixels[hole]), 2);
    CY_CHECK_LE(step_between(cut.pixels[solid], whole.pixels[solid]), 2);
    const f32 removed = std::numbers::pi_v<f32> * kHoleRadius * kHoleRadius;
    const f32 on_the_screen =
        1.0F - share(differing(cut.pixels, none.pixels), differing(whole.pixels, none.pixels));
    const f32 in_the_map =
        1.0F - share(raised(cut.shadow, none.shadow), raised(whole.shadow, none.shadow));
    CY_TEST_MESSAGE("cut out: ", removed, " of the card, ", on_the_screen, " of the screen, ",
                    in_the_map, " of the shadow");
    CY_CHECK_LE(std::fabs(on_the_screen - removed), 0.03F);
    CY_CHECK_LE(std::fabs(in_the_map - removed), 0.03F);
    CY_CHECK_EQ(differing(gone.pixels, none.pixels), 0U);
    CY_CHECK_EQ(fixture.device.validation_errors(), 0U);
}

CY_TEST_CASE("(b) the back of a two-sided card is shaded as the card turned round") {
    Fixture fixture;
    if (fixture.skip()) {
        return;
    }
    ModelScene scene(fixture.device);
    CY_REQUIRE(scene.ready());
    Card card;
    Frame none;
    Frame front;
    Frame behind;
    Frame one_sided;
    card.drawn = false;
    CY_REQUIRE(scene.render(card, none));
    card.drawn = true;
    card.traits.two_sided = true;
    CY_REQUIRE(scene.render(card, front));
    card.face = kBackFace;
    CY_REQUIRE(scene.render(card, behind));
    card.traits = {};
    CY_REQUIRE(scene.render(card, one_sided));

    const usize middle = pixel_at(scene.scene(), 0.3F, 0.3F);
    CY_CHECK_GT(step_between(front.pixels[middle], none.pixels[middle]), 20);
    CY_CHECK_LE(step_between(front.pixels[middle], behind.pixels[middle]), 2);
    CY_CHECK_EQ(differing(one_sided.pixels, none.pixels), 0U);
    CY_CHECK_EQ(fixture.device.validation_errors(), 0U);
}

CY_TEST_CASE("(c) a texture that clamps keeps its far edge out, and one that repeats does not") {
    Fixture fixture;
    if (fixture.skip()) {
        return;
    }
    ModelScene scene(fixture.device, Image::Halves);
    CY_REQUIRE(scene.ready());
    Card card;
    Frame repeats;
    Frame clamps;
    Frame mirrors;
    CY_REQUIRE(scene.render(card, repeats));
    card.traits.maps[0] = {model::Wrap::Clamp, model::Wrap::Repeat, 2, 2};
    CY_REQUIRE(scene.render(card, clamps));
    card.traits.maps[0].u = model::Wrap::Mirror;
    CY_REQUIRE(scene.render(card, mirrors));

    // Two texels across: the coordinate 0.02 is half the red one and half the green one when the
    // image repeats, and the red one alone when it stops.
    const usize edge = pixel_at(scene.scene(), 0.02F, 0.5F);
    const usize inside = pixel_at(scene.scene(), 0.25F, 0.5F);
    CY_CHECK_GT(channel(repeats.pixels[edge], 1), 60);
    CY_CHECK_LE(channel(clamps.pixels[edge], 1), channel(clamps.pixels[inside], 1) + 2);
    CY_CHECK_GT(channel(clamps.pixels[edge], 0), 100);
    CY_CHECK_LE(step_between(mirrors.pixels[edge], clamps.pixels[edge]), 2);
    CY_CHECK_LE(step_between(repeats.pixels[inside], clamps.pixels[inside]), 2);
    CY_CHECK_EQ(fixture.device.validation_errors(), 0U);
}

CY_TEST_CASE("(d) a material that asks for nothing is the frame's own to draw") {
    Fixture fixture;
    if (fixture.skip()) {
        return;
    }
    ModelScene scene(fixture.device);
    CY_REQUIRE(scene.ready());
    model::ModelSurface surface;
    CY_REQUIRE(surface.create(fixture.device.device(), scene.scene().pipelines(), 4, false));
    rendering::pipeline::DrawPipelineSelection out;
    using rendering::pipeline::FramePipelineKind;
    CY_CHECK_FALSE(surface.wanted());
    CY_CHECK_FALSE(surface.select(FramePipelineKind::Opaque, 0, false, out));
    model::SurfaceTraits wraps;
    wraps.maps[2] = {model::Wrap::Repeat, model::Wrap::Mirror, 8, 8};
    surface.set(3, wraps);
    surface.place(0);
    CY_CHECK(surface.wanted());
    CY_CHECK_FALSE(surface.select(FramePipelineKind::Opaque, 2, false, out));
    CY_CHECK_FALSE(surface.select(FramePipelineKind::Depth, 3, false, out));
    CY_CHECK(surface.select(FramePipelineKind::Opaque, 3, false, out));
    CY_CHECK_FALSE(surface.select(FramePipelineKind::Transparent, 3, false, out));
    // Made for rigid draws alone, and for four materials.
    CY_CHECK_FALSE(surface.select(FramePipelineKind::Opaque, 3, true, out));
    surface.set(9, wraps);
    CY_CHECK_FALSE(surface.select(FramePipelineKind::Opaque, 9, false, out));
}

CY_TEST_CASE("(e) a skinned card is drawn and moves as the frame's own draws and moves it") {
    Fixture fixture;
    if (fixture.skip()) {
        return;
    }
    ModelScene scene(fixture.device);
    CY_REQUIRE(scene.ready());
    Card card;
    Frame none;
    Frame own;
    Frame ours;
    Frame cut;
    Frame rigid;
    card.drawn = false;
    CY_REQUIRE(scene.render(card, none));
    card.drawn = true;
    card.skinned = true;
    CY_REQUIRE(scene.render(card, own));
    card.traits.two_sided = true;
    CY_REQUIRE(scene.render(card, ours));
    card.traits.cutoff = 0.5F;
    CY_REQUIRE(scene.render(card, cut));
    card.skinned = false;
    CY_REQUIRE(scene.render(card, rigid));

    CY_CHECK_GT(differing(own.pixels, none.pixels), 1000U);
    CY_CHECK_EQ(differing(own.pixels, ours.pixels), 0U);
    f32 apart = 0.0F;
    for (usize pixel = 0; pixel < kPixels; ++pixel) {
        apart = std::max(apart, length(own.velocity[pixel] - ours.velocity[pixel]));
    }
    CY_CHECK_LE(apart, 1e-4F);
    CY_CHECK_GT(length(ours.velocity[pixel_at(scene.scene(), 0.5F, 0.5F)]), 0.005F);
    CY_CHECK_LE(share(differing(cut.pixels, rigid.pixels), differing(rigid.pixels, none.pixels)),
                0.01F);
    CY_CHECK(cut.shadow == rigid.shadow);
    CY_CHECK_EQ(fixture.device.validation_errors(), 0U);
}

CY_TEST_CASE("(f) a blended card is as solid as its alpha, and casts where it is half opaque") {
    Fixture fixture;
    if (fixture.skip()) {
        return;
    }
    ModelScene scene(fixture.device);
    CY_REQUIRE(scene.ready());
    Card card;
    card.traits.two_sided = true;
    Frame none;
    Frame solid;
    Frame cut;
    card.drawn = false;
    CY_REQUIRE(scene.render(card, none));
    card.drawn = true;
    CY_REQUIRE(scene.render(card, solid));
    card.traits.cutoff = 0.5F;
    CY_REQUIRE(scene.render(card, cut));

    card.traits.cutoff = 0.0F;
    card.traits.see_through = model::SeeThrough::Blend;
    Frame full;
    Frame half;
    Frame empty;
    Frame behind;
    Frame skinned;
    CY_REQUIRE(scene.render(card, full));
    card.alpha = 0.4F;
    CY_REQUIRE(scene.render(card, half));
    card.face = kBackFace;
    CY_REQUIRE(scene.render(card, behind));
    card.face = kFrontFace;
    card.skinned = true;
    CY_REQUIRE(scene.render(card, skinned));
    card.skinned = false;
    card.alpha = 0.0F;
    CY_REQUIRE(scene.render(card, empty));

    const usize middle = pixel_at(scene.scene(), 0.08F, 0.08F);
    const usize hole = pixel_at(scene.scene(), 0.5F, 0.5F);
    CY_CHECK_GT(step_between(solid.pixels[middle], none.pixels[middle]), 40);
    CY_CHECK_LE(step_between(full.pixels[middle], solid.pixels[middle]), 2);
    CY_CHECK_LE(step_between(full.pixels[hole], none.pixels[hole]), 1);
    CY_CHECK_EQ(differing(empty.pixels, none.pixels), 0U);
    for (u32 lane = 0; lane < 3U; ++lane) {
        CY_CHECK_GT(channel(half.pixels[middle], lane), channel(none.pixels[middle], lane) + 5);
        CY_CHECK_LT(channel(half.pixels[middle], lane), channel(solid.pixels[middle], lane) - 5);
    }
    CY_CHECK_LE(step_between(half.pixels[middle], behind.pixels[middle]), 2);
    CY_CHECK_EQ(differing(half.pixels, skinned.pixels), 0U);
    // The shadow is the cut-out's while the solid part is half opaque, and then none.
    CY_CHECK_GT(raised(full.shadow, none.shadow), 100U);
    CY_CHECK(full.shadow == cut.shadow);
    CY_CHECK(half.shadow == none.shadow);
    CY_CHECK_EQ(fixture.device.validation_errors(), 0U);
}

CY_TEST_CASE("(g) glass tints what is behind it, reflects what is about it and throws no shadow") {
    Fixture fixture;
    if (fixture.skip()) {
        return;
    }
    ModelScene scene(fixture.device);
    CY_REQUIRE(scene.ready());
    Card card;
    card.roughness = 0.0F;
    Frame none;
    card.drawn = false;
    CY_REQUIRE(scene.render(card, none));
    card.drawn = true;
    card.traits.see_through = model::SeeThrough::Glass;
    card.traits.transmission = 1.0F;
    card.colour = Vec3{1.0F, 1.0F, 1.0F};
    Frame clear;
    Frame green;
    Frame bright;
    Frame skinned;
    CY_REQUIRE(scene.render(card, clear));
    card.colour = Vec3{0.1F, 1.0F, 0.1F};
    CY_REQUIRE(scene.render(card, green));
    card.skinned = true;
    CY_REQUIRE(scene.render(card, skinned));
    card.skinned = false;
    card.colour = Vec3{1.0F, 1.0F, 1.0F};
    constexpr Vec3 kWhite{1.0e5F, 1.0e5F, 1.0e5F};
    scene.surround(model::Surroundings{kWhite, kWhite, kWhite});
    CY_REQUIRE(scene.render(card, bright));

    const usize middle = pixel_at(scene.scene(), 0.08F, 0.08F);
    const auto lane = [middle](const Frame& frame, u32 index) {
        return channel(frame.pixels[middle], index);
    };
    CY_TEST_MESSAGE("behind ", lane(none, 0), " ", lane(none, 1), ", clear ", lane(clear, 0), " ",
                    lane(clear, 1), ", green ", lane(green, 0), " ", lane(green, 1), ", bright ",
                    lane(bright, 0));
    CY_CHECK_LE(step_between(clear.pixels[middle], none.pixels[middle]), 8);
    CY_CHECK_LE(std::abs(lane(green, 1) - lane(clear, 1)), 2);
    CY_CHECK_LT(lane(green, 0) * 3, lane(clear, 0) * 2);
    CY_CHECK_LT(lane(green, 2) * 3, lane(clear, 2) * 2);
    CY_CHECK_GT(lane(bright, 0), lane(clear, 0) + 10);
    CY_CHECK_EQ(differing(green.pixels, skinned.pixels), 0U);
    CY_CHECK(green.shadow == none.shadow);
    CY_CHECK_EQ(fixture.device.validation_errors(), 0U);
}

CY_TEST_CASE("(h) only a transparent draw of a see-through material is this module's to blend") {
    Fixture fixture;
    if (fixture.skip()) {
        return;
    }
    ModelScene scene(fixture.device);
    CY_REQUIRE(scene.ready());
    model::ModelSurface surface;
    CY_REQUIRE(surface.create(fixture.device.device(), scene.scene().pipelines(), 4, false));
    using rendering::pipeline::DrawPipelineSelection;
    using rendering::pipeline::FramePipelineKind;
    CY_CHECK_FALSE(surface.sees_through());
    model::SurfaceTraits blend;
    blend.see_through = model::SeeThrough::Blend;
    model::SurfaceTraits glass;
    glass.see_through = model::SeeThrough::Glass;
    glass.transmission = 1.0F;
    surface.set(1, blend);
    surface.set(2, glass);
    blend.two_sided = true;
    glass.two_sided = true;
    surface.set(3, blend);
    surface.place(0);
    CY_CHECK(surface.sees_through());
    CY_CHECK(surface.casts_when_opaque(1));
    CY_CHECK_FALSE(surface.casts_when_opaque(2));
    const auto draws = [&surface](u32 material) {
        DrawPipelineSelection out;
        return surface.select(FramePipelineKind::Transparent, material, false, out)
                   ? 1U + out.again_count
                   : 0U;
    };
    CY_CHECK_EQ(draws(0), 0U);
    CY_CHECK_EQ(draws(1), 1U);
    CY_CHECK_EQ(draws(2), 2U);
    CY_CHECK_EQ(draws(3), 2U);
    surface.set(2, glass);
    surface.place(0);
    CY_CHECK_EQ(draws(2), 4U);
    // What a material that is no longer see-through leaves behind is nothing.
    for (u32 slot = 1; slot < 4U; ++slot) {
        surface.set(slot, {});
    }
    CY_CHECK_FALSE(surface.sees_through());
}
