// SPDX-License-Identifier: MIT
// `integration.editor_window_play_animation` — #112's gaps: an event the author placed on the
// Animation panel's timeline reaches the game in Play, at the time it was placed.
//
// The whole path a project takes, with the hosted runtime's own glue and no stand-ins: a character
// FBX imported by the real importer (`animation_character_fixture.h`) and its records written
// where the importer writes them (`<project>/.cy/cooked/<id>.cyasset`); a graph with two events
// baked for it by `AnimationRigBaker` reading those files through `ProjectAnimationAssets`; the
// bake's files written where the editor writes them (`.cy/cooked/animation/hero/`); and Play's
// `PlayAnimation` loading the rig through the asset system and `AnimationLibrary`, as a game
// would, and animating an entity of a running `PlaySession` through the ABI's animation backend —
// the calls a Swift behaviour's `Animator.attach` and `Animation.events` make.
// `smoke.editor_animation_events` drives the same rig from a Swift behaviour.

#include <cy/abi/cy_abi.h>
#include <cy/abi/game/services.h>
#include <cy/core/assets/cooked.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/core/reflect/registry.h>
#include <cy/editor/animation_rig.h>
#include <cy/gameplay/play/session.h>
#include <cy/scene/serialization/worldfile.h>
#include <cy/servers/physics/reference/server.h>
#include <cy/test/test.h>
#include <cy_reflect_generated_scene.h>

#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "play_animation.h"
#include "play_animation_fixture.h"
#include "shared_workers.h"

namespace {

namespace ser = cy::scene::serialization;
using namespace cy;
using sample::editor_window::testing::allocator;
using sample::editor_window::testing::baked_project;
using sample::editor_window::testing::write_file;

constexpr std::string_view kWorld = R"(cyworld 1
type 1 runtime "Transform"
  field 1 quat "rotation" ""
  field 2 vec3 "translation" ""
  field 3 vec3 "scale" ""
node 0 - "test" "Hero"
  component 1
    field 1 0 0 0 1
    field 2 0 0 0
    field 3 1 1 1
)";

/// A running Play over a one-node world, its solver and schema kept alive beside it.
struct Playing {
    Playing() : schema(allocator()), world(allocator()) {
        CY_REQUIRE(reflect::register_scene_types(registry).has_value());
        CY_REQUIRE(ser::build_authoring_schema(registry, schema).has_value());
        CY_REQUIRE(ser::read_world(kWorld, "worlds/hero.cyworld", world).has_value());
        CY_REQUIRE(ser::resolve_against(world, schema).has_value());
        Expected<physics::PhysicsServer*, Error> created =
            physics::reference::create_server(allocator());
        CY_REQUIRE(created.has_value());
        physics = *created;
        CY_REQUIRE(physics->initialize().has_value());
        play = std::make_unique<gameplay::PlaySession>(allocator(), world);
        gameplay::PlayConfiguration configuration;
        configuration.physics = physics;
        configuration.schema = &schema;
        CY_REQUIRE(play->enter(configuration).has_value());
    }

    ~Playing() {
        (void)play->stop();
        play.reset();
        physics->shutdown();
        physics::reference::destroy_server(physics, allocator());
    }

    Playing(const Playing&) = delete;
    Playing& operator=(const Playing&) = delete;

    [[nodiscard]] CyEntity hero() const {
        return play->entity_for(world.nodes()[0].identity).bits();
    }

    reflect::TypeRegistry registry;
    ser::AuthoringSchema schema;
    ser::World world;
    physics::PhysicsServer* physics = nullptr;
    std::unique_ptr<gameplay::PlaySession> play;
};

CyResult attach(abi::game::AnimationBackend& backend, CyEntity entity, const char* rig) {
    CyAnimatorDesc desc{};
    desc.struct_size = static_cast<u32>(sizeof(CyAnimatorDesc));
    desc.rig = rig;
    return backend.attach(entity, desc);
}

}  // namespace

