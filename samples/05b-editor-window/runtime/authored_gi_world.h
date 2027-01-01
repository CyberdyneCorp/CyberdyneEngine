// SPDX-License-Identifier: MIT
#pragma once
// An authored world, lit by CyberGI: the `.cyworld` read into the engine's
// `gi_world::IlluminationWorld`, for whoever draws it — the editor's viewport, whose
// `AuthoredIllumination` (gi_runtime.h) adds the debug views and the report, and a packaged game.
//
// The GI is kept in step lazily: a document change marks it stale, and the next frame brings it up
// to date — rebuilt when the geometry changed, applied in place otherwise.
//
// ================================================================================================
// THE AUTHORED NAMES (the document schema the editor's `gi.*` commands write)
// ================================================================================================
//
//   GiSettings  mode, quality, tier (text: the engine's names, lower case), hardware_ray_tracing
//               (bool), budget_ms (float). One per world; absent is the engine's defaults.
//   GiVolume    priority (int), blend_distance, weight (float), sets (int: the
//               `gi::gi_volume_bit` mask), quality, tier (text), probe_density, update_rate,
//               diffuse_intensity, specular_intensity, far_field (float). The box is the node's
//               transform applied to the unit cube about its origin: the translation is its centre
//               and the scale its size, so the transform gizmo places and sizes it.
//   GiObject    class (text: automatic, static, slow-dynamic, fast-dynamic, transient) on a
//               placed object.
//   GiEmission  material (text: the drawn material's reference), mode (text: automatic,
//               cache-only, promote, off).
//
// A MeshRenderer is an object of the GI; one with a RigidBody or a KinematicBody, or whose mesh has
// a skin, moves. Its material is its imported slot 0, else the renderer's material: a cooked
// standard material gives its base colour and emission, anything else the frame's default grey.
//
// ================================================================================================
// WHAT THE PICTURE LEAVES OUT, THE LIGHT LEAVES OUT (`follow`)
// ================================================================================================
//
// A world that plays is lit as it is drawn: the frame's own list of the nodes that its player does
// not see (`AuthoredFrame::hidden_nodes`) is handed to `follow`, and nothing on it reaches the GI:
// no object, no light, no volume, and no number that any of them would have moved. A thing that
// goes out of sight is taken out of the light in the frame that stops drawing it.

#include <cy/core/base/expected.h>
#include <cy/core/memory/allocator.h>
#include <cy/import/mesh.h>
#include <cy/import/model.h>
#include <cy/rendering/gi_world/illumination_world.h>
#include <cy/scene/serialization/worldfile.h>

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "authored_gi.h"

namespace cy::sample::editor_window {

/// Whether `world` has the "Global Illumination" node, in any mode. Reads nothing else of it.
[[nodiscard]] bool names_global_illumination(const scene::serialization::World& world) noexcept;

/// A `GiVolume`'s box, for every one that is shown.
struct GiVolumeBox {
    u64 node = 0;
    Aabb bounds{};
};

/// An object of the world, for whoever names it by something else.
struct NamedObject {
    /// Its row in the world.
    u32 row = 0;
    u64 node = 0;
    /// The number the GI has it under, or 0 while the picture leaves it out.
    u32 instance = 0;
    /// The class it has by its author's word or its size.
    rendering::gi::IlluminationClass klass = rendering::gi::IlluminationClass::Static;
};

class AuthoredGiWorld {
public:
    /// `project` holds the meshes and the cooked materials that the world names.
    AuthoredGiWorld(Allocator& allocator, std::string project) noexcept;
    virtual ~AuthoredGiWorld();

    AuthoredGiWorld(const AuthoredGiWorld&) = delete;
    AuthoredGiWorld& operator=(const AuthoredGiWorld&) = delete;
    AuthoredGiWorld(AuthoredGiWorld&&) = delete;
    AuthoredGiWorld& operator=(AuthoredGiWorld&&) = delete;

    /// The world to light. Borrowed; null closes it.
    void bind(const scene::serialization::World* world) noexcept;
    /// The world changed: the next frame brings the GI up to date.
    void world_changed() noexcept { stale_ = true; }
    /// Read what is slow to read of the world, before there is a picture to light.
    void prepare() noexcept;

    /// The GI, brought up to the world. Null when the world has nothing for it to light.
    [[nodiscard]] rendering::gi_world::IlluminationWorld* lit() noexcept;

    /// Whether the world asks for its frame to be lit by the GI: it holds the "Global
    /// Illumination" settings node, in a mode that admits the dynamic GI into a surface. A world
    /// without the node is drawn as it always was.
    [[nodiscard]] bool lights_frame() noexcept;
    /// One frame of the GI from `eye` — brought up to the document first — and what the device
    /// frame is lit by. False when the world has nothing for the GI to light.
    [[nodiscard]] bool advance(Vec3 eye, AuthoredGi& out) noexcept;
    /// What the device frame would be lit by now, without advancing the GI.
    [[nodiscard]] bool current(AuthoredGi& out) noexcept;
    /// THE WORLD AS IT IS DRAWN NOW, while it plays: what came, went and moved in it does so in the
    /// GI, which is not built again, and the nodes in `hidden` are not in it. `hidden` is what the
    /// frame was told not to draw, identities in ascending order. Before the frame's `advance`.
    /// Returns how many objects moved.
    u32 follow(Span<const u64> hidden) noexcept;
    /// Play stopped: the world is lit as it stands, all of it.
    void end_play() noexcept;
    /// The GI's sky: a uniform dome of `radiance`, the frame's own flat ambient
    /// (`AuthoredFrame::ambient_radiance`), so the GI that replaces the ambient lights an open
    /// surface as the ambient did. Applied to the running GI in place; nothing is rebuilt.
    void set_sky_radiance(Vec3 radiance) noexcept;

