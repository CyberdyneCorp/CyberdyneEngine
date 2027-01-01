// SPDX-License-Identifier: MIT
// An authored world's baked navigation in Play: agents that go round what is in their way, the
// obstacles, links and costs its author gave it, and a bake that is refused by name. The mesh is
// baked here over the yard's ground and a wall across it; no editor is needed. And a battle on it,
// as the picture has it: combat is where navigation is.

#include <cy/abi/game/menus.h>
#include <cy/abi/game/play_state.h>
#include <cy/core/assets/file.h>
#include <cy/game_backend/authored_navigation.h>
#include <cy/game_backend/play_picture.h>
#include <cy/navigation/bake.h>
#include <cy/navigation/bake_codec.h>
#include <cy/navigation/recast.h>
#include <cy/navigation/tile_identity.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

#include "play_spawn.h"
#include "yard.h"

using namespace cy::play_test;
using cy::usize;
namespace nav = cy::navigation;
namespace backend = cy::game_backend;

namespace {

/// These cases bake as the tools do.
[[maybe_unused]] const bool kBakesWithRecast = (cy::navigation::use_recast(), true);

/// The wall stands across the yard at z = 10, from its west edge to x = 14: the way past is the
/// gap to the east.
constexpr f32 kWallZ = 10.0F;
constexpr f32 kGap = 14.0F;
/// Mud lies across the south side of it, x 8 to 12 and z 12 to 18.
constexpr nav::AreaType kMud = 5;
const std::string kProject = CY_PLAY_NAVIGATION_WORK;

void add_box(Vec3 low, Vec3 high, cy::Array<Vec3>& vertices, cy::Array<u32>& indices) {
    const u32 base = static_cast<u32>(vertices.size());
    for (u32 corner = 0; corner < 8; ++corner) {
        CY_REQUIRE(vertices
                       .push_back(Vec3{(corner & 1U) != 0U ? high.x : low.x,
                                       (corner & 2U) != 0U ? high.y : low.y,
                                       (corner & 4U) != 0U ? high.z : low.z})
                       .has_value());
    }
    for (const u32 index :
         {0U, 2U, 1U, 1U, 2U, 3U, 4U, 5U, 6U, 5U, 7U, 6U, 0U, 1U, 4U, 1U, 5U, 4U,
          2U, 6U, 3U, 3U, 6U, 7U, 0U, 4U, 2U, 2U, 4U, 6U, 1U, 3U, 5U, 3U, 7U, 5U}) {
        CY_REQUIRE(indices.push_back(base + index).has_value());
    }
}

struct Bake {
    cy::u64 identity = 0;
    cy::u64 fingerprint = 0;
};

/// The yard's ground, where its node stands, and the wall, baked and written below `kProject`. The
/// ground rises by `slope` for each metre north. `rock` is one more box on it, unless it is empty.
[[nodiscard]] Bake bake_yard(f32 slope, cy::Aabb rock = {},
                             nav::NavBuildBackend by = nav::NavBuildBackend::Engine) {
    cy::terrain::RegionSnapshot ground(allocator());
    lay_ground(ground);
    cy::Array<Vec3> vertices(allocator());
    for (const Vec3 position : ground.positions) {
        CY_REQUIRE(
            vertices
                .push_back(position + Vec3{0, kGroundHeight + (slope * (20.0F - position.z)), 0})
                .has_value());
    }
    add_box({0, 0.5F, kWallZ - 0.3F}, {kGap, 4, kWallZ + 0.3F}, vertices, ground.indices);
    if (!rock.is_empty()) {
        add_box(rock.min, rock.max, vertices, ground.indices);
    }
    const nav::NavSurfaceVolume surface{1, cy::Aabb::from_min_max({0, 0, 0}, {20, 5, 20}), false};
    nav::NavBakeSource source;
    source.geometry =
        nav::NavSourceGeometry{vertices.span(), ground.indices.span(), {}, {}, {}, {}};
    source.surfaces = {&surface, 1};
    const nav::NavAreaVolume mud{2, cy::Aabb::from_min_max({8, 0, 12}, {12, 5, 18}), kMud, 1.0F};
    source.areas = {&mud, 1};
    nav::NavBakeSettings settings;
    settings.cell_size = 0.4F;  // as the example level's
    settings.backend = by;
    nav::NavMesh mesh(allocator(), cy::Name::intern("test"), settings.tile_size);
    const auto report = nav::bake_tiles(allocator(), settings, source,
                                        nav::surface_region(source.surfaces), mesh, nullptr);
    CY_REQUIRE(report.has_value());
    CY_REQUIRE(report->totals.polys > 0U);
    Bake out;
    out.fingerprint = nav::source_fingerprint(settings, source, 1);
    out.identity = nav::mesh_bake_identity(out.fingerprint, mesh).value();
    cy::Array<cy::u8> bytes(allocator());
    CY_REQUIRE(nav::encode_nav_bake(settings, out.fingerprint, mesh, bytes).has_value());
    CY_REQUIRE(cy::assets::fs::create_directories((kProject + "/navigation").c_str()));
    const std::string path = kProject + "/" + backend::navigation_sidecar(out.identity);
    CY_REQUIRE(cy::assets::fs::write_atomic(path.c_str(), bytes.data(), bytes.size()));
    return out;
}

[[nodiscard]] const Bake& bake() {
    static const Bake made = bake_yard(0.0F);
    return made;
}

[[nodiscard]] std::string types() {
    std::string out(kTypes);
    const std::string_view speed = "  field 5 float \"speed\" \"\"\n";
    out.insert(out.find(speed) + speed.size(), "  field 14 float \"character\" \"\"\n");
    return out + R"(type 7 runtime "NavigationWorld"
  field 20 int "world" ""
  field 21 text "bake_identity" ""
  field 22 text "source_fingerprint" ""
type 8 runtime "NavObstacle"
  field 23 vec3 "shape.half_extents" ""
  field 28 int "world" ""
type 9 runtime "NavArea"
  field 24 vec3 "bounds.min" ""
  field 25 vec3 "bounds.max" ""
  field 26 int "area" ""
  field 27 float "cost" ""
  field 29 int "world" ""
)";
}

