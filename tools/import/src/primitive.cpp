// The primitive importer: a `.cyprim` through the same steps as every model. M8.a task 2.1.
//
// The argument for every structural decision here is in primitive.h; the shapes themselves are in
// primitive_shape.cpp.

#include <cy/import/model.h>
#include <cy/import/primitive.h>

#include <cstdio>
#include <string>

namespace cy::import {

namespace {

constexpr std::string_view kExtensions[] = {kPrimitiveExtension};
constexpr assets::AssetKind kProduces[] = {assets::AssetKind::Mesh, assets::AssetKind::Prefab};

constexpr std::string_view kCollisionChoices[] = {"none", "convex", "decompose", "triangle"};

// Every one of these is a model importer's option, under the same name and with the same default.
// See the note in primitive.h about what is deliberately absent.
constexpr OptionSpec kPrimitiveOptions[] = {
    {"weld-tolerance",
     OptionType::Float,
     OptionValue::of_float(1.0e-5),
     "How close two positions must be, in metres, to be merged into one vertex. A generated shape "
     "duplicates its seam and its hard edges on purpose, and the weld keeps them apart because "
     "their normals and texture coordinates differ rather than because it is switched off.",
     {},
     0.0,
     1.0},
    {"smoothing-angle",
     OptionType::Float,
     OptionValue::of_float(60.0),
     "The angle in degrees beyond which two faces are a hard edge. A generated shape supplies its "
     "own normals, so this is read only when a later step has to regenerate them.",
     {},
     0.0,
     180.0},
    {"generate-tangents",
     OptionType::Bool,
     OptionValue::of_bool(true),
     "Whether to generate a tangent basis. Needed by every normal-mapped material, and generated "
     "by the same function and in the same convention as an imported mesh's.",
     {},
     0.0,
     0.0},
    {"optimise",
     OptionType::Bool,
     OptionValue::of_bool(true),
     "Whether to reorder triangles for the post-transform vertex cache and for overdraw, and "
     "vertices for fetch locality. Off only to compare against an unoptimised generation.",
     {},
     0.0,
     0.0},
    {"overdraw-threshold",
     OptionType::Float,
     OptionValue::of_float(1.05),
     "How much of the vertex cache's efficiency the overdraw reorder may spend, as a ratio. 1 "
     "forbids any regression and disables the step in practice.",
     {},
     1.0,
     4.0},
    {"generate-lightmap-uvs",
     OptionType::Bool,
     OptionValue::of_bool(false),
     "Whether to unwrap a second texture coordinate set for lightmapping. A floor plane is the "
     "commonest thing anybody lightmaps, so this is the option a project turns on first.",
     {},
     0.0,
     0.0},
    {"lightmap-texel-density",
     OptionType::Float,
     OptionValue::of_float(16.0),
     "Texels per world unit for the generated lightmap atlas.",
     {},
     0.25,
     1024.0},
    {"lightmap-padding",
     OptionType::Int,
     OptionValue::of_int(2),
     "Texels left between charts so a bilinear tap at a chart's edge cannot reach its neighbour.",
     {},
     0.0,
     32.0},
    {"lod-count",
     OptionType::Int,
     OptionValue::of_int(0),
     "How many reduced levels of detail to generate after the full-detail mesh. Zero produces "
     "none, which is the right answer for a box and the wrong one for a 512-segment sphere.",
     {},
     0.0,
     8.0},
    {"lod-ratio",
     OptionType::Float,
     OptionValue::of_float(0.5),
     "The share of the previous level's triangles each level of detail keeps.",
     {},
     0.05,
     0.95},
    {"lod-error-bound",
     OptionType::Float,
     OptionValue::of_float(0.0),
     "Stop simplifying a level before a collapse whose squared error exceeds this, so a mesh that "
     "cannot be reduced safely comes back larger rather than damaged. Zero means no bound.",
     {},
     0.0,
     1.0e6},
    {"collision-suffix",
     OptionType::Text,
     OptionValue::of_text("_collision"),
     "A primitive whose name ends with this becomes a collider and is excluded from rendering — "
     "the same convention, and the same option, a model importer applies to a node's name. Empty "
     "disables it.",
     {},
     0.0,
     0.0},
    {"collision-mode", OptionType::Enumeration, OptionValue::of_enumeration("convex"),
     "What a collision primitive produces: nothing, one convex hull, a bounded set of hulls from a "
     "convex decomposition, or the triangle mesh as it stands.",
     Span<const std::string_view>(kCollisionChoices), 0.0, 0.0},
};

/// Read the schema into the shared options, or say that the schema and this function disagree.
[[nodiscard]] Expected<ModelBuildOptions, Error> read_build_options(
    const ImportRequest& request, const OptionsSchema& schema) noexcept {
    const auto option = [&](std::string_view name) noexcept {
        return request.option(schema, name);
    };
    Expected<OptionValue, Error> weld_tolerance = option("weld-tolerance");
    Expected<OptionValue, Error> smoothing = option("smoothing-angle");
    Expected<OptionValue, Error> tangents = option("generate-tangents");
    Expected<OptionValue, Error> optimise_option = option("optimise");
    Expected<OptionValue, Error> overdraw = option("overdraw-threshold");
    Expected<OptionValue, Error> lightmap = option("generate-lightmap-uvs");
    Expected<OptionValue, Error> density = option("lightmap-texel-density");
    Expected<OptionValue, Error> padding = option("lightmap-padding");
    Expected<OptionValue, Error> lod_count = option("lod-count");
    Expected<OptionValue, Error> lod_ratio = option("lod-ratio");
    Expected<OptionValue, Error> lod_error = option("lod-error-bound");
    Expected<OptionValue, Error> collision_suffix = option("collision-suffix");
    Expected<OptionValue, Error> collision_mode = option("collision-mode");
    if (!weld_tolerance || !smoothing || !tangents || !optimise_option || !overdraw || !lightmap ||
        !density || !padding || !lod_count || !lod_ratio || !lod_error || !collision_suffix ||
        !collision_mode) {
        return fail(ErrorCode::Internal,
                    "the primitive importer's own option schema is inconsistent");
    }

    ModelBuildOptions build;
    build.weld_tolerance = static_cast<f32>(weld_tolerance.value().as_float());
    build.smoothing_angle = static_cast<f32>(smoothing.value().as_float());
    build.generate_tangent_basis = tangents.value().as_bool();
    build.optimise = optimise_option.value().as_bool();
    build.overdraw_threshold = static_cast<f32>(overdraw.value().as_float());
    build.generate_lightmap_uvs = lightmap.value().as_bool();
    build.uv2.texel_density = static_cast<f32>(density.value().as_float());
    build.uv2.padding = static_cast<u32>(padding.value().as_int());
    build.lod_count = lod_count.value().as_int();
    build.lod_ratio = static_cast<f32>(lod_ratio.value().as_float());
    build.lod_error_bound = static_cast<f32>(lod_error.value().as_float());
    build.collision_suffix = collision_suffix.value().as_text();
    build.collision_mode = collision_mode.value().as_text();
    return build;
}

}  // namespace

OptionsSchema primitive_options() noexcept {
    return OptionsSchema(Span<const OptionSpec>(kPrimitiveOptions));
}

ImporterInfo PrimitiveImporter::info() const noexcept {
    ImporterInfo info;
    info.name = "primitive";
    info.version = 1;
    info.extensions = Span<const std::string_view>(kExtensions);
    info.produces = Span<const assets::AssetKind>(kProduces);
    // Steps 1 to 6 and 10, which is the hierarchy set without materials: a `.cyprim` declares no
    // material, so step 9 is one this format cannot express rather than one this importer skipped.
    // Declaring it here is what makes a cache HIT say the same thing a miss does — see the note on
    // `ModelImportStep`.
    info.steps = static_cast<ModelImportStepSet>(kHierarchyModelSteps &
                                                 ~step_bit(ModelImportStep::Materials));
    info.description =
        "Generates a box, sphere, cylinder, plane or capsule from a .cyprim source into a cooked "
        "mesh with levels of detail, a collision proxy from the same naming convention a model "
        "import uses, and the one-node hierarchy the cook step turns into a prefab. Every step "
        "after the shape itself is shared with the glTF and FBX importers, so nothing downstream "
        "can tell a generated mesh from an imported one.";
    return info;
}

OptionsSchema PrimitiveImporter::schema() const noexcept {
    return primitive_options();
}

Status PrimitiveImporter::import(const ImportRequest& request, ImportResult& out) noexcept {
    const OptionsSchema schema = this->schema();
    Expected<ModelBuildOptions, Error> options = read_build_options(request, schema);
    if (!options) {
        return make_unexpected(options.error());
    }
    const ModelBuildOptions& build = options.value();

    // --- 1. Parse. The one step that is this importer's own.
    const std::string_view text(reinterpret_cast<const char*>(request.bytes.data()),
                                request.bytes.size());
    u32 line = 0;
    Expected<PrimitiveSpec, Error> parsed = parse_primitive_source(text, &line);
    if (!parsed) {
        char subject[ImportDiagnostic::kSubjectCapacity] = {};
        (void)std::snprintf(subject, sizeof(subject), "%.*s:%u",
                            static_cast<int>(request.source.view().size()),
                            request.source.view().data(), line);
        return out.report(ImportSeverity::Error, "malformed-primitive", parsed.error().message,
                          subject);
    }
    const PrimitiveSpec& spec = parsed.value();

    MeshData mesh;
    if (Status generated = build_primitive_mesh(spec, mesh); !generated) {
        return out.report(ImportSeverity::Error, "ungeneratable-primitive",
                          generated.error().message, spec.name);
    }

    // --- 2 to 5. `model.h`'s, in `model.h`'s order, with no step of this importer's own between
    // them. This is what "no downstream system can tell it from an import" reduces to in code.
    SubAssetNames names;
    const std::string mesh_name = names.unique("mesh/", spec.name, 0);
    if (Status finished = finish_mesh(mesh, build, out, mesh_name); !finished) {
        return finished;
    }
    if (Status emitted = emit_mesh_with_lods(mesh, mesh_name, build, out); !emitted) {
        return emitted;
    }

    // --- 6. Collision, by the importers' naming convention rather than a parameter of its own.
    ImportedNode node;
    node.name = spec.name;
    node.parent = -1;
    node.mesh = 0;
    const bool collider = !build.collision_suffix.empty() &&
                          ends_with(spec.name, build.collision_suffix) &&
                          build.collision_mode != "none";
    if (collider) {
        node.collision_only = true;
        node.mesh = -1;
        const std::string collider_name = "collision/" + spec.name;
        Expected<usize, Error> emitted = emit_collision(mesh, collider_name, build, out);
        if (!emitted) {
            return make_unexpected(emitted.error());
        }
        if (emitted.value() != 0) {
            node.collision = 0;
        }
    }

    // --- 10. The hierarchy: one node, which is what a one-mesh source file is.
    return emit_prefab(Span<const ImportedNode>(&node, 1), out);
}

}  // namespace cy::import
