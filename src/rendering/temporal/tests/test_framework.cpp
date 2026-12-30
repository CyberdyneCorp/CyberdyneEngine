// The framework as the SINGLE owner. Task 8.3.
//
// Every case here registers TWO consumers, because a suite with one would pass just as well against
// five separate frameworks — which is the arrangement `temporal-rendering` exists to prevent and
// M7 `design.md` §5 lists first among the things that must not be retrofitted.

#include <cy/test/test.h>

#include <cy/core/math/projection.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/rendering/temporal/framework.h>

#include <cstring>

namespace {

using cy::rendering::ConsumerId;
using cy::rendering::HistoryDeclaration;
using cy::rendering::HistoryFormat;
using cy::rendering::HistoryId;
using cy::rendering::HistoryState;
using cy::rendering::temporal_invalidation_name;
using cy::rendering::TemporalConfig;
using cy::rendering::TemporalFramework;
using cy::rendering::TemporalInvalidation;
using cy::rendering::TemporalView;

cy::Allocator& allocator() noexcept {
    return cy::system_allocator(cy::MemoryDomain::Renderer);
}

TemporalView view_at(cy::Vec3 eye, cy::u32 width = 1920, cy::u32 height = 1080,
                     cy::f32 fov_degrees = 60.0F) noexcept {
    TemporalView view;
    view.width = width;
    view.height = height;
    view.view = cy::look_at(eye, eye + cy::Vec3{0.0F, 0.0F, -1.0F});
    view.projection = cy::perspective_reversed_z(
        cy::math::radians(fov_degrees), static_cast<cy::f32>(width) / static_cast<cy::f32>(height),
        0.1F, 1000.0F);
    view.camera_position = eye;
    return view;
}

}  // namespace

CY_TEST_CASE("two consumers read one jitter, and neither can apply it") {
    TemporalFramework framework(allocator());
    CY_REQUIRE(framework.initialize(TemporalConfig{}).has_value());

    const cy::Expected<ConsumerId, cy::Error> taa = framework.register_consumer("taa", true);
    const cy::Expected<ConsumerId, cy::Error> upscaler =
        framework.register_consumer("upscaler", true);
    CY_REQUIRE(taa.has_value());
    CY_REQUIRE(upscaler.has_value());

    framework.begin_frame(view_at(cy::Vec3{0.0F, 0.0F, 0.0F}));
    const cy::Vec2 offset = framework.jitter().current();
    CY_CHECK(framework.jitter().enabled());
    // Both consumers read the same object. There is no second offset for them to disagree about,
    // which is the requirement's scenario satisfied by construction.
    CY_CHECK_EQ(framework.jitter().current().x, offset.x);

    // The projection is jittered ONCE, by the framework. A pass that jittered again would be
    // applying it twice; there is nowhere for it to do so.
    const cy::Mat4 jittered = framework.jittered_view_projection();
    CY_CHECK(jittered != framework.view().view_projection());
}

CY_TEST_CASE("no consumer needs jitter, so the projection is unjittered") {
    TemporalFramework framework(allocator());
    CY_REQUIRE(framework.initialize(TemporalConfig{}).has_value());
    // A shadow-cache consumer wants history and reprojection but not a jittered projection.
    CY_REQUIRE(framework.register_consumer("shadow-cache", false).has_value());

    framework.begin_frame(view_at(cy::Vec3{0.0F, 0.0F, 0.0F}));
    CY_CHECK_FALSE(framework.jitter().enabled());
    CY_CHECK_EQ(framework.jitter().current().x, 0.0F);
    CY_CHECK(framework.jittered_view_projection() == framework.view().view_projection());
}