CY_TEST_CASE("Play loads a baked rig, and the timeline's events arrive on the ticks they fall in") {
    const std::filesystem::path project = baked_project("play-animation-events");
    Playing playing;
    sample::editor_window::PlayAnimation animation(allocator(), project.string().c_str());
    CY_REQUIRE(animation.start(*playing.play).has_value());
    CY_CHECK(animation.problems().empty());
    CY_REQUIRE_EQ(animation.rigs().size(), 1U);
    CY_CHECK_EQ(animation.rigs()[0], "hero");
    abi::game::AnimationBackend* backend = animation.backend();
    CY_REQUIRE(backend != nullptr);
    CY_REQUIRE_EQ(attach(*backend, playing.hero(), "hero"), CY_RESULT_OK);

    std::vector<std::pair<u64, u32>> fired;
    for (u32 tick = 1; tick <= 60; ++tick) {
        CY_REQUIRE(animation.tick(1.0F / 60.0F).has_value());
        CY_REQUIRE(animation.begin_frame().has_value());
        for (const CyAnimationEvent& event : backend->events()) {
            CY_CHECK_EQ(event.entity, playing.hero());
            fired.emplace_back(event.name, tick);
        }
    }
    CY_REQUIRE_EQ(fired.size(), 2U);
    CY_CHECK_EQ(fired[0].first, abi::game::name_hash("footstep"));
    CY_CHECK_EQ(fired[0].second, 16U);
    CY_CHECK_EQ(fired[1].first, abi::game::name_hash("land"));
    CY_CHECK_EQ(fired[1].second, 46U);
    // The pose is the imported clip's: the spine has turned.
    CyPose spine{};
    CY_REQUIRE_EQ(backend->joint_pose(playing.hero(), "Spine", spine), CY_RESULT_OK);
    CY_CHECK_GT(spine.rotation[2] * spine.rotation[2], 0.0001F);
    animation.stop();
    CY_CHECK(animation.backend() == nullptr);
}

CY_TEST_CASE("a frame after several ticks reads the events of them all, once") {
    const std::filesystem::path project = baked_project("play-animation-frames");
    Playing playing;
    sample::editor_window::PlayAnimation animation(allocator(), project.string().c_str());
    CY_REQUIRE(animation.start(*playing.play).has_value());
    abi::game::AnimationBackend* backend = animation.backend();
    CY_REQUIRE_EQ(attach(*backend, playing.hero(), "hero"), CY_RESULT_OK);
    // The footstep falls in tick 16 and the landing in tick 46: neither is a frame's last tick.
    std::vector<u64> fired;
    for (u32 frame = 0; frame < 3; ++frame) {
        for (u32 tick = 0; tick < 20; ++tick) {
            CY_REQUIRE(animation.tick(1.0F / 60.0F).has_value());
        }
        // And a frame that ran no tick has none.
        for (u32 look = 0; look < 2; ++look) {
            CY_REQUIRE(animation.begin_frame().has_value());
            for (const CyAnimationEvent& event : backend->events()) {
                fired.push_back(event.name);
            }
        }
    }
    CY_REQUIRE_EQ(fired.size(), 2U);
    CY_CHECK_EQ(fired[0], abi::game::name_hash("footstep"));
    CY_CHECK_EQ(fired[1], abi::game::name_hash("land"));
}

CY_TEST_CASE("Play says which node is posed, with the rig's mesh and a matrix for each joint") {
    const std::filesystem::path project = baked_project("play-animation-posed");
    Playing playing;
    sample::editor_window::PlayAnimation animation(allocator(), project.string().c_str());
    CY_REQUIRE(animation.start(*playing.play).has_value());
    CY_CHECK(animation.posed(playing.world).empty());
    CY_REQUIRE_EQ(attach(*animation.backend(), playing.hero(), "hero"), CY_RESULT_OK);
    CY_REQUIRE(animation.tick(1.0F / 60.0F).has_value());
    const Span<const sample::editor_window::AnimatedNode> posed = animation.posed(playing.world);
    CY_REQUIRE_EQ(posed.size(), 1U);
    CY_CHECK_EQ(posed[0].identity, playing.world.nodes()[0].identity);
    CY_CHECK_FALSE(posed[0].mesh.empty());
    CY_CHECK(posed[0].matrices.size() > 1U);
    const u64 first = animation.backend()->pose_digest(playing.hero());
    CY_CHECK_NE(first, 0U);
    CY_REQUIRE(animation.tick(0.25F).has_value());
    CY_CHECK_NE(animation.backend()->pose_digest(playing.hero()), first);
}

