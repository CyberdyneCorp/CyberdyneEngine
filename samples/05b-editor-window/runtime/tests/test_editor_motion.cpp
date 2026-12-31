// SPDX-License-Identifier: MIT
// The motion vectors of what a played world moves and poses, each against where the surface was a
// frame ago: `render.motion_blur` (a), in the frame that the viewport, Play and a packaged game
// draw. A part of `smoke.editor_effects`.
#include "effects_studio.h"
#include "motion_pixels.h"

#include <cy/core/assets/cooked.h>
#include <cy/core/assets/file.h>
#include <cy/import/primitive.h>

#include <filesystem>
#include <utility>

namespace {
using namespace cy;
using namespace cy::effects_test;
using cy::sample::editor_window::AnimatedNode;
using cy::sample::editor_window::FlownNode;
using cy::sample::editor_window::motion_pixels;

/// What a motion vector may miss by, in pixels: a half float's rounding across the picture, and the
/// jitter's half a pixel of a surface that turns.
constexpr f32 kMiss = 0.12F;
constexpr const char* kPanel = "panel";
constexpr const char* kTallPanel = "tall-panel";
constexpr f32 kSide = 1.2F;
constexpr f32 kDeep = 0.1F;

/// A project of its own with a skinned panel, upright about its middle and bound to one joint.
class PanelProject {
public:
    PanelProject()
        : root_(std::filesystem::temp_directory_path() /
                ("cy-motion-" +
                 std::to_string(
                     std::filesystem::file_time_type::clock::now().time_since_epoch().count()))) {
        std::filesystem::create_directories(root_ / ".cy" / "cooked");
        const std::filesystem::path block(kBlock);
        std::filesystem::create_directories(root_ / block.parent_path());
        std::filesystem::copy_file(std::filesystem::path(CY_TEST_PROJECT) / block, root_ / block);
        cook(kPanel, kSide);
        cook(kTallPanel, kSide * 1.5F);
    }
    ~PanelProject() {
        std::error_code ignored;
        std::filesystem::remove_all(root_, ignored);
    }
    PanelProject(const PanelProject&) = delete;
    PanelProject& operator=(const PanelProject&) = delete;
    [[nodiscard]] std::string path() const { return root_.string(); }

private:
    void cook(const char* name, f32 height) const {
        import::PrimitiveSpec spec;
        spec.shape = import::PrimitiveShape::Box;
        spec.parameters.extent = Vec3{kSide, height, kDeep};
        import::MeshData mesh;
        CY_REQUIRE(import::build_primitive_mesh(spec, mesh).has_value());
        import::SkinInfluence whole{};
        whole.weights[0] = 1.0F;
        for (usize vertex = 0; vertex < mesh.positions.size(); ++vertex) {
            CY_REQUIRE(mesh.skin.push_back(whole).has_value());
        }
        Array<u8> record(allocator());
        CY_REQUIRE(import::write_cooked_mesh(mesh, record).has_value());
        Array<u8> cooked(allocator());
        CY_REQUIRE(assets::write_cooked_asset(assets::AssetKind::Mesh, assets::VariantKey{},
                                              {record.data(), record.size()}, cooked)
                       .has_value());
        const std::string file = (root_ / ".cy" / "cooked" / name).string() + ".cyasset";
        CY_REQUIRE(
            assets::fs::write_atomic(file.c_str(), cooked.data(), cooked.size()).has_value());
    }
    std::filesystem::path root_;
};

/// An upright panel in the world: where its middle is, and how far it is turned about the line of
/// sight. `posed` is the share of both that its pose does, and the rest is its object's.
struct Panel {
    Vec3 middle;
    f32 turn = 0.0F;
    bool posed = true;
    const char* mesh = kPanel;
    bool shown = true;

    [[nodiscard]] Mat4 place() const {
        return posed ? Mat4::from_translation(Vec3{0.0F, 0.0F, middle.z})
                     : Mat4::from_translation(middle) * turned();
    }
    [[nodiscard]] Mat4 pose() const {
        return posed ? Mat4::from_translation(Vec3{middle.x, middle.y, 0.0F}) * turned()
                     : Mat4::identity();
    }
    [[nodiscard]] Quat rotation() const {
        return Quat::from_axis_angle(Vec3{0.0F, 0.0F, 1.0F}, turn);
    }
    [[nodiscard]] Mat4 turned() const { return Mat4::from_quat(rotation()); }
};

/// One frame: its camera and its panels, the same ones in the same order in every frame.
struct Moment {
    Camera camera = look(Vec3{0.0F, 1.2F, 0.0F}, Vec3{0.0F, 1.2F, -10.0F});
    std::vector<Panel> panels;
    /// Copies of the first panel in the air, each by its key: arrows.
    std::vector<std::pair<u64, Panel>> flown;
};

/// Draws moments, and says how far a panel's motion is from where its surface was.
class Watcher {
public:
    Watcher() : studio_(true, {}, project_.path(), true) {
        if (studio_.usable()) {
            studio_.frame().set_playing(true);
        }
    }
    [[nodiscard]] bool usable() noexcept {
        return studio_.usable() && studio_.frame().skinned_preview_supported();
    }
    [[nodiscard]] AuthoredFrame& frame() noexcept { return studio_.frame(); }

