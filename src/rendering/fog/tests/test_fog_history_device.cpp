// SPDX-License-Identifier: MIT
// The fog's history on a Vulkan device, with validation and synchronisation validation on.
// `render.volumetric_fog_history`.
//
// The march alone, frame after frame: a haze with one spot hanging in it, and a sheet high above
// with a gap in it that the sun comes through. Nothing else is drawn, so what a case reads is the
// volume, through `fog_at` along the rays of a small picture. Two things are asked of a history and
// each is a number here:
//
//   IT IS WORTH HAVING. Against the single-scattering integral along the same rays, taken on the
//   processor with no volume at all, the picture with a history is nearer than the one without, at
//   every quality level.
//
//   IT IS NEVER SEEN. When the lamp moves, goes out or changes its colour, the gap moves, or the
//   camera turns, what is left of the frames before is compared with the volume a march with no
//   past fills for the same moment.

#include <cy/backends/rhi/backend.h>
#include <cy/backends/rhi/null/null_device.h>
#include <cy/backends/rhi/vulkan/vulkan_backend.h>
#include <cy/core/math/projection.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/rendering/fog/fog_pass.h>
#include <cy/rendering/graph/executor.h>
#include <cy/test/test.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

using namespace cy;
using namespace cy::rendering::fog;
using cy::rendering::GpuLight;
using cy::rendering::QualityLevel;
using cy::rendering::ResourceId;
using cy::rendering::TemporalFramework;
using cy::rendering::TemporalInvalidation;
using cy::rendering::TemporalView;

namespace {

constexpr u32 kSheetTexels = 256;
constexpr f32 kSheetRadius = 16.0F;
constexpr f32 kFar = 40.0F;
constexpr u32 kAcross = 64;
constexpr u32 kDown = 36;
constexpr f32 kFovY = 0.9F;
constexpr f32 kAspect = 16.0F / 9.0F;

Allocator& allocator() noexcept {
    return system_allocator(MemoryDomain::Renderer);
}

void count_validation(rhi::ValidationSeverity severity, const char* message, void* user) noexcept {
    if (severity == rhi::ValidationSeverity::Error && user != nullptr) {
        ++*static_cast<u32*>(user);
    }
    std::fprintf(stderr, "graphics validation: %s\n", message != nullptr ? message : "");
}

class DeviceFixture {
public:
    DeviceFixture() noexcept : allocator_(system_allocator(MemoryDomain::Gpu)) {
        (void)rhi::vulkan::register_vulkan_backend();
        (void)rhi::null::register_null_backend();
        rhi::DeviceDescription description;
        description.application_name = "cy_test_render_volumetric_fog_history";
        description.enable_validation = true;
        description.enable_synchronisation_validation = true;
        device_ = rhi::create_device(allocator_, "vulkan", description, selection_);
        if (device_.has_value()) {
            device_.value()->set_validation_callback(&count_validation, &errors_);
        }
    }
    ~DeviceFixture() {
        if (device_.has_value()) {
            (void)device_.value()->wait_idle();
            rhi::destroy_device(allocator_, device_.value());
        }
    }
    DeviceFixture(const DeviceFixture&) = delete;
    DeviceFixture& operator=(const DeviceFixture&) = delete;

