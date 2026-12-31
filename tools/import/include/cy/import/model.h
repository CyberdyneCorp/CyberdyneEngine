#ifndef CY_IMPORT_MODEL_H
#define CY_IMPORT_MODEL_H
// The half of a model import that does not depend on the source FORMAT. M6 task 8.1.
//
// `asset-import-pipeline` — "Model import" fixes ten steps in a defined order, and only the first
// of them is about the file on disk. Steps 2 to 6 and 10 — build meshes split by material, generate
// what is missing, optimise, generate the level-of-detail chain, generate collision by the naming
// convention, and produce the hierarchy — are the same work whether the bytes arrived as glTF, as
// FBX or, later, as USD.
//
// ================================================================================================
// WHY THIS FILE EXISTS, AND WHAT WOULD HAVE HAPPENED WITHOUT IT
// ================================================================================================
//
// At M5 there was one model importer, so its post-processing lived inside it. M6 adds a second, and
// the alternative to this file is six hundred lines of welding, tangent generation, chain
// simplification and collision derivation copied into `fbx.cpp` — where it would drift. The failure
// that follows is specific and expensive: the same mesh imported from a glTF and from an FBX would
// weld to different vertex counts, and a project that re-exported one model in the other format
// would find every downstream `AssetId` rebound and every cooked artefact different.
//
// So the format-specific half of an importer is: parse, convert to the engine's conventions, and
// hand `MeshData` and a node list to the functions below. `gltf.cpp` and `fbx.cpp` both do exactly
// that, and the ORDER of the steps is fixed here rather than in either of them.

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/values/asset_id.h>
#include <cy/import/gltf.h>
#include <cy/import/importer.h>
#include <cy/import/mesh.h>

#include <string>
#include <string_view>
#include <vector>

namespace cy::import {

/// What a model importer's shared steps are configured by.
///
/// Every field is the value of a declared option — the two importers' schemas both carry them under
/// the same names, deliberately, so that a project that switches a model from FBX to glTF keeps its
/// import settings. A field here that no schema declares would be a setting that changes the output
/// and cannot reach the derivation key, which `options.h` calls the one defect a cook cache cannot
/// survive.
struct ModelBuildOptions {
    f32 weld_tolerance = 1.0e-5f;
    f32 smoothing_angle = 60.0f;
    bool generate_tangent_basis = true;
    bool optimise = true;
    /// The overdraw budget, as the share of the vertex-cache miss ratio the reorder may give up.
    /// 1.0 forbids any regression, which in practice disables the step.
    f32 overdraw_threshold = 1.05f;
    /// Whether to generate the lightmap coordinate set. Off by default because it costs an unwrap
    /// per mesh, and a project that bakes no lightmaps should not pay for one.
    bool generate_lightmap_uvs = false;
    Uv2Options uv2;
    i64 lod_count = 0;
    f32 lod_ratio = 0.5f;
    f32 lod_error_bound = 0.0f;
    std::string_view collision_suffix = "_collision";
    /// One of "none", "convex", "decompose" or "triangle".
    std::string_view collision_mode = "convex";
};

/// Names that are unique within one import.
///
/// A sub-asset's name is what its `AssetId` is bound to across re-imports, so two nodes called
/// "Cube" must not produce one name — the second would take the first's id and the first would be
/// re-minted on the next import.
class SubAssetNames {
public:
    /// A name of the form `<prefix><name>`, suffixed with `.1`, `.2`, … until it is unused. An
    /// empty `name` becomes `unnamed-<fallback_index>`, which is stable because the index is the
    /// source's own ordering of the thing that has no name.
    [[nodiscard]] std::string unique(std::string_view prefix, std::string_view name,
                                     usize fallback_index);

private:
    std::vector<std::string> taken_;
};

/// True when `text` ends with `suffix`. The collision naming convention's whole test.
[[nodiscard]] bool ends_with(std::string_view text, std::string_view suffix) noexcept;

/// Steps 3, 2 and 4, in the order `asset-import-pipeline` fixes: generate the normals the source
/// did not supply, weld within the tolerances, generate the tangent basis, then optimise for the
/// post-transform vertex cache, for overdraw and for vertex fetch — and, when it is asked for,
/// unwrap the lightmap coordinate set.
///
/// THE UNWRAP RUNS BEFORE THE OPTIMISERS AND AFTER THE WELD, which is the only order that works:
/// unwrapping splits vertices, so a fetch order computed before it would be discarded; and welding
/// after it would merge the split the unwrap just made.
///
/// Diagnostics about the mesh go to `out` under `subject`; a returned error is about the machine.
[[nodiscard]] Status finish_mesh(MeshData& mesh, const ModelBuildOptions& options,
                                 ImportResult& out, std::string_view subject) noexcept;

/// Step 5: emit the mesh as a cooked sub-asset, followed by its level-of-detail chain.
///
/// Each level is simplified from the level above it rather than from the full-detail mesh, so a
/// chain of 0.5 ratios halves, quarters and eighths. `name` is the mesh's stable sub-asset name;
/// the levels take `<name>/lod<n>`.
///
/// `primary` marks the full-detail mesh as the sub-asset the SOURCE resolves to, and is what a
/// format with no prefab has instead. A level of detail is never primary. It defaults to false
/// because the two importers that produce a hierarchy nominate their prefab and not a mesh; the
/// OBJ importer, which reaches no step 10, passes true for its first render mesh. M8.a task 3.2.
[[nodiscard]] Status emit_mesh_with_lods(const MeshData& mesh, std::string_view name,
                                         const ModelBuildOptions& options, ImportResult& out,
                                         bool primary = false) noexcept;

/// Step 6: emit the collision representation of one node, derived from the SOURCE mesh.
///
/// "WHEN a 50-million-triangle asset is cooked THEN its collision representation SHALL be generated
/// from the source mesh to its own budget, and SHALL NOT derive from the render clusters." So this
/// takes the mesh as it was built, never a level of detail, and it is the caller's job to pass the
/// former.
///
/// `collision-mode` decides the shape: `convex` is one hull, `decompose` is a bounded set of hulls
/// emitted as `<name>/part<n>`, and `triangle` keeps the topology with every render attribute
/// stripped. Returns how many sub-assets were emitted, which is zero when the mode is `none`.
[[nodiscard]] Expected<usize, Error> emit_collision(const MeshData& source, std::string_view name,
                                                    const ModelBuildOptions& options,
                                                    ImportResult& out) noexcept;

// --- The standard material record ---------------------------------------------------------------

/// The cooked material payload's format version. Moved when the layout changes.
inline constexpr u32 kCookedMaterialVersion = 4;

/// The standard material's parameters, as every model importer writes them.
///
/// `asset-import-pipeline` — "Import materials, mapping source parameters to the standard
/// material". WHICH standard material is the point: glTF's metallic-roughness and FBX's PBR maps
/// are two spellings of one model, and if each importer wrote its own record the same asset
/// re-exported from one format to the other would cook to different bytes and rebind every
/// downstream reference. So the record is here, both importers fill it, and one function writes it.
///
/// A texture sub-asset is named while importing and receives its stable id when the import is
/// published. The cooked material carries that id so the runtime never searches source paths.
/// How a map is read outside 0 to 1, along one axis.
enum class TextureWrap : u8 { Repeat = 0, Clamp = 1, Mirror = 2 };

/// The maps a standard material may have, in the order its record keeps them.
enum class StandardMap : u8 {
    /// sRGB, with a cut-out in its alpha.
    BaseColor = 0,
    /// Tangent space, green up.
    Normal = 1,
    /// Occlusion in red, roughness in green, metallic in blue.
    OcclusionRoughnessMetallic = 2,
    /// sRGB.
    Emissive = 3,
};
constexpr usize kStandardMapCount = 4;

/// One map: the cooked texture, and how it wraps.
struct StandardMapLink {
    AssetId texture;
    /// Import-time link to a sub-asset in the same source. Kept in the cached payload so publishing
    /// can resolve it after stable ids are bound; the runtime uses `texture` instead.
    std::string name;
    TextureWrap wrap[2] = {TextureWrap::Repeat, TextureWrap::Repeat};

