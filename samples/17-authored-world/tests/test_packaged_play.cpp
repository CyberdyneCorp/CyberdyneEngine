// SPDX-License-Identifier: MIT
// The cooked level played with no device, its behaviours in C (module/guard.c): the guard is given
// each event of its animation once, and the embers rise at their node by their object's parameters
// until it changes them, and the wind is another once it has ended the first. What is drawn of both
// is smoke.playable_world's.

#include <cy/game_backend/gameplay_input.h>
#include <cy/test/test.h>
#include <cy/vfx/runtime.h>

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "authored_wind.h"
#include "level_copy.h"
#include "rig_bake.h"
#include "world_play.h"

namespace {

using namespace sample::authored;
using namespace sample::authored::testing;
using cy::Vec3;

constexpr cy::f32 kStep = 1.0F / 60.0F;
/// The embers are simulated at 30 Hz, in every second tick.
constexpr u32 kTicksPerStep = 2;
/// What the level's author gives the embers, in motes a step; their document says 2.
constexpr usize kAuthored = 3;
/// What the guard sets when an event reaches it.
constexpr usize kStoked = 7;
/// The level's Embers node.
constexpr Vec3 kFire{20.1F, 0.3F, 24.4F};
/// No mote ends before its 72nd tick.
constexpr u32 kAllAlive = 70;

/// The level with only the guard's behaviour, and two events on its animations, between ticks: 0.26
/// s is crossed by the 16th and 0.76 s by the 46th.
class Played {
public:
    enum class Has { AsAuthored, NestedEmbers, TwoWinds };
    explicit Played(const char* name, Has has = Has::AsAuthored)
        : level_(name, {}), input_(allocator()) {
        if (has == Has::NestedEmbers) {
            // The embers where they were, below the Camera, which is turned a quarter about +Y.
            level_.rewrite("\"Camera\"\n  component 3\n    field 3 0 0 0 1\n",
                           "\"Camera\"\n  component 3\n    field 3 0 0.70710678 0 0.70710678\n");
            level_.rewrite("node 32 - \"\" \"Embers\"\n", "node 32 24 \"\" \"Embers\"\n");
            level_.rewrite("    field 4 20.1 0.3 24.4\n", "    field 4 21.6 -2.7 -3.9\n");
        }
        if (has == Has::TwoWinds) {
            level_.add("Wind",
                       "  field @1 float \"speed_mps\" \"\"\n"
                       "  field @2 float \"direction_degrees\" \"\"\n",
                       {{"Breeze", "    field @1 3\n    field @2 0\n"},
                        {"Gale", "    field @1 18\n    field @2 90\n"}});
        }
        for (const std::string other : {"Walker", "GateButton", "Beacon", "Lair"}) {
            // A node with no class runs nothing. The Beacon's and the Lair's lose their names with
            // it.
            level_.rewrite('"' + other + '"', "\"\"");
        }
        const files::path from = files::path(kLevel) / "characters";
        std::string graph = slurp(from / "guard.cyanimgraph");
        replace(graph, R"(prop "events" : "name" = "")",
                R"(prop "events" : "name" = "breath@0.26; sigh@0.76")");
        spill(level_.at("level/characters/guard.cyanimgraph"), graph);
        spill(level_.at("level/characters/guard.glb.import"), slurp(from / "guard.glb.import"));
        CY_REQUIRE(bake_rig(level_.at("level").string(), "characters/guard.cyanimgraph",
                            "characters/guard.glb")
                       .has_value());
        CookReport report;
        std::string detail;
        const cy::Status cooked = level_.cook("out", report, detail);
        CY_TEST_INFO(detail);
        CY_REQUIRE(cooked.has_value());
        const std::string package = level_.at("out").string();
        auto loaded = load_package(allocator(), package, detail);
        CY_REQUIRE(loaded.has_value());
        world_ = std::move(*loaded);
        CY_REQUIRE(cy::game_backend::start_gameplay_input(input_, allocator()).has_value());
        play_ = std::make_unique<WorldPlay>(allocator(), *world_, input_);
        const cy::Status started = play_->start(package, CY_GUARD_MODULE, detail);
        CY_TEST_INFO(detail);
        CY_REQUIRE(started.has_value());
    }

    void tick(u32 count = 1) {
        for (u32 each = 0; each < count; ++each) {
            now_ += 16'666'667;
            CY_REQUIRE(play_->tick(now_).has_value());
        }
    }
    void frame() { CY_REQUIRE(play_->frame({kStep, 0.0, false}).has_value()); }

    [[nodiscard]] CyVar guard(const char* name) {
        for (const auto& node : world_->world.nodes()) {
            if (world_->world.text(node.name) == "Guard") {
                const auto value = play_->game().read_export(node.identity, name);
                CY_REQUIRE(value.has_value());
                return *value;
            }
        }
        CY_REQUIRE(false);
        return {};
    }
    [[nodiscard]] cy::i64 events() { return guard("events").payload.as_i64; }