    [[nodiscard]] bool has_gpu() const noexcept {
        const bool usable = device_.has_value() &&
                            device_.value()->capabilities().backend() == rhi::BackendKind::Vulkan;
        if (!usable) {
            std::fprintf(stderr, "no requested graphics device on this machine; %s\n",
                         selection_.reason != nullptr ? selection_.reason : "(no reason given)");
        }
        return usable;
    }
    [[nodiscard]] rhi::Device& device() const noexcept { return *device_.value(); }
    [[nodiscard]] u32 validation_errors() const noexcept { return errors_; }

private:
    Allocator& allocator_;
    rhi::BackendSelection selection_{};
    u32 errors_ = 0;
    Expected<rhi::Device*, Error> device_ = fail(ErrorCode::Unavailable, "not created");
};

/// One moment: everything that can change between two frames.
struct Moment {
    /// The lamp, in the world. It shines straight down.
    Vec3 lamp{0.0F, 3.0F, -9.0F};
    Vec3 colour{1.0F, 0.8F, 0.6F};
    f32 candela = 300.0F;
    /// Where the gap in the sheet is, metres along x, and the sun that comes through it.
    f32 gap = -5.0F;
    f32 sun = 40.0F;
    /// Radians the sun leans from straight above, along x.
    f32 lean = 0.0F;
    f32 ambient = 1.0F;
    Vec3 eye{0.0F, 0.0F, 0.0F};
    /// Radians about the vertical.
    f32 turned = 0.0F;
    /// Banks in the haze, and how far the wind has carried them.
    f32 banks = 0.0F;
    Vec3 drift{0.0F, 0.0F, 0.0F};
    f32 extinction = 0.03F;
    /// A ball of denser fog, whose radius is zero where there is none.
    Vec3 ball{3.0F, 1.0F, -9.0F};
    f32 ball_radius = 0.0F;
};

[[nodiscard]] FogMedium haze(const Moment& moment) noexcept {
    FogMedium medium;
    medium.height.extinction = moment.extinction;
    medium.height.base_height = 100.0F;
    medium.height.albedo = Vec3{1.0F, 1.0F, 1.0F};
    medium.height.anisotropy = 0.2F;
    medium.height.noise.strength = moment.banks;
    medium.height.noise.scale = 4.0F;
    medium.height.noise.drift = moment.drift;
    if (moment.ball_radius > 0.0F) {
        FogVolume& ball = medium.volumes[0];
        ball.shape = FogVolumeShape::Sphere;
        ball.centre = moment.ball;
        ball.size = Vec3{2.0F, 2.0F, 2.0F} * moment.ball_radius;
        ball.edge = 0.0F;
        ball.extinction = 0.6F;
        medium.volume_count = 1;
    }
    return medium;
}

[[nodiscard]] FogView view_of(const Moment& moment) noexcept {
    const Vec3 forward{std::sin(moment.turned), 0.0F, -std::cos(moment.turned)};
    return fog_view_from(look_at(Vec3{}, forward, Vec3{0.0F, 1.0F, 0.0F}), kFovY, kAspect, Vec3{},
                         moment.eye);
}

/// A cone of 25 degrees with a 3 degree edge, twelve metres long.
[[nodiscard]] GpuLight lamp_of(const Moment& moment) noexcept {
    GpuLight lamp{};
    lamp.kind = rendering::kGpuLightSpot;
    const Vec3 at = moment.lamp - moment.eye;
    for (u32 axis = 0; axis < 3; ++axis) {
        lamp.position_relative_to_camera[axis] = at[axis];
        lamp.color[axis] = moment.colour[axis];
    }
    lamp.direction[1] = -1.0F;
    lamp.range = 12.0F;
    lamp.intensity = moment.candela;
    const f32 inner = std::cos(0.38F);
    const f32 outer = std::cos(0.436F);
    lamp.spot_scale = 1.0F / (inner - outer);
    lamp.spot_bias = -outer * lamp.spot_scale;
    lamp.shadow_slot = 0xFFFFFFFFU;
    return lamp;
}

[[nodiscard]] Vec3 to_sun(const Moment& moment) noexcept {
    return Vec3{std::sin(moment.lean), std::cos(moment.lean), 0.0F};
}

[[nodiscard]] FogShadow shadow_of(const Moment& moment) noexcept {
    const Vec3 centre = Vec3{0.0F, 0.0F, -12.0F} - moment.eye;
    const Mat4 view = look_at(centre + (to_sun(moment) * 20.0F), centre, Vec3{0.0F, 0.0F, -1.0F});
    FogShadow shadow;
    shadow.enabled = true;
    shadow.extent = kSheetTexels;
    shadow.relative_to_uv =
        shadow_uv_rows(orthographic_reversed_z(-kSheetRadius, kSheetRadius, -kSheetRadius,
                                               kSheetRadius, 0.1F, 40.0F) *
                           view,
                       true);
    return shadow;
}

/// The sheet: nearest the sun everywhere but in a gap a metre and a half wide.
[[nodiscard]] std::vector<f32> sheet_of(const Moment& moment) {
    std::vector<f32> depth(static_cast<usize>(kSheetTexels) * kSheetTexels, 1.0F);
    for (u32 x = 0; x < kSheetTexels; ++x) {
        const f32 metres =
            (((static_cast<f32>(x) + 0.5F) / static_cast<f32>(kSheetTexels) * 2.0F) - 1.0F) *
            kSheetRadius;
        if (std::fabs(metres - moment.gap) < 0.75F) {
            for (u32 y = 0; y < kSheetTexels; ++y) {
                depth[(static_cast<usize>(y) * kSheetTexels) + x] = 0.0F;
            }
        }
    }
    return depth;
}

[[nodiscard]] FogLight light_of(const Moment& moment) noexcept {
    FogLight light;
    light.to_sun = to_sun(moment);
    light.sun_illuminance = Vec3{moment.sun, moment.sun, moment.sun};
    light.ambient_radiance = Vec3{0.05F, 0.07F, 0.1F} * moment.ambient;
    return light;
}

/// The red of a small picture, each ray to the volume's far end.
using Picture = std::vector<f32>;

template <class At>
[[nodiscard]] Picture picture_of(const FogView& view, const At& at) {
    Picture picture;
    picture.reserve(static_cast<usize>(kAcross) * kDown);
    for (u32 y = 0; y < kDown; ++y) {
        for (u32 x = 0; x < kAcross; ++x) {
            const f32 u = ((static_cast<f32>(x) + 0.5F) / static_cast<f32>(kAcross) * 2.0F) - 1.0F;
            const f32 v = ((static_cast<f32>(y) + 0.5F) / static_cast<f32>(kDown) * 2.0F) - 1.0F;
            picture.push_back(at(normalize(view.forward + (view.right * (u * view.tan_half_fov_x)) +
                                           (view.up * (v * view.tan_half_fov_y)))));
        }
    }
    return picture;
}

/// What the picture is, with no volume in it.
[[nodiscard]] Picture exact(const Moment& moment) {
    const FogView view = view_of(moment);
    const GpuLight lamp = lamp_of(moment);
    FogLamps lamps;
    lamps.lights = Span<const GpuLight>(&lamp, 1);
    FogLight light = light_of(moment);
    light.lamps = &lamps;
    const FogShadow shadow = shadow_of(moment);
    const std::vector<f32> sheet = sheet_of(moment);
    const HostShadowMap map{Span<const f32>(sheet.data(), sheet.size()), kSheetTexels};
    const FogMedium medium = haze(moment);
    return picture_of(view, [&](Vec3 direction) {
        const f32 distance = 24.0F / dot(direction, view.forward);
        return single_scattering_reference(view, light, shadow, map, medium, direction, distance,
                                           400)
            .in_scattering.x;
    });
}

/// Whether a cell's ray passes within half a metre of a place: some three froxels, at the lamp.
[[nodiscard]] bool beside(Vec3 place, const Moment& moment, usize cell) noexcept {
    const FogView view = view_of(moment);
    const usize column = cell % kAcross;
    const usize row = cell / kAcross;
    const f32 u = ((static_cast<f32>(column) + 0.5F) / static_cast<f32>(kAcross) * 2.0F) - 1.0F;
    const f32 v = ((static_cast<f32>(row) + 0.5F) / static_cast<f32>(kDown) * 2.0F) - 1.0F;
    const Vec3 ray = normalize(view.forward + (view.right * (u * view.tan_half_fov_x)) +
                               (view.up * (v * view.tan_half_fov_y)));
    const Vec3 to = place - moment.eye;
    return length(to - (ray * dot(to, ray))) < 0.5F;
}

[[nodiscard]] f32 rms(const Picture& a, const Picture& b) noexcept {
    f64 sum = 0.0;
    for (usize index = 0; index < a.size(); ++index) {
        const f64 off = static_cast<f64>(a[index] - b[index]);
        sum += off * off;
    }
    return static_cast<f32>(std::sqrt(sum / static_cast<f64>(a.size())));
}

[[nodiscard]] f32 brightest(const Picture& picture) noexcept {
    return *std::ranges::max_element(picture);
}

/// Each place as bright as the brightest of the nine about it: a cell of the picture is two and a
/// half froxels wide, and a light that is off by less than that is a light in its place.
[[nodiscard]] Picture spread(const Picture& picture) {
    Picture out = picture;
    for (usize index = 0; index < picture.size(); ++index) {
        const usize x = index % kAcross;
        const usize y = index / kAcross;
        for (usize row = y - std::min<usize>(y, 1); row <= std::min<usize>(y + 1, kDown - 1);
             ++row) {
            for (usize column = x - std::min<usize>(x, 1);
                 column <= std::min<usize>(x + 1, kAcross - 1); ++column) {
                out[index] = std::max(out[index], picture[(row * kAcross) + column]);
            }
        }
    }
    return out;
}

/// The furthest `picture` is above `now`: light that is no longer there.
[[nodiscard]] f32 left_over(const Picture& picture, const Picture& now) noexcept {
    f32 most = 0.0F;
    for (usize index = 0; index < picture.size(); ++index) {
        most = std::max(most, picture[index] - now[index]);
    }
    return most;
}

/// The march, and everything a frame of it needs.
class Marcher {
public:
    Marcher(rhi::Device& device, const FogSettings& settings, bool history) noexcept
        : device_(&device),
          executor_(allocator(), device),
          temporal_(allocator()),
          settings_(settings),
          remembers_(history) {}
    ~Marcher() {
        (void)device_->wait_idle();
        pass_.reset();
        for (const rhi::BufferHandle buffer : {lights_, headers_, indices_, staging_}) {
            if (!buffer.is_null()) {
                device_->destroy_buffer(buffer);
            }
        }
        if (!sheet_.is_null()) {
            device_->destroy_texture(sheet_);
        }
        if (!spare_.is_null()) {
            device_->destroy_descriptor_set_layout(spare_);
        }
    }
    Marcher(const Marcher&) = delete;
    Marcher& operator=(const Marcher&) = delete;

