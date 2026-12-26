// SPDX-License-Identifier: MIT
// integration.authored_trunks — a packaged world's painted trees, played: a character is stopped by
// a trunk, walks past its edge and through a bush, the same way every run, and an erased tree is
// gone the next time the world is played. The game module is the C one of
// integration.authored_play. An agent finds its way through a grove without touching a tree.

#include <cy/core/assets/file.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/core/reflect/registry.h>
#include <cy/foliage/painting.h>
#include <cy/game_backend/authored_navigation.h>
#include <cy/game_backend/gameplay_input.h>
#include <cy/navigation/bake.h>
#include <cy/navigation/bake_codec.h>
#include <cy/navigation/recast.h>
#include <cy/navigation/tile_identity.h>
#include <cy/scene/serialization/authoring_schema.h>
#include <cy/scene/serialization/worldfile.h>
#include <cy/servers/physics/queries.h>
#include <cy/terrain/region.h>
#include <cy/test/test.h>
#include <cy_reflect_generated_scene.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "plant_look.h"
#include "plant_trunks.h"
#include "world_package.h"
#include "world_play.h"

namespace {

/// These cases bake as the tools do.
[[maybe_unused]] const bool kBakesWithRecast = (cy::navigation::use_recast(), true);

namespace foliage = cy::foliage;
namespace ser = cy::scene::serialization;
namespace terrain = cy::terrain;
using cy::f32;
using cy::u32;
using cy::Vec3;
using cy::game_backend::TrunkStand;
namespace nav = cy::navigation;
using sample::authored::AuthoredWorld;
using sample::authored::WorldPlay;

/// Where the terrain's node stands: the trunks have to move with it.
constexpr Vec3 kTerrainAt{10.0F, 3.0F, -20.0F};
constexpr f32 kPlayerRadius = 0.3F;

[[nodiscard]] cy::Allocator& allocator() noexcept {
    return cy::system_allocator(cy::MemoryDomain::World);
}

[[nodiscard]] terrain::RegionDescription land() {
    terrain::RegionDescription region;
    region.terrain = 7;
    region.tiles = 2;
    region.extent = 64.0F;
    return region;
}

/// What a dab of `key`, `radius` wide, grows on `ground`; nothing once it is erased.
void paint(const char* key, f32 radius, bool erased, const terrain::RegionSnapshot& ground,
           foliage::StoredFoliage& out, f32 spacing = 6.0F) {
    foliage::PaintSpecies species;
    species.id = foliage::species_id(key);
    species.spacing_metres = spacing;
    species.scale_min = 1.2F;
    species.scale_max = 1.2F;
    const foliage::PaintDab dab{32.0F, 32.0F, 1.0F};
    foliage::PaintStroke strokes[2];
    for (foliage::PaintStroke& stroke : strokes) {
        stroke.radius = radius;
        stroke.falloff = 0.0F;
        stroke.dab_count = 1;
    }
    strokes[1].op = foliage::PaintOp::Erase;
    strokes[1].radius = 20.0F;
    foliage::PaintRequest request;
    request.seed = 29;
    request.species = {&species, 1};
    request.strokes = {strokes, erased ? 2U : 1U};
    request.dabs = {&dab, 1};
    CY_REQUIRE(out.painted.update(request, foliage::RegionGround(land(), ground)).has_value());
    CY_REQUIRE(out.keys.push_back(key).has_value());
}

[[nodiscard]] std::string triple(Vec3 at) {
    char text[96] = {};
    (void)std::snprintf(text, sizeof(text), "%.5f %.5f %.5f", static_cast<double>(at.x),
                        static_cast<double>(at.y), static_cast<double>(at.z));
    return text;
}

[[nodiscard]] terrain::RegionSnapshot level_ground() {
    terrain::ModifierStack stack(allocator(), terrain::region_layout(land()), 0x29);
    terrain::TerrainGenerator flat;
    flat.base_height = 1.0F;
    flat.octaves = 0;
    stack.set_generator(flat);
    auto ground = terrain::evaluate_region(allocator(), stack, land());
    CY_REQUIRE(ground.has_value());
    return std::move(*ground);
}

/// `text` as `world`'s nodes.
void author(const std::string& text, ser::World& world) {
    CY_REQUIRE(ser::read_world(text, "worlds/one.cyworld", world).has_value());
    cy::reflect::TypeRegistry types;
    CY_REQUIRE(cy::reflect::register_scene_types(types).has_value());
    ser::AuthoringSchema schema(allocator());
    CY_REQUIRE(ser::build_authoring_schema(types, schema).has_value());
    CY_REQUIRE(ser::resolve_against(world, schema).has_value());
}

/// The game over `world`, from a directory of its own.
[[nodiscard]] std::unique_ptr<WorldPlay> started(AuthoredWorld& world,
                                                 cy::input::InputServer& input,
                                                 const std::string& directory) {
    std::filesystem::create_directories(directory);
    std::ofstream(directory + "/module.toml")
        << "name = \"players\"\nentry_symbol = \"cy_module_entry\"\nmin_abi_major = "
        << CY_ABI_MAJOR << "\nmin_abi_minor = 0\n";
    auto play = std::make_unique<WorldPlay>(allocator(), world, input);
    std::string detail;
    const cy::Status begun = play->start(directory, CY_PLAYERS_MODULE, detail);
    CY_TEST_INFO(detail);
    CY_REQUIRE(begun.has_value());
    play->record();
    return play;
}

[[nodiscard]] Vec3 place(WorldPlay& play, const ser::WorldNode& node) {
    return play.session()
        .tree()
        ->node(play.session().entity_for(node.identity))
        .world_transform()
        .translation;
}

[[nodiscard]] std::string world_text(Vec3 player) {
    const auto node = [](int ordinal, const char* name, Vec3 at) {
        return "node " + std::to_string(ordinal) + R"( - "test" ")" + name +
               "\"\n  component 1\n    field 1 0 0 0 1\n    field 2 " + triple(at) +
               "\n    field 3 1 1 1\n";
    };
    return R"(cyworld 1
type 1 runtime "Transform"
  field 1 quat "rotation" ""
  field 2 vec3 "translation" ""
  field 3 vec3 "scale" ""
type 2 runtime "ScriptBehaviour"
  field 4 text "class" ""
  field 5 float "speed" ""
type 3 runtime "TerrainAuthoring"
  field 6 text "source" ""
)" + node(0, "Ground", kTerrainAt) +
           "  component 3\n    field 6 \"ground\"\n" + node(1, "Player", player) +
           "  component 2\n    field 4 \"Mover\"\n    field 5 3\n";
}