namespace {

[[nodiscard]] std::vector<Mat4> kept(Span<const Mat4> pose) {
    return {pose.begin(), pose.end()};
}

[[nodiscard]] bool same(const std::vector<Mat4>& one, const std::vector<Mat4>& other) {
    return one.size() == other.size() &&
           std::memcmp(one.data(), other.data(), one.size() * sizeof(Mat4)) == 0;
}

/// Play with the hero attached.
struct Animated {
    explicit Animated(const std::filesystem::path& project)
        : animation(allocator(), project.string().c_str()) {
        CY_REQUIRE(animation.start(*playing.play).has_value());
        CY_REQUIRE_EQ(attach(*animation.backend(), playing.hero(), "hero"), CY_RESULT_OK);
    }
    ~Animated() { animation.stop(); }
    Animated(const Animated&) = delete;
    Animated& operator=(const Animated&) = delete;

    void tick() { CY_REQUIRE(animation.tick(1.0F / 60.0F).has_value()); }
    [[nodiscard]] u64 worked_out() const { return animation.animation().poses_worked_out(); }

    Playing playing;
    sample::editor_window::PlayAnimation animation;
};

/// The only node's matrices.
[[nodiscard]] std::vector<Mat4> only(Span<const sample::editor_window::AnimatedNode> posed) {
    CY_REQUIRE_EQ(posed.size(), 1U);
    return kept(posed[0].matrices);
}

}  // namespace

// The whole way from a node in the world to what its picture is skinned from, beside a Play that
// nobody looks at. The hero stands at the origin.
CY_TEST_CASE("Play poses ahead who is small in the picture, exactly who is near, nobody hidden") {
    const std::filesystem::path project = baked_project("play-animation-distant");
    Animated seen(project);
    Animated plain(project);
    const auto tick = [&] {
        seen.tick();
        plain.tick();
    };
    const auto drawn = [&](const game_backend::PoseViewer& viewer) {
        return only(seen.animation.posed_for(seen.playing.world, viewer, {}));
    };
    const auto exact = [&] { return only(plain.animation.posed(plain.playing.world)); };
    const game_backend::PoseViewer near{Vec3{0.0F, 1.0F, 3.0F}, 1300.0F};
    const game_backend::PoseViewer far{Vec3{0.0F, 1.0F, 80.0F}, 1300.0F};

    tick();
    CY_CHECK(same(drawn(near), exact()));
    CY_CHECK_EQ(seen.animation.animation().distant(), 0U);

    (void)drawn(far);
    CY_CHECK_EQ(seen.animation.animation().distant(), 1U);
    const u64 before = seen.worked_out();
    std::vector<Mat4> last;
    u32 mixed = 0;
    for (u32 step = 0; step < 24; ++step) {
        tick();
        const std::vector<Mat4> now = drawn(far);
        // It moves in every tick all the same.
        CY_CHECK_FALSE(same(now, last));
        mixed += same(now, exact()) ? 0U : 1U;
        last = now;
    }
    CY_CHECK_LT(seen.worked_out() - before, 24U);
    CY_CHECK_GT(mixed, 0U);
    CY_CHECK_EQ(seen.animation.backend()->pose_digest(seen.playing.hero()),
                plain.animation.backend()->pose_digest(plain.playing.hero()));

    // Whom the fog of war hides is not posed, and is exact when it is seen again.
    const u64 hero = seen.playing.world.nodes()[0].identity;
    CY_CHECK(seen.animation.posed_for(seen.playing.world, near, {&hero, 1}).empty());
    const u64 unseen = seen.worked_out();
    for (u32 step = 0; step < 8; ++step) {
        tick();
        CY_CHECK(seen.animation.posed_for(seen.playing.world, near, {&hero, 1}).empty());
    }
    CY_CHECK_EQ(seen.worked_out(), unseen);
    CY_CHECK(same(drawn(near), exact()));
}