CY_TEST_CASE(
    "a resolution change reallocates and invalidates every history, and no consumer notices") {
    TemporalFramework framework(allocator());
    CY_REQUIRE(framework.initialize(TemporalConfig{}).has_value());
    const ConsumerId taa = framework.register_consumer("taa", true).value();
    const ConsumerId ssr = framework.register_consumer("ssr", true).value();

    HistoryDeclaration full;
    full.format = HistoryFormat::Rgba16F;
    HistoryDeclaration half;
    half.format = HistoryFormat::Rgba16F;
    half.resolution_scale = 0.5F;

    framework.begin_frame(view_at(cy::Vec3{0.0F, 0.0F, 0.0F}, 1920, 1080));
    const HistoryId colour = framework.declare_history(taa, full).value();
    const HistoryId reflections = framework.declare_history(ssr, half).value();

    framework.mark_history_written(colour);
    framework.mark_history_written(reflections);
    CY_REQUIRE(framework.history(colour)->valid);
    CY_CHECK_EQ(framework.history(colour)->width, 1920U);
    CY_CHECK_EQ(framework.history(reflections)->width, 960U);

    // Per-consumer memory, which is the required diagnostic.
    CY_CHECK_EQ(framework.history_bytes(taa), 1920ULL * 1080ULL * 8ULL * 2ULL);
    CY_CHECK_GT(framework.history_bytes(taa), framework.history_bytes(ssr));

    framework.begin_frame(view_at(cy::Vec3{0.0F, 0.0F, 0.0F}, 1280, 720));
    CY_CHECK(framework.invalidated_this_frame());
    CY_CHECK_EQ(framework.statistics().last_cause, TemporalInvalidation::ResolutionChange);
    CY_CHECK_EQ(framework.history(colour)->width, 1280U);
    CY_CHECK_EQ(framework.history(reflections)->width, 640U);
    CY_CHECK_FALSE(framework.history(colour)->valid);
    CY_CHECK_FALSE(framework.history(reflections)->valid);
}

CY_TEST_CASE("a cut invalidates every consumer's history in the same frame") {
    TemporalFramework framework(allocator());
    CY_REQUIRE(framework.initialize(TemporalConfig{}).has_value());
    const ConsumerId taa = framework.register_consumer("taa", true).value();
    const ConsumerId gi = framework.register_consumer("ssgi", false).value();

    framework.begin_frame(view_at(cy::Vec3{0.0F, 0.0F, 0.0F}));
    const HistoryId colour = framework.declare_history(taa, HistoryDeclaration{}).value();
    const HistoryId radiance = framework.declare_history(gi, HistoryDeclaration{}).value();
    framework.mark_history_written(colour);
    framework.mark_history_written(radiance);

    framework.begin_frame(view_at(cy::Vec3{0.0F, 0.0F, -0.1F}));
    CY_CHECK_FALSE(framework.invalidated_this_frame());
    framework.mark_history_written(colour);
    framework.mark_history_written(radiance);

    // A cinematic cuts. Both histories go, on the same frame, and neither consumer had to notice.
    framework.signal_cut(TemporalInvalidation::CameraCut);
    framework.begin_frame(view_at(cy::Vec3{0.0F, 0.0F, -0.2F}));
    CY_CHECK(framework.invalidated_this_frame());
    CY_CHECK_FALSE(framework.history(colour)->valid);
    CY_CHECK_FALSE(framework.history(radiance)->valid);
    CY_CHECK_EQ(framework.statistics().last_cause, TemporalInvalidation::CameraCut);
    CY_CHECK_EQ(framework.statistics()
                    .invalidations[static_cast<cy::usize>(TemporalInvalidation::CameraCut)],
                1U);

    // The safety net: a teleport nobody signalled is still a cut.
    framework.mark_history_written(colour);
    framework.begin_frame(view_at(cy::Vec3{0.0F, 0.0F, -900.0F}));
    CY_CHECK(framework.invalidated_this_frame());
    CY_CHECK_EQ(framework.statistics().last_cause, TemporalInvalidation::Teleport);

    // A field-of-view change is a projection change, and walking is not — which is why the view and
    // the projection are separate fields.
    framework.mark_history_written(colour);
    framework.begin_frame(view_at(cy::Vec3{0.0F, 0.0F, -901.0F}, 1920, 1080, 35.0F));
    CY_CHECK(framework.invalidated_this_frame());
    CY_CHECK_EQ(framework.statistics().last_cause, TemporalInvalidation::ProjectionChange);
}