/// The one-plant world, played as the packaged game plays it.
class Played {
public:
    /// The player starts two metres south of the plant and `aside` of it, and walks north.
    Played(const char* plant, f32 aside, bool erased = false)
        : world(allocator()), input(allocator()) {
        world.ground.region = land();
        world.ground.snapshot = level_ground();

        // The narrowest dab that grows anything grows one plant.
        foliage::StoredFoliage grown(allocator());
        f32 radius = 0.5F;
        while (grown.painted.plant_count() == 0U && radius < 12.0F) {
            radius += 0.5F;
            grown = foliage::StoredFoliage(allocator());
            paint(plant, radius, false, world.ground.snapshot, grown);
        }
        CY_REQUIRE_EQ(grown.painted.plant_count(), 1U);
        const auto& cluster = *std::ranges::find_if(
            grown.painted.clusters(), [](const foliage::PaintedFoliage::Cluster& each) {
                return !each.plants.instances().empty();
            });
        const auto at = cluster.plants.bounds().decode(cluster.plants.instances()[0]);
        root = kTerrainAt +
               Vec3{static_cast<f32>(at.x), static_cast<f32>(at.y), static_cast<f32>(at.z)};
        paint(plant, radius, erased, world.ground.snapshot, world.foliage);

        author(world_text(root + Vec3{aside, 0.95F, 2.0F}), world.world);
        CY_REQUIRE(cy::game_backend::start_gameplay_input(input, allocator()).has_value());
        cy::input::DeviceDescription description;
        description.kind = cy::input::DeviceKind::Keyboard;
        const auto connected = input.devices().connect(description, 0);
        CY_REQUIRE(connected.has_value());
        keyboard = *connected;
        CY_REQUIRE(input.assign(keyboard, 0, 0).has_value());

        play = started(world, input, std::string(CY_TEST_BINARY_DIR) + "/authored-trunks");
    }