    /// Every GI volume's box, from the document.
    [[nodiscard]] Status volumes(std::vector<GiVolumeBox>& out) const noexcept;

    /// Every object of the world as it stands, drawn or left out.
    [[nodiscard]] std::vector<NamedObject> named_objects() const;

    /// The scene `lit()` last read.
    [[nodiscard]] const rendering::gi_world::IlluminationScene& scene() const noexcept {
        return scene_;
    }
    [[nodiscard]] u32 mesh_failures() const noexcept { return mesh_failures_; }

protected:
    /// Over a GI of the caller's making: the editor's, which draws views of it too.
    AuthoredGiWorld(Allocator& allocator, std::string project,
                    std::unique_ptr<rendering::gi_world::IlluminationWorld> gi) noexcept;

    [[nodiscard]] Allocator& allocator() const noexcept { return *allocator_; }
    /// The GI as it is, brought up to nothing.
    [[nodiscard]] rendering::gi_world::IlluminationWorld& held() const noexcept { return *gi_; }

private:
    struct LoadedMesh {
        import::MeshData data;
        /// Its triangles without the sections in the key's bits, which light goes through.
        std::map<u64, std::vector<u32>> solid;
    };
    /// A mesh and a material as the light finds them, or nothing where all of it is see-through.
    struct Solid {
        u32 mesh = 0;
        u32 material = 0;
    };

    /// What a row of the world is to the GI, read once: Play changes where a node is and whether it
    /// is there, and nothing else of it.
    struct Row {
        u64 node = 0;
        std::optional<Solid> solid;
        bool movable = false;
        bool has_class = false;
        rendering::gi::IlluminationClass klass = rendering::gi::IlluminationClass::Static;
        bool light = false;
        /// It has GI settings, a volume or an emitter rule.
        bool rules = false;
    };

    /// Read the whole world again.
    void gather() noexcept;
    void read_row(const scene::serialization::WorldNode& node, Row& out) noexcept;
    /// The scene, of the rows that are drawn.
    [[nodiscard]] Status arrange() noexcept;
    /// The class of a solid row, as the GI would derive it.
    [[nodiscard]] rendering::gi::IlluminationClass class_of(const Row& row,
                                                            const Mat4& matrix) const noexcept;
    void arrange_light(const scene::serialization::WorldNode& node, const Mat4& matrix) noexcept;
    void arrange_rules(const scene::serialization::WorldNode& node, const Mat4& matrix) noexcept;
    [[nodiscard]] LoadedMesh* mesh(const std::string& reference) noexcept;
    [[nodiscard]] std::optional<Solid> solid_part(const scene::serialization::WorldNode& node,
                                                  const std::string& reference,
                                                  const std::string& primary) noexcept;
    [[nodiscard]] u32 material(const std::string& reference) noexcept;
    /// What a cooked material says, read once a gathering, and null where it is not one.
    [[nodiscard]] const import::StandardMaterial* cooked(const std::string& reference) noexcept;
    [[nodiscard]] bool lets_light_by(const std::string& reference) noexcept;

    Allocator* allocator_;
    std::string project_;
    const scene::serialization::World* world_ = nullptr;
    std::unique_ptr<rendering::gi_world::IlluminationWorld> gi_;
    std::map<std::string, std::unique_ptr<LoadedMesh>> meshes_;
    std::map<std::string, u32> mesh_index_;
    std::map<std::string, u32> material_index_;
    std::vector<rendering::gi_world::IlluminationMesh> scene_meshes_;
    /// Theirs, in their own space.
    std::vector<Aabb> mesh_boxes_;
    std::vector<rendering::gi_world::IlluminationMaterial> scene_materials_;
    std::map<std::string, std::optional<import::StandardMaterial>> cooked_;
    std::vector<rendering::gi_world::IlluminationObject> scene_objects_;
    std::vector<rendering::gi::GiLight> scene_lights_;
    std::vector<rendering::gi::GiVolume> scene_volumes_;
    std::vector<rendering::gi_world::IlluminationEmission> scene_emission_;
    rendering::gi_world::IlluminationScene scene_{};
    u32 mesh_failures_ = 0;
    bool stale_ = true;
    std::vector<Row> rows_;
    /// The objects there are, hidden ones too, in one number, and how often it has changed.
    u64 standing_ = 0;
    u64 arrivals_ = 0;
    /// The emitter rules met by the last `arrange`, by their material's name.
    std::vector<std::pair<std::string, rendering::gi::EmitterOverride>> named_emission_;
    /// What the picture leaves out.
    std::vector<u64> hidden_;
    /// Whether the last gather met the world's GI settings node.
    bool has_settings_ = false;
    /// The sky the GI is lit by: the GI's default until the frame names its ambient.
    rendering::gi::SkyTerm sky_{};
};

}  // namespace cy::sample::editor_window