CY_TEST_CASE("two consumers agree about whether a pixel's history is valid") {
    TemporalFramework framework(allocator());
    CY_REQUIRE(framework.initialize(TemporalConfig{}).has_value());
    const ConsumerId taa = framework.register_consumer("taa", true).value();
    const ConsumerId ssr = framework.register_consumer("ssr", true).value();

    framework.begin_frame(view_at(cy::Vec3{0.0F, 0.0F, 0.0F}));
    const HistoryId colour = framework.declare_history(taa, HistoryDeclaration{}).value();
    const HistoryId reflections = framework.declare_history(ssr, HistoryDeclaration{}).value();
    framework.mark_history_written(colour);
    framework.mark_history_written(reflections);

    framework.begin_frame(view_at(cy::Vec3{0.0F, 0.0F, -0.5F}));
    const cy::rendering::SurfaceMotion motion =
        framework.surface_motion(cy::Vec3{0.0F, 0.0F, -20.0F}, cy::Vec3{0.0F, 0.0F, -20.0F});
    CY_REQUIRE(motion.representable);

    const cy::rendering::ReprojectionResult a =
        framework.classify(colour, motion.current_uv, motion, 20.0F, 20.0F);
    const cy::rendering::ReprojectionResult b =
        framework.classify(reflections, motion.current_uv, motion, 20.0F, 20.0F);
    CY_CHECK_EQ(a.state, b.state);
    CY_CHECK_EQ(a.state, HistoryState::Valid);
    CY_CHECK_EQ(a.history_uv.x, b.history_uv.x);

    // And they agree after a cut, too — which is the case that a per-effect invalidation gets wrong
    // for exactly one of them.
    framework.signal_cut(TemporalInvalidation::Explicit);
    framework.begin_frame(view_at(cy::Vec3{0.0F, 0.0F, -1.0F}));
    const cy::rendering::SurfaceMotion after =
        framework.surface_motion(cy::Vec3{0.0F, 0.0F, -20.0F}, cy::Vec3{0.0F, 0.0F, -20.0F});
    CY_CHECK_EQ(framework.classify(colour, after.current_uv, after, 20.0F, 20.0F).state,
                HistoryState::Unrepresentable);
    CY_CHECK_EQ(framework.classify(reflections, after.current_uv, after, 20.0F, 20.0F).state,
                HistoryState::Unrepresentable);
    CY_CHECK_NEAR(framework.statistics().classification.fraction(HistoryState::Unrepresentable),
                  1.0F, 1e-6F);
}

CY_TEST_CASE(
    "a history carries the view it was produced with, and cannot be declared anonymously") {
    TemporalFramework framework(allocator());
    CY_REQUIRE(framework.initialize(TemporalConfig{}).has_value());

    // A history the framework does not know the owner of would be missing from the memory report
    // and from the invalidation broadcast. It is refused rather than tolerated.
    const cy::Expected<HistoryId, cy::Error> orphan =
        framework.declare_history(ConsumerId{}, HistoryDeclaration{});
    CY_REQUIRE_FALSE(orphan.has_value());
    CY_CHECK_EQ(orphan.error().code, cy::ErrorCode::InvalidArgument);

    const ConsumerId taa = framework.register_consumer("taa", true).value();
    HistoryDeclaration nothing;
    nothing.frames = 0;
    CY_CHECK_FALSE(framework.declare_history(taa, nothing).has_value());

    framework.begin_frame(view_at(cy::Vec3{0.0F, 0.0F, 0.0F}));
    const HistoryId colour = framework.declare_history(taa, HistoryDeclaration{}).value();
    framework.mark_history_written(colour);

    const cy::rendering::HistoryResource* resource = framework.history(colour);
    CY_REQUIRE(resource != nullptr);
    CY_CHECK_EQ(resource->produced_with.frame, framework.frame());
    CY_CHECK_EQ(resource->produced_with.width, 1920U);
    CY_CHECK_NE(resource->produced_with.projection_key, 0ULL);
    CY_CHECK(framework.history(HistoryId{}) == nullptr);
}