    [[nodiscard]] Status create() noexcept {
        if (Status ready = temporal_.initialize({}); !ready) {
            return ready;
        }
        auto registered = temporal_.register_consumer("volumetric fog", false);
        if (!registered) {
            return make_unexpected(registered.error());
        }
        consumer_ = *registered;
        for (const auto& [buffer, size] :
             {std::pair{&lights_, static_cast<u64>(sizeof(GpuLight))},
              std::pair{&headers_,
                        static_cast<u64>(sizeof(u32) * 2U * rendering::kClusterElementTypeCount)},
              std::pair{&indices_, static_cast<u64>(sizeof(u32) * 4U)},
              std::pair{&staging_, static_cast<u64>(kSheetTexels) * kSheetTexels * sizeof(f32)}}) {
            rhi::BufferDescription description;
            description.name = "fog history test";
            description.size = size;
            description.usage = rhi::BufferUsage::Storage | rhi::BufferUsage::TransferSource;
            description.memory = rhi::MemoryUse::Upload;
            auto made = device_->create_buffer(description);
            if (!made) {
                return make_unexpected(made.error());
            }
            *buffer = *made;
        }
        rhi::TextureDescription sheet;
        sheet.name = "fog history sheet";
        sheet.format = rhi::Format::R32Sfloat;
        sheet.extent = rhi::Extent3D{kSheetTexels, kSheetTexels, 1};
        sheet.usage = rhi::TextureUsage::Sampled | rhi::TextureUsage::TransferDestination;
        auto made = device_->create_texture(sheet);
        if (!made) {
            return make_unexpected(made.error());
        }
        sheet_ = *made;
        rhi::DescriptorBinding binding;
        binding.kind = rhi::DescriptorKind::SampledTexture;
        binding.count = 1;
        binding.stages = rhi::ShaderStage::Compute;
        rhi::DescriptorSetLayoutDescription layout;
        layout.bindings = Span<const rhi::DescriptorBinding>(&binding, 1);
        auto spare = device_->create_descriptor_set_layout(layout);
        if (!spare) {
            return make_unexpected(spare.error());
        }
        spare_ = *spare;
        return remake(settings_);
    }

