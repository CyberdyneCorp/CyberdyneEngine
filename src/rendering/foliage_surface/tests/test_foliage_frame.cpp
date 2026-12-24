// SPDX-License-Identifier: MIT
// render.foliage_surface, the frame — a card of leaf drawn by the engine's forward frame through
// this module's pipelines, with validation and synchronisation validation on.
//
// ================================================================================================
// THE SCENE
// ================================================================================================
//
// `pipeline_test::FrameScene` with its boxes moved out of view and box 1 reduced to ONE FACE of its
// cube, a card a metre and more across that faces the camera or turns its back to it. Its texture
// is white with a round hole in the alpha. The scene has no lightmap coordinates, so the frame
// binds the texture's in their place and a vertex's height on the plant is its u, which on this
// card runs UP: the bottom edge is the ground and the top edge sways.
//
//   (a) the hole is the frame without the card, the rest is the card, and the shadow map loses the
//       same share: the prepass, the opaque pass and the shadow pass agree about the cut-out;
//   (b) a card seen from behind is drawn, and shaded as the same card turned round would be; drawn
//       as wood it is not there at all;
//   (c) light comes through a leaf with the sun behind it, and through none that is opaque;
//   (d) in still air the frame is the same bytes at every time and nothing has moved; in wind the
//       card moves, and its motion vectors are the displacement `cy::foliage` computes;
//   (e) the two levels of a cross-fade keep complementary pixels;
//   (f) needles thinner than a pixel keep their share of it, and do not fuse into a flake;
//   (k) a leaf's slope is its normal image's first two channels and its openness its other image's
//       first, whatever else either holds.

#include "device.h"
#include "frame_scene.h"

#include <cy/core/memory/system_allocator.h>
#include <cy/foliage/wind.h>
#include <cy/rendering/foliage_surface/coverage_mips.h>
#include <cy/rendering/foliage_surface/foliage_surface.h>
#include <cy/rendering/foliage_surface/level_fade.h>
#include <cy/rendering/graph/executor.h>
#include <cy/rendering/material/standard.h>
#include <cy/rendering/pipeline/material_textures.h>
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
namespace plants = cy::rendering::foliage;

namespace {

constexpr u32 kPixels = kWidth * kHeight;
constexpr u32 kPlant = 1;
/// The boxes that share the plant's material, so their draws and its are neighbours in the list.
constexpr u32 kCrowd[3] = {kPlant, kPlant + pipeline_test::kMaterialCount,
                           kPlant + (2U * pipeline_test::kMaterialCount)};
/// The cube's faces in `CubeMesh`'s order: the fifth looks along +z, at the camera.
constexpr u32 kFrontFace = 4;
constexpr u32 kBackFace = 5;
constexpr f32 kHalf = 0.8F;
constexpr Vec3 kCard{0.0F, 0.0F, -4.0F};
constexpr u32 kTextureEdge = 64;
/// The needles': several texels to a pixel, so one is thinner than the pixel that sees it.
constexpr u32 kNeedleEdge = 512;
constexpr u32 kNeedlePitch = 8;
constexpr f32 kHoleRadius = 0.3F;
constexpr u32 kShadowExtent = 256;
constexpr u32 kShadowSlot = 63;

Allocator& allocator() noexcept {
    return system_allocator(MemoryDomain::Renderer);
}

/// What the card's texture is: white, with this in the alpha.
enum class Leaf : u8 { Hole, Needles };

struct Card {
    bool drawn = true;
    /// `DrawSurface`'s, on the card's own draw.
    u32 set_flags = 0;
    u32 clear_flags = 0;
    u32 face = kFrontFace;
    bool two_sided = true;
    f32 cutoff = 0.0F;
    Vec3 transmission{0.0F, 0.0F, 0.0F};
    u32 fade = 0;
    /// No history: each frame is its own, so two of them compare. Motion needs the frame before.
    bool cut = true;
    /// Where the plants stand from the eye, beyond `kCard`: a camera moved the other way.
    Vec3 shift{0.0F, 0.0F, 0.0F};
    /// Which way the sun travels.
    Vec3 sun{-0.28F, -0.30F, -0.90F};
};

struct Frame {
    std::vector<u32> pixels;
    std::vector<Vec2> velocity;
    std::vector<f32> shadow;
    /// The opaque pass's own output, before the resolve: four half floats a pixel.
    std::vector<u64> radiance;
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

class PlantScene {
public:
    /// `crowd` is three plants rather than one, no two alike: see `crowd_row`.
    explicit PlantScene(render_test::DeviceFixture& fixture, Leaf leaf = Leaf::Hole,
                        bool crowd = false)
        : crowd_(crowd),
          device_(&fixture.device()),
          scene_(allocator()),
          server_(system_allocator(MemoryDomain::Gpu)) {
        FrameSceneHooks hooks;
        hooks.user = this;
        hooks.configure = [](rendering::assembly::AssemblyDescription& description,
                             void* /*user*/) noexcept { description.pin_jitter = true; };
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
        ready_ = create_texture(leaf) && create_targets() && create_surface();
        // The scene's first frame has no frame before it, with a cut or without one.
        Frame first;
        ready_ = ready_ && render(Card{}, plants::WindFrame{}, first);
    }

    ~PlantScene() {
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
             {velocity_buffer_, shadow_buffer_, radiance_buffer_}) {
            if (!buffer.is_null()) {
                device_->destroy_buffer(buffer);
            }
        }
    }
    PlantScene(const PlantScene&) = delete;
    PlantScene& operator=(const PlantScene&) = delete;