CY_TEST_CASE("pinned, two frameworks driven identically produce identical temporal state") {
    TemporalFramework early(allocator());
    TemporalFramework late(allocator());
    CY_REQUIRE(early.initialize(TemporalConfig{}).has_value());
    CY_REQUIRE(late.initialize(TemporalConfig{}).has_value());
    CY_REQUIRE(early.register_consumer("taa", true).has_value());
    CY_REQUIRE(late.register_consumer("taa", true).has_value());

    // One has been rendering for a while. That is the difference a golden image must not see.
    for (cy::u32 frame = 0; frame < 23; ++frame) {
        early.begin_frame(view_at(cy::Vec3{0.0F, 0.0F, 0.0F}));
    }
    early.pin_jitter(0);
    late.pin_jitter(0);

    for (cy::u32 frame = 0; frame < 6; ++frame) {
        early.begin_frame(view_at(cy::Vec3{0.0F, 0.0F, 0.0F}));
        late.begin_frame(view_at(cy::Vec3{0.0F, 0.0F, 0.0F}));
        CY_CHECK_EQ(early.jitter().current().x, late.jitter().current().x);
        CY_CHECK_EQ(early.jitter().current().y, late.jitter().current().y);
        CY_CHECK(early.jittered_view_projection() == late.jittered_view_projection());
    }
}

CY_TEST_CASE(
    "a framework destroyed with many consumers and histories, after resizing, frees them") {
    // Teardown under occupancy rather than under concurrency: nothing here is threaded — the
    // framework is stepped once a frame on the frame thread and says so — so the state that can go
    // wrong is a framework destroyed while it owns a lot. Meaningful because the suite is run under
    // AddressSanitizer with leak detection and under ThreadSanitizer.
    for (cy::u32 round = 0; round < 4; ++round) {
        TemporalFramework framework(allocator());
        CY_REQUIRE(framework.initialize(TemporalConfig{}).has_value());

        cy::u32 declared = 0;
        for (cy::u32 index = 0; index < 24; ++index) {
            const cy::Expected<ConsumerId, cy::Error> consumer =
                framework.register_consumer("consumer", (index % 3U) == 0U);
            CY_REQUIRE(consumer.has_value());
            framework.begin_frame(view_at(cy::Vec3{0.0F, 0.0F, 0.0F}));
            for (cy::u32 slot = 0; slot < 4; ++slot) {
                HistoryDeclaration declaration;
                declaration.resolution_scale = 1.0F / static_cast<cy::f32>(slot + 1U);
                declaration.frames = 2 + slot;
                const cy::Expected<HistoryId, cy::Error> history =
                    framework.declare_history(consumer.value(), declaration);
                CY_REQUIRE(history.has_value());
                framework.mark_history_written(history.value());
                ++declared;
            }
        }
        CY_CHECK_EQ(declared, 96U);
        CY_CHECK_GT(framework.statistics().history_bytes, 0ULL);

        // Resize repeatedly: every history is reallocated and invalidated by the framework each
        // time, which is the path that owns the most and is the one a teardown is written last for.
        for (cy::u32 step = 0; step < 8; ++step) {
            framework.begin_frame(
                view_at(cy::Vec3{0.0F, 0.0F, 0.0F}, 640U + (step * 64U), 360U + (step * 36U)));
            CY_CHECK(framework.invalidated_this_frame());
        }
        // Destroyed here, holding 24 consumers and 96 history declarations.
    }
}