    /// Another quality, as the editor changes it.
    [[nodiscard]] Status remake(const FogSettings& settings) noexcept {
        settings_ = settings;
        FogPassDescription description;
        description.settings = settings;
        description.readback = true;
        description.temporal = remembers_ ? &temporal_ : nullptr;
        description.consumer = consumer_;
        auto pass = std::make_unique<FogPass>();
        if (Status created = pass->create(allocator(), *device_, description); !created) {
            return created;
        }
        pass->set_medium(haze(Moment{}));
        pass_ = std::move(pass);
        return ok();
    }

    void cut() noexcept { temporal_.signal_cut(TemporalInvalidation::Explicit); }
    void resize(u32 width) noexcept { width_ = width; }
    /// A frame in which the fog is not drawn.
    void look_away(const Moment& moment) noexcept { begin(moment); }
    [[nodiscard]] TemporalFramework& temporal() noexcept { return temporal_; }
    [[nodiscard]] rendering::ConsumerId consumer() const noexcept { return consumer_; }
    [[nodiscard]] const FogPass& pass() const noexcept { return *pass_; }

    /// A frame of the device's, which gives back what the one before it took for itself. With
    /// `starved`, one in which there is no descriptor set left for the march.
    [[nodiscard]] Status frame(const Moment& moment, bool starved = false) noexcept {
        if (const auto begun = device_->begin_frame(); !begun) {
            return make_unexpected(begun.error());
        }
        if (starved) {
            for (u32 taken = 0; taken < 100'000; ++taken) {
                if (!device_->allocate_descriptor_set(spare_, true).has_value()) {
                    break;
                }
            }
        }
        const Status drawn = march(moment);
        const Status ended = device_->end_frame();
        return drawn ? ended : drawn;
    }

    [[nodiscard]] Status march(const Moment& moment) noexcept {
        begin(moment);
        const GpuLight lamp = lamp_of(moment);
        const std::vector<f32> sheet = sheet_of(moment);
        std::vector<u32> headers(static_cast<usize>(2U) * rendering::kClusterElementTypeCount, 0U);
        headers[1] = 1U;
        const u32 indices[4] = {};
        write(lights_, &lamp, sizeof(lamp));
        write(headers_, headers.data(), headers.size() * sizeof(u32));
        write(indices_, indices, sizeof(indices));
        write(staging_, sheet.data(), sheet.size() * sizeof(f32));

        rendering::RenderGraph graph(allocator());
        rendering::TextureRequest request;
        request.name = "fog history sheet";
        request.format = rhi::Format::R32Sfloat;
        request.width = kSheetTexels;
        request.height = kSheetTexels;
        request.extra_usage = rhi::TextureUsage::TransferDestination;
        const ResourceId map = graph.import_texture(request, sheet_, rhi::ImageUse::Undefined);
        graph.add_pass("fog history sheet", rhi::QueueKind::Graphics)
            .write(map, rhi::Access::TransferWrite)
            .record(&copy_sheet, this);

        FogLamps lamps;
        lamps.lights = Span<const GpuLight>(&lamp, 1);
        lamps.grid.dimensions[0] = lamps.grid.dimensions[1] = lamps.grid.dimensions[2] = 1;
        lamps.header_count = rendering::kClusterElementTypeCount;
        lamps.index_count = 4;
        FogFrame frame;
        frame.view = view_of(moment);
        frame.light = light_of(moment);
        frame.light.lamps = &lamps;
        frame.shadow = shadow_of(moment);
        frame.shadow_resource = map;
        frame.lamp_buffers = {lights_, headers_, indices_};
        pass_->set_medium(haze(moment));
        if (Status set = pass_->set_frame(frame); !set) {
            return set;
        }
        rendering::ScreenSpaceStageInputs inputs;
        inputs.target = pass_->import_target(graph);
        if (pass_->declare(graph, inputs) == rendering::kInvalidPass) {
            return fail(ErrorCode::Internal, "the fog was not declared");
        }
        const auto ran = executor_.execute(graph, {}, {});
        if (!ran) {
            return make_unexpected(ran.error());
        }
        return device_->wait_idle();
    }

    [[nodiscard]] Status frames(const Moment& moment, u32 count) noexcept {
        for (u32 index = 0; index < count; ++index) {
            if (Status drawn = frame(moment); !drawn) {
                return drawn;
            }
        }
        return ok();
    }

    [[nodiscard]] std::vector<Vec4> volume() const {
        std::vector<Vec4> texels(pass_->readback_count());
        CY_REQUIRE(pass_->read_back(Span<Vec4>(texels.data(), texels.size())).has_value());
        return texels;
    }
    [[nodiscard]] Picture picture(const Moment& moment) const {
        const std::vector<Vec4> texels = volume();
        const FogView view = view_of(moment);
        return picture_of(view, [&](Vec3 direction) {
            return fog_at(Span<const Vec4>(texels.data(), texels.size()), pass_->extent(),
                          direction * (24.0F / dot(direction, view.forward)))
                .in_scattering.x;
        });
    }

private:
    void begin(const Moment& moment) noexcept {
        TemporalView view;
        view.width = width_;
        view.height = 1080;
        view.projection = perspective_reversed_z(kFovY, kAspect, 0.1F, 100.0F);
        view.camera_position = moment.eye;
        temporal_.begin_frame(view);
    }
    void write(rhi::BufferHandle buffer, const void* data, usize size) noexcept {
        std::memcpy(device_->buffer_mapped_pointer(buffer), data, size);
    }
    static void copy_sheet(const rendering::PassContext& context, void* user) noexcept {
        const auto& self = *static_cast<const Marcher*>(user);
        rhi::BufferTextureCopy region;
        region.texture_extent = rhi::Extent3D{kSheetTexels, kSheetTexels, 1};
        context.commands->copy_buffer_to_texture(self.staging_, self.sheet_,
                                                 Span<const rhi::BufferTextureCopy>(&region, 1));
    }