[[nodiscard]] std::string recorded(const Bake& of) {
    char fields[160] = {};
    (void)std::snprintf(fields, sizeof(fields),
                        "  component 7\n    field 20 1\n    field 21 \"0x%016llx\"\n"
                        "    field 22 \"0x%016llx\"\n",
                        static_cast<unsigned long long>(of.identity),
                        static_cast<unsigned long long>(of.fingerprint));
    return fields;
}

[[nodiscard]] std::string seeker(std::string_view speed, bool character) {
    return "  component 2\n    field 4 \"Seeker\"\n    field 5 " + std::string(speed) +
           "\n    field 14 " + (character ? "1" : "0") + "\n";
}

/// Ground, the way it was baked, somewhere to go behind the wall, then `rest`.
[[nodiscard]] std::string walled(const std::string& rest, const Bake& of = bake()) {
    return types() + node(0, "Ground", "0 1 0", kTerrain) +
           node(1, "Navigation", "0 0 0", recorded(of)) + node(2, "Goal", "3 1.9 6", "") + rest;
}

constexpr u32 kSeeker = 3;

struct Walk {
    /// The furthest east it went, and where it ended.
    f32 east = 0.0F;
    Vec3 end;
};

[[nodiscard]] Walk follow(Yard& yard_, u32 ticks) {
    Walk out;
    for (u32 tick = 0; tick < ticks; ++tick) {
        yard_.run(1);
        out.end = yard_.place(kSeeker);
        out.east = std::max(out.east, out.end.x);
    }
    return out;
}

/// An agent of each kind: a character, a kinematic body, a node with nothing.
[[nodiscard]] std::string agent_of(u32 kind) {
    const std::string body = kind == 1 ? "  component 3\n    field 6 \"box\"\n    field 7 0.2 0.2 "
                                         "0.2\n  component 6\n"
                                       : "";
    return body + seeker("4", kind == 0);
}

}  // namespace

CY_TEST_CASE("an agent goes round the wall, whatever moves it") {
    for (const u32 kind : {0U, 1U, 2U}) {
        CY_TEST_INFO("kind ", kind);
        Yard yard_(walled(node(kSeeker, "Seeker", "3 1.9 15", agent_of(kind))));
        yard_.what.navigation = kProject;
        CY_REQUIRE(yard_.start().has_value());
        const Walk walk = follow(yard_, 600);
        // It turns for the next corner a little before it is at this one.
        CY_CHECK_GT(walk.east, kGap - 0.1F);
        CY_CHECK_NEAR(walk.end.x, 3.0F, 0.5F);
        CY_CHECK_NEAR(walk.end.z, 6.0F, 0.5F);
        CY_CHECK_NEAR(walk.end.y, 1.9F, 0.15F);
        CY_CHECK_EQ(yard_.count(kSeeker, "arrived"), 1);
        CY_CHECK_EQ(yard_.count(kSeeker, "failed"), 0);
    }
}

CY_TEST_CASE("a bare node goes up and down with the ground it was baked on") {
    constexpr f32 kSlope = 0.1F;
    Yard yard_(walled(node(kSeeker, "Seeker", "3 2.4 15", agent_of(2)), bake_yard(kSlope)));
    yard_.what.navigation = kProject;
    CY_REQUIRE(yard_.start().has_value());
    const Walk walk = follow(yard_, 600);
    CY_CHECK_NEAR(walk.end.z, 6.0F, 0.5F);
    CY_CHECK_NEAR(walk.end.y, 2.4F + (kSlope * (15.0F - walk.end.z)), 0.2F);
}

CY_TEST_CASE("one that stands beside a rock is on the ground, not on the rock") {
    // REGRESSION. The floor nearest to a node was taken for the one it stands on. A model's node is
    // its middle, so beside a rock as high as that it was the rock's top: its paths began up there
    // and led nowhere, or it was lifted onto it.
    const cy::Aabb rock = cy::Aabb::from_min_max({3.5F, 0.5F, 13.0F}, {7.5F, 1.9F, 17.0F});
    Yard yard_(walled(node(kSeeker, "Seeker", "3.4 1.9 15", agent_of(2)), bake_yard(0.0F, rock)));
    yard_.what.navigation = kProject;
    CY_REQUIRE(yard_.start().has_value());
    f32 highest = 0.0F;
    for (u32 tick = 0; tick < 600; ++tick) {
        yard_.run(1);
        highest = std::max(highest, yard_.place(kSeeker).y);
    }
    CY_CHECK_LT(highest, 2.1F);
    CY_CHECK_NEAR(yard_.place(kSeeker).z, 6.0F, 0.5F);
    CY_CHECK_EQ(yard_.count(kSeeker, "arrived"), 1);
}

CY_TEST_CASE("an agent below another object goes its way and keeps the turns it is given") {
    // It and its goal are below a camp turned by 73.74 degrees, and stand where the others do.
    for (const u32 kind : {0U, 2U}) {
        CY_TEST_INFO("kind ", kind);
        std::string text = types() + node(0, "Ground", "0 1 0", kTerrain) +
                           node(1, "Navigation", "0 0 0", recorded(bake())) +
                           node(2, "Camp", "5 1 5", "") +
                           node(kSeeker, "Seeker", "-10.16 0.9 0.88", agent_of(kind), "2") +
                           node(4, "Goal", "-1.52 0.9 -1.64", "", "2");
        const std::string_view straight = "field 1 0 0 0 1";
        text.replace(text.find(straight, text.find("\"Camp\"")), straight.size(),
                     "field 1 0 0.6 0 0.8");
        Yard yard_(text);
        yard_.what.navigation = kProject;
        CY_REQUIRE(yard_.start().has_value());
        CY_CHECK_NEAR(yard_.place(kSeeker).x, 3.0F, 0.01F);
        CY_CHECK_NEAR(yard_.place(kSeeker).z, 15.0F, 0.01F);
        yard_.run(30);
        const auto seeker = yard_.session->entity_for(yard_.world.nodes()[kSeeker].identity);
        CY_CHECK(cy::same_rotation(yard_.session->tree()->node(seeker).local_transform().rotation,
                                   cy::Quat::from_axis_angle(cy::kAxisUp, 0.02F * 30.0F), 1.0e-3F));
        const Walk walk = follow(yard_, 600);
        CY_CHECK_GT(walk.east, kGap - 0.1F);
        CY_CHECK_NEAR(walk.end.x, 3.0F, 0.5F);
        CY_CHECK_NEAR(walk.end.z, 6.0F, 0.5F);
        CY_CHECK_EQ(yard_.count(kSeeker, "arrived"), 1);
    }
}

