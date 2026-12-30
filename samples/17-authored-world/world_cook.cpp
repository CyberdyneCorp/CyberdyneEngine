// SPDX-License-Identifier: MIT
#include "world_cook.h"

#include <cy/core/assets/cooked.h>
#include <cy/core/assets/file.h>
#include <cy/core/assets/hash.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/core/serialize/record.h>
#include <cy/editor/foliage_service.h>
#include <cy/editor/terrain_service.h>
#include <cy/game_backend/authored_play.h>
#include <cy/import/model.h>
#include <cy/import/project_input.h>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <system_error>

#include "authored_components.h"
#include "ground_cook.h"
#include "ground_images.h"
#include "look_cook.h"
#include "material_cook.h"
#include "plant_set.h"
#include "plant_trunks.h"
#include "presence_cook.h"
#include "shared_workers.h"
#include "sound_cook.h"
#include "world_navigation.h"
#include "world_package.h"

namespace sample::authored {
namespace {

using cy::Array;
using cy::ErrorCode;
using cy::Span;
using cy::Status;
using cy::u32;
using cy::u8;
namespace assets = cy::assets;
namespace editor = cy::editor;
namespace files = std::filesystem;
namespace viewport = cy::sample::editor_window;
namespace ser = cy::scene::serialization;

/// "CYGX", and the layout `cy-editor-services/src/world_export.rs` writes.
constexpr u32 kExportMagic = 0x5847'5943;
constexpr u32 kExportVersion = 1;

constexpr std::string_view kGroundScheme = "engine:ground/";
constexpr const char* kGroundFolder = "content/terrain/textures/";

[[nodiscard]] cy::Allocator& scratch() noexcept {
    return cy::system_allocator(cy::MemoryDomain::Assets);
}

[[nodiscard]] Span<const u8> bytes_of(std::string_view text) noexcept {
    return {reinterpret_cast<const u8*>(text.data()), text.size()};
}

[[nodiscard]] std::string_view view_of(Span<const u8> bytes) noexcept {
    return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

/// Collects the files a world is drawn from, each copied below the output once.
class Carrier {
public:
    Carrier(const CookRequest& request, std::string& detail) noexcept
        : request_(&request), detail_(&detail) {}

    [[nodiscard]] Status carry(const files::path& from, const std::string& to) {
        if (!carried_.insert(to).second) {
            return cy::ok();
        }
        if (!stays_inside(to)) {
            *detail_ = to;
            return cy::fail(ErrorCode::InvalidArgument, "a file outside the project");
        }
        const files::path target = files::path(request_->out) / to;
        std::error_code failed;
        files::create_directories(target.parent_path(), failed);
        if (!failed) {
            files::copy_file(from, target, failed);
        }
        if (failed) {
            *detail_ = from.string();
            return cy::fail(ErrorCode::NotFound, "a file the world is drawn from is not there");
        }
        return cy::ok();
    }

    /// An image set of the engine's or the project's, compressed here because a game carries no
    /// encoder: a colour and the two companions it may have, as one record in the colour's place.
    [[nodiscard]] Status carry_ground_image(const files::path& root, const std::string& prefix,
                                            const std::string& image, bool grain = false) {
        const std::string to = prefix + image + std::string(viewport::kCookedGroundSuffix);
        if (carried_.contains(to)) {
            return cy::ok();
        }
        if (!stays_inside(to)) {
            *detail_ = to;
            return cy::fail(ErrorCode::InvalidArgument, "a file outside the project");
        }
        if (workers_ == nullptr) {
            auto started = viewport::shared_workers();
            if (!started) {
                return cy::make_unexpected(started.error());
            }
            workers_ = std::move(*started);
        }
        const viewport::GroundRequest wanted{
            .path = (root / image).string(), .grain = grain, .blocks = request_->compress_ground};
        Array<u8> record(scratch());
        if (Status made = cook_ground(*workers_, wanted, request_->kept_ground, record); !made) {
            *detail_ = wanted.path;
            return made;
        }
        return store(to, record.span());
    }

    /// A cooked asset of the project, by its reference.
    [[nodiscard]] Status carry_cooked(const std::string& reference) {
        const std::string path = cooked_path(reference);
        return carry(files::path(request_->project) / path, std::string(kProjectName) + "/" + path);
    }

    /// A cooked material and its textures. Two models that hold the same image have a texture of
    /// their own each; the game gets the first, and the materials that name it.
    [[nodiscard]] Status carry_material(const std::string& reference) {
        if (!materials_.insert(reference).second) {
            return cy::ok();
        }
        const std::string path = cooked_path(reference);
        Array<u8> cooked(scratch());
        if (Status read = read_cooked(path, cooked); !read) {
            return read;
        }
        const auto header = assets::read_cooked_header(cooked.data(), cooked.size());
        const auto payload = assets::read_cooked_payload(cooked.data(), cooked.size(), true);
        cy::import::StandardMaterial material;
        if (!header || !payload || !cy::import::read_cooked_material(*payload, material)) {
            *detail_ = path;
            return cy::fail(ErrorCode::InvalidArgument, "not a cooked material");
        }
        bool renamed = false;
        for (cy::import::StandardMapLink& map : material.maps) {
            if (map.texture.is_nil()) {
                continue;
            }
            const auto held = carry_texture(map.texture);
            if (!held) {
                return cy::make_unexpected(held.error());
            }
            renamed = renamed || *held != map.texture;
            map.texture = *held;
        }
        if (!renamed) {
            return carry_cooked(reference);
        }
        Array<u8> record(scratch());
        Array<u8> written(scratch());
        Status made = cy::import::write_cooked_material(material, record);
        made =
            made ? assets::write_cooked_asset(header->kind, header->variant, record.span(), written)
                 : made;
        return made ? store(std::string(kProjectName) + "/" + path, written.span()) : made;
    }

    /// `why`, said of the file `name`.
    [[nodiscard]] Status refuse(const std::string& name, Status why) {
        *detail_ = name;
        return why;
    }

    /// A file the cook made, below the output.
    [[nodiscard]] Status store(const std::string& to, Span<const u8> bytes) {
        carried_.insert(to);
        const files::path target = files::path(request_->out) / to;
        std::error_code failed;
        files::create_directories(target.parent_path(), failed);
        if (std::ofstream(target, std::ios::binary) << view_of(bytes)) {
            return cy::ok();
        }
        *detail_ = to;
        return cy::fail(ErrorCode::Io, "the file could not be written");
    }

    [[nodiscard]] u32 surfaces_read() const noexcept { return surfaces_read_; }
    [[nodiscard]] std::vector<std::string> carried() const {
        return {carried_.begin(), carried_.end()};
    }

private:
    [[nodiscard]] static std::string cooked_path(const std::string& reference) {
        return ".cy/cooked/" + reference + ".cyasset";
    }

    [[nodiscard]] Status read_cooked(const std::string& path, Array<u8>& out) {
        if (!stays_inside(path)) {
            *detail_ = path;
            return cy::fail(ErrorCode::InvalidArgument, "a file outside the project");
        }
        ++surfaces_read_;
        const Status read = assets::fs::read_whole((request_->project + "/" + path).c_str(), out);
        if (!read) {
            *detail_ = path;
        }
        return read;
    }

    /// The texture the package has for `identity`: itself, or one of the same bytes before it.
    [[nodiscard]] cy::Expected<cy::AssetId, cy::Error> carry_texture(cy::AssetId identity) {
        if (const auto known = held_as_.find(identity); known != held_as_.end()) {
            return known->second;
        }
        char reference[cy::AssetId::kTextLength + 1] = {};
        (void)identity.format(reference);
        Array<u8> cooked(scratch());
        if (Status read = read_cooked(cooked_path(reference), cooked); !read) {
            return cy::make_unexpected(read.error());
        }
        const auto [held, first] =
            textures_.emplace(assets::content_hash(cooked.data(), cooked.size()), identity);
        if (first) {
            if (Status carried = carry_cooked(reference); !carried) {
                return cy::make_unexpected(carried.error());
            }
        }
        held_as_.emplace(identity, held->second);
        return held->second;
    }

    const CookRequest* request_;
    std::string* detail_;
    std::set<std::string> carried_;
    std::set<std::string> materials_;
    u32 surfaces_read_ = 0;
    /// The texture that stands for each in the package.
    std::map<cy::AssetId, cy::AssetId> held_as_;
    /// The materials' textures, by their bytes.
    std::map<assets::ContentHash, cy::AssetId> textures_;
    /// Compresses the ground's images. Asked for by the first.
    std::shared_ptr<cy::jobs::JobSystem> workers_;
};

[[nodiscard]] std::string text_field(const ser::World& world, const ser::WorldNode& node,
                                     std::string_view type, std::string_view field) {
    const ser::WorldValue* value =
        cy::sample::editor_window::ComponentReader(world, node, type).value(field);
    if (value == nullptr || value->kind != ser::WorldValueKind::Text) {
        return {};
    }
    const Span<const u8> bytes = world.blob(*value);
    return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

[[nodiscard]] Status carry_ground(const CookRequest& request, const std::string& material,
                                  Carrier& out) {
    if (material.starts_with(kGroundScheme)) {
        return out.carry_ground_image(
            request.engine, "",
            kGroundFolder + material.substr(kGroundScheme.size()) + "_albedo.png");
    }
    if (material.ends_with(".png")) {
        return out.carry_ground_image(request.project, std::string(kProjectName) + "/", material);
    }
    return material.empty() || is_graph(material) ? cy::ok() : out.carry_material(material);
}

[[nodiscard]] Status carry_looks(const CookRequest& request, const std::string& look,
                                 Carrier& out) {
    std::vector<std::string> looks;
    if (Status checked = files_of_look(request.project, look, looks); !checked) {
        return out.refuse(look, checked);
    }
    for (const std::string& each : looks) {
        if (Status carried = out.carry(files::path(request.project) / each,
                                       std::string(kProjectName) + "/" + each);
            !carried) {
            return carried;
        }
    }
    return cy::ok();
}

[[nodiscard]] Status carry_object(const CookRequest& request, const ser::World& world,
                                  const ser::WorldNode& node, Carrier& out) {
    const std::string mesh = text_field(world, node, "MeshRenderer", "mesh");
    if (!mesh.empty()) {
        const Status carried = mesh.ends_with(".cyprim")
                                   ? out.carry(files::path(request.project) / mesh,
                                               std::string(kProjectName) + "/" + mesh)
                                   : out.carry_cooked(mesh);
        if (!carried) {
            return carried;
        }
    }
    if (const std::string image = text_field(world, node, "Decal", "image"); !image.empty()) {
        if (Status carried = out.carry_cooked(image); !carried) {
            return carried;
        }
    }
    if (Status carried =
            carry_looks(request, text_field(world, node, "ColourGrading", "look"), out);
        !carried) {
        return carried;
    }
    std::vector<std::string> materials = {text_field(world, node, "MeshRenderer", "material")};
    for (const ser::WorldComponent& component : node.components()) {
        const ser::WorldTypeDecl* type = world.type(component.file_type);
        if (type == nullptr || world.text(type->name) != "ImportedMaterialSlots") {
            continue;
        }
        for (const ser::WorldFieldDecl& field : type->fields()) {
            materials.push_back(
                text_field(world, node, "ImportedMaterialSlots", world.text(field.name)));
        }
    }
    for (const std::string& material : materials) {
        if (material.empty() || is_graph(material)) {
            continue;
        }
        if (Status carried = out.carry_material(material); !carried) {
            return carried;
        }
    }
    for (const auto& [type, field] :
         {std::pair{"TerrainAuthoring", "ground"}, std::pair{"TerrainMaterialLayer", "material"}}) {
        if (Status carried = carry_ground(request, text_field(world, node, type, field), out);
            !carried) {
            return carried;
        }
    }
    return cy::ok();
}

[[nodiscard]] Status carry_world(const CookRequest& request, const ser::World& world, Carrier& out,
                                 std::string& detail) {
    for (const ser::WorldNode& node : world.nodes()) {
        if (!node.live) {
            continue;
        }
        if (Status carried = carry_object(request, world, node, out); !carried) {
            const std::string name(world.text(node.name));
            const std::string within = detail;
            detail = "'";
            detail.append(name).append("'").append(within.empty() ? "" : ", ").append(within);
            return carried;
        }
    }
    // What the viewport varies a plain colour's ground by. The constant begins with a slash, as the
    // viewport joins it to a root.
    if (Status carried =
            out.carry_ground_image(request.engine, "", viewport::kGrainImage + 1, true);
        !carried) {
        return carried;
    }
    const std::string materials = std::string(kGroundFolder) + "materials.txt";
    return out.carry(files::path(request.engine) / materials, materials);
}

[[nodiscard]] Status carry_sounds(const CookRequest& request, const ser::World& world, Carrier& out,
                                  std::string& detail) {
    std::vector<std::string> sounds;
    if (Status checked = sounds_of(world, request.project, sounds, detail); !checked) {
        return checked;
    }
    for (const std::string& each : sounds) {
        if (Status carried = out.carry(files::path(request.project) / each,
                                       std::string(kProjectName) + "/" + each);
            !carried) {
            return carried;
        }
    }
    return cy::ok();
}

[[nodiscard]] Status carry_navigation(const CookRequest& request, const ser::World& world,
                                      const editor::TerrainPreview& terrain,
                                      const editor::FoliagePreview& foliage, Carrier& out,
                                      std::string& detail) {
    std::vector<std::string> baked;
    Status carried = baked_navigation(request.project, world, terrain, foliage,
                                      sample::plants::trunks_of(foliage.painted(), foliage.keys()),
                                      baked, detail);
    for (const std::string& file : baked) {
        carried = carried ? out.carry(files::path(request.project) / file,
                                      std::string(kProjectName) + "/" + file)
                          : carried;
    }
    return carried;
}

/// The world's graphs, their shaders and the images they sample.
[[nodiscard]] Status carry_graphs(const CookedGraphs& graphs, Carrier& out, std::string& detail) {
    const std::string project = std::string(kProjectName) + "/";
    for (const CookedGraph& graph : graphs.graphs) {
        if (Status stored = out.store(project + graph.reference, bytes_of(graph.text)); !stored) {
            return stored;
        }
        for (const std::string& image : graph.images) {
            if (Status carried = out.carry_cooked(image); !carried) {
                detail.insert(0, named_use(graph.object, graph.reference).append(", "));
                return carried;
            }
        }
    }
    for (const StoredShaders& shaders : graphs.shaders) {
        if (Status stored = out.store(project + shaders.path, bytes_of(shaders.bytes)); !stored) {
            return stored;
        }
    }
    return cy::ok();
}

struct CookedPresence {
    CookedRigs rigs;
    std::vector<StoredEffect> effects;
};

[[nodiscard]] Status cook_presence(const CookRequest& request, const ser::World& world,
                                   CookedPresence& out, CookReport& report, std::string& detail) {
    if (Status checked = check_rigs(request.project, world, out.rigs, detail); !checked) {
        return checked;
    }
    if (Status compiled = compile_effects(request.project, world, out.effects, detail); !compiled) {
        return compiled;
    }
    report.rigs = out.rigs.count;
    report.effects = static_cast<u32>(out.effects.size());
    return cy::ok();
}

/// The project's rigs as they were baked, and the world's effects as they were compiled.
[[nodiscard]] Status carry_presence(const CookRequest& request, const CookedPresence& presence,
                                    Carrier& out) {
    const std::string project = std::string(kProjectName) + "/";
    for (const std::string& file : presence.rigs.files) {
        if (Status carried = out.carry(files::path(request.project) / file, project + file);
            !carried) {
            return carried;
        }
    }
    for (const StoredEffect& effect : presence.effects) {
        if (Status stored = out.store(project + effect.path, bytes_of(effect.bytes)); !stored) {
            return stored;
        }
    }
    return cy::ok();
}

/// The game leaves out a plant it has no model for, so the cook makes sure there is none.
[[nodiscard]] Status check_plants(const std::string& path, const editor::FoliagePreview& foliage,
                                  std::string& detail) {
    plants::PlantSet known;
    if (Status read = plants::load_plant_set(path, known); !read) {
        detail = path;
        return read;
    }
    const Span<const cy::foliage::PaintSpecies> species = foliage.painted().species();
    for (cy::usize at = 0; at < species.size(); ++at) {
        const std::string& key = foliage.keys()[at];
        if (!species[at].grass && foliage.painted().counts()[at].grown > 0 &&
            known.find(key.c_str()) == nullptr) {
            detail = key;
            return cy::fail(ErrorCode::NotFound, "a painted plant is not among the cooked ones");
        }
    }
    return cy::ok();
}

[[nodiscard]] Status prepare_output(const std::string& out, std::string& detail) {
    std::error_code failed;
    files::create_directories(out, failed);
    if (failed || !files::is_empty(out, failed)) {
        detail = out;
        return cy::fail(ErrorCode::InvalidArgument, "the output directory is not an empty one");
    }
    return cy::ok();
}

/// The engine that packages a world is the one its Swift is compiled against, so an older one must
/// not open the module.
[[nodiscard]] Status write_module_manifest(const std::string& out, std::string& detail) {
    detail = kModuleName;
    std::ofstream file(files::path(out) / kModuleName, std::ios::binary);
    file << "name = \"game\"\nentry_symbol = \"cy_module_entry\"\nmin_abi_major = " << CY_ABI_MAJOR
         << "\nmin_abi_minor = " << CY_ABI_MINOR << "\nhot_reload = false\n\n[platform.linux]\n"
         << "library = \"" << kModuleLibrary << "\"\n";
    file.close();
    return file ? cy::ok() : cy::fail(ErrorCode::Io, "the module's manifest could not be written");
}

[[nodiscard]] Status write_input(const CookRequest& request, std::vector<std::string>& beside,
                                 std::string& detail) {
    Array<u8> cooked(scratch());
    if (Status read = cy::import::cook_project_input(request.project, cooked, detail);
        !read || cooked.empty()) {
        return read;
    }
    detail = kInputName;
    beside.emplace_back(kInputName);
    return assets::fs::write_atomic((request.out + "/" + kInputName).c_str(), cooked.data(),
                                    cooked.size());
}

}  // namespace

Status read_export(const std::string& path, ExportedWorld& out) noexcept {
    if (Status read = assets::fs::read_whole(path.c_str(), out.bytes); !read) {
        return read;
    }
    cy::serialize::RecordReader reader(out.bytes.span());
    if (reader.take_u32() != kExportMagic || reader.take_u32() != kExportVersion) {
        return cy::fail(ErrorCode::InvalidArgument,
                        "not an exported world of this version; export it again");
    }
    out.world = reader.take_text();
    out.ground = reader.take_text();
    out.foliage = reader.take_text();
    out.heightmap = reader.take_text();
    out.path = reader.take_text();
    return reader.complete()
               ? cy::ok()
               : cy::fail(ErrorCode::InvalidArgument, "the exported world is cut short");
}

namespace {

[[nodiscard]] Status open_export(const std::string& path, ExportedWorld& source,
                                 ser::World& world) {
    const Status read = read_export(path, source);
    return read ? read_authored_world({source.path, source.world}, world) : read;
}

}  // namespace

Status evaluate_ground(const ExportedWorld& source, editor::TerrainPreview& out) noexcept {
    Array<u8> reply(scratch());
    const Status put =
        source.heightmap.empty() ? cy::ok() : out.put_heightmap(bytes_of(source.heightmap), reply);
    return put ? out.evaluate(bytes_of(source.ground), reply) : put;
}

Status bake_world_navigation(const std::string& export_file, const std::string& project,
                             std::vector<NavigationBake>& out, std::string& detail) {
    detail = export_file;
    ExportedWorld source(scratch());
    ser::World world(scratch());
    if (Status read = open_export(export_file, source, world); !read) {
        return read;
    }
    Array<u8> reply(scratch());
    editor::TerrainPreview terrain(scratch());
    editor::FoliagePreview foliage(scratch());
    Status placed = evaluate_ground(source, terrain);
    placed = placed ? foliage.evaluate(bytes_of(source.foliage), terrain, reply) : placed;
    return placed ? bake_navigation(project, world, terrain, foliage,
                                    sample::plants::trunks_of(foliage.painted(), foliage.keys()),
                                    out, detail)
                  : placed;
}

Status cook_world(const CookRequest& request, CookReport& report, std::string& detail) {
    detail = request.source;
    ExportedWorld source(scratch());
    ser::World world(scratch());
    if (Status read = open_export(request.source, source, world); !read) {
        return read;
    }

    CookedPresence presence;
    if (Status cooked = cook_presence(request, world, presence, report, detail); !cooked) {
        return cooked;
    }

    CookedGraphs graphs;
    if (Status compiled = compile_graphs(request.project, world, graphs, detail); !compiled) {
        report.needs_compiler = graphs.needs_compiler;
        return compiled;
    }
    report.graphs_compiled = static_cast<u32>(graphs.shaders.size());

    const auto started = std::chrono::steady_clock::now();
    Array<u8> reply(scratch());
    editor::TerrainPreview terrain(scratch());
    editor::FoliagePreview foliage(scratch());
    Status placed = evaluate_ground(source, terrain);
    placed = placed ? foliage.evaluate(bytes_of(source.foliage), terrain, reply) : placed;
    if (!placed) {
        return placed;
    }
    report.place_ms =
        std::chrono::duration<cy::f64, std::milli>(std::chrono::steady_clock::now() - started)
            .count();
    for (const cy::foliage::PaintedFoliage::Cluster& cluster : foliage.painted().clusters()) {
        report.grass_patches += static_cast<u32>(cluster.grass.size());
    }
    report.plants = foliage.painted().plant_count();
    report.placements = describe_placements(foliage.painted(), foliage.keys());
    report.species = static_cast<u32>(
        std::ranges::count_if(foliage.painted().counts(),
                              [](const cy::foliage::PaintCounts& each) { return each.grown > 0; }));

    detail.clear();
    if (Status ready = prepare_output(request.out, detail); !ready) {
        return ready;
    }
    Carrier carrier(request, detail);
    if (Status carried = carry_world(request, world, carrier, detail); !carried) {
        return carried;
    }
    if (Status carried = carry_sounds(request, world, carrier, detail); !carried) {
        return carried;
    }
    if (Status carried = carry_navigation(request, world, terrain, foliage, carrier, detail);
        !carried) {
        return carried;
    }
    if (Status carried = carry_graphs(graphs, carrier, detail); !carried) {
        return carried;
    }
    if (Status carried = carry_presence(request, presence, carrier); !carried) {
        return carried;
    }
    if (report.plants + report.grass_patches > 0) {
        if (Status known = check_plants(request.plants, foliage, detail); !known) {
            return known;
        }
        if (Status carried = carrier.carry(request.plants, kPlantsName); !carried) {
            return carried;
        }
    }
    std::vector<std::string> beside = carrier.carried();
    report.surfaces_read = carrier.surfaces_read();
    if (cy::game_backend::has_behaviours(world)) {
        if (Status stated = write_module_manifest(request.out, detail); !stated) {
            return stated;
        }
        beside.emplace_back(kModuleName);
    }
    if (Status input = write_input(request, beside, detail); !input) {
        return input;
    }
    std::ranges::sort(beside);
    report.files = static_cast<u32>(beside.size());
    if (Status written =
            write_package(request.out, {source.path, source.world}, terrain.region(),
                          *terrain.snapshot(), foliage.painted(), foliage.keys(), beside, detail);
        !written) {
        return written;
    }
    std::error_code none;
    report.package_bytes = files::file_size(files::path(request.out) / kPackageName, none);
    return cy::ok();
}

}  // namespace sample::authored