    rhi::Device* device_;
    rendering::GraphExecutor executor_;
    TemporalFramework temporal_;
    rendering::ConsumerId consumer_{};
    FogSettings settings_;
    bool remembers_;
    u32 width_ = 1920;
    std::unique_ptr<FogPass> pass_;
    rhi::BufferHandle lights_;
    rhi::BufferHandle headers_;
    rhi::BufferHandle indices_;
    rhi::BufferHandle staging_;
    rhi::TextureHandle sheet_;
    rhi::DescriptorSetLayoutHandle spare_;
};

[[nodiscard]] FogSettings settings_at(QualityLevel level) noexcept {
    return fog_settings_for(level, kFar);
}

/// What a march that has seen nothing but this moment, for long enough, shows of it.
[[nodiscard]] Picture settled(rhi::Device& device, const Moment& moment) {
    Marcher fresh(device, settings_at(QualityLevel::Medium), true);
    CY_REQUIRE(fresh.create().has_value());
    CY_REQUIRE(fresh.frames(moment, 48).has_value());
    return fresh.picture(moment);
}

/// The worst share of the brightest light by which `picture` is brighter, or darker, than every
/// march of the moment with no past is within a cell of there: the one frame of a march without a
/// history, the first of one with it, and the settled one. Each of those is a picture of the
/// moment: they differ by how finely they sample it. Brighter is what a light leaves where it was,
/// and darker what a shadow does.
[[nodiscard]] f32 ghost(rhi::Device& device, const Picture& picture, const Moment& moment) {
    const Picture steady = settled(device, moment);
    Picture high = steady;
    Picture low = steady;
    for (const bool history : {false, true}) {
        Marcher fresh(device, settings_at(QualityLevel::Medium), history);
        CY_REQUIRE(fresh.create().has_value());
        CY_REQUIRE(fresh.frame(moment).has_value());
        const Picture first = fresh.picture(moment);
        for (usize index = 0; index < steady.size(); ++index) {
            high[index] = std::max(high[index], first[index]);
            low[index] = std::min(low[index], first[index]);
        }
    }
    for (f32& value : low) {
        value = -value;
    }
    high = spread(high);
    low = spread(low);
    f32 most = 0.0F;
    for (usize index = 0; index < steady.size(); ++index) {
        most = std::max({most, picture[index] - high[index], -low[index] - picture[index]});
    }
    return most / brightest(steady);
}

[[nodiscard]] bool same_bytes(const std::vector<Vec4>& a, const std::vector<Vec4>& b) noexcept {
    return a.size() == b.size() && std::memcmp(a.data(), b.data(), a.size() * sizeof(Vec4)) == 0;
}

}  // namespace

CY_TEST_CASE("a history brings the picture nearer to the integral at every quality level") {
    const DeviceFixture fixture;
    if (!fixture.has_gpu()) {
        return;
    }
    const Moment moment;
    const Picture truth = exact(moment);
    const f32 scale = brightest(truth);
    for (const QualityLevel level :
         {QualityLevel::Low, QualityLevel::Medium, QualityLevel::High, QualityLevel::Ultra}) {
        f32 off[2] = {};
        for (const bool history : {false, true}) {
            Marcher marcher(fixture.device(), settings_at(level), history);
            CY_REQUIRE(marcher.create().has_value());
            CY_REQUIRE(marcher.frames(moment, history ? 48U : 1U).has_value());
            off[history ? 1 : 0] = rms(marcher.picture(moment), truth) / scale;
        }
        std::fprintf(stderr, "level %u: off the integral by %.4f alone, %.4f with a history\n",
                     static_cast<u32>(level), static_cast<double>(off[0]),
                     static_cast<double>(off[1]));
        // Sixteen even sub-steps a frame are within the volume's own coarseness of the mean, and
        // the frames after them add nothing that this can measure.
        const f32 coarseness = level == QualityLevel::Ultra ? 0.0005F : 0.0F;
        CY_CHECK(off[1] < off[0] + coarseness);
    }
    CY_CHECK_EQ(fixture.validation_errors(), 0U);
}