CY_TEST_CASE("an agent takes the same way every time") {
    const auto recorded_run = [] {
        Yard yard_(walled(node(kSeeker, "Seeker", "3 1.9 15", seeker("4", true))));
        yard_.what.navigation = kProject;
        CY_REQUIRE(yard_.start().has_value());
        std::vector<std::string> states;
        for (u32 tick = 0; tick < 200; ++tick) {
            yard_.run(1);
            states.push_back(yard_.game->describe());
        }
        return states;
    };
    CY_CHECK(recorded_run() == recorded_run());
}

CY_TEST_CASE("an authored obstacle closes the way, and an area's cost turns an agent from it") {
    // The gap filled: the goal cannot be reached.
    Yard closed(walled(
        node(kSeeker, "Seeker", "3 1.9 15", seeker("4", true)) +
        node(4, "Crate", "17 1.5 10", "  component 8\n    field 23 3.2 2 1\n    field 28 1\n")));
    closed.what.navigation = kProject;
    CY_REQUIRE(closed.start().has_value());
    CY_CHECK(follow(closed, 600).end.z > kWallZ);

    // The straight way to a goal on this side is through the mud, until mud is dear.
    const auto widest = [](const std::string& rest) {
        Yard yard_(types() + node(0, "Ground", "0 1 0", kTerrain) +
                   node(1, "Navigation", "0 0 0", recorded(bake())) +
                   node(2, "Goal", "17 1.9 15", "") +
                   node(kSeeker, "Seeker", "3 1.9 15", seeker("4", true)) + rest);
        yard_.what.navigation = kProject;
        CY_REQUIRE(yard_.start().has_value());
        f32 off = 0.0F;
        for (u32 tick = 0; tick < 500; ++tick) {
            yard_.run(1);
            off = std::max(off, std::abs(yard_.place(kSeeker).z - 15.0F));
        }
        CY_CHECK_EQ(yard_.count(kSeeker, "arrived"), 1);
        return off;
    };
    const auto mud = [](std::string_view cost) {
        return node(4, "Mud", "10 0 15",
                    "  component 9\n    field 24 -2 0 -3\n    field 25 2 5 3\n    field 26 5\n"
                    "    field 27 " +
                        std::string(cost) + "\n    field 29 1\n");
    };
    CY_CHECK(widest(mud("1")) < 1.0F);
    CY_CHECK(widest(mud("20")) > 2.0F);
}

CY_TEST_CASE("an obstacle made while playing closes the way, and opens it again when it is gone") {
    const auto played = [](u32 until) {
        Yard yard_(walled(
            node(kSeeker, "Seeker", "3 1.9 15", seeker("4", true)) +
            node(4, "Pattern", "1 9 1",
                 "  component 8\n    field 23 3.2 2 1\n    field 28 1\n" + std::string(kOff)) +
            node(5, "Maker", "17 1.5 10", maker(1, 30, until))));
        yard_.what.navigation = kProject;
        CY_REQUIRE(yard_.start().has_value());
        const Walk walk = follow(yard_, 700);
        CY_CHECK_EQ(yard_.count(5, "made"), 1);
        CY_CHECK_EQ(yard_.count(kSeeker, "failed"), 0);
        return walk;
    };
    CY_CHECK(played(0).end.z > kWallZ);
    CY_CHECK_NEAR(played(50).end.z, 6.0F, 0.5F);
}

CY_TEST_CASE("nine buildings that fall in one step all open the way again") {
    Yard yard_(
        walled(node(kSeeker, "Seeker", "3 1.9 15", seeker("4", true)) +
               node(4, "Pattern", "1 9 1",
                    "  component 8\n    field 23 3.2 2 1\n    field 28 1\n" + std::string(kOff)) +
               node(5, "Maker", "12.2 1.5 10", maker(9, 30, 60))));
    yard_.what.navigation = kProject;
    CY_REQUIRE(yard_.start().has_value());
    CY_CHECK(follow(yard_, 59).end.z > kWallZ);
    CY_CHECK_EQ(yard_.count(5, "made"), 9);
    CY_CHECK_NEAR(follow(yard_, 500).end.z, 6.0F, 0.5F);
    CY_CHECK_EQ(yard_.count(kSeeker, "failed"), 0);
}

CY_TEST_CASE("obstacles that move all the time do not keep the way closed where another was") {
    const auto crate = [](int ordinal, std::string_view at) {
        return node(ordinal, "Crate", at, "  component 8\n    field 23 3.2 2 1\n    field 28 1\n");
    };
    Yard yard_(walled(node(kSeeker, "Seeker", "3 1.9 15", seeker("4", true)) + crate(4, "4 9 2") +
                      crate(5, "10 9 2") + crate(6, "16 9 2") + crate(7, "17 1.5 10")));
    yard_.what.navigation = kProject;
    CY_REQUIRE(yard_.start().has_value());
    const auto at = [&yard_](u32 ordinal) {
        return yard_.session->tree()->node(
            yard_.session->entity_for(yard_.world.nodes()[ordinal].identity));
    };
    for (u32 tick = 0; tick < 600; ++tick) {
        for (u32 moving = 4; moving < 7; ++moving) {
            CY_REQUIRE(at(moving)
                           .set_world_position(at(moving).local_transform().translation +
                                               Vec3{(tick & 1U) != 0U ? 0.1F : -0.1F, 0, 0})
                           .has_value());
        }
        if (tick == 40) {
            CY_REQUIRE(at(7).destroy().has_value());
        }
        yard_.run(1);
    }
    CY_CHECK_NEAR(yard_.place(kSeeker).z, 6.0F, 0.5F);
}