// `temporal-rendering` — "Invalidation events": the framework SHALL define and broadcast camera
// cut, teleport, projection change, resolution change, SCENE LOAD OR RELOAD, and an EXPLICIT
// application-triggered cut. Four of the six are observed by the two cases above; the two this case
// adds are the two that only arrive through `signal_cut()`, and the second of them is the
// requirement's own "Gameplay teleport" scenario — "it SHALL be able to signal a cut explicitly,
// and all consumers SHALL respond".
//
// EVERY CAUSE IS WALKED HERE RATHER THAN THE TWO NEW ONES, because the diagnostic the requirement
// asks for is "invalidation events AND THEIR CAUSES": a framework that invalidated on all six and
// reported one name for all six would satisfy every other case in this file.
CY_TEST_CASE(
    "every invalidation cause the specification names invalidates, and says which it was") {
    TemporalFramework framework(allocator());
    CY_REQUIRE(framework.initialize(TemporalConfig{}).has_value());
    const ConsumerId taa = framework.register_consumer("taa", true).value();
    const ConsumerId fog = framework.register_consumer("volumetrics", false).value();

    framework.begin_frame(view_at(cy::Vec3{0.0F, 0.0F, 0.0F}));
    const HistoryId colour = framework.declare_history(taa, HistoryDeclaration{}).value();
    const HistoryId scattering = framework.declare_history(fog, HistoryDeclaration{}).value();

    // A cut a consumer signals, and a scene load: neither is derivable from the view, so neither
    // reaches a consumer unless the framework carries it. `signal_cut` is the only door.
    const TemporalInvalidation signalled[2] = {TemporalInvalidation::Explicit,
                                               TemporalInvalidation::SceneLoad};
    cy::Vec3 eye{0.0F, 0.0F, 0.0F};
    for (const TemporalInvalidation cause : signalled) {
        framework.mark_history_written(colour);
        framework.mark_history_written(scattering);
        CY_REQUIRE(framework.history(colour)->valid);
        CY_REQUIRE(framework.history(scattering)->valid);

        framework.signal_cut(cause);
        eye.z -= 0.1F;  // a step, not a teleport: the cause under test must be the one reported
        framework.begin_frame(view_at(eye));

        CY_CHECK(framework.invalidated_this_frame());
        // BOTH consumers, in the frame the cut lands, and neither of them detected anything.
        CY_CHECK_FALSE(framework.history(colour)->valid);
        CY_CHECK_FALSE(framework.history(scattering)->valid);
        CY_CHECK_EQ(framework.statistics().last_cause, cause);
        CY_CHECK_EQ(framework.statistics().invalidations[static_cast<cy::usize>(cause)], 1U);
    }

    // A signalled cause does not fire twice off one call, or a consumer that reconstructed
    // spatially for one frame would go on doing it.
    framework.mark_history_written(colour);
    eye.z -= 0.1F;
    framework.begin_frame(view_at(eye));
    CY_CHECK_FALSE(framework.invalidated_this_frame());
    CY_CHECK(framework.history(colour)->valid);

    // And the remaining four causes, each reached the way it actually arrives, so that the tally
    // the diagnostic reports is the six the specification enumerates and not one name six times.
    framework.signal_cut(TemporalInvalidation::CameraCut);
    eye.z -= 0.1F;
    framework.begin_frame(view_at(eye));
    CY_CHECK_EQ(framework.statistics().last_cause, TemporalInvalidation::CameraCut);

    eye.z -= 900.0F;
    framework.begin_frame(view_at(eye));
    CY_CHECK_EQ(framework.statistics().last_cause, TemporalInvalidation::Teleport);

    eye.z -= 0.1F;
    framework.begin_frame(view_at(eye, 1920, 1080, 35.0F));
    CY_CHECK_EQ(framework.statistics().last_cause, TemporalInvalidation::ProjectionChange);

    eye.z -= 0.1F;
    framework.begin_frame(view_at(eye, 1280, 720, 35.0F));
    CY_CHECK_EQ(framework.statistics().last_cause, TemporalInvalidation::ResolutionChange);

    const auto& counts = framework.statistics().invalidations;
    for (const TemporalInvalidation cause :
         {TemporalInvalidation::CameraCut, TemporalInvalidation::Teleport,
          TemporalInvalidation::ProjectionChange, TemporalInvalidation::ResolutionChange,
          TemporalInvalidation::SceneLoad, TemporalInvalidation::Explicit}) {
        CY_CHECK_EQ(counts[static_cast<cy::usize>(cause)], 1U);
        CY_CHECK(std::strcmp(temporal_invalidation_name(cause), "Unknown") != 0);
    }
    CY_CHECK_EQ(counts[static_cast<cy::usize>(TemporalInvalidation::None)], 0U);
}