CY_TEST_CASE("a still picture settles, and to the same bytes whatever was drawn before the cut") {
    const DeviceFixture fixture;
    if (!fixture.has_gpu()) {
        return;
    }
    const Moment moment;
    Marcher first(fixture.device(), settings_at(QualityLevel::Medium), true);
    CY_REQUIRE(first.create().has_value());
    CY_REQUIRE(first.frames(moment, 48).has_value());
    const std::vector<Vec4> settled_bytes = first.volume();
    // The sixteen places a froxel is sampled at come round, and what each of them found weighs less
    // the longer the picture has stood: least of all where a lamp hangs within a froxel.
    CY_REQUIRE(first.frames(moment, 256).has_value());
    const Picture steady = first.picture(moment);
    f32 at_lamp = 0.0F;
    f32 elsewhere = 0.0F;
    for (u32 index = 0; index < 16; ++index) {
        CY_REQUIRE(first.frame(moment).has_value());
        const Picture next = first.picture(moment);
        for (usize cell = 0; cell < next.size(); ++cell) {
            f32& worst = beside(moment.lamp, moment, cell) ? at_lamp : elsewhere;
            worst = std::max(worst, std::fabs(next[cell] - steady[cell]) / brightest(steady));
        }
    }
    std::fprintf(stderr,
                 "over sixteen frames of a still picture: %.5f of the brightest at the lamp, %.5f "
                 "elsewhere\n",
                 static_cast<double>(at_lamp), static_cast<double>(elsewhere));
    CY_CHECK(at_lamp < 0.05F);
    CY_CHECK(elsewhere < 0.012F);
    // Another framework, another start, and a past that the cut ends.
    Moment before = moment;
    before.lamp.x = 4.0F;
    before.turned = 0.7F;
    Marcher second(fixture.device(), settings_at(QualityLevel::Medium), true);
    CY_REQUIRE(second.create().has_value());
    CY_REQUIRE(second.frames(before, 7).has_value());
    second.cut();
    CY_REQUIRE(second.frames(moment, 48).has_value());
    CY_CHECK(same_bytes(settled_bytes, second.volume()));
    CY_CHECK_EQ(fixture.validation_errors(), 0U);
}

CY_TEST_CASE("a cut, a resize, another quality and a frame without fog each begin again") {
    const DeviceFixture fixture;
    if (!fixture.has_gpu()) {
        return;
    }
    const FogSettings medium = settings_at(QualityLevel::Medium);
    const FogSettings low = settings_at(QualityLevel::Low);
    Moment before;
    before.lamp.x = 3.0F;
    const Moment moment;
    Marcher fresh(fixture.device(), medium, true);
    CY_REQUIRE(fresh.create().has_value());
    CY_REQUIRE(fresh.frame(moment).has_value());
    CY_CHECK(!fresh.pass().history_kept());
    const std::vector<Vec4> first = fresh.volume();

    Marcher marcher(fixture.device(), medium, true);
    CY_REQUIRE(marcher.create().has_value());
    const auto begins_again = [&] {
        CY_REQUIRE(marcher.frame(moment).has_value());
        CY_CHECK(!marcher.pass().history_kept());
        CY_CHECK(same_bytes(marcher.volume(), first));
        CY_REQUIRE(marcher.frames(before, 6).has_value());
        CY_CHECK(marcher.pass().history_kept());
    };
    CY_REQUIRE(marcher.frames(before, 6).has_value());
    CY_CHECK(marcher.pass().history_kept());
    marcher.cut();
    begins_again();
    marcher.resize(1280);
    begins_again();
    marcher.look_away(before);
    begins_again();
    // A frame whose march could not be recorded wrote nothing for the next to build on.
    CY_REQUIRE(marcher.frame(before, true).has_value());
    begins_again();
    const u64 bytes = marcher.temporal().history_bytes(marcher.consumer());
    CY_CHECK_EQ(bytes, static_cast<u64>(medium.volume.width) * medium.volume.height *
                           medium.volume.depth * 8U * 2U * 2U);
    CY_REQUIRE(marcher.remake(low).has_value());
    CY_CHECK(marcher.temporal().history_bytes(marcher.consumer()) < bytes);
    CY_REQUIRE(marcher.frames(before, 2).has_value());
    CY_REQUIRE(marcher.remake(medium).has_value());
    CY_CHECK_EQ(marcher.temporal().history_bytes(marcher.consumer()), bytes);
    begins_again();
    CY_CHECK_EQ(fixture.validation_errors(), 0U);
}

CY_TEST_CASE("a lamp that moves, goes out or changes colour leaves nothing behind it") {
    const DeviceFixture fixture;
    if (!fixture.has_gpu()) {
        return;
    }
    Marcher marcher(fixture.device(), settings_at(QualityLevel::Medium), true);
    CY_REQUIRE(marcher.create().has_value());
    Moment moment;
    CY_REQUIRE(marcher.frames(moment, 32).has_value());
    // Six metres a second, and a brisk walk, sixty frames a second.
    for (const f32 step : {0.1F, 0.025F}) {
        for (u32 index = 0; index < 24; ++index) {
            moment.lamp.x += step;
            CY_REQUIRE(marcher.frame(moment).has_value());
        }
        const f32 share = ghost(fixture.device(), marcher.picture(moment), moment);
        std::fprintf(stderr, "a lamp at %.3f m a frame trails %.4f of the brightest\n",
                     static_cast<double>(step), static_cast<double>(share));
        CY_CHECK(share < 0.03F);
    }
    const f32 candela = moment.candela;
    moment.candela = 0.0F;
    CY_REQUIRE(marcher.frame(moment).has_value());
    Moment lit = moment;
    lit.candela = candela;
    const f32 share = left_over(marcher.picture(moment), settled(fixture.device(), moment)) /
                      brightest(settled(fixture.device(), lit));
    std::fprintf(stderr, "a lamp switched off leaves %.4f of it in the next frame\n",
                 static_cast<double>(share));
    CY_CHECK(share < 0.03F);
    moment.candela = candela;
    CY_REQUIRE(marcher.frames(moment, 32).has_value());
    moment.colour = Vec3{0.05F, 0.8F, 1.0F};
    CY_REQUIRE(marcher.frame(moment).has_value());
    const f32 tinted = ghost(fixture.device(), marcher.picture(moment), moment);
    std::fprintf(stderr, "a lamp turned from orange to blue keeps red, %.4f of what it has now\n",
                 static_cast<double>(tinted));
    CY_CHECK(tinted < 0.03F);
    CY_CHECK_EQ(fixture.validation_errors(), 0U);
}

