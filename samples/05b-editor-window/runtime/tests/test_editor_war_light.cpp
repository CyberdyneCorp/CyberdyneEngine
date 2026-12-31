// SPDX-License-Identifier: MIT
// What a player does not see does not reach the picture through the light either: not in what it
// throws back, not in the shadow it stands in, not in its own glow, its smoke or its marks, and not
// later through what an earlier picture had kept of it.
//
// Two worlds are drawn side by side, each by a device frame of its own. Every node that both
// players see is the same in both. The ones neither sees are not: other places, other sizes, other
// light, other meshes and materials, and more of them. Each picture of one is the other's to the
// byte.

#include "effects_studio.h"
#include "shadow_project.h"

namespace {
using namespace cy;
using namespace cy::effects_test;

constexpr Extent kSmall{320, 180};
using Project = cy::sample::shadow_studio::Project;
const Camera kEye = look(Vec3{0.0F, 3.2F, 7.5F}, Vec3{0.0F, 0.8F, -1.0F});

/// What the unseen things are like in a world.
struct Unseen {
    /// A wall there, or only the place for one.
    bool wall = false;
    Vec3 wall_at{0.0F, 1.5F, -40.0F};
    Vec3 wall_size{0.5F, 0.5F, 0.5F};
    Vec3 torch_at{0.0F, 1.0F, -40.0F};
    f32 torch = 0.0F;
    /// A glowing forge, a searchlight that throws a shadow, and a lit window.
    bool camp = false;
};

/// Whatever is never seen has a name that begins so. The two after it walk.
constexpr std::string_view kNever = "Unseen";
constexpr const char* kWalker = "Walker";
constexpr const char* kLantern = "Lantern";
constexpr Vec3 kSunlight{0.5F, -0.7F, -0.4F};
constexpr const char* kBall = "content/beauty/meshes/sphere.cyprim";
/// What only the unseen forge is made of, and what only the walker is.
constexpr const char* kEmbers = "embers";
constexpr const char* kCloth = "cloth";

void cook(const Project& project) {
    import::StandardMaterial embers = cy::sample::shadow_studio::coloured(Vec3{0.9F, 0.3F, 0.1F});
    embers.emissive[0] = 60000.0F;
    embers.emissive[1] = 20000.0F;
    project.cook(kEmbers, embers);
    project.cook(kCloth, cy::sample::shadow_studio::coloured(Vec3{0.2F, 0.4F, 0.8F}));
}

Scene& glowing(Scene& scene, const char* name, Vec3 at, f32 intensity,
               render::LightKind kind = render::LightKind::Point) {
    const Quat turn = kind == render::LightKind::Point
                          ? Quat{0.0F, 0.0F, 0.0F, 1.0F}
                          : Quat::look_rotation(normalize(kSunlight), Vec3{0.0F, 1.0F, 0.0F});
    return scene.object(name)
        .at(at, Vec3{1.0F, 1.0F, 1.0F}, turn)
        .with("LightSource", {{"int", "kind", std::to_string(static_cast<u32>(kind))},
                              {"float", "intensity", number(intensity)},
                              {"float", "range", "9"},
                              {"float", "source_width", "1.5"},
                              {"float", "source_height", "1.5"},
                              {"bool", "casts_shadow", "true"}});
}

/// A court of three walls under a low sun, in fog, with everything that a world may ask of its
/// light; a big stone and a lantern that walk; and what nobody sees.
Scene court(const Unseen& unseen) {
    Scene scene;
    scene.object("Light").with("GiSettings", {{"text", "mode", "\"dynamic\""}});
    scene.object("Haze").with("VolumetricFog", {{"bool", "enabled", "true"},
                                                {"float", "visibility_metres", "150"},
                                                {"text", "quality", "\"medium\""}});
    scene.object("Bloom").with("Bloom", {{"bool", "enabled", "true"}});
    scene.object("Occlusion").with("AmbientOcclusion", {{"bool", "enabled", "true"}});
    scene.object("Contacts").with("ContactShadows", {{"bool", "enabled", "true"}});
    const auto stone = [&scene](const char* name, Vec3 middle, Vec3 size) -> Scene& {
        return scene.object(name).at(
            middle - Vec3{0.0F, size.y * 0.5F, 0.0F},
            Vec3{size.x / kBlockSide, size.y / kBlockHeight, size.z / kBlockSide});
    };
    const auto of = [](Scene& what, const char* mesh, const char* material) {
        what.with("MeshRenderer",
                  {{"text", "mesh", quoted(mesh)}, {"text", "material", quoted(material)}});
    };
    of(stone("Ground", Vec3{0.0F, -0.25F, 0.0F}, Vec3{14.0F, 0.5F, 14.0F}), kBlock, "");
    of(stone("Back", Vec3{0.0F, 2.0F, -5.0F}, Vec3{14.0F, 4.0F, 0.5F}), kBlock, "");
    of(stone("Side", Vec3{-5.0F, 2.0F, 0.0F}, Vec3{0.5F, 4.0F, 10.0F}), kBlock, "");
    of(stone("Crate", Vec3{1.5F, 0.5F, -1.0F}, Vec3{1.0F, 1.0F, 1.0F}), kBlock, "");
    glowing(scene, "Sun", Vec3{}, 20000.0F, render::LightKind::Directional);
    // Before what walks, so that a number given out as the world is read would be another.
    Scene& wall = stone("Unseen wall", unseen.wall_at, unseen.wall_size);
    if (unseen.wall) {
        of(wall, kBall, kEmbers);
    }
    glowing(scene, "Unseen torch", unseen.torch_at, unseen.torch);
    scene.object("Unseen stain")
        .at(unseen.torch_at, Vec3{3.0F, 3.0F, 3.0F})
        .with("Decal",
              {{"bool", "enabled", "true"}, {"float", "opacity", "1"}, {"float", "colour.r", "0"}});
    of(stone(kWalker, Vec3{2.5F, 1.5F, -2.5F}, Vec3{3.0F, 3.0F, 1.0F}), kBlock, kCloth);
    glowing(scene, kLantern, Vec3{0.5F, 1.2F, -3.0F}, 1500000.0F);
    if (unseen.camp) {
        of(stone("Unseen forge", Vec3{1.0F, 0.5F, 1.5F}, Vec3{1.2F, 1.0F, 1.2F}), kBlock, kEmbers);
        glowing(scene, "Unseen searchlight", Vec3{-2.0F, 3.5F, 2.0F}, 9000000.0F,
                render::LightKind::Spot);
        glowing(scene, "Unseen window", Vec3{2.0F, 2.5F, 1.0F}, 40000.0F, render::LightKind::Rect);
    }
    return scene;
}

/// A world that plays, and the frame of one who watches it.
class Watched {
public:
    Watched(const Project& project, const Unseen& unseen)
        : world_(allocator()), studio_(false, kSmall, project.path()) {
        if (studio_.usable()) {
            studio_.read(court(unseen), world_);
            studio_.frame().set_playing(true);
            lit_ = studio_.light_by_gi(&world_);
        }
    }
    [[nodiscard]] bool lit() const noexcept { return lit_; }