CY_TEST_CASE("a house on open ground is gone round, wherever on it") {
    // REGRESSION. It took the polygons whose centre it covered. Recast makes them larger than a
    // house on open ground, and one beside their middle stood in nobody's way.
    const Bake large = bake_yard(0.0F, {}, nav::NavBuildBackend::Recast);
    for (const f32 x : {8.0F, 10.0F, 12.5F}) {
        CY_TEST_INFO("house at ", x);
        Yard yard_(types() + node(0, "Ground", "0 1 0", kTerrain) +
                   node(1, "Navigation", "0 0 0", recorded(large)) +
                   node(2, "Goal", "17 1.9 15", "") +
                   node(kSeeker, "Seeker", "3 1.9 15", seeker("4", true)) +
                   node(4, "House", std::to_string(x) + " 1.5 15.2",
                        "  component 8\n    field 23 1 2 1.1\n    field 28 1\n"));
        yard_.what.navigation = kProject;
        CY_REQUIRE(yard_.start().has_value());
        bool inside = false;
        for (u32 tick = 0; tick < 300; ++tick) {
            yard_.run(1);
            const Vec3 at = yard_.place(kSeeker);
            // Its own middle may cut a corner by a little.
            inside = inside || (std::abs(at.x - x) < 0.7F && std::abs(at.z - 15.2F) < 0.8F);
        }
        CY_CHECK_FALSE(inside);
        CY_CHECK_EQ(yard_.count(kSeeker, "arrived"), 1);
    }
}

CY_TEST_CASE("a mesh that is missing, damaged or another bake's is refused by name") {
    const Bake whole = bake();
    const std::string rest = node(kSeeker, "Seeker", "3 1.9 15", seeker("4", true));
    const auto refused = [&](const Bake& of, const std::string& project) {
        Yard yard_(walled(rest, of));
        yard_.what.navigation = project;
        CY_CHECK_FALSE(yard_.start().has_value());
        CY_CHECK_FALSE(yard_.game->scripted());
        CY_CHECK(yard_.game->problem().find("navigation world 1") != std::string::npos);
        return yard_.game->problem();
    };
    CY_CHECK(refused(whole, "/no/such/project").find("is missing") != std::string::npos);
    CY_CHECK(refused({whole.identity, whole.fingerprint + 1}, kProject).find("another bake") !=
             std::string::npos);

    const std::string damaged = kProject + "/damaged";
    const std::string file = "/" + backend::navigation_sidecar(whole.identity);
    cy::Array<cy::u8> bytes(allocator());
    CY_REQUIRE(cy::assets::fs::read_whole((kProject + file).c_str(), bytes));
    bytes[bytes.size() / 2] ^= 1U;
    CY_REQUIRE(cy::assets::fs::create_directories((damaged + "/navigation").c_str()));
    CY_REQUIRE(cy::assets::fs::write_atomic((damaged + file).c_str(), bytes.data(), bytes.size()));
    CY_CHECK(refused(whole, damaged).find("damaged") != std::string::npos);
}

CY_TEST_CASE("a world never baked plays, and an agent on it is told there is no way") {
    Yard yard_(walled(node(kSeeker, "Seeker", "3 1.9 15", seeker("4", true)), Bake{}));
    CY_REQUIRE(yard_.start().has_value());
    const Walk walk = follow(yard_, 60);
    CY_CHECK_NEAR(walk.end.z, 15.0F, 0.1F);
    CY_CHECK_EQ(yard_.count(kSeeker, "arrived"), 0);
}

namespace {

constexpr u32 kAgents = 100;

/// A hundred agents south of the wall, every one of them sent round it in the first tick.
[[nodiscard]] std::string crowd_of_agents() {
    std::string crowd;
    for (u32 index = 0; index < kAgents; ++index) {
        const u32 row = index / 20;
        const std::string at = std::to_string(1.0F + (static_cast<f32>(index % 20) * 0.9F)) +
                               " 1.9 " + std::to_string(12.0F + (static_cast<f32>(row) * 1.4F));
        crowd += node(static_cast<int>(kSeeker + index), "Agent" + std::to_string(index), at,
                      seeker("4", true));
    }
    return walled(crowd);
}

/// The tick each agent first moved in, and where all of them were at the end.
struct Departure {
    std::vector<u32> at;
    std::vector<Vec3> places;
};

[[nodiscard]] Departure depart(u32 ticks) {
    Yard yard_(crowd_of_agents());
    yard_.what.navigation = kProject;
    CY_REQUIRE(yard_.start().has_value());
    Departure out;
    out.at.resize(kAgents);
    const auto look = [&] {
        out.places.clear();
        for (u32 index = 0; index < kAgents; ++index) {
            out.places.push_back(yard_.place(kSeeker + index));
        }
    };
    look();
    const std::vector<Vec3> stood = out.places;
    for (u32 tick = 1; tick <= ticks; ++tick) {
        yard_.run(1);
        look();
        for (u32 index = 0; index < kAgents; ++index) {
            const Vec3 moved = out.places[index] - stood[index];
            if (out.at[index] == 0 && (moved.x != 0.0F || moved.z != 0.0F)) {
                out.at[index] = tick;
            }
        }
    }
    return out;
}

}  // namespace

CY_TEST_CASE("a crowd ordered at once sets off over a few ticks, in order, the same way twice") {
    constexpr u32 kTicks = 30;
    const Departure once = depart(kTicks);
    // Ordered in the first step and searched for in the second; a character is seen to have moved a
    // step after it is driven, and one held by its neighbour's body a step after that.
    CY_CHECK_EQ(once.at.front(), 3U);
    for (u32 index = 1; index < kAgents; ++index) {
        CY_CHECK_GE(once.at[index] + 1U, once.at[index - 1]);
    }
    CY_CHECK_GT(once.at.back(), 10U);
    CY_CHECK_LE(once.at.back(), 22U);
    for (u32 tick = 1; tick <= kTicks; ++tick) {
        CY_CHECK_LE(std::ranges::count(once.at, tick), 10);
    }
    const Departure twice = depart(kTicks);
    CY_CHECK(once.at == twice.at);
    CY_CHECK(once.places == twice.places);
}