CY_TEST_CASE("the shaft of a gap that moves leaves nothing behind it") {
    const DeviceFixture fixture;
    if (!fixture.has_gpu()) {
        return;
    }
    Marcher marcher(fixture.device(), settings_at(QualityLevel::Medium), true);
    CY_REQUIRE(marcher.create().has_value());
    Moment moment;
    // No lamp, so that a trail is measured against the shaft itself.
    moment.candela = 0.0F;
    CY_REQUIRE(marcher.frames(moment, 32).has_value());
    for (const f32 step : {0.12F, 0.03F}) {
        for (u32 index = 0; index < 24; ++index) {
            moment.gap += step;
            CY_REQUIRE(marcher.frame(moment).has_value());
        }
        const f32 share = ghost(fixture.device(), marcher.picture(moment), moment);
        std::fprintf(stderr, "a gap at %.3f m a frame trails %.4f of the brightest\n",
                     static_cast<double>(step), static_cast<double>(share));
        CY_CHECK(share < 0.01F);
    }
    // Then a hand's breadth after a long rest, less than a froxel: the middles of some of the
    // froxels it crosses see nothing of it. What those still hold fades in half a second.
    CY_REQUIRE(marcher.frames(moment, 256).has_value());
    moment.gap += 0.08F;
    CY_REQUIRE(marcher.frames(moment, 30).has_value());
    const f32 share = ghost(fixture.device(), marcher.picture(moment), moment);
    std::fprintf(stderr, "a gap that moved by less than a froxel, half a second on: %.4f\n",
                 static_cast<double>(share));
    CY_CHECK(share < 0.03F);
    CY_CHECK_EQ(fixture.validation_errors(), 0U);
}

CY_TEST_CASE("a camera that turns and walks takes its history with it") {
    const DeviceFixture fixture;
    if (!fixture.has_gpu()) {
        return;
    }
    // Turning at 0.4 degrees a frame, and at three; walking at three metres a second.
    struct Motion {
        f32 turn;
        f32 walk;
    };
    for (const Motion motion :
         {Motion{0.007F, 0.0F}, Motion{0.05F, 0.0F}, Motion{0.0F, 0.05F}, Motion{0.007F, 0.05F}}) {
        Marcher marcher(fixture.device(), settings_at(QualityLevel::Medium), true);
        CY_REQUIRE(marcher.create().has_value());
        Moment moment;
        moment.turned = -motion.turn * 12.0F;
        CY_REQUIRE(marcher.frames(moment, 32).has_value());
        for (u32 index = 0; index < 12; ++index) {
            moment.turned += motion.turn;
            moment.eye += Vec3{motion.walk, 0.0F, -motion.walk};
            CY_REQUIRE(marcher.frame(moment).has_value());
        }
        CY_CHECK(marcher.pass().history_kept());
        const Picture picture = marcher.picture(moment);
        const f32 share = ghost(fixture.device(), picture, moment);
        const Picture truth = exact(moment);
        Marcher alone(fixture.device(), settings_at(QualityLevel::Medium), false);
        CY_REQUIRE(alone.create().has_value());
        CY_REQUIRE(alone.frame(moment).has_value());
        const f32 without = rms(alone.picture(moment), truth) / brightest(truth);
        const f32 with = rms(picture, truth) / brightest(truth);
        std::fprintf(stderr,
                     "turning %.3f, walking %.3f: %.4f astray at worst; off the integral by "
                     "%.4f alone, %.4f with a history\n",
                     static_cast<double>(motion.turn), static_cast<double>(motion.walk),
                     static_cast<double>(share), static_cast<double>(without),
                     static_cast<double>(with));
        CY_CHECK(share < 0.01F);
        CY_CHECK(with < without);
    }
    CY_CHECK_EQ(fixture.validation_errors(), 0U);
}

CY_TEST_CASE("mist that drifts past the lamp is where the wind has brought it, not behind it") {
    const DeviceFixture fixture;
    if (!fixture.has_gpu()) {
        return;
    }
    Moment moment;
    moment.banks = 1.0F;
    Marcher marcher(fixture.device(), settings_at(QualityLevel::Medium), true);
    CY_REQUIRE(marcher.create().has_value());
    CY_REQUIRE(marcher.frames(moment, 32).has_value());
    // Three metres a second, and a gale.
    for (const f32 step : {0.05F, 0.3F}) {
        for (u32 index = 0; index < 40; ++index) {
            moment.drift += Vec3{step, 0.0F, step * 0.5F};
            CY_REQUIRE(marcher.frame(moment).has_value());
        }
        const Picture picture = marcher.picture(moment);
        const Picture truth = exact(moment);
        // What the picture would be if it were ten frames late.
        Moment before = moment;
        before.drift -= Vec3{step, 0.0F, step * 0.5F} * 10.0F;
        Marcher alone(fixture.device(), settings_at(QualityLevel::Medium), false);
        CY_REQUIRE(alone.create().has_value());
        CY_REQUIRE(alone.frame(moment).has_value());
        const f32 without = rms(alone.picture(moment), truth) / brightest(truth);
        const f32 with = rms(picture, truth) / brightest(truth);
        const f32 share = ghost(fixture.device(), picture, moment);
        std::fprintf(stderr,
                     "mist at %.2f m a frame: %.4f astray at worst; off the integral by %.4f "
                     "alone, %.4f with a history; ten frames are a change of %.4f\n",
                     static_cast<double>(step), static_cast<double>(share),
                     static_cast<double>(without), static_cast<double>(with),
                     static_cast<double>(rms(exact(before), truth) / brightest(truth)));
        CY_CHECK(marcher.pass().history_kept());
        CY_CHECK(with < without);
        CY_CHECK(share < 0.02F);
    }
    CY_CHECK_EQ(fixture.validation_errors(), 0U);
}