    /// The wind that the frame would take from the world.
    [[nodiscard]] cy::sample::editor_window::AuthoredWindSettings wind() const {
        return cy::sample::editor_window::read_wind(world_->world);
    }

    /// Where the frame would draw each mote.
    [[nodiscard]] std::vector<Vec3> motes() {
        const cy::vfx::SimulationWorld* effects = play_->presence().effects();
        CY_REQUIRE(effects != nullptr);
        cy::Array<cy::rendering::particles::ParticleInstance> sprites(allocator());
        cy::vfx::PublishReport report;
        CY_REQUIRE(cy::vfx::publish_sprites(*effects, Vec3{}, 4096, sprites, report).has_value());
        std::vector<Vec3> out;
        for (const auto& sprite : sprites.span()) {
            out.push_back({sprite.position[0], sprite.position[1], sprite.position[2]});
        }
        return out;
    }

private:
    Level level_;
    cy::UniquePtr<AuthoredWorld> world_;
    cy::input::InputServer input_;
    std::unique_ptr<WorldPlay> play_;
    cy::Nanoseconds now_ = 0;
};

}  // namespace

CY_TEST_CASE("a packaged game gives a behaviour each animation event once, in the next frame") {
    Played each("play-events");
    std::vector<u32> given;
    for (u32 tick = 1; tick <= 60; ++tick) {
        const cy::i64 before = each.events();
        each.tick();
        CY_CHECK_EQ(each.events(), before);
        each.frame();
        if (each.events() != before) {
            CY_CHECK_EQ(each.events(), before + 1);
            given.push_back(tick);
        }
    }
    CY_CHECK(given == std::vector<u32>{16, 46});
}

CY_TEST_CASE("a frame after several ticks of a packaged game has the events of them all, once") {
    Played late("play-late-events");
    late.tick(60);
    late.frame();
    CY_CHECK_EQ(late.events(), 2);
    late.frame();
    CY_CHECK_EQ(late.events(), 2);
}

namespace {

void check_embers_rise_at_the_fire(Played& played) {
    CY_CHECK(played.motes().empty());
    for (u32 tick = 1; tick <= kAllAlive; ++tick) {
        played.tick();
        CY_REQUIRE_EQ(played.motes().size(), kAuthored * (tick / kTicksPerStep));
    }
    cy::f32 highest = 0.0F;
    for (const Vec3& mote : played.motes()) {
        CY_CHECK(cy::length(Vec3{mote.x - kFire.x, 0.0F, mote.z - kFire.z}) < 1.0F);
        CY_CHECK(mote.y >= kFire.y);
        highest = std::max(highest, mote.y - kFire.y);
    }
    // The first rise at half a metre a second or more, for more than a second.
    CY_CHECK(highest > 0.5F);
}

}  // namespace

CY_TEST_CASE("a packaged effect plays at its object, by the object's parameters") {
    Played played("play-effect");
    check_embers_rise_at_the_fire(played);
}

CY_TEST_CASE("a packaged effect below another object plays where it stands") {
    Played played("play-nested-effect", Played::Has::NestedEmbers);
    check_embers_rise_at_the_fire(played);
}

CY_TEST_CASE("a behaviour of a packaged game changes the parameters of an effect") {
    Played played("play-stoked");
    played.tick();
    played.frame();
    CY_CHECK_EQ(played.guard("density").payload.as_f32, static_cast<cy::f32>(kAuthored));
    played.tick(19);
    CY_CHECK_EQ(played.motes().size(), kAuthored * 20 / kTicksPerStep);
    // The first event is of the 16th tick, and this frame gives it.
    played.frame();
    CY_CHECK_EQ(played.guard("density").payload.as_f32, static_cast<cy::f32>(kStoked));
    played.tick(10);
    CY_CHECK_EQ(played.motes().size(), ((kAuthored * 20) + (kStoked * 10)) / kTicksPerStep);
}

CY_TEST_CASE("a behaviour of a packaged game changes the wind") {
    Played played("play-wind", Played::Has::TwoWinds);
    played.tick(45);
    played.frame();
    CY_CHECK(played.wind().authored);
    CY_CHECK_EQ(played.wind().speed_mps, 3.0F);
    // The guard ends it at its second event, of the 46th tick.
    played.tick(2);
    played.frame();
    played.tick();
    played.frame();
    CY_CHECK(played.wind().authored);
    CY_CHECK_EQ(played.wind().speed_mps, 18.0F);
    CY_CHECK_NEAR(played.wind().velocity.z, 18.0F, 1.0e-3F);
}