CY_TEST_CASE("a hundred agents go round the wall together") {
    Yard yard_(crowd_of_agents());
    yard_.what.navigation = kProject;
    CY_REQUIRE(yard_.start().has_value());
    constexpr u32 kTicks = 250;
    std::vector<double> ticks;
    for (u32 tick = 0; tick < kTicks; ++tick) {
        const auto before = std::chrono::steady_clock::now();
        yard_.run(1);
        ticks.push_back(
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - before)
                .count());
    }
    std::ranges::sort(ticks);
    // Printed, not judged: docs/guides/navigation.md says what it was and on what.
    std::printf("100 agents: tick median %.3f ms, p99 %.3f ms, worst %.3f ms\n", ticks[kTicks / 2],
                ticks[kTicks - 3], ticks[kTicks - 1]);
    const auto round = [&] {
        u32 count = 0;
        for (u32 index = 0; index < kAgents; ++index) {
            count += yard_.place(kSeeker + index).z < kWallZ ? 1U : 0U;
        }
        return count;
    };
    // They crowd at the corner, where only a few abreast get by at a time and none may cut it over
    // ground that is off the mesh. A quarter are round after some 250 ticks, a few more or less as
    // the processor rounds. By the 400th, 37 are.
    constexpr u32 kLongest = 400;
    u32 tick = kTicks;
    for (; tick < kLongest && round() <= kAgents / 4U; ++tick) {
        yard_.run(1);
    }
    std::printf("100 agents: %u are round after %u ticks\n", round(), tick);
    CY_CHECK_GT(round(), kAgents / 4U);
}

namespace {

[[nodiscard]] std::string tower(u32 side, u32 health, u32 sight) {
    return "  component 2\n    field 4 \"Tower\"\n    field 34 " + std::to_string(side) +
           "\n    field 35 " + std::to_string(health) + "\n    field 36 " + std::to_string(sight) +
           "\n";
}

/// Two towers of blue's, whole and hurt, and two of red's, near them and far away, each with a
/// roof; and the arrow that they shoot. The far one sees blue's, and they do not see it.
constexpr u32 kNear = 3;
constexpr u32 kFar = 5;
constexpr u32 kArrow = 7;
[[nodiscard]] std::string siege() {
    return types() + node(0, "Ground", "0 1 0", kTerrain) +
           node(1, "Whole", "3 2 3", tower(0, 100, 6)) + node(2, "Hurt", "3 2 6", tower(0, 25, 6)) +
           node(3, "Near", "8 2 4", tower(1, 50, 2)) + node(4, "NearRoof", "0 1 0", "", "3") +
           node(5, "Far", "17 2 17", tower(1, 50, 20)) + node(6, "FarRoof", "0 1 0", "", "5") +
           node(7, "Arrow", "0 0 0", "  component 11\n    field 32 false\n    field 33 true\n") +
           node(8, "Navigation", "0 0 0", recorded(Bake{}));
}

/// Keeps the bars of the last frame.
class Bars final : public cy::game_backend::PlayInterface {
public:
    void bind(cy::abi::Host& /*host*/) noexcept override {}
    void clear() noexcept override {}
    [[nodiscard]] Status frame(
        f32 /*seconds*/, cy::Vec2 /*window*/, const CyInputPointer& /*pointer*/,
        const std::function<void(const CyUiEvent&)>& /*deliver*/) noexcept override {
        return cy::ok();
    }
    [[nodiscard]] bool pointer_over() const noexcept override { return false; }
    void show_bars(cy::Span<const cy::game_backend::WorldBar> bars) noexcept override {
        shown.assign(bars.begin(), bars.end());
    }
    std::vector<cy::game_backend::WorldBar> shown;
};

}  // namespace

CY_TEST_CASE("the picture is what the shown side sees, with what it shoots") {
    Yard yard_(siege());
    cy::game_backend::PlayPicture picture;
    yard_.game->gather_picture(picture);
    CY_CHECK(picture.fog == nullptr);
    CY_REQUIRE(yard_.start().has_value());
    yard_.run(3);
    CY_CHECK_EQ(yard_.count(kNear, "refused"), 0);
    yard_.game->gather_picture(picture);
    const auto identity = [&](u32 ordinal) { return yard_.world.nodes()[ordinal].identity; };
    std::vector<u64> far_one{identity(kFar), identity(kFar + 1)};
    std::ranges::sort(far_one);
    CY_CHECK(picture.hidden == far_one);
    CY_REQUIRE(picture.fog != nullptr);
    CY_CHECK_EQ(picture.team, 1U);
    // As large as the ground.
    CY_CHECK_EQ(picture.fog->width(), 20U);
    CY_CHECK_EQ(picture.fog->height(), 20U);
    // Both of blue's shoot at the red one they see. Neither arrow is any node's, and each its own.
    // What the far one shoots is still in the fog.
    CY_REQUIRE(picture.flown.size() == 2U);
    CY_CHECK_EQ(picture.flown[0].node, identity(kArrow));
    CY_CHECK_NE(picture.flown[0].key, picture.flown[1].key);
    const std::string state = yard_.game->describe();
    CY_CHECK(state.find("\nshots 3 ") != std::string::npos);
    CY_CHECK(state.find("\nfog ") != std::string::npos);
    yard_.game->stop();
    yard_.game->gather_picture(picture);
    CY_CHECK(picture.hidden.empty());
    CY_CHECK(picture.flown.empty());
    CY_CHECK(picture.fog == nullptr);
}