    /// Hold W for `ticks`.
    void walk(u32 ticks) {
        cy::input::DeviceEvent event;
        event.timestamp = now;
        event.device = keyboard;
        event.control = cy::input::key_control(cy::input::Key::W);
        event.value = 1.0F;
        input.submit(event);
        for (u32 tick = 0; tick < ticks; ++tick) {
            now += 16'666'667;
            CY_REQUIRE(play->tick(now).has_value());
            CY_REQUIRE(play->game().frame({1.0F / 60.0F, 0.0, false}).has_value());
        }
    }
    /// The player, from the plant's root.
    [[nodiscard]] Vec3 player() const { return place(*play, world.world.nodes()[1]) - root; }
    [[nodiscard]] cy::physics::RayCastHit ray(Vec3 from, Vec3 direction) const {
        cy::gameplay::PlaySession& session = play->session();
        cy::physics::RayCastInput line;
        line.origin = root + from;
        line.direction = direction;
        line.max_distance = 10.0F;
        const auto hit = session.physics_server()->raycast(session.physics_world(), line,
                                                           cy::physics::QueryFilter{});
        CY_REQUIRE(hit.has_value());
        return *hit;
    }
    [[nodiscard]] cy::scene::Node node_of(const cy::physics::RayCastHit& hit) const {
        cy::gameplay::PlaySession& session = play->session();
        return session.tree()->node(cy::ecs::Entity::from_bits(hit.user_data));
    }

    AuthoredWorld world;
    cy::input::InputServer input;
    cy::input::DeviceId keyboard;
    std::unique_ptr<WorldPlay> play;
    Vec3 root;
    cy::Nanoseconds now = 0;
};

}  // namespace

CY_TEST_CASE("a character goes round a trunk, never through it, and walks past its edge") {
    // Three metres a second, straight at it: held off by the trunk, then round it.
    Played met("fir", 0.0F);
    f32 nearest = 2.0F;
    for (u32 tick = 0; tick < 90; ++tick) {
        met.walk(1);
        nearest = std::min(nearest, std::hypot(met.player().x, met.player().z));
    }
    CY_CHECK(nearest > kPlayerRadius);
    CY_CHECK(nearest < kPlayerRadius + 0.15F);
    CY_CHECK(met.player().z > -2.0F);
    CY_CHECK(std::abs(met.player().x) > 0.2F);

    Played past("fir", kPlayerRadius + 0.2F);
    past.walk(90);
    CY_CHECK_NEAR(past.player().z, -2.5F, 0.3F);
    CY_CHECK_NEAR(past.player().x, kPlayerRadius + 0.2F, 0.01F);
}

CY_TEST_CASE("a character walks through a bush") {
    Played bush("shrub", 0.0F);
    bush.walk(90);
    CY_CHECK_NEAR(bush.player().z, -2.5F, 0.3F);
}

CY_TEST_CASE("a ray names the kind of tree it hit, below the terrain") {
    Played tree("fir", 0.0F);
    const auto hit = tree.ray({-3.0F, 1.0F, 0.0F}, {1.0F, 0.0F, 0.0F});
    CY_REQUIRE_FALSE(hit.body.is_null());
    const cy::scene::Node kind = tree.node_of(hit);
    CY_REQUIRE(kind.valid());
    CY_CHECK(kind.name() == cy::Name::intern("fir"));
    CY_CHECK(kind.parent().name() == cy::Name::intern("Ground"));
    CY_CHECK(tree.node_of(tree.ray({-3.0F, 1.0F, 0.0F}, {0.0F, -1.0F, 0.0F})).name() ==
             cy::Name::intern("Ground"));
}

CY_TEST_CASE("an erased tree is not solid the next time the world is played") {
    Played erased("fir", 0.0F, true);
    CY_CHECK(erased.ray({-3.0F, 1.0F, 0.0F}, {1.0F, 0.0F, 0.0F}).body.is_null());
    erased.walk(90);
    CY_CHECK_NEAR(erased.player().z, -2.5F, 0.3F);
}

CY_TEST_CASE("the same walk into a tree gives the same state every run") {
    const auto walked = [] {
        Played tree("broadleaf", 0.1F);
        tree.walk(90);
        return tree.play->state();
    };
    const std::string first = walked();
    CY_CHECK(first == walked());
}

namespace {

/// Where the grove's agent sets off and where it goes, on the terrain: the grove is between them.
constexpr Vec3 kFrom{32.0F, 1.9F, 39.0F};
constexpr Vec3 kTo{32.0F, 1.9F, 25.0F};
/// The game module's characters are this wide.
constexpr f32 kSeekerRadius = 0.3F;

/// The part of the terrain a case bakes. All of it costs an unoptimised build seconds.
[[nodiscard]] cy::Aabb part(Vec3 least, Vec3 most) {
    return cy::Aabb::from_min_max(kTerrainAt + least, kTerrainAt + most);
}

/// What a bake of `where` on `ground`, with `trunks`, is made from.
struct Grove {
    Grove(const terrain::RegionSnapshot& ground, const TrunkStand& trunks, const cy::Aabb& where)
        : vertices(allocator()), surface{1, where, false} {
        for (const Vec3 position : ground.positions) {
            CY_REQUIRE(vertices.push_back(position + kTerrainAt).has_value());
        }
        for (const auto& each : trunks.segments) {
            pillars.push_back({each.foot + kTerrainAt, each.top + kTerrainAt, each.radius});
        }
        source.geometry.vertices = vertices.span();
        source.geometry.indices = ground.indices.span();
        source.geometry.pillars = {pillars.data(), pillars.size()};
        source.surfaces = {&surface, 1};
    }