CY_TEST_CASE("Play skips a rig that does not load, names it, and plays the rest") {
    const std::filesystem::path project = baked_project("play-animation-stale");
    // A rig whose character was deleted after it was baked.
    const std::string stale =
        "cyrig 1\nrig \"ghost\"\nmodel \"gone.fbx\"\nskeleton "
        "\"0123456789abcdef0123456789abcdef\"\n"
        "mesh \"\"\nprogram \"program.cyasset\"\n";
    write_file(project / ".cy" / "cooked" / "animation" / "ghost" / "rig.cyrig", stale.data(),
               stale.size());
    // And one whose manifest reaches out of its directory for a record.
    std::string escaping;
    {
        std::ifstream manifest(project / ".cy" / "cooked" / "animation" / "hero" / "rig.cyrig");
        std::ostringstream text;
        text << manifest.rdbuf();
        escaping = text.str();
    }
    const usize program = escaping.find("program \"program.cyasset\"");
    CY_REQUIRE(program != std::string::npos);
    escaping.replace(program, 25, "program \"../hero/program.cyasset\"");
    escaping.replace(escaping.find("rig \"hero\""), 10, "rig \"thief\"");
    write_file(project / ".cy" / "cooked" / "animation" / "thief" / "rig.cyrig", escaping.data(),
               escaping.size());
    Playing playing;
    sample::editor_window::PlayAnimation animation(allocator(), project.string().c_str());
    CY_REQUIRE(animation.start(*playing.play).has_value());
    CY_REQUIRE_EQ(animation.rigs().size(), 1U);
    CY_CHECK_EQ(animation.rigs()[0], "hero");
    CY_REQUIRE_EQ(animation.problems().size(), 2U);
    CY_CHECK_EQ(animation.problems()[0].rig, "ghost");
    CY_CHECK_NE(animation.problems()[0].reason.find("skeleton"), std::string::npos);
    CY_CHECK_EQ(animation.problems()[1].rig, "thief");
    CY_CHECK_NE(animation.problems()[1].reason.find("outside"), std::string::npos);
}

CY_TEST_CASE("Play with no project loads no rig, not even the working directory's") {
    const std::filesystem::path project = baked_project("play-animation-cwd");
    const std::filesystem::path before = std::filesystem::current_path();
    std::filesystem::current_path(project);
    Playing playing;
    sample::editor_window::PlayAnimation animation(allocator(), "");
    const Status started = animation.start(*playing.play);
    std::filesystem::current_path(before);
    CY_REQUIRE(started.has_value());
    CY_CHECK(animation.rigs().empty());
    CY_CHECK(animation.problems().empty());
}

// The ground holds the workers from its first painted layer on, so Play has to share them.
CY_TEST_CASE("Play starts while something else in the engine holds the workers") {
    const auto ground = sample::editor_window::shared_workers();
    CY_REQUIRE(ground.has_value());
    Playing playing;
    sample::editor_window::PlayAnimation animation(allocator(), "");
    const Status started = animation.start(*playing.play);
    CY_REQUIRE_MESSAGE(started.has_value(), started.error().message);
    animation.stop();
    CY_CHECK((*ground)->is_running());
}

CY_TEST_CASE("Play with nothing baked animates nothing and refuses an unknown rig by name") {
    const std::filesystem::path project =
        std::filesystem::path(CY_TEST_BINARY_DIR) / "play-animation-empty";
    std::filesystem::remove_all(project);
    std::filesystem::create_directories(project);
    Playing playing;
    sample::editor_window::PlayAnimation animation(allocator(), project.string().c_str());
    CY_REQUIRE(animation.start(*playing.play).has_value());
    CY_CHECK(animation.rigs().empty());
    CY_REQUIRE(animation.backend() != nullptr);
    CY_CHECK_EQ(attach(*animation.backend(), playing.hero(), "hero"), CY_RESULT_NOT_FOUND);
}