CY_TEST_CASE("the sun, the ambient and the fog itself may change, and none of it is left behind") {
    const DeviceFixture fixture;
    if (!fixture.has_gpu()) {
        return;
    }
    struct Change {
        const char* what;
        void (*make)(Moment&);
        u32 frames;
        /// Whether the whole history ends with it.
        bool ends;
    };
    const Change changes[] = {
        {"the sun turns by 0.1 degrees a frame", [](Moment& m) { m.lean += 0.002F; }, 40, false},
        {"the sun turns by 1 degree a frame", [](Moment& m) { m.lean += 0.02F; }, 20, true},
        {"the sun jumps by half a degree", [](Moment& m) { m.lean += 0.01F; }, 1, true},
        {"the sun goes out", [](Moment& m) { m.sun = 0.0F; }, 1, true},
        {"the sun fades by 0.4% a frame", [](Moment& m) { m.sun *= 0.996F; }, 40, false},
        {"the ambient doubles", [](Moment& m) { m.ambient *= 2.0F; }, 1, true},
        {"the ambient fades by 0.4% a frame", [](Moment& m) { m.ambient *= 0.996F; }, 40, false},
        {"the fog is half as dense again", [](Moment& m) { m.extinction *= 1.5F; }, 1, false},
        {"the fog is six times as dense", [](Moment& m) { m.extinction *= 6.0F; }, 1, true},
        {"a ball of fog at 0.05 m a frame", [](Moment& m) { m.ball.x += 0.05F; }, 40, false},
        {"a ball of fog at 0.3 m a frame", [](Moment& m) { m.ball.x -= 0.3F; }, 20, false},
        {"the gap jumps by four metres", [](Moment& m) { m.gap += 4.0F; }, 1, false},
        {"the gap closes", [](Moment& m) { m.gap = 100.0F; }, 1, false},
        {"a ball of fog goes", [](Moment& m) { m.ball_radius = 0.0F; }, 1, false},
    };
    for (const Change& change : changes) {
        Moment moment;
        moment.ball_radius = 1.0F;
        Marcher marcher(fixture.device(), settings_at(QualityLevel::Medium), true);
        CY_REQUIRE(marcher.create().has_value());
        CY_REQUIRE(marcher.frames(moment, 48).has_value());
        for (u32 index = 0; index < change.frames; ++index) {
            change.make(moment);
            CY_REQUIRE(marcher.frame(moment).has_value());
        }
        CY_CHECK_EQ(marcher.pass().history_kept(), !change.ends);
        const f32 share = ghost(fixture.device(), marcher.picture(moment), moment);
        std::fprintf(stderr, "%s: %.4f astray at worst\n", change.what, static_cast<double>(share));
        CY_CHECK(share < 0.03F);
    }
    CY_CHECK_EQ(fixture.validation_errors(), 0U);
}

CY_TEST_CASE("a night and a noon keep the same history") {
    const DeviceFixture fixture;
    if (!fixture.has_gpu()) {
        return;
    }
    // Powers of two, so that only what is stored and what is held to a least value can differ:
    // from the light of a dim night to more than the sun's.
    Picture reference;
    for (const f32 brightness : {1.0F, 0.000244140625F, 4096.0F}) {
        Moment moment;
        moment.candela *= brightness;
        moment.sun *= brightness;
        moment.ambient *= brightness;
        moment.turned = -0.24F;
        Marcher marcher(fixture.device(), settings_at(QualityLevel::Medium), true);
        CY_REQUIRE(marcher.create().has_value());
        CY_REQUIRE(marcher.frames(moment, 32).has_value());
        for (u32 index = 0; index < 12; ++index) {
            // The shaft moves too, which the probes have to see at every brightness.
            moment.turned += 0.02F;
            moment.gap += 0.12F;
            CY_REQUIRE(marcher.frame(moment).has_value());
            CY_CHECK(marcher.pass().history_kept());
        }
        Picture picture = marcher.picture(moment);
        for (f32& value : picture) {
            value /= brightness;
        }
        if (reference.empty()) {
            reference = picture;
            continue;
        }
        f32 most = 0.0F;
        for (usize index = 0; index < picture.size(); ++index) {
            most = std::max(most, std::fabs(picture[index] - reference[index]));
        }
        std::fprintf(stderr, "%g times the light: %.5f off the same picture at most\n",
                     static_cast<double>(brightness),
                     static_cast<double>(most / brightest(reference)));
        CY_CHECK(most < 0.005F * brightest(reference));
    }
    CY_CHECK_EQ(fixture.validation_errors(), 0U);
}