    cy::Array<Vec3> vertices;
    std::vector<nav::NavPillar> pillars;
    nav::NavSurfaceVolume surface;
    nav::NavBakeSource source;
};

/// The way across `ground` and round `trunks`, baked below `directory`.
[[nodiscard]] std::string baked(const terrain::RegionSnapshot& ground, const TrunkStand& trunks,
                                const std::string& directory) {
    // The grove, and room to go round it.
    const Grove grove(ground, trunks, part({20, 0, 20}, {44, 8, 44}));
    const nav::NavBakeSource& source = grove.source;
    const nav::NavBakeSettings settings;
    nav::NavMesh mesh(allocator(), cy::Name::intern("grove"), settings.tile_size);
    CY_REQUIRE(nav::bake_tiles(allocator(), settings, source, nav::surface_region(source.surfaces),
                               mesh, nullptr)
                   .has_value());
    const cy::u64 fingerprint = nav::source_fingerprint(settings, source, 1);
    const cy::u64 identity = nav::mesh_bake_identity(fingerprint, mesh).value();
    cy::Array<cy::u8> bytes(allocator());
    CY_REQUIRE(nav::encode_nav_bake(settings, fingerprint, mesh, bytes).has_value());
    const std::string path = directory + "/" + sample::authored::kProjectName + "/" +
                             cy::game_backend::navigation_sidecar(identity);
    std::filesystem::create_directories(std::filesystem::path(path).parent_path());
    CY_REQUIRE(cy::assets::fs::write_atomic(path.c_str(), bytes.data(), bytes.size()));
    char fields[128] = {};
    (void)std::snprintf(fields, sizeof(fields),
                        "  component 4\n    field 9 1\n    field 10 \"0x%016llx\"\n"
                        "    field 11 \"0x%016llx\"\n",
                        static_cast<unsigned long long>(identity),
                        static_cast<unsigned long long>(fingerprint));
    return fields;
}

[[nodiscard]] std::string grove_text(const std::string& navigation) {
    std::string text = world_text(kTerrainAt + kFrom);
    const std::string_view speed = "  field 5 float \"speed\" \"\"\n";
    text.insert(text.find(speed) + speed.size(), "  field 8 float \"character\" \"\"\n");
    text.insert(text.find("node 0 "),
                "type 4 runtime \"NavigationWorld\"\n  field 9 int \"world\" \"\"\n"
                "  field 10 text \"bake_identity\" \"\"\n"
                "  field 11 text \"source_fingerprint\" \"\"\n");
    text.replace(text.find("\"Mover\""), 7, "\"Seeker\"");
    const std::string place = "\n  component 1\n    field 1 0 0 0 1\n    field 2 ";
    return text + "    field 8 1\n" + R"(node 2 - "test" "Goal")" + place +
           triple(kTerrainAt + kTo) + "\n    field 3 1 1 1\n" + R"(node 3 - "test" "Navigation")" +
           place + "0 0 0\n    field 3 1 1 1\n" + navigation;
}

/// How far `point` is, seen from above, from the outside of the nearest trunk an agent of its
/// height would meet.
[[nodiscard]] f32 clear_of(const TrunkStand& trunks, Vec3 point) {
    f32 nearest = 1000.0F;
    for (const auto& each : trunks.segments) {
        if (each.foot.y > point.y + 1.0F) {
            continue;
        }
        const Vec3 along = each.top - each.foot;
        const Vec3 from = point - each.foot;
        const f32 length = (along.x * along.x) + (along.z * along.z);
        const f32 at =
            length > 0.0F
                ? std::clamp(((from.x * along.x) + (from.z * along.z)) / length, 0.0F, 1.0F)
                : 0.0F;
        nearest = std::min(
            nearest, std::hypot(from.x - (at * along.x), from.z - (at * along.z)) - each.radius);
    }
    return nearest;
}

struct Crossing {
    /// The least there was between the agent's side and a trunk.
    f32 clear = 1000.0F;
    Vec3 end;
    cy::i64 arrived = 0;
    std::string state;
};

[[nodiscard]] Crossing cross_the_grove() {
    AuthoredWorld world(allocator());
    cy::input::InputServer input(allocator());
    CY_REQUIRE(cy::game_backend::start_gameplay_input(input, allocator()).has_value());
    world.ground.region = land();
    world.ground.snapshot = level_ground();
    paint("fir", 5.5F, false, world.ground.snapshot, world.foliage, 2.5F);
    const TrunkStand trunks =
        sample::plants::trunks_of(world.foliage.painted, world.foliage.keys.span());
    CY_REQUIRE(trunks.trees > 8U);
    // Nobody walks straight across it.
    f32 straight = 1000.0F;
    for (u32 step = 0; step <= 280; ++step) {
        const f32 z = kTo.z + (static_cast<f32>(step) * 0.05F);
        straight = std::min(straight, clear_of(trunks, {kFrom.x, kFrom.y, z}));
    }
    CY_REQUIRE(straight < kSeekerRadius);

    const std::string directory = std::string(CY_TEST_BINARY_DIR) + "/authored-grove";
    author(grove_text(baked(world.ground.snapshot, trunks, directory)), world.world);
    const std::unique_ptr<WorldPlay> play = started(world, input, directory);
    Crossing out;
    cy::Nanoseconds now = 0;
    const ser::WorldNode& seeker = world.world.nodes()[1];
    for (u32 tick = 0; tick < 600; ++tick) {
        now += 16'666'667;
        CY_REQUIRE(play->tick(now).has_value());
        CY_REQUIRE(play->game().frame({1.0F / 60.0F, 0.0, false}).has_value());
        out.end = place(*play, seeker) - kTerrainAt;
        out.clear = std::min(out.clear, clear_of(trunks, out.end) - kSeekerRadius);
    }
    const auto arrived = play->game().read_export(seeker.identity, "arrived");
    CY_REQUIRE(arrived.has_value());
    out.arrived = arrived->payload.as_i64;
    out.state = play->state();
    return out;
}

}  // namespace