CY_TEST_CASE("a health bar is over the hurt whom the player may see, and nobody else") {
    Yard yard_(siege());
    Bars bars;
    yard_.game->set_interface(&bars);
    CY_REQUIRE(yard_.start().has_value());
    yard_.game->set_viewport(800, 600);
    yard_.run(3);
    CY_REQUIRE(bars.shown.size() == 2U);
    const auto& ours = bars.shown[0].colour == 0x102030U ? bars.shown[0] : bars.shown[1];
    const auto& theirs = bars.shown[0].colour == 0x102030U ? bars.shown[1] : bars.shown[0];
    CY_CHECK_EQ(ours.left, 0.25F);
    CY_CHECK_EQ(theirs.left, 0.5F);
    CY_CHECK_EQ(theirs.colour, 0x102031U);
    // Seen from above, with north up: red's is to the right of ours.
    CY_CHECK_GT(theirs.middle.x, ours.middle.x + 20.0F);
    CY_CHECK_GT(ours.size.x, ours.size.y);
    CY_CHECK_GT(ours.middle.x, 0.0F);
    CY_CHECK_LT(ours.middle.x, 400.0F);
    yard_.game->stop();
    yard_.game->set_interface(nullptr);
}

namespace {

/// `siege`, where a mark may be made and each team's sight set.
struct Marked {
    Yard yard;

    Marked() : yard(text()) {
        CY_REQUIRE(yard.start().has_value());
        yard.run(3);
        mark_.struct_size = sizeof(mark_);
        mark_.half_extent[0] = mark_.half_extent[1] = mark_.half_extent[2] = 0.5F;
        CY_REQUIRE_EQ(table().decal_find_material(&yard.game->host(), "Scorch", &mark_.material),
                      CY_RESULT_OK);
    }
    ~Marked() { yard.game->stop(); }
    Marked(const Marked&) = delete;
    Marked& operator=(const Marked&) = delete;

    [[nodiscard]] static const CyInterface& table() {
        return *cy_get_interface(CY_ABI_MAJOR, CY_ABI_MINOR);
    }
    [[nodiscard]] static std::string text() {
        std::string out = siege();
        out.insert(out.find("node 0 "),
                   "type 12 runtime \"Decal\"\n  field 40 bool \"enabled\" \"\"\n");
        return out + node(9, "Scorch", "0 0 0", "  component 12\n    field 40 false\n");
    }

    CyDecal mark(f32 along, f32 importance = 0.0F) {
        mark_.pose.position[0] = along;
        mark_.pose.position[2] = along;
        mark_.importance = importance;
        CyDecal made = CY_DECAL_NULL;
        CY_REQUIRE_EQ(table().decal_spawn(&yard.game->host(), &mark_, &made), CY_RESULT_OK);
        return made;
    }
    /// Where the marks of the picture are.
    [[nodiscard]] std::vector<f32> shown() const {
        cy::game_backend::PlayPicture picture;
        yard.game->gather_picture(picture);
        std::vector<f32> places;
        places.reserve(picture.marks.size());
        for (const auto& each : picture.marks) {
            places.push_back(each.placed.center.x);
        }
        return places;
    }
    /// How far the one at `ordinal` sees, for `team`.
    void see(u32 ordinal, u32 team, cy::i64 metres, u32 flags = 0) {
        CyFogVision vision{};
        vision.struct_size = sizeof(vision);
        vision.team = team;
        vision.flags = flags;
        vision.reveal_radius = metres * (cy::i64{1} << 32);
        const CyEntity whom =
            cy::abi::to_abi(yard.session->entity_for(yard.world.nodes()[ordinal].identity));
        CY_REQUIRE_EQ(table().fog_set_vision(&yard.game->host(), whom, &vision), CY_RESULT_OK);
    }

private:
    CyDecalDesc mark_{};
};

}  // namespace

CY_TEST_CASE("a mark made in the fog shows once its place has been seen, and then stays") {
    // REGRESSION. A mark was in the picture from the step it was made, wherever that was.
    Marked play;
    (void)play.mark(4.0F);
    (void)play.mark(16.0F);
    CY_CHECK(play.shown() == std::vector<f32>{4.0F});
    play.see(1, 1, 30);
    play.yard.run(1);
    CY_CHECK(play.shown() == (std::vector<f32>{4.0F, 16.0F}));
    play.see(1, 1, 6);
    play.yard.run(1);
    CY_CHECK(play.shown() == (std::vector<f32>{4.0F, 16.0F}));
}

CY_TEST_CASE("marks made in the fog take none out of the picture, however many they are") {
    // REGRESSION. The hidden ones shared the budget of the shown: 256 of them, and what the player
    // was looking at was gone, which told that somebody fired out of sight.
    Marked play;
    (void)play.mark(4.0F, 0.1F);
    for (u32 index = 0; index < 600U; ++index) {
        (void)play.mark(16.0F, 0.9F);
    }
    CY_CHECK(play.shown() == std::vector<f32>{4.0F});
    play.yard.run(1);
    CY_CHECK(play.shown() == std::vector<f32>{4.0F});
}

CY_TEST_CASE("each team has seen its own marks, whichever is shown") {
    // REGRESSION. Only the shown team's sight was kept, and only of what was drawn: a picture of
    // the other side had none of the marks that it had seen, nor one gone on with undrawn.
    Marked play;
    play.see(1, 1, 5);
    play.see(3, 2, 3);
    play.yard.run(1);
    (void)play.mark(4.0F);
    (void)play.mark(16.0F);
    play.yard.run(1);
    // Red's far tower goes blind. What it saw it has seen, with no picture taken of it.
    play.see(5, 2, 1);
    play.yard.run(2);
    CY_CHECK(play.shown() == std::vector<f32>{4.0F});
    CY_REQUIRE_EQ(Marked::table().fog_show(&play.yard.game->host(), 2), CY_RESULT_OK);
    play.yard.run(1);
    CY_CHECK(play.shown() == (std::vector<f32>{4.0F, 16.0F}));
    CY_REQUIRE_EQ(Marked::table().fog_show(&play.yard.game->host(), 1), CY_RESULT_OK);
    play.yard.run(1);
    CY_CHECK(play.shown() == std::vector<f32>{4.0F});
}

