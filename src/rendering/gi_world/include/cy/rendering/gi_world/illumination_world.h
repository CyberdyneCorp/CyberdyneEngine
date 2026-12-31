// SPDX-License-Identifier: MIT
#pragma once
// A world of placed meshes as the GI holds it. Issue #35.
//
// Whoever draws a world lit by CyberGI — the editor's viewport and the game that was packaged from
// it — has the same meshes, materials, lights and settings to turn into a `gi::IlluminationSystem`.
// This is the one place that does:
//
//   * GEOMETRY decides a rebuild. Cards (`gi::append_mesh_cards`) over every object's triangles in
//     its material's albedo and emission, and each mesh's own signed distance grid
//     (`gi::MeshDistanceField`, built once per mesh) placed by the object's transform. A movable
//     object is registered `Movable`, so the classification derives its class as a game's would.
//   * EVERYTHING ELSE IS APPLIED IN PLACE through the same calls a game makes through ABI 1.9:
//     `set_runtime_settings`, `set_volumes`, `set_object_class` and `set_emitter_rules`.
//   * A WORLD THAT RUNS IS FOLLOWED (`follow`): what came, what went and what moved is added, taken
//     away and moved in the GI that there is. What is not in the scene it is handed leaves no trace
//     in it, not in a number either: every slot is given out in the order in which things appear.
//     What a running game tuned through that ABI stays, until the scene itself says otherwise.
//
// The editor's `IlluminationPreview` is this with the debug views and the report over it.

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/math/matrix.h>
#include <cy/core/math/shapes.h>
#include <cy/core/math/vec.h>
#include <cy/core/memory/array.h>
#include <cy/rendering/gi/mesh_cards.h>
#include <cy/rendering/gi/system.h>

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace cy::rendering::gi_world {

/// A mesh's triangles in its own space. Borrowed for the duration of `sync`.
struct IlluminationMesh {
    /// The host's name for it, which keys the distance grid cache: the same name is the same mesh.
    std::string key;
    Span<const Vec3> positions;
    Span<const u32> indices;
};

/// A material as the GI reads it: a card's albedo and emission.
struct IlluminationMaterial {
    /// The authored reference, which an emitter rule and the report name it by.
    std::string name;
    Vec3 albedo{0.5F, 0.5F, 0.5F};
    Vec3 emission{0.0F, 0.0F, 0.0F};
    f32 roughness = 0.8F;
};

/// One placed object.
struct IlluminationObject {
    /// The node's engine identity: the object's GI id, and the name the report gives it.
    u64 node = 0;
    u32 mesh = 0;
    u32 material = 0;
    Mat4 transform = Mat4::identity();
    bool movable = false;
    /// The class an author set, or none: derived from mobility and size.
    bool has_class = false;
    gi::IlluminationClass klass = gi::IlluminationClass::Static;
};

/// A material's emitter rule, by its index in `IlluminationScene::materials`.
struct IlluminationEmission {
    u32 material = 0;
    gi::EmitterOverride mode = gi::EmitterOverride::Automatic;
};

/// What the host read from the authored world.
struct IlluminationScene {
    Span<const IlluminationMesh> meshes;
    Span<const IlluminationMaterial> materials;
    Span<const IlluminationObject> objects;
    Span<const gi::GiLight> lights;
    Span<const gi::GiVolume> volumes;
    Span<const IlluminationEmission> emission;
    gi::GiRuntimeSettings settings{};
    gi::SkyTerm sky{};
};

/// The GI object id a node's object is registered under: its identity without the GI's own cell
/// tag bit. What a game binding (`game_backend::IlluminationAdapter::bind_object`) names it by.
[[nodiscard]] u64 illumination_object_id(u64 node) noexcept;

/// A world lit by CyberGI: synced from its description, rebuilt only when its geometry changed.
class IlluminationWorld {
public:
    explicit IlluminationWorld(Allocator& allocator) noexcept;
    virtual ~IlluminationWorld();

    IlluminationWorld(const IlluminationWorld&) = delete;
    IlluminationWorld& operator=(const IlluminationWorld&) = delete;
    IlluminationWorld(IlluminationWorld&&) = delete;
    IlluminationWorld& operator=(IlluminationWorld&&) = delete;

    /// Bring the GI to `scene`: rebuilt when its geometry, materials or lights changed, otherwise
    /// the settings, volumes, classes and emitter rules applied in place. Converges a rebuilt GI
    /// before returning, so the first view of it is settled.
    [[nodiscard]] Status sync(const IlluminationScene& scene) noexcept;

    /// Bring the GI to `scene`, the world that `sync` was given or its successor, as it runs:
    /// objects and lights are added, removed and moved in place. The meshes and materials are those
    /// `sync` saw, in their order, with any new ones behind them. An object that moves is movable
    /// from then on. Built as `sync` builds it when there is no GI yet.
    ///
    /// Of the settings, classes and emitter rules only what the scene changed is applied: the rest
    /// is as `sync` left it or as a game has set it since. `sync` puts all of them back.
    ///
    /// HOW FAR LIGHT GOES IS MEASURED ON THE WORLD THERE IS. One that has come to want a quarter
    /// more than it was built for is built again, as `sync` would (`rebuilds`), so that a world of
    /// which little was seen at first is not lit by short rays for good. The run-time settings go
    /// over to it; volumes and rules that a game placed are its owner's to place again.
    [[nodiscard]] Status follow(const IlluminationScene& scene) noexcept;

    /// Read what is slow to read of the scene's meshes, so that one of their objects appearing
    /// costs its frame little. Changes nothing that is lit.
    [[nodiscard]] Status prepare(const IlluminationScene& scene) noexcept;

    /// `frames` frames of the GI from `eye`.
    void update(Vec3 eye, u32 frames) noexcept;

    /// Whether a scene has been synced at all.
    [[nodiscard]] bool ready() const noexcept { return ready_; }
    [[nodiscard]] u64 rebuilds() const noexcept { return rebuilds_; }
    /// The system's clock: the frame its last update ran, which its caches' ages count from.
    [[nodiscard]] u64 frame() const noexcept { return frame_; }
    /// The bounds of every object there has been since the last rebuild.
    [[nodiscard]] const Aabb& bounds() const noexcept { return bounds_; }
    /// The objects the GI holds, in `IlluminationScene::objects` order after a rebuild and then in
    /// the order they appeared, with 0 for one that went: object `index` carries
    /// `Surfel::instance_id` `index + 1` and the GI object id `illumination_object_id(node)`. An
    /// object that comes back is a new entry, so the list grows, by some hundred bytes each time,
    /// until the next rebuild.
    [[nodiscard]] Span<const u64> object_nodes() const noexcept {
        return {object_nodes_.data(), object_nodes_.size()};
    }
    /// The `Surfel::instance_id` of a node's object, or 0 for one the GI does not hold.
    [[nodiscard]] u32 instance_of(u64 node) const noexcept;
    /// The materials by name, in `IlluminationScene::materials` order: material `index` carries
    /// `Surfel::material_id` `index + 1`.
    [[nodiscard]] Span<const std::string> material_names() const noexcept {
        return {material_names_.data(), material_names_.size()};
    }
    [[nodiscard]] u64 applications() const noexcept { return applications_; }
    /// Moves when `object_nodes` or `material_names` does.
    [[nodiscard]] u64 roster() const noexcept { return roster_; }
    /// How many objects the last `follow` moved.
    [[nodiscard]] u32 moved() const noexcept { return moved_; }
    [[nodiscard]] gi::IlluminationSystem& system() noexcept { return *system_; }
    [[nodiscard]] const gi::IlluminationSystem& system() const noexcept { return *system_; }

protected:
    /// Called with each scene that is about to be built, before anything of the last one is gone.
    [[nodiscard]] virtual Status rebuilding(const IlluminationScene& scene) noexcept;

    [[nodiscard]] Allocator& allocator() const noexcept { return *allocator_; }
    [[nodiscard]] Span<const gi::GiLight> lights() const noexcept {
        return {lights_.data(), lights_.size()};
    }

private:
    struct Fields;
    /// An object as the GI last took it, at the slot its `instance_id` names.
    struct Placed {
        Mat4 transform = Mat4::identity();
        u32 mesh = 0;
        u32 material = 0;
        bool movable = false;
        /// The class the scene last gave it.
        bool has_class = false;
        gi::IlluminationClass klass = gi::IlluminationClass::Static;
        /// The `follow` that last found it in the scene.
        u64 seen = 0;
    };

    /// Built anew, for a world as large as `bounds`.
    [[nodiscard]] Status rebuild(const IlluminationScene& scene, const Aabb& bounds,
                                 u64 digest) noexcept;
    [[nodiscard]] Status build(const IlluminationScene& scene, const Aabb& bounds) noexcept;
    [[nodiscard]] Status grow(const IlluminationScene& scene) noexcept;
    /// All that the scene says of its settings, sky, volumes, classes and rules.
    [[nodiscard]] Status apply(const IlluminationScene& scene) noexcept;
    /// What the scene says otherwise than it did.
    [[nodiscard]] Status apply_changes(const IlluminationScene& scene) noexcept;
    [[nodiscard]] Status apply_surroundings(const IlluminationScene& scene) noexcept;
    [[nodiscard]] Status apply_rules(const IlluminationScene& scene, bool over_the_game) noexcept;
    [[nodiscard]] static Status check(const IlluminationScene& scene) noexcept;
    [[nodiscard]] Expected<gi::MeshDistanceField*, Error> field_of(
        const IlluminationMesh& mesh) noexcept;
    [[nodiscard]] Expected<std::vector<gi::Surfel>*, Error> cards_of(const IlluminationMesh& mesh,
                                                                     f32 spacing) noexcept;
    /// The GI's own numbers for a mesh and a material of the scene, given out at their first use.
    [[nodiscard]] Expected<u32, Error> geometry_of(const IlluminationScene& scene,
                                                   u32 mesh) noexcept;
    [[nodiscard]] u32 material_of(const IlluminationScene& scene, u32 material) noexcept;
    [[nodiscard]] Status add_object(const IlluminationScene& scene,
                                    const IlluminationObject& object) noexcept;
    void remove_object(u32 slot) noexcept;
    /// The scene's objects and lights.
    [[nodiscard]] Status follow_scene(const IlluminationScene& scene) noexcept;
    [[nodiscard]] Status follow_class(Placed& placed, const IlluminationObject& object) noexcept;
    [[nodiscard]] Status follow_object(const IlluminationScene& scene,
                                       const IlluminationObject& object) noexcept;
    void follow_lights(Span<const gi::GiLight> lights) noexcept;

    Allocator* allocator_;
    std::unique_ptr<gi::IlluminationSystem> system_;
    std::unique_ptr<Fields> fields_;
    std::vector<gi::GiLight> lights_;
    std::vector<std::string> material_names_;
    std::vector<u64> object_nodes_;
    std::vector<Placed> placed_;
    /// The slots of the objects there are, in the order they appeared.
    std::vector<u32> standing_;
    std::unordered_map<u64, u32> slot_of_;
    /// `geometry_of` and `material_of` by the scene's own index, or 0 before the first use.
    std::vector<u32> geometries_;
    std::vector<u32> materials_;
    u32 geometry_count_ = 0;
    u64 geometry_digest_ = 0;
    u64 follows_ = 0;
    u64 roster_ = 0;
    u32 moved_ = 0;
    u64 frame_ = 0;
    u64 rebuilds_ = 0;
    u64 applications_ = 0;
    Aabb bounds_{};
    /// The settings and the emitter rules that the scene last gave.
    gi::GiRuntimeSettings settings_{};
    std::vector<gi::EmitterRule> rules_;
    bool ready_ = false;
};

}  // namespace cy::rendering::gi_world