CY_TEST_CASE("the jitter is a fraction of a rendered pixel, and a render extent change is no cut") {
    TemporalFramework framework(allocator());
    CY_REQUIRE(framework.initialize(TemporalConfig{}).has_value());
    const cy::Expected<ConsumerId, cy::Error> upscaler =
        framework.register_consumer("upscaler", true);
    CY_REQUIRE(upscaler.has_value());
    cy::rendering::HistoryDeclaration colour;
    const cy::Expected<HistoryId, cy::Error> history = framework.declare_history(*upscaler, colour);
    CY_REQUIRE(history.has_value());

    // An upscaler's view: the OUTPUT extent, and the scene rendered at half of it.
    TemporalView view = view_at(cy::Vec3{0.0F, 0.0F, 0.0F});
    view.render_width = 960;
    view.render_height = 540;
    framework.begin_frame(view);
    framework.mark_history_written(*history);
    const cy::Vec2 jitter = framework.jitter().current();
    CY_REQUIRE(jitter.x != 0.0F);
    // The clip-space x offset of a point at w = 1 is 2 * jitter / RENDER width: a rendered pixel's
    // fraction. At the output width it would be half of that, and the samples would cover only half
    // of each rendered pixel.
    const cy::Mat4 jittered = framework.jittered_view_projection();
    const cy::Mat4 plain = framework.view().view_projection();
    const cy::Vec4 point{0.0F, 0.0F, -5.0F, 1.0F};
    const cy::Vec4 a = jittered * point;
    const cy::Vec4 b = plain * point;
    CY_CHECK_NEAR((a.x / a.w) - (b.x / b.w), 2.0F * jitter.x / 960.0F, 1e-6F);

    // DYNAMIC RESOLUTION: the render extent moves and the output does not. Not a cut, and the
    // history the consumer wrote is still valid.
    view.render_width = 640;
    view.render_height = 360;
    framework.begin_frame(view);
    CY_CHECK_FALSE(framework.invalidated_this_frame());
    CY_CHECK(framework.history(*history)->valid);
    CY_CHECK_EQ(framework.statistics().last_cause, TemporalInvalidation::None);

    // The camera-relative transforms: this frame's is the projection times the rotation alone, and
    // a still camera's previous one is the same matrix.
    const cy::Mat4 relative = cy::rendering::camera_relative_to_clip(framework.view());
    CY_CHECK(relative == framework.view().projection * framework.view().view);
    CY_CHECK(cy::rendering::previous_camera_relative_to_clip(framework) == relative);
}