    [[nodiscard]] bool repeats() const noexcept {
        return wrap[0] == TextureWrap::Repeat && wrap[1] == TextureWrap::Repeat;
    }
};

struct StandardMaterial {
    f32 base_colour[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    f32 metallic = 1.0f;
    f32 roughness = 1.0f;
    f32 emissive[3] = {0.0f, 0.0f, 0.0f};
    /// 0 opaque, 1 masked against `alpha_cutoff`, 2 blended.
    u32 alpha_mode = 0;
    f32 alpha_cutoff = 0.5f;
    bool double_sided = false;
    /// How much of the light that a thin sheet of it does not reflect goes through, tinted by the
    /// base colour: 0 none, 1 clear glass. Unless `alpha_mode` is 2, the base colour texture's
    /// alpha is how much of this each place has.
    f32 transmission = 0.0f;
    /// Set by `read_cooked_material` for a record that asks for see-through. A blended material
    /// cooked before there was such a thing was drawn solid, and is until it is imported again.
    bool see_through = false;
    StandardMapLink maps[kStandardMapCount];

    [[nodiscard]] StandardMapLink& map(StandardMap which) noexcept {
        return maps[static_cast<usize>(which)];
    }
    [[nodiscard]] const StandardMapLink& map(StandardMap which) const noexcept {
        return maps[static_cast<usize>(which)];
    }
};

/// Write the record, little-endian, as a pure function of the parameters.
[[nodiscard]] Status write_cooked_material(const StandardMaterial& material,
                                           Array<u8>& out) noexcept;

/// Read one back. For the tests, and for a tool that inspects a package.
[[nodiscard]] Status read_cooked_material(Span<const u8> payload, StandardMaterial& out) noexcept;

/// Step 10: write the node table as the cooked scene graph, and add it as the import's PRIMARY
/// sub-asset. Every model import ends with this call.
[[nodiscard]] Status emit_prefab(Span<const ImportedNode> nodes, ImportResult& out) noexcept;

}  // namespace cy::import

#endif  // CY_IMPORT_MODEL_H