CY_TEST_CASE("an agent finds its way through a grove and touches no tree, the same way twice") {
    const Crossing once = cross_the_grove();
    CY_CHECK_EQ(once.arrived, 1);
    CY_CHECK_NEAR(once.end.x, kTo.x, 0.5F);
    CY_CHECK_NEAR(once.end.z, kTo.z, 0.5F);
    CY_CHECK_GT(once.clear, 0.03F);
    CY_CHECK_EQ(once.state, cross_the_grove().state);
}

CY_TEST_CASE("a dense forest is baked with a gap for every tree") {
    const terrain::RegionSnapshot ground = level_ground();
    foliage::StoredFoliage forest(allocator());
    paint("fir", 46.0F, false, ground, forest, 1.5F);
    const TrunkStand trunks = sample::plants::trunks_of(forest.painted, forest.keys.span());
    const cy::Aabb half = part({0, 0, 0}, {64, 8, 32});
    const nav::NavBakeSettings settings;
    cy::u32 bare = 0;
    for (const bool with : {false, true}) {
        const Grove grove(ground, with ? trunks : TrunkStand{}, half);
        nav::NavMesh mesh(allocator(), cy::Name::intern("forest"), settings.tile_size);
        const auto begun = std::chrono::steady_clock::now();
        const auto report =
            nav::bake_tiles(allocator(), settings, grove.source,
                            nav::surface_region(grove.source.surfaces), mesh, nullptr);
        const std::chrono::duration<double, std::milli> took =
            std::chrono::steady_clock::now() - begun;
        CY_REQUIRE(report.has_value());
        // Told, not judged: the machine may be doing something else.
        std::printf("64 m by 32 m, %s: %.1f ms, %u cells\n", with ? "forest" : "bare", took.count(),
                    report->totals.spans);
        if (!with) {
            bare = report->totals.spans;
            continue;
        }
        CY_CHECK_LT(report->totals.spans, bare);
        cy::u32 met = 0;
        for (const nav::NavPillar& pillar : grove.pillars) {
            if (pillar.foot.y > kTerrainAt.y + 1.5F || pillar.foot.z > half.max.z) {
                continue;
            }
            ++met;
            Vec3 nearest;
            CY_CHECK_FALSE(mesh.find_nearest({pillar.foot.x, kTerrainAt.y + 1.0F, pillar.foot.z},
                                             {0.3F, 0.5F, 0.3F}, nav::kAllAreas, nearest)
                               .valid());
        }
        CY_CHECK_GT(met, 500U);
    }
}