    [[nodiscard]] bool ready() const noexcept { return ready_; }
    [[nodiscard]] const FrameScene& scene() const noexcept { return scene_; }
    /// The leaf's normal and openness images, a colour each. The texture keeps what it was given
    /// for the life of the scene.
    [[nodiscard]] bool bind_images(const u8 (&normal)[4], const u8 (&openness)[4]) {
        const rendering::StandardParameters ids;
        const std::pair<rendering::ParameterId, const u8*> images[] = {
            {ids.normal_texture, normal}, {ids.detail_texture, openness}};
        rendering::MaterialTable& table = scene_.assembly().materials();
        for (const auto& [parameter, colour] : images) {
            const auto texture = upload_colour(colour);
            if (!texture ||
                !table.set_texture(scene_.material_program(), scene_.material_slots()[kPlant],
                                   parameter, textures_.slot_of(*texture))) {
                return false;
            }
        }
        resident_ = static_cast<u32>(textures_.slots({slots_, std::size(slots_)}));
        return resident_ <= std::size(slots_);
    }
    void set_instancing(bool on) noexcept { scene_.recorder().set_instancing(on); }

    [[nodiscard]] bool render(const Card& card, const plants::WindFrame& wind, Frame& out) {
        card_ = card;
        // One slot is enough: `render` waits for the device.
        surface_.place(0, wind);
        rendering::MaterialTable& table = scene_.assembly().materials();
        const rendering::MaterialProgram& program = scene_.material_program();
        const u32 material = scene_.material_slots()[kPlant];
        const rendering::StandardParameters ids;
        const Vec4 through{card.transmission.x, card.transmission.y, card.transmission.z, 1.0F};
        rendering::assembly::AssemblyReport report;
        if (!table.set_float(program, material, ids.alpha_cutoff, card.cutoff) ||
            !table.set_color(program, material, ids.subsurface_color, through) ||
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
        const auto* radiance =
            static_cast<const u64*>(device_->buffer_mapped_pointer(radiance_buffer_));
        out.radiance.assign(radiance, radiance + kPixels);
        return true;
    }

private:
    static void place_box(u32 which, Vec3& centre, f32& half, void* user) noexcept {
        const auto& self = *static_cast<PlantScene*>(user);
        if (self.plant_at(which) != 3U) {
            centre = self.centre_of(kFrontFace);
            half = kHalf;
        } else {
            centre = Vec3{static_cast<f32>(which) * 3.0F, 0.0F, 60.0F};
        }
    }

    /// The box whose `face` lies in the card's plane.
    [[nodiscard]] static Vec3 centre_of(u32 face) noexcept {
        return Vec3{kCard.x, kCard.y, kCard.z + (face == kFrontFace ? -kHalf : kHalf)};
    }

    /// Which plant of the crowd `slot` is, or 3 for a slot that is no plant in this frame.
    [[nodiscard]] u32 plant_at(u32 slot) const noexcept {
        const auto* found = std::ranges::find(kCrowd, slot);
        const auto which = static_cast<u32>(found - std::begin(kCrowd));
        return which == 0U || crowd_ ? which : 3U;
    }

    /// Everything a plant has of its own: its place, one behind the other so they overlap, its
    /// tint and its phase. Its fade is `before_upload`'s.
    void crowd_row(u32 which, rendering::pipeline::InstanceTransform& row) const noexcept {
        const f32 step = static_cast<f32>(which);
        const Vec3 centre = centre_of(card_.face);
        row.row0[3] = centre.x + card_.shift.x + ((step - 1.0F) * kHalf * (crowd_ ? 1.2F : 0.0F));
        row.row1[3] = centre.y + card_.shift.y;
        row.row2[3] = centre.z + card_.shift.z - (step * 0.4F);
        if (!crowd_) {
            row.tint[3] = 0.0F;
            return;
        }
        for (u32 column = 0; column < 3U; ++column) {
            row.row0[column] = column == 0U ? 2.0F * kHalf : 0.0F;
            row.row1[column] = column == 1U ? 2.0F * kHalf : 0.0F;
            row.row2[column] = column == 2U ? 2.0F * kHalf : 0.0F;
            row.tint[column] = column == which ? 1.0F : 0.3F;
        }
        row.tint[3] = step * 1.7F;
    }

    static bool geometry(u32 which, rendering::pipeline::DrawGeometry& out, void* user) noexcept {
        const auto& self = *static_cast<PlantScene*>(user);
        if (self.plant_at(which) == 3U) {
            return false;
        }
        out.indices = self.scene_.index_buffer();
        out.first_index = self.card_.face * 6U;
        out.index_count = self.card_.drawn ? 6U : 0U;
        return true;
    }

    static bool pipeline(rendering::pipeline::FramePipelineKind kind,
                         const render::DrawItem& /*item*/,
                         const rendering::GpuDrawInstance& instance, void* user,
                         rendering::pipeline::DrawPipelineSelection& out) noexcept {
        const auto& self = *static_cast<PlantScene*>(user);
        return self.plant_at(instance.instance_slot) != 3U &&
               self.surface_.select(kind, self.card_.two_sided, out);
    }

    /// The scene's, with the card's flags on the plants' draws.
    static Span<const rendering::DrawSurface> surfaces(const rendering::VisibleInstance& instance,
                                                       void* user) noexcept {
        auto& self = *static_cast<PlantScene*>(user);
        const Span<const rendering::DrawSurface> found =
            self.scene_surfaces_(instance, self.scene_surfaces_user_);
        if (self.plant_at(instance.slot) == 3U) {
            return found;
        }
        self.plant_draws_.assign(found.begin(), found.end());
        for (rendering::DrawSurface& surface : self.plant_draws_) {
            surface.set_flags = self.card_.set_flags;
            surface.clear_flags = self.card_.clear_flags;
        }
        return {self.plant_draws_.data(), self.plant_draws_.size()};
    }

    static Status before_assemble(rendering::RenderGraph& graph,
                                  rendering::assembly::AssemblyView& view,
                                  rendering::assembly::FrameSinks& sinks, void* user) noexcept {
        auto& self = *static_cast<PlantScene*>(user);
        rendering::pipeline::FrameRecorder& recorder = self.scene_.recorder();
        recorder.set_draw_pipeline(&pipeline, user);
        view.cut = self.card_.cut;
        rendering::TextureRequest request;
        request.name = "plant shadow map";
        request.format = rhi::Format::R32Sfloat;
        request.width = kShadowExtent;
        request.height = kShadowExtent;
        request.extra_usage = rhi::TextureUsage::TransferSource;
        view.shadow_color =
            graph.import_texture(request, self.shadow_color_, rhi::ImageUse::Undefined);
        request.name = "plant shadow depth";
        request.format = rhi::Format::D32Sfloat;
        request.extra_usage = rhi::TextureUsage{};
        view.shadow_depth =
            graph.import_texture(request, self.shadow_depth_, rhi::ImageUse::Undefined);
        recorder.set_shadow_targets(view.shadow_color, view.shadow_depth, kShadowExtent);
        self.scene_surfaces_ = sinks.surfaces;
        self.scene_surfaces_user_ = sinks.surfaces_user;
        sinks.surfaces = &surfaces;
        sinks.surfaces_user = user;
        const auto shadow = static_cast<usize>(rendering::FramePassKind::Shadow);
        sinks.passes[shadow] = recorder.sinks().passes[shadow];
        self.shadow_resource_ = view.shadow_color;
        self.reads_[0] =
            rendering::FrameResourceRead{view.shadow_color, rhi::Access::FragmentSampledRead};
        sinks.passes[static_cast<usize>(rendering::FramePassKind::Opaque)].reads =
            Span<const rendering::FrameResourceRead>(self.reads_, 1);
        return ok();
    }

    static Status before_upload(rendering::pipeline::FrameUpload& upload, void* user) noexcept {
        auto& self = *static_cast<PlantScene*>(user);
        self.lights_.assign(upload.lights.begin(), upload.lights.end());
        u32 sun = 0;
        const Vec3 travel = normalize(self.card_.sun);
        for (u32 index = 0; index < self.lights_.size(); ++index) {
            if (self.lights_[index].kind == rendering::kGpuLightDirectional) {
                sun = index;
                self.lights_[index].direction[0] = travel.x;
                self.lights_[index].direction[1] = travel.y;
                self.lights_[index].direction[2] = travel.z;
            } else {
                // The sun alone, so what falls on the card has one direction.
                self.lights_[index].intensity = 0.0F;
            }
        }
        upload.lights = Span<const rendering::GpuLight>(self.lights_.data(), self.lights_.size());
        self.instances_.assign(upload.instances.begin(), upload.instances.end());
        // The box the drawn face belongs to, so either face lies in the card's plane.
        for (u32 which = 0; which < (self.crowd_ ? 3U : 1U); ++which) {
            self.crowd_row(which, self.instances_[kCrowd[which]]);
        }
        upload.instances = Span<const rendering::pipeline::InstanceTransform>(
            self.instances_.data(), self.instances_.size());
        self.draws_.assign(upload.draws.begin(), upload.draws.end());
        for (rendering::GpuDrawInstance& draw : self.draws_) {
            const u32 which = self.plant_at(draw.instance_slot);
            if (which < 3U) {
                draw.parameter_offset = self.card_.fade;
            }
            // In a crowd the second stands in the first one's shadow and receives none, and the
            // last is half way through a cross-fade.
            if (which == 1U) {
                draw.flags &= ~static_cast<u32>(render::kInstanceReceivesShadow);
            } else if (which == 2U) {
                draw.parameter_offset = plants::pack_fade(0.5F, true);
            }
        }
        upload.draws =
            Span<const rendering::GpuDrawInstance>(self.draws_.data(), self.draws_.size());
        const Mat4 to_clip = shadow_to_clip(travel);
        for (u32 row = 0; row < 4U; ++row) {
            for (u32 column = 0; column < 4U; ++column) {
                upload.view.shadow_to_clip[(row * 4U) + column] = to_clip.at(row, column);
            }
        }
        upload.view.shadow_control[0] = kShadowSlot;
        upload.view.shadow_control[1] = sun;
        upload.view.shadow_control[2] = kShadowExtent;
        upload.view.shadow_control[3] = 1U;
        std::vector<rendering::pipeline::MaterialTextureSlot> slots(self.slots_,
                                                                    self.slots_ + self.resident_);
        slots.push_back({kShadowSlot, self.shadow_view_});
        return self.scene_.set_frame_textures({slots.data(), slots.size()});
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
        auto& self = *static_cast<PlantScene*>(user);
        self.velocity_copy_ = Copy{resources.velocity, self.velocity_buffer_, kWidth, kHeight};
        declare_copy(graph, self.velocity_copy_, "plant velocity capture");
        self.shadow_copy_ =
            Copy{self.shadow_resource_, self.shadow_buffer_, kShadowExtent, kShadowExtent};
        declare_copy(graph, self.shadow_copy_, "plant shadow capture");
        self.radiance_copy_ = Copy{resources.color, self.radiance_buffer_, kWidth, kHeight, 8};
        declare_copy(graph, self.radiance_copy_, "plant radiance capture");
        return ok();
    }

    [[nodiscard]] static bool solid(Leaf leaf, u32 x, u32 y) noexcept {
        if (leaf == Leaf::Needles) {
            return x % kNeedlePitch < kNeedlePitch / 4U;
        }
        const f32 dx = ((static_cast<f32>(x) + 0.5F) / kTextureEdge) - 0.5F;
        const f32 dy = ((static_cast<f32>(y) + 0.5F) / kTextureEdge) - 0.5F;
        return std::hypot(dx, dy) >= kHoleRadius;
    }

    [[nodiscard]] bool create_texture(Leaf leaf) {
        render::RenderServerConfig config;
        config.debug_primitive_capacity = 16;
        config.debug_label_capacity = 4;
        rhi::SamplerDescription sampler;
        sampler.name = "plant test sampler";
        if (!server_.configure(config) || !server_.initialize() ||
            !textures_.initialize(*device_, system_allocator(MemoryDomain::Gpu), sampler)) {
            return false;
        }
        const u32 edge = leaf == Leaf::Needles ? kNeedleEdge : kTextureEdge;
        std::vector<u8> texels(static_cast<usize>(edge) * edge * 4U, 255U);
        for (u32 y = 0; y < edge; ++y) {
            for (u32 x = 0; x < edge; ++x) {
                texels[(((static_cast<usize>(y) * edge) + x) * 4U) + 3U] =
                    solid(leaf, x, y) ? 255U : 0U;
            }
        }
        if (leaf == Leaf::Needles) {
            texels = plants::build_coverage_mips({texels.data(), texels.size()}, edge, edge, 0.5F,
                                                 false);
        }
        render::TextureRecord record;
        record.format = render::TextureFormat::Rgba8Unorm;
        record.usage_class = render::TextureUsageClass::Data;
        record.width = edge;
        record.height = edge;
        record.mip_levels =
            static_cast<u8>(leaf == Leaf::Needles ? plants::mip_count(edge, edge) : 1U);
        record.name = Name::intern("plant test leaf");
        const auto texture = server_.create_texture(record);
        if (!texture) {
            return false;
        }
        const rendering::pipeline::TextureUpload upload{*texture, {texels.data(), texels.size()}};
        if (!textures_.upload(server_, {&upload, 1}) || textures_.slots({slots_, 1}) != 1U) {
            return false;
        }
        return scene_.bind_material_texture(textures_.slot_of(*texture), {slots_, 1}).has_value();
    }

    /// A texture of one colour.
    [[nodiscard]] Expected<render::TextureHandle, Error> upload_colour(const u8* colour) {
        render::TextureRecord record;
        record.format = render::TextureFormat::Rgba8Unorm;
        record.usage_class = render::TextureUsageClass::Data;
        record.width = 1;
        record.height = 1;
        record.mip_levels = 1;
        record.name = Name::intern("plant test colour");
        auto texture = server_.create_texture(record);
        if (texture) {
            const rendering::pipeline::TextureUpload upload{*texture, {colour, 4}};
            if (Status sent = textures_.upload(server_, {&upload, 1}); !sent) {
                return make_unexpected(sent.error());
            }
        }
        return texture;
    }

    [[nodiscard]] bool create_surface() {
        const rendering::StandardParameters ids;
        const rendering::MaterialProgram& program = scene_.material_program();
        const auto word = [&program](rendering::ParameterId id) {
            const rendering::MaterialParameter* parameter = program.find(id);
            return parameter != nullptr ? parameter->offset / 4U : 0U;
        };
        const plants::MaterialWords words{word(ids.alpha_cutoff), word(ids.subsurface_color),
                                          word(ids.normal_texture), word(ids.detail_texture)};
        const plants::WindResponse responses[pipeline_test::kMaterialCount] = {
            {}, {kAmplitude, kStiffness, 1U}, {}, {}};
        return surface_
            .create(*device_, scene_.pipelines(), words,
                    Span<const plants::WindResponse>(responses))
            .has_value();
    }

    [[nodiscard]] bool create_targets() {
        const auto readback = [this](u64 texels, rhi::BufferHandle& out) {
            rhi::BufferDescription description;
            description.name = "plant readback";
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
            description.name = "plant shadow map";
            description.format = format;
            description.extent = rhi::Extent3D{kShadowExtent, kShadowExtent, 1};
            description.usage = usage;
            const auto made = device_->create_texture(description);
            out = made ? *made : rhi::TextureHandle{};
            return made.has_value();
        };
        if (!readback(kPixels, velocity_buffer_) ||
            !readback(u64{kShadowExtent} * kShadowExtent, shadow_buffer_) ||
            !readback(u64{kPixels} * 2U, radiance_buffer_) ||
            !target(rhi::Format::R32Sfloat,
                    rhi::TextureUsage::ColorAttachment | rhi::TextureUsage::Sampled |
                        rhi::TextureUsage::TransferSource,
                    shadow_color_) ||
            !target(rhi::Format::D32Sfloat, rhi::TextureUsage::DepthStencilAttachment,
                    shadow_depth_)) {
            return false;
        }
        rhi::TextureViewDescription view;
        view.name = "plant shadow map";
        view.texture = shadow_color_;
        const auto made = device_->create_texture_view(view);
        shadow_view_ = made ? *made : rhi::TextureViewHandle{};
        return made.has_value();
    }

public:
    static constexpr f32 kAmplitude = 0.05F;
    static constexpr f32 kStiffness = 0.25F;

private:
    bool crowd_ = false;
    rhi::Device* device_ = nullptr;
    FrameScene scene_;
    render::RenderServer server_;
    rendering::pipeline::MaterialTextureTable textures_;
    plants::FoliageSurface surface_;
    Card card_;
    /// What the frame's table holds: the card's texture, then what `bind_images` adds.
    rendering::pipeline::MaterialTextureSlot slots_[16];
    u32 resident_ = 1;
    rhi::BufferHandle velocity_buffer_;
    rhi::BufferHandle shadow_buffer_;
    rhi::BufferHandle radiance_buffer_;
    rhi::TextureHandle shadow_color_;
    rhi::TextureHandle shadow_depth_;
    rhi::TextureViewHandle shadow_view_;
    rendering::ResourceId shadow_resource_ = rendering::kInvalidResource;
    rendering::FrameResourceRead reads_[1] = {};
    Copy velocity_copy_;
    Copy shadow_copy_;
    Copy radiance_copy_;
    std::vector<rendering::GpuLight> lights_;
    std::vector<rendering::pipeline::InstanceTransform> instances_;
    std::vector<rendering::GpuDrawInstance> draws_;
    std::vector<rendering::DrawSurface> plant_draws_;
    rendering::SurfaceQueryFn scene_surfaces_ = nullptr;
    void* scene_surfaces_user_ = nullptr;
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

/// Where a point of the card is on the screen, in pixels: `u` up it and `v` across it, 0..1.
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
    render_test::DeviceFixture device{"vulkan", "cy_foliage_surface"};
    [[nodiscard]] bool skip() const {
        if (device.is(rhi::BackendKind::Vulkan)) {
            return false;
        }
        device.report_skip();
        return true;
    }
};

const plants::WindFrame kStill{};

}  // namespace

CY_TEST_CASE("(a) the frame, its prepass and its shadow map cut the same leaf out") {
    Fixture fixture;
    if (fixture.skip()) {
        return;
    }
    PlantScene scene(fixture.device);
    CY_REQUIRE(scene.ready());
    Frame none;
    Frame whole;
    Frame cut;
    Card card;
    card.drawn = false;
    CY_REQUIRE(scene.render(card, kStill, none));
    card.drawn = true;
    CY_REQUIRE(scene.render(card, kStill, whole));
    card.cutoff = 0.5F;
    CY_REQUIRE(scene.render(card, kStill, cut));

    const usize hole = pixel_at(scene.scene(), 0.5F, 0.5F);
    const usize leaf = pixel_at(scene.scene(), 0.08F, 0.08F);
    CY_CHECK_GT(step_between(whole.pixels[hole], none.pixels[hole]), 20);
    CY_CHECK_LE(step_between(cut.pixels[hole], none.pixels[hole]), 2);
    // The opaque pass found the prepass's depth where the leaf is: EQUAL, with no cut-out of its
    // own.
    CY_CHECK_LE(step_between(cut.pixels[leaf], whole.pixels[leaf]), 2);
    CY_CHECK_GT(step_between(cut.pixels[leaf], none.pixels[leaf]), 20);

    const auto share = [](usize part, usize all) {
        return static_cast<f32>(part) / static_cast<f32>(all);
    };
    const f32 removed = std::numbers::pi_v<f32> * kHoleRadius * kHoleRadius;
    const f32 on_the_screen =
        1.0F - share(differing(cut.pixels, none.pixels), differing(whole.pixels, none.pixels));
    const f32 in_the_map =
        1.0F - share(raised(cut.shadow, none.shadow), raised(whole.shadow, none.shadow));
    CY_TEST_MESSAGE("cut out: ", removed, " of the card, ", on_the_screen, " of the screen, ",
                    in_the_map, " of the shadow");
    CY_CHECK_LE(std::fabs(on_the_screen - removed), 0.03F);
    CY_CHECK_LE(std::fabs(in_the_map - removed), 0.03F);
    CY_CHECK_EQ(fixture.device.validation_errors(), 0U);
}

CY_TEST_CASE("(j) a plant's screen and its shadow are drawn apart, each where it belongs alone") {
    Fixture fixture;
    if (fixture.skip()) {
        return;
    }
    PlantScene scene(fixture.device);
    CY_REQUIRE(scene.ready());
    Card card;
    card.cutoff = 0.5F;
    Frame both;
    Frame none;
    Frame shadow_alone;
    Frame screen_alone;
    CY_REQUIRE(scene.render(card, kStill, both));
    card.set_flags = render::kInstanceShadowOnly;
    CY_REQUIRE(scene.render(card, kStill, shadow_alone));
    card.set_flags = 0;
    card.clear_flags = render::kInstanceCastsShadow;
    CY_REQUIRE(scene.render(card, kStill, screen_alone));
    card.drawn = false;
    CY_REQUIRE(scene.render(card, kStill, none));

    const usize leaf = pixel_at(scene.scene(), 0.08F, 0.08F);
    CY_CHECK_GT(raised(both.shadow, none.shadow), 0U);
    CY_CHECK(shadow_alone.shadow == both.shadow);
    CY_CHECK_LE(step_between(shadow_alone.pixels[leaf], none.pixels[leaf]), 2);
    CY_CHECK(screen_alone.shadow == none.shadow);
    CY_CHECK_GT(step_between(screen_alone.pixels[leaf], none.pixels[leaf]), 20);
    CY_CHECK_EQ(fixture.device.validation_errors(), 0U);
}

CY_TEST_CASE("(b) the back of a leaf is shaded as the leaf turned round, and wood has no back") {
    Fixture fixture;
    if (fixture.skip()) {
        return;
    }
    PlantScene scene(fixture.device);
    CY_REQUIRE(scene.ready());
    Frame none;
    Frame front;
    Frame behind;
    Frame wood;
    Card card;
    card.drawn = false;
    CY_REQUIRE(scene.render(card, kStill, none));
    card.drawn = true;
    CY_REQUIRE(scene.render(card, kStill, front));
    card.face = kBackFace;
    CY_REQUIRE(scene.render(card, kStill, behind));
    card.two_sided = false;
    CY_REQUIRE(scene.render(card, kStill, wood));

    CY_CHECK_GT(differing(front.pixels, none.pixels), usize{4000});
    // Past the card its shadow is on the floor, which a face with no back throws too.
    i32 turned = 0;
    i32 missing = 0;
    for (u32 step = 0; step < 100U; ++step) {
        const u32 column = step / 10U;
        const usize at = pixel_at(scene.scene(), 0.35F + (0.06F * static_cast<f32>(column)),
                                  0.05F + (0.1F * static_cast<f32>(step % 10U)));
        turned = std::max(turned, step_between(front.pixels[at], behind.pixels[at]));
        missing = std::max(missing, step_between(wood.pixels[at], none.pixels[at]));
    }
    CY_CHECK_LE(turned, 1);
    CY_CHECK_EQ(missing, 0);
    CY_CHECK_EQ(fixture.device.validation_errors(), 0U);
}

CY_TEST_CASE("(c) the sun behind a leaf comes through it, and through nothing opaque") {
    Fixture fixture;
    if (fixture.skip()) {
        return;
    }
    PlantScene scene(fixture.device);
    CY_REQUIRE(scene.ready());
    Card card;
    card.sun = Vec3{0.20F, -0.25F, 0.95F};
    Frame opaque;
    Frame leaf;
    CY_REQUIRE(scene.render(card, kStill, opaque));
    card.transmission = Vec3{0.2F, 0.6F, 0.05F};
    CY_REQUIRE(scene.render(card, kStill, leaf));
    const usize middle = pixel_at(scene.scene(), 0.5F, 0.5F);
    const auto gain = [&](u32 index) {
        return channel(leaf.pixels[middle], index) - channel(opaque.pixels[middle], index);
    };
    CY_TEST_MESSAGE("through the leaf: ", gain(0), " ", gain(1), " ", gain(2));
    CY_CHECK_GT(gain(1), 25);
    // The leaf's own colour of light, not a brighter leaf.
    CY_CHECK_GT(gain(1), gain(2));
    CY_CHECK_EQ(fixture.device.validation_errors(), 0U);
}

CY_TEST_CASE("(k) a leaf's slope and its openness are each read from their own image") {
    Fixture fixture;
    if (fixture.skip()) {
        return;
    }
    PlantScene scene(fixture.device);
    CY_REQUIRE(scene.ready());
    const Card card;
    const usize middle = pixel_at(scene.scene(), 0.5F, 0.5F);
    const auto shade = [&](const u8(&normal)[4], const u8(&openness)[4]) {
        CY_REQUIRE(scene.bind_images(normal, openness));
        Frame frame;
        CY_REQUIRE(scene.render(card, kStill, frame));
        return channel(frame.pixels[middle], 1);
    };
    const i32 open = shade({128, 128, 255, 255}, {255, 0, 0, 255});
    const i32 closed = shade({128, 128, 255, 255}, {0, 255, 255, 255});
    CY_TEST_MESSAGE("open ", open, ", closed ", closed);
    CY_CHECK_GT(open - closed, 20);
    // What a two-channel and a one-channel format leave at zero changes nothing.
    CY_CHECK_EQ(shade({128, 128, 0, 255}, {255, 255, 255, 255}), open);
    // The card is lit from its left, so a slope to the right is darker.
    CY_CHECK_GT(std::abs(shade({255, 128, 255, 255}, {255, 0, 0, 255}) -
                         shade({0, 128, 255, 255}, {255, 0, 0, 255})),
                5);
    CY_CHECK_EQ(fixture.device.validation_errors(), 0U);
}

/// A wind along x of `speed` metres a second, at `seconds`.
[[nodiscard]] plants::WindFrame air(f32 speed, f32 seconds) {
    plants::WindFrame wind;
    wind.wind = Vec3{speed, 0.0F, 0.0F};
    wind.seconds = seconds;
    return wind;
}

/// The most the frame says anything moved over the foot of the card, which the wind leaves where it
/// was.
[[nodiscard]] f32 furthest(const FrameScene& scene, const Frame& frame) {
    f32 most = 0.0F;
    for (u32 step = 0; step < 81U; ++step) {
        const u32 column = step / 9U;
        const f32 u = 0.05F + (0.05F * static_cast<f32>(column));
        const f32 v = 0.4F + (0.025F * static_cast<f32>(step % 9U));
        const Vec2 velocity = frame.velocity[pixel_at(scene, u, v)];
        most = std::max(most, std::fabs(velocity.x) + std::fabs(velocity.y));
    }
    return most;
}

CY_TEST_CASE("(d) in still air the frame is the same to the bit whenever it is drawn") {
    const Card card;
    // On a device of its own: the jitter moves on with every frame, and starts where it started.
    Frame first;
    {
        Fixture earlier;
        if (earlier.skip()) {
            return;
        }
        PlantScene scene(earlier.device);
        CY_REQUIRE(scene.ready());
        CY_REQUIRE(scene.render(card, air(0.0F, 1.0F), first));
    }
    Fixture fixture;
    if (fixture.skip()) {
        return;
    }
    PlantScene scene(fixture.device);
    CY_REQUIRE(scene.ready());
    Frame later;
    CY_REQUIRE(scene.render(card, air(0.0F, 2.7F), later));
    CY_CHECK_EQ(std::memcmp(first.pixels.data(), later.pixels.data(), kPixels * sizeof(u32)), 0);
    CY_CHECK_EQ(fixture.device.validation_errors(), 0U);
}

CY_TEST_CASE("(e) in wind the motion vectors are the displacement, and in still air nothing") {
    Fixture fixture;
    if (fixture.skip()) {
        return;
    }
    PlantScene scene(fixture.device);
    CY_REQUIRE(scene.ready());
    Card card;
    card.cut = false;
    Frame still;
    CY_REQUIRE(scene.render(card, air(0.0F, 2.7F), still));
    CY_REQUIRE(scene.render(card, air(0.0F, 4.1F), still));
    CY_CHECK_EQ(furthest(scene.scene(), still), 0.0F);

    // A steady wind at one instant twice: bent, and moving nowhere.
    Frame bent;
    CY_REQUIRE(scene.render(card, air(8.0F, 1.0F), bent));
    CY_CHECK_GT(furthest(scene.scene(), bent), 0.0F);
    CY_REQUIRE(scene.render(card, air(8.0F, 1.0F), bent));
    CY_CHECK_EQ(furthest(scene.scene(), bent), 0.0F);
    CY_CHECK_GT(differing(bent.pixels, still.pixels), usize{200});

    Frame blown;
    CY_REQUIRE(scene.render(card, air(8.0F, 1.3F), blown));
    foliage::SpeciesDeclaration species;
    species.wind_amplitude = PlantScene::kAmplitude;
    species.stiffness = PlantScene::kStiffness;
    foliage::ClusterWind wind;
    wind.wind = Vec3{8.0F, 0.0F, 0.0F};
    wind.detail = foliage::WindDetail::Sway;
    const auto top = [&](f32 seconds) {
        return foliage::evaluate_response(species, wind, {}, {1.0F, 0.0F, 0.0F}, seconds).offset;
    };
    // Along the card's top edge every vertex moves as one, so near it a pixel moves by that.
    const Vec3 now = top(1.3F);
    const Vec3 before = top(1.0F);
    const f32 to_uv = scene.scene().projection().at(0, 0) / -kCard.z * 0.5F;
    const f32 expected = (before.x - now.x) * to_uv;
    const f32 u = 0.95F;
    const usize near_top = pixel_at(scene.scene(), u + (now.y * u / (2.0F * kHalf)),
                                    0.5F + (now.x * u / (2.0F * kHalf)));
    const f32 measured = blown.velocity[near_top].x;
    CY_TEST_MESSAGE("motion near the top ", measured, ", the displacement's ", expected * u);
    CY_CHECK_GT(std::fabs(expected) * kWidth, 3.0F);
    CY_CHECK_LE(std::fabs(measured - (expected * u)), std::fabs(expected) * 0.03F);

    // A gust alone moves it: last frame's plant stood in last frame's wind, whatever the time.
    Frame gust;
    CY_REQUIRE(scene.render(card, air(3.0F, 1.3F), gust));
    CY_CHECK_GT(furthest(scene.scene(), gust) * kWidth, 1.0F);
    CY_CHECK_EQ(fixture.device.validation_errors(), 0U);
}

CY_TEST_CASE("(f) the two levels of a cross-fade share the card's pixels between them") {
    Fixture fixture;
    if (fixture.skip()) {
        return;
    }
    PlantScene scene(fixture.device);
    CY_REQUIRE(scene.ready());
    Frame none;
    Frame whole;
    Frame leaving;
    Frame arriving;
    Card card;
    card.drawn = false;
    CY_REQUIRE(scene.render(card, kStill, none));
    card.drawn = true;
    CY_REQUIRE(scene.render(card, kStill, whole));
    card.fade = plants::pack_fade(0.3F, false);
    CY_REQUIRE(scene.render(card, kStill, leaving));
    card.fade = plants::pack_fade(0.3F, true);
    CY_REQUIRE(scene.render(card, kStill, arriving));

    // The motion target says who covered a pixel without the resolve's filter over it, but a still
    // card moves nowhere; the shadow map has no resolve at all.
    usize both = 0;
    usize neither = 0;
    usize kept_arriving = 0;
    usize card_texels = 0;
    for (usize texel = 0; texel < whole.shadow.size(); ++texel) {
        if (!(whole.shadow[texel] > none.shadow[texel])) {
            continue;
        }
        ++card_texels;
        const bool one = leaving.shadow[texel] > none.shadow[texel];
        const bool other = arriving.shadow[texel] > none.shadow[texel];
        both += one && other ? 1U : 0U;
        neither += !one && !other ? 1U : 0U;
        kept_arriving += other ? 1U : 0U;
    }
    CY_REQUIRE(card_texels > usize{1000});
    CY_CHECK_EQ(both, usize{0});
    CY_CHECK_EQ(neither, usize{0});
    const f32 share = static_cast<f32>(kept_arriving) / static_cast<f32>(card_texels);
    CY_CHECK_LE(std::fabs(share - 0.3F), 0.03F);
    CY_CHECK_EQ(fixture.device.validation_errors(), 0U);
}

CY_TEST_CASE("(g) needles thinner than a pixel keep their share of the card") {
    Fixture fixture;
    if (fixture.skip()) {
        return;
    }
    PlantScene scene(fixture.device, Leaf::Needles);
    CY_REQUIRE(scene.ready());
    Frame none;
    Frame whole;
    Card card;
    card.drawn = false;
    CY_REQUIRE(scene.render(card, kStill, none));
    card.drawn = true;
    CY_REQUIRE(scene.render(card, kStill, whole));
    card.cutoff = 0.5F;
    // Averaged over the jitter, as the temporal pass does.
    constexpr u32 kFrames = 8;
    f32 kept = 0.0F;
    for (u32 frame = 0; frame < kFrames; ++frame) {
        Frame needles;
        CY_REQUIRE(scene.render(card, kStill, needles));
        kept += static_cast<f32>(differing(needles.pixels, none.pixels)) /
                static_cast<f32>(differing(whole.pixels, none.pixels)) / kFrames;
    }
    CY_TEST_MESSAGE("needles cover ", kept, " of the card");
    CY_CHECK_LE(std::fabs(kept - 0.25F), 0.08F);
    CY_CHECK_EQ(fixture.device.validation_errors(), 0U);
}

CY_TEST_CASE("(h) a crowd drawn instanced is the crowd drawn one plant at a time") {
    Card card;
    card.cutoff = 0.5F;
    card.cut = false;
    // On a device of its own each way, for (d)'s reason. Two frames, so the second one's motion is
    // the wind's.
    rendering::pipeline::RecorderReport recorded[2];
    const auto draw = [&](bool instanced, Frame& out) {
        Fixture fixture;
        if (fixture.skip()) {
            return false;
        }
        PlantScene scene(fixture.device, Leaf::Hole, true);
        CY_REQUIRE(scene.ready());
        scene.set_instancing(instanced);
        CY_REQUIRE(scene.render(card, air(8.0F, 1.0F), out));
        CY_REQUIRE(scene.render(card, air(8.0F, 1.3F), out));
        CY_CHECK_GT(furthest(scene.scene(), out), 0.0F);
        CY_CHECK_EQ(fixture.device.validation_errors(), 0U);
        recorded[instanced ? 1U : 0U] = scene.scene().recorded();
        return true;
    };
    Frame apart;
    Frame together;
    if (!draw(false, apart) || !draw(true, together)) {
        return;
    }
    // The depth, shadow and opaque passes each draw the three plants in one call.
    CY_CHECK_EQ(recorded[0].draw_calls - recorded[1].draw_calls, 6U);
    CY_CHECK_EQ(recorded[1].opaque_draws, recorded[0].opaque_draws);
    CY_CHECK_EQ(recorded[1].prepass_draws, recorded[0].prepass_draws);
    CY_CHECK(std::ranges::equal(together.shadow, apart.shadow));
    CY_CHECK(together.pixels == apart.pixels);
    CY_CHECK(std::ranges::equal(together.velocity, apart.velocity,
                                [](Vec2 a, Vec2 b) { return a.x == b.x && a.y == b.y; }));
}

CY_TEST_CASE("(i) a camera moving past plants never sees a hole where the two passes disagree") {
    // The opaque pass keeps what is as deep as the prepass wrote. A pipeline that rounded a vertex
    // its own way would leave the frame's clear colour in the prepass's own pixels.
    u32 holes = 0;
    u32 seen = 0;
    u32 clear_pixels = 0;
    Fixture fixture;
    if (fixture.skip()) {
        return;
    }
    PlantScene scene(fixture.device, Leaf::Hole, true);
    CY_REQUIRE(scene.ready());
    Card card;
    card.cutoff = 0.5F;
    for (u32 step = 0; step < 48U; ++step) {
        // Close, and from many places: whether two pipelines round alike depends on where it is.
        const f32 along = static_cast<f32>(step);
        card.shift =
            Vec3{(0.0137F * along) - 0.3F, 0.2F - (0.0091F * along), 0.5F + (0.031F * along)};
        scene.set_instancing(step % 2U == 0U);
        Frame frame;
        CY_REQUIRE(scene.render(card, air(6.0F, 3.0F + (0.31F * along)), frame));
        // The corner is sky: the clear value of both targets. A plant has motion of its own.
        const u64 clear = frame.radiance[0];
        const Vec2 still = frame.velocity[0];
        for (usize pixel = 0; pixel < kPixels; ++pixel) {
            const Vec2 velocity = frame.velocity[pixel];
            const bool drawn = velocity.x != still.x || velocity.y != still.y;
            const bool shaded = frame.radiance[pixel] != clear;
            seen += drawn ? 1U : 0U;
            holes += drawn && !shaded ? 1U : 0U;
            clear_pixels += shaded ? 0U : 1U;
        }
    }
    CY_TEST_MESSAGE(holes, " holes in ", seen, " pixels of plants, and ", clear_pixels, " of sky");
    CY_CHECK_GT(seen, 500'000U);
    CY_CHECK_GT(clear_pixels, 100'000U);
    CY_CHECK_EQ(holes, 0U);
    CY_CHECK_EQ(fixture.device.validation_errors(), 0U);
}