    void draw(const Moment& moment) {
        Scene scene;
        for (const Panel& panel : moment.panels) {
            const Vec3 at = panel.posed ? Vec3{0.0F, 0.0F, panel.middle.z} : panel.middle;
            scene.object("Panel")
                .at(at, Vec3{1.0F, 1.0F, 1.0F}, panel.posed ? Quat{} : panel.rotation())
                .with("MeshRenderer", {{"text", "mesh", quoted(panel.mesh)}});
        }
        scene.sun(Vec3{0.3F, -0.6F, -1.0F}, 60000.0F);
        ser::World world(allocator());
        studio_.read(scene, world);
        std::vector<Mat4> poses(moment.panels.size());
        std::vector<AnimatedNode> animated;
        std::vector<u64> hidden;
        for (usize index = 0; index < moment.panels.size(); ++index) {
            const Panel& panel = moment.panels[index];
            const u64 identity = world.nodes()[index].identity;
            poses[index] = panel.pose();
            if (!panel.shown) {
                hidden.push_back(identity);
            } else if (panel.posed) {
                animated.push_back({identity, panel.mesh, {&poses[index], 1}});
            }
        }
        std::ranges::sort(hidden);
        std::ranges::sort(animated, {}, &AnimatedNode::identity);
        studio_.frame().set_hidden_nodes({hidden.data(), hidden.size()});
        studio_.frame().set_animated_nodes({animated.data(), animated.size()});
        std::vector<FlownNode> flown;
        flown.reserve(moment.flown.size());
        for (const auto& [key, panel] : moment.flown) {
            flown.push_back({key, world.nodes()[0].identity,
                             Mat4::from_translation(panel.middle) * panel.turned()});
        }
        studio_.frame().set_flown({flown.data(), flown.size()});
        (void)studio_.draw(world, moment.camera);
    }

    /// The farthest that the motion of `now`'s front is from where it was as `before`, in pixels.
    [[nodiscard]] f32 miss(const Moment& at, const Panel& now, const Camera& was,
                           const Panel& before) {
        const auto texels = studio_.frame().motion_texels();
        const Extent extent = studio_.extent();
        CY_REQUIRE_EQ(texels.size(), static_cast<usize>(extent.width) * extent.height);
        f32 worst = 0.0F;
        // Inside its edge, where the jitter cannot put another surface.
        for (i32 row = -8; row <= 8; ++row) {
            for (i32 column = -8; column <= 8; ++column) {
                const Vec3 local{static_cast<f32>(column) * kSide * 0.05F,
                                 static_cast<f32>(row) * kSide * 0.05F, kDeep * 0.5F};
                const Vec2 here = seen_at(at.camera, put(now, local), extent);
                const Vec2 there = seen_at(was, put(before, local), extent);
                CY_REQUIRE((here.x > 1.0F && here.y > 1.0F &&
                            here.x < static_cast<f32>(extent.width) - 1.0F &&
                            here.y < static_cast<f32>(extent.height) - 1.0F));
                const usize pixel =
                    (static_cast<usize>(here.y) * extent.width) + static_cast<usize>(here.x);
                const Vec2 moved = motion_pixels(texels[pixel], extent.width, extent.height);
                worst = std::max(worst, length(moved - (there - here)));
            }
        }
        return worst;
    }

private:
    [[nodiscard]] static Vec3 put(const Panel& panel, Vec3 local) {
        return panel.middle + (panel.rotation() * local);
    }
    PanelProject project_;
    Studio studio_;
};

/// The camera and the panels as they are at `frame`: all of them move, and one hides behind none.
/// The first and the third are posed, the second is a plain object a game moves.
Moment moving(u32 frame) {
    const auto step = static_cast<f32>(frame);
    Moment moment;
    moment.camera = look(Vec3{0.02F * step, 1.2F, 0.01F * step}, Vec3{0.05F * step, 1.2F, -10.0F});
    moment.panels = {
        {Vec3{-2.4F + (0.05F * step), 1.2F, -6.0F}, 0.03F * step, true},
        {Vec3{0.0F, 1.0F + (0.04F * step), -6.5F}, -0.02F * step, false},
        {Vec3{2.4F, 1.4F - (0.03F * step), -7.0F}, 0.02F * step, true},
    };
    return moment;
}

/// Draw `then` and after it `now`, and expect each panel shown to come from where it was.
void expect_followed(Watcher& watcher, const Moment& then, const Moment& now) {
    watcher.draw(then);
    watcher.draw(now);
    for (usize index = 0; index < now.panels.size(); ++index) {
        const Panel& panel = now.panels[index];
        // One that was not there comes from where it is.
        const bool was_there = index < then.panels.size() && then.panels[index].shown;
        const Panel& before = was_there ? then.panels[index] : panel;
        if (panel.shown) {
            const f32 miss = watcher.miss(now, panel, then.camera, before);
            std::printf("motion: panel %zu misses by %.3f px\n", index, static_cast<double>(miss));
            CY_CHECK_LT(miss, kMiss);
        }
    }
}

}  // namespace