CY_TEST_CASE("a building seen once and lost stays in the picture, and so in what lights it") {
    // `PlayPicture::hidden` is the one list for both.
    Marked play;
    const auto hides = [&play](u32 ordinal) {
        cy::game_backend::PlayPicture picture;
        play.yard.game->gather_picture(picture);
        return std::ranges::binary_search(picture.hidden,
                                          play.yard.world.nodes()[ordinal].identity);
    };
    for (const u32 building : {kNear, kFar}) {
        play.see(building, 2, 2, CY_FOG_LEAVES_GHOST);
    }
    play.yard.run(1);
    CY_CHECK_FALSE(hides(kNear));
    CY_CHECK(hides(kFar));
    // Blue goes blind.
    play.see(1, 1, 1);
    play.see(2, 1, 1);
    play.yard.run(1);
    CY_CHECK_FALSE(hides(kNear));
    CY_CHECK_FALSE(hides(kNear + 1));  // Its roof.
    CY_CHECK(hides(kFar));
}

// --- A play that is gone on with -----------------------------------------------------------------

namespace {

/// The player's one file.
class OneFile final : public cy::abi::game::UserDataBackend {
public:
    std::vector<cy::u8> bytes;

    [[nodiscard]] CyResult write(const char* /*name*/, const void* /*bytes*/,
                                 u64 /*size*/) noexcept override {
        return CY_RESULT_UNSUPPORTED;
    }
    [[nodiscard]] CyResult read(const char* /*name*/, void* buffer, u64 capacity,
                                u64& size) noexcept override {
        size = bytes.size();
        if (buffer != nullptr) {
            std::copy_n(bytes.begin(), std::min<usize>(bytes.size(), capacity),
                        static_cast<cy::u8*>(buffer));
        }
        return bytes.empty() ? CY_RESULT_NOT_FOUND : CY_RESULT_OK;
    }
};

constexpr u32 kCaller = 4;
constexpr u32 kWalkers = 12;

/// Towers that shoot at each other and see; walkers sent round the wall in step 20, who are gone in
/// step 200; and a house that closes the gap from step 30 to step 90. Everybody made here is made
/// while it plays, and some of the walkers under numbers the house had.
[[nodiscard]] std::string busy() {
    const auto tower_at = [](int ordinal, std::string_view at, u32 side) {
        return node(ordinal, "Tower" + std::to_string(ordinal), at, tower(side, 90, 12));
    };
    return walled(
        node(3, "Arrow", "0 0 0", std::string(kOff)) +
        node(kCaller, "Caller", "0 0 0", maker(3, 1, 0, "Caller")) + tower_at(5, "2 2 3", 0) +
        tower_at(6, "9 2 4", 1) + node(7, "Camp", "0 0 0", "") +
        node(8, "Pattern", "1 9 1", seeker("4", false) + std::string(kOff), "7") +
        node(9, "Maker", "1 1.9 13", maker(kWalkers, 20, 200), "7") +
        node(10, "Town", "0 0 0", "") +
        node(11, "Pattern", "1 9 1",
             "  component 8\n    field 23 3.2 2 1\n    field 28 1\n" + std::string(kOff), "10") +
        node(12, "Maker", "17 1.5 10", maker(1, 30, 90), "10") + node(13, "Late", "0 0 0", "") +
        node(14, "Pattern", "1 9 1", seeker("3", false) + std::string(kOff), "13") +
        node(15, "Maker", "2 1.9 17", maker(5, 95, 0), "13"));
}

/// `busy`, gone on from `state` if that is one.
struct Going {
    explicit Going(std::vector<cy::u8> state = {}, const std::string& text = busy()) : yard(text) {
        file.bytes = std::move(state);
        yard.what.navigation = kProject;
        yard.game->host().game.user_data = &file;
        CY_REQUIRE(yard.start().has_value());
    }

    [[nodiscard]] std::vector<cy::u8> saved() const {
        cy::abi::game::PlayStateBackend& state = *yard.game->host().game.state;
        u64 size = 0;
        CY_REQUIRE_EQ(state.save({}, size), CY_RESULT_OK);
        std::vector<cy::u8> out(size);
        CY_REQUIRE_EQ(state.save(out, size), CY_RESULT_OK);
        return out;
    }

    OneFile file;
    Yard yard;
};

}  // namespace

namespace {

/// Leaves `busy` in each of the steps `left`, and compares the rest of it with the one that went
/// on.
void goes_on_from(std::initializer_list<u32> left) {
    constexpr u32 kLast = 320;
    Going first;
    std::vector<std::string> steps(1);
    std::vector<std::vector<cy::u8>> states(1);
    for (u32 tick = 1; tick <= kLast; ++tick) {
        first.yard.run(1);
        steps.push_back(first.yard.game->describe());
        states.push_back(first.saved());
    }
    CY_CHECK_EQ(first.yard.count(9, "made"), kWalkers);
    CY_CHECK(steps[60].find("shots 0") == std::string::npos);
    for (const u32 from : left) {
        Going second(states[from]);
        second.yard.run(2);
        CY_CHECK_EQ(second.yard.session->clock().tick(), from);
        CY_CHECK_EQ(second.yard.count(kCaller, "refused"), 0);
        u32 same = 0;
        for (u32 tick = from; tick <= kLast; ++tick) {
            if (tick > from) {
                second.yard.run(1);
            }
            // To the byte, and so in everything that is not to be read off it too.
            const bool seen = second.yard.game->describe() == steps[tick];
            if (!seen || second.saved() != states[tick]) {
                CY_TEST_MESSAGE("left at ", from, ", another at ", tick, ", seen ", seen);
                break;
            }
            ++same;
        }
        CY_CHECK_EQ(same, kLast - from + 1U);
    }
}

}  // namespace

// Three cases, as each has a budget and an unoptimised build took all of one.
CY_TEST_CASE("a play that is gone on with is the one that was left: as the walkers are made") {
    // The first step, the one before they are made, that one, and the one after.
    goes_on_from({1U, 19U, 20U, 21U});
}

CY_TEST_CASE("a play that is gone on with is the one that was left: while the house stands") {
    // The step it came in, the one after, and one in between.
    goes_on_from({30U, 31U, 60U});
}

CY_TEST_CASE("a play that is gone on with is the one that was left: when things are gone") {
    // The steps the house fell in, the last were made in where it was, and the walkers went in.
    goes_on_from({90U, 91U, 95U, 150U, 200U, 201U});
}