    /// Hide what is never seen, and those who walk where they are not.
    void hide(bool walkers) {
        std::vector<u64> hidden;
        for (const ser::WorldNode& each : world_.nodes()) {
            const std::string_view name = world_.text(each.name);
            if (name.starts_with(kNever) || (walkers && (name == kWalker || name == kLantern))) {
                hidden.push_back(each.identity);
            }
        }
        std::ranges::sort(hidden);
        studio_.frame().set_hidden_nodes({hidden.data(), hidden.size()});
    }
    void show_all() { studio_.frame().set_hidden_nodes({}); }
    void move(const char* name, Vec3 by) {
        const auto* const type = std::ranges::find_if(world_.types(), [this](const auto& declared) {
            return world_.text(declared.name) == "Transform";
        });
        CY_REQUIRE(type != world_.types().end());
        // The rotation and then the translation, as `Scene::at` writes them.
        ser::WorldField* place =
            node(name).find(type->file_type)->find(type->fields()[1].file_field);
        CY_REQUIRE(place != nullptr);
        place->value.lanes[0] += by.x;
        place->value.lanes[1] += by.y;
        place->value.lanes[2] += by.z;
    }
    [[nodiscard]] Picture draw(const char* name = nullptr) {
        return studio_.draw(world_, kEye, name, static_cast<f32>(drawn_++) / 60.0F);
    }

private:
    ser::WorldNode& node(const char* name) {
        for (ser::WorldNode& each : world_.nodes()) {
            if (world_.text(each.name) == name) {
                return each;
            }
        }
        CY_REQUIRE_MESSAGE(false, "no node named " << name);
        return world_.nodes()[0];
    }