CY_TEST_CASE("a history of its own extent keeps it through a resize, and one released is gone") {
    TemporalFramework framework(allocator());
    CY_REQUIRE(framework.initialize(TemporalConfig{}).has_value());
    const auto colour = framework.register_consumer("taa", true);
    const auto fog = framework.register_consumer("volumetric fog", false);
    CY_REQUIRE(colour.has_value());
    CY_REQUIRE(fog.has_value());
    framework.begin_frame(view_at(cy::Vec3{}, 1280, 720));
    HistoryDeclaration volume;
    volume.format = HistoryFormat::Rgba16F;
    volume.fixed_width = 160;
    volume.fixed_height = 5760;
    const auto screen = framework.declare_history(*colour, HistoryDeclaration{});
    const auto froxels = framework.declare_history(*fog, volume);
    CY_REQUIRE(screen.has_value());
    CY_REQUIRE(froxels.has_value());
    constexpr cy::u64 kFroxelBytes = 160ULL * 5760ULL * 8ULL * 2ULL;
    CY_CHECK_EQ(framework.history_bytes(*fog), kFroxelBytes);
    framework.mark_history_written(*froxels);

    framework.begin_frame(view_at(cy::Vec3{}, 1920, 1080));
    CY_CHECK_EQ(framework.history(*froxels)->width, 160U);
    CY_CHECK_EQ(framework.history(*froxels)->height, 5760U);
    // Of its own extent, and of another picture all the same.
    CY_CHECK(!framework.history(*froxels)->valid);
    CY_CHECK_EQ(framework.history(*screen)->width, 1920U);

    const cy::u64 all = framework.statistics().history_bytes;
    framework.release_history(*froxels);
    CY_CHECK(framework.history(*froxels) == nullptr);
    CY_CHECK_EQ(framework.history_bytes(*fog), 0U);
    CY_CHECK_EQ(framework.statistics().history_bytes, all - kFroxelBytes);
    framework.mark_history_written(*froxels);
    framework.release_history(*froxels);
    // A resize counts what is left, and the next to be declared is not taken for the released one.
    framework.begin_frame(view_at(cy::Vec3{}, 1280, 720));
    CY_CHECK_EQ(framework.statistics().history_bytes, framework.history_bytes(*colour));
    const auto again = framework.declare_history(*fog, volume);
    CY_REQUIRE(again.has_value());
    CY_CHECK(again->value != froxels->value);
    CY_CHECK(framework.history(*screen) != nullptr);
}

CY_TEST_CASE("a change of the surfaces ends their histories and leaves one of the world") {
    TemporalFramework framework(allocator());
    CY_REQUIRE(framework.initialize(TemporalConfig{}).has_value());
    const auto consumer = framework.register_consumer("taa", true);
    CY_REQUIRE(consumer.has_value());
    framework.begin_frame(view_at(cy::Vec3{}, 1280, 720));
    HistoryDeclaration world;
    world.of_the_world = true;
    const auto surface = framework.declare_history(*consumer, HistoryDeclaration{});
    const auto place = framework.declare_history(*consumer, world);
    CY_REQUIRE(surface.has_value());
    CY_REQUIRE(place.has_value());
    const auto next = [&](cy::u32 width) {
        framework.mark_history_written(*surface);
        framework.begin_frame(view_at(cy::Vec3{}, width, 720));
        CY_CHECK(framework.invalidated_this_frame());
        CY_CHECK(!framework.history(*surface)->valid);
    };
    // Nothing written is not made valid by being kept.
    framework.signal_cut(TemporalInvalidation::Surfaces);
    next(1280);
    CY_CHECK(!framework.history(*place)->valid);
    framework.mark_history_written(*place);
    framework.signal_cut(TemporalInvalidation::Surfaces);
    next(1280);
    CY_CHECK(framework.history(*place)->valid);
    CY_CHECK(framework.statistics().last_cause == TemporalInvalidation::Surfaces);
    // In whichever order they were signalled, and beside a resize, the cause that ends all does.
    for (const bool first : {false, true}) {
        framework.mark_history_written(*place);
        framework.signal_cut(first ? TemporalInvalidation::Explicit
                                   : TemporalInvalidation::Surfaces);
        framework.signal_cut(first ? TemporalInvalidation::Surfaces
                                   : TemporalInvalidation::Explicit);
        next(1280);
        CY_CHECK(!framework.history(*place)->valid);
        CY_CHECK(framework.statistics().last_cause == TemporalInvalidation::Explicit);
    }
    framework.mark_history_written(*place);
    framework.signal_cut(TemporalInvalidation::Surfaces);
    next(1920);
    CY_CHECK(!framework.history(*place)->valid);
    CY_CHECK(framework.statistics().last_cause == TemporalInvalidation::ResolutionChange);
}