CY_TEST_CASE("what is no state of this world changes nothing in it") {
    const auto answered = [](std::vector<cy::u8> bytes, const std::string& text = busy()) {
        Going one(std::move(bytes), text);
        one.yard.run(3);
        CY_CHECK_EQ(one.yard.session->clock().tick(), 3U);
        return one.yard.count(kCaller, "refused");
    };
    Going whole;
    whole.yard.run(100);
    const std::vector<cy::u8> state = whole.saved();
    const auto changed = [&state](usize at) {
        std::vector<cy::u8> out(state);
        if (at < out.size()) {
            out[at] ^= 1U;
        }
        return out;
    };
    std::vector<cy::u8> cut = state;
    cut.pop_back();
    // Sized once: GCC 13 under ThreadSanitizer takes the growth of a full copy for an overflow.
    std::vector<cy::u8> longer(state.size() + 1U, 0U);
    std::ranges::copy(state, longer.begin());
    CY_CHECK_EQ(answered({1, 2, 3}), CY_RESULT_INVALID_ARGUMENT);
    CY_CHECK_EQ(answered(changed(0)), CY_RESULT_INVALID_ARGUMENT);
    CY_CHECK_EQ(answered(cut), CY_RESULT_INVALID_ARGUMENT);
    CY_CHECK_EQ(answered(longer), CY_RESULT_INVALID_ARGUMENT);
    CY_CHECK_EQ(answered(changed(state.size() / 2)), CY_RESULT_INVALID_ARGUMENT);
    CY_CHECK_EQ(answered(changed(state.size() - 1)), CY_RESULT_INVALID_ARGUMENT);
    CY_CHECK_EQ(answered(changed(6)), CY_RESULT_VERSION_MISMATCH);
    CY_CHECK_EQ(answered(state, busy() + node(16, "New", "0 0 0", "")), CY_RESULT_NOT_FOUND);
    // And a world that has gone its own way is not brought into another's.
    whole.yard.game->host().game.clock.phase = CY_PHASE_FIXED_UPDATE;
    CY_CHECK_EQ(whole.yard.game->host().game.state->restore(state), CY_RESULT_OK);
    CY_CHECK_EQ(whole.yard.game->host().game.state->restore(state), CY_RESULT_ALREADY_EXISTS);
}

CY_TEST_CASE("a world whose bodies the solver moves is not saved") {
    Going one({}, busy() + node(16, "Crate", "5 3 5", kCrate));
    one.yard.run(2);
    u64 size = 0;
    CY_CHECK_EQ(one.yard.game->host().game.state->save({}, size), CY_RESULT_UNAVAILABLE);
}

namespace {

/// `rest`, a Caller that does `act` in step 30, and a Crumb to be copied.
[[nodiscard]] std::string nursery(u32 act, const std::string& rest) {
    return walled(node(3, "Crumb", "1 9 1", kOff) +
                  node(kCaller, "Caller", "0 0 0", maker(act, 30, 0, "Caller")) + rest);
}

[[nodiscard]] CyResult save_of(const Going& going) {
    u64 size = 0;
    return going.yard.game->host().game.state->save({}, size);
}

[[nodiscard]] usize crumbs(const Going& going) {
    const std::string text = going.yard.game->describe();
    usize count = 0;
    for (usize at = text.find("node Crumb"); at != std::string::npos;
         at = text.find("node Crumb", at + 1)) {
        ++count;
    }
    return count;
}

}  // namespace

// It was saved, and could not be put back: what is made in `onReady` was made once by the log and
// again as the restored world told everybody that they are ready.
CY_TEST_CASE("a world whose copies make others when they are ready is not saved") {
    const std::string nest = maker(0, 0, 0, "Nest");
    Going one({}, nursery(1, node(5, "Town", "0 0 0", "") +
                                 node(6, "Pattern", "1 9 1", nest + std::string(kOff), "5") +
                                 node(7, "Maker", "17 1.5 10", maker(1, 30, 0), "5") +
                                 node(8, "Crumb", "1 9 1", kOff, "5")));
    one.yard.run(29);
    CY_CHECK_EQ(save_of(one), CY_RESULT_OK);
    one.yard.run(2);
    CY_CHECK_EQ(crumbs(one), 3U);
    CY_CHECK_EQ(save_of(one), CY_RESULT_UNAVAILABLE);
}

CY_TEST_CASE("what the authored make when they are ready, and the woken when created, is kept") {
    const std::string text =
        nursery(4, node(5, "Nest", "0 0 0", maker(0, 0, 0, "Nest")) +
                       node(6, "Sleeper", "0 0 0", maker(0, 0, 0, "Brood") + std::string(kOff)));
    Going first({}, text);
    first.yard.run(60);
    CY_CHECK_EQ(crumbs(first), 3U);
    Going second(first.saved(), text);
    second.yard.run(2);
    CY_CHECK_EQ(second.yard.session->clock().tick(), 60U);
    CY_CHECK_EQ(second.yard.game->describe(), first.yard.game->describe());
    first.yard.run(40);
    second.yard.run(40);
    CY_CHECK_EQ(second.yard.game->describe(), first.yard.game->describe());
}

CY_TEST_CASE("a world in which the module made an entity by itself is not saved") {
    Going one({}, nursery(5, ""));
    one.yard.run(29);
    CY_CHECK_EQ(save_of(one), CY_RESULT_OK);
    one.yard.run(1);
    CY_CHECK_EQ(save_of(one), CY_RESULT_UNAVAILABLE);
}

CY_TEST_CASE("the log of what was made ends, and gives its memory back") {
    backend::PlayLog log;
    for (usize entry = 0; entry < backend::PlayLog::kMost; ++entry) {
        log.note({backend::PlayLog::Kind::Copy, 1, entry, 0, {}});
    }
    log.note_ready();
    CY_CHECK(log.lost() == nullptr);
    CY_CHECK_EQ(log.entries().size(), backend::PlayLog::kMost);
    log.note({backend::PlayLog::Kind::Destroy, 0, 1, 0, {}});
    log.note_step();
    CY_CHECK(log.lost() != nullptr);
    CY_CHECK_EQ(log.entries().capacity(), 0U);
    CY_CHECK_EQ(log.ready(), 0U);
}
