// SPDX-License-Identifier: MIT
// integration.authored_trunks — a packaged world's painted trees, played: a character is stopped by
// a trunk, walks past its edge and through a bush, the same way every run, and an erased tree is
// gone the next time the world is played. The game module is the C one of
// integration.authored_play.

#include <cy/core/memory/system_allocator.h>
#include <cy/core/reflect/registry.h>
#include <cy/foliage/painting.h>
#include <cy/game_backend/gameplay_input.h>
#include <cy/scene/serialization/authoring_schema.h>
#include <cy/scene/serialization/worldfile.h>
#include <cy/servers/physics/queries.h>
#include <cy/terrain/region.h>
#include <cy/test/test.h>
#include <cy_reflect_generated_scene.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <utility>

#include "plant_look.h"
#include "world_package.h"
#include "world_play.h"

namespace {

namespace foliage = cy::foliage;
namespace ser = cy::scene::serialization;
namespace terrain = cy::terrain;
using cy::f32;
using cy::u32;
using cy::Vec3;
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
           foliage::StoredFoliage& out) {
    foliage::PaintSpecies species;
    species.id = foliage::species_id(key);
    species.spacing_metres = 6.0F;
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
        terrain::ModifierStack stack(allocator(), terrain::region_layout(land()), 0x29);
        terrain::TerrainGenerator flat;
        flat.base_height = 1.0F;
        flat.octaves = 0;
        stack.set_generator(flat);
        auto ground = terrain::evaluate_region(allocator(), stack, land());
        CY_REQUIRE(ground.has_value());
        world.ground.region = land();
        world.ground.snapshot = std::move(*ground);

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

        CY_REQUIRE(ser::read_world(world_text(root + Vec3{aside, 0.95F, 2.0F}),
                                   "worlds/one.cyworld", world.world)
                       .has_value());
        cy::reflect::TypeRegistry types;
        CY_REQUIRE(cy::reflect::register_scene_types(types).has_value());
        ser::AuthoringSchema schema(allocator());
        CY_REQUIRE(ser::build_authoring_schema(types, schema).has_value());
        CY_REQUIRE(ser::resolve_against(world.world, schema).has_value());

        CY_REQUIRE(cy::game_backend::start_gameplay_input(input, allocator()).has_value());
        cy::input::DeviceDescription description;
        description.kind = cy::input::DeviceKind::Keyboard;
        const auto connected = input.devices().connect(description, 0);
        CY_REQUIRE(connected.has_value());
        keyboard = *connected;
        CY_REQUIRE(input.assign(keyboard, 0, 0).has_value());

        const std::string directory = std::string(CY_TEST_BINARY_DIR) + "/authored-trunks";
        std::filesystem::create_directories(directory);
        std::ofstream(directory + "/module.toml")
            << "name = \"players\"\nentry_symbol = \"cy_module_entry\"\nmin_abi_major = "
            << CY_ABI_MAJOR << "\nmin_abi_minor = 0\n";
        play = std::make_unique<WorldPlay>(allocator(), world, input);
        std::string detail;
        const cy::Status started = play->start(directory, CY_PLAYERS_MODULE, detail);
        CY_TEST_INFO(detail);
        CY_REQUIRE(started.has_value());
        play->record();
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
    [[nodiscard]] Vec3 player() const {
        cy::gameplay::PlaySession& session = play->session();
        return session.tree()
                   ->node(session.entity_for(world.world.nodes()[1].identity))
                   .world_transform()
                   .translation -
               root;
    }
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