    ser::World world_;
    Studio studio_;
    bool lit_ = false;
    u32 drawn_ = 0;
};

constexpr Unseen kFarOff{};
/// Beside what is seen, large, and bright.
constexpr Unseen kClose{.wall = true,
                        .wall_at = Vec3{-2.5F, 1.75F, -1.5F},
                        .wall_size = Vec3{3.0F, 3.5F, 1.0F},
                        .torch_at = Vec3{-1.0F, 0.8F, 1.0F},
                        .torch = 5000000.0F,
                        .camp = true};
constexpr f32 kStep = 0.15F;

}  // namespace

CY_TEST_CASE("light gives nothing away of what the player does not see") {
    const Project project;
    cook(project);
    Watched one(project, kFarOff);
    if (!one.lit()) {
        return;
    }
    Watched other(project, kClose);
    u32 frame = 0;
    const auto alike = [&](u32 frames) {
        for (const u32 last = frame + frames; frame < last; ++frame) {
            const Picture mine = one.draw();
            const Picture its = other.draw();
            CY_REQUIRE_MESSAGE(
                mine == its, "picture " << frame << " differs by " << worst_difference(mine, its));
        }
    };
    // Neither the wall nor the torch has been seen, nor the two that walk behind the hill.
    one.hide(true);
    other.hide(true);
    alike(10);

    // The two that walk come into sight, and go on in sight, the same way in both.
    for (Watched* world : {&one, &other}) {
        world->hide(false);
    }
    for (u32 step = 0; step < 10; ++step) {
        for (Watched* world : {&one, &other}) {
            world->move(kWalker, Vec3{-kStep, 0.0F, 0.0F});
            world->move(kLantern, Vec3{-kStep, 0.0F, 0.0F});
        }
        alike(1);
    }

    // And out of it again, where they part.
    one.hide(true);
    other.hide(true);
    for (u32 step = 0; step < 20; ++step) {
        one.move(kWalker, Vec3{kStep, 0.0F, 0.0F});
        one.move(kLantern, Vec3{0.0F, 0.0F, kStep});
        other.move(kWalker, Vec3{0.0F, 0.0F, 4.0F});
        alike(1);
    }

    // What was kept back does show, once it is seen: the pictures were not alike for want of it.
    one.show_all();
    other.show_all();
    CY_CHECK_GT(worst_difference(one.draw("war-light-far"), other.draw("war-light-close")), 40U);
}

CY_TEST_CASE("the light of what goes out of sight goes with it, and does not linger") {
    const Project project;
    cook(project);
    Watched never(project, kFarOff);
    if (!never.lit()) {
        return;
    }
    Watched seen(project, kFarOff);
    never.hide(true);
    seen.hide(false);
    Picture dark;
    Picture bright;
    for (u32 frame = 0; frame < 24; ++frame) {
        dark = never.draw();
        bright = seen.draw(frame == 23 ? "war-light-lantern" : nullptr);
    }
    // The wall behind the lantern, lit by it and by what the ground beside it throws back.
    constexpr Vec3 kBehind{0.0F, 1.5F, -4.75F};
    const auto over = [&](const Picture& picture) {
        return level_at(picture, kEye, kBehind, kSmall) - level_at(dark, kEye, kBehind, kSmall);
    };
    const f32 lit = over(bright);
    CY_CHECK_GT(lit, 20.0F);
    seen.hide(true);
    f32 left[3] = {};
    for (u32 frame = 0; frame < 24; ++frame) {
        dark = never.draw();
        bright = seen.draw(frame == 0 ? "war-light-gone" : nullptr);
        left[0] = frame == 0 ? over(bright) : left[0];
        left[1] = frame == 3 ? over(bright) : left[1];
        left[2] = over(bright);
    }
    std::printf(
        "of %.1f levels of a lantern's light %.1f are left in the picture after it, %.1f in "
        "the fourth and %.1f in the last\n",
        static_cast<double>(lit), static_cast<double>(left[0]), static_cast<double>(left[1]),
        static_cast<double>(left[2]));
    CY_CHECK_LT(std::fabs(left[0]), 0.1F * lit);
    CY_CHECK_LT(std::fabs(left[2]), 0.05F * lit);
}