CY_TEST_CASE("what a pose and an object move, their motion vectors follow") {
    Watcher watcher;
    if (!watcher.usable()) {
        return;
    }
    watcher.draw(moving(0));
    expect_followed(watcher, moving(1), moving(2));

    // Held by a game that is paused: nothing moves, and nothing is said to.
    expect_followed(watcher, moving(2), moving(2));
}

// Every row after the one that came or went took the place of another, and was drawn for a frame as
// if it had not moved: a soldier fell and the army behind him in the list was smeared.
CY_TEST_CASE("one that comes or goes does not cost the others their motion") {
    Watcher watcher;
    if (!watcher.usable()) {
        return;
    }
    Moment then = moving(1);
    Moment now = moving(2);
    now.panels[0].shown = false;
    expect_followed(watcher, then, now);
    // And back, in the first place of the list.
    then = moving(3);
    then.panels[0].shown = false;
    expect_followed(watcher, then, moving(4));
}

// The first of two arrows hits, and the second takes its place in the list.
CY_TEST_CASE("an arrow in the air has its own motion when the one before it has landed") {
    Watcher watcher;
    if (!watcher.usable()) {
        return;
    }
    Moment then = moving(1);
    Moment now = moving(2);
    then.panels[0].shown = false;
    now.panels[0].shown = false;
    const Panel first{Vec3{-2.4F, 1.4F, -6.0F}, 0.0F, false};
    const Panel second{Vec3{-2.5F, 1.2F, -6.0F}, 0.1F, false};
    Panel flew = second;
    flew.middle.x += 0.4F;
    then.flown = {{7U, first}, {8U, second}};
    now.flown = {{8U, flew}};
    expect_followed(watcher, then, now);
    const f32 miss = watcher.miss(now, flew, then.camera, second);
    std::printf("motion: the arrow misses by %.3f px\n", static_cast<double>(miss));
    CY_CHECK_LT(miss, kMiss);
}

// Three where there was one is more than the skinning has room for, and it starts over.
CY_TEST_CASE("characters that arrive do not cost the others their last pose") {
    Watcher watcher;
    if (!watcher.usable()) {
        return;
    }
    const auto alone = [](u32 frame) {
        Moment moment = moving(frame);
        moment.panels.push_back({Vec3{0.0F, 2.4F, -6.0F}, 0.0F, true});
        moment.panels[1].posed = true;
        for (usize index = 0; index < 4U; ++index) {
            moment.panels[index].shown = index == 2U;
        }
        return moment;
    };
    watcher.draw(alone(0));
    Moment all = alone(2);
    for (Panel& panel : all.panels) {
        panel.shown = true;
    }
    expect_followed(watcher, alone(1), all);
}

CY_TEST_CASE("one that is put elsewhere, or wears another mesh, leaves no streak") {
    Watcher watcher;
    if (!watcher.usable()) {
        return;
    }
    const Moment then = moving(1);
    Moment now = moving(2);
    now.panels[1].middle.z -= 6.0F;
    watcher.draw(then);
    watcher.draw(now);
    CY_CHECK_LT(watcher.miss(now, now.panels[1], then.camera, now.panels[1]), kMiss);

    // Another mesh has no last pose, and is where the object is.
    Moment changed = moving(3);
    changed.panels[1] = now.panels[1];
    changed.panels[2] = now.panels[2];
    changed.panels[2].mesh = kTallPanel;
    watcher.draw(changed);
    CY_CHECK_LT(watcher.miss(changed, changed.panels[2], now.camera, now.panels[2]), kMiss);
}

// The resolve drops what it kept when the camera turns this fast. The motion blur still wants to
// know that what the camera turns about went with it.
CY_TEST_CASE("a camera that turns fast still sees what moved") {
    Watcher watcher;
    if (!watcher.usable()) {
        return;
    }
    const Moment then = moving(1);
    Moment now = moving(2);
    now.camera = look(eye_of(now.camera), Vec3{0.45F, 1.2F, -10.0F});
    expect_followed(watcher, then, now);
    CY_CHECK(watcher.frame().history_dropped());
}
