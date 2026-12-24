// SPDX-License-Identifier: MIT
// map_render.cpp — the RTS session drawn on the RTS test map. See map_render.h.

#include "map_render.h"

#include <cy/animation/clip.h>
#include <cy/animation/skeleton.h>
#include <cy/backends/rhi/backend.h>
#include <cy/backends/rhi/null/null_device.h>
#include <cy/backends/rhi/vulkan/vulkan_backend.h>
#include <cy/core/math/matrix.h>
#include <cy/core/math/projection.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/gameplay/fog/fog_of_war.h>
#include <cy/rendering/assembly/frame_assembly.h>
#include <cy/rendering/fog_of_war/fog_of_war_pass.h>
#include <cy/rendering/fog_of_war/minimap.h>
#include <cy/rendering/foliage_surface/coverage_mips.h>
#include <cy/rendering/gi_gpu/gpu_frame.h>
#include <cy/rendering/graph/executor.h>
#include <cy/rendering/graph/frame_timestamps.h>
#include <cy/rendering/lighting/soft_shadows.h>
#include <cy/rendering/material/standard.h>
#include <cy/rendering/minimap/topographic.h>
#include <cy/rendering/occlusion/occlusion_pass.h>
#include <cy/rendering/particles/particle_renderer.h>
#include <cy/rendering/pipeline/frame_recorder.h>
#include <cy/rendering/pipeline/material_textures.h>
#include <cy/rendering/selection/outline_pass.h>
#include <cy/rendering/selection/selection_component.h>
#include <cy/rendering/skinning/frame_skinning.h>
#include <cy/rendering/skinning/skinned_scene.h>
#include <cy/servers/render/geometry/skin_dispatch.h>
#include <cy/servers/render/mesh.h>
#include <cy/servers/render/server.h>
#include <cy/ui/paint.h>
#include <cy/ui/render/ui_renderer.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <deque>
#include <numbers>
#include <utility>
#include <vector>

#include "fog.h"
#include "golden.h"
#include "illumination.h"
#include "map_blocks.h"
#include "map_format.h"
#include "map_layers.h"
#include "map_minimap.h"
#include "plant_draw.h"
#include "plant_images.h"
#include "plant_look.h"
#include "present_pass.h"
#include "rts_host.h"

namespace sample::rts {

using cy::rendering::layered::choose_ground;
using cy::rendering::layered::eye_from_corner;
using cy::rendering::layered::ground_tier_features;
using cy::rendering::layered::ground_tier_name;
using cy::rendering::layered::GroundChoice;
using cy::rendering::layered::LayeredGround;
using cy::rendering::layered::ShoreLook;
namespace {

namespace rendering = cy::rendering;
namespace pipeline = cy::rendering::pipeline;
namespace gi_gpu = cy::rendering::gi_gpu;
namespace fow = cy::rendering::fog_of_war;
namespace gfog = cy::gameplay::fog;
namespace rhi = cy::rhi;
using cy::Aabb;
using cy::f32;
using cy::f64;
using cy::i32;
using cy::Mat4;
using cy::Status;
using cy::u16;
using cy::u32;
using cy::u64;
using cy::u8;
using cy::usize;
using cy::Vec2;
using cy::Vec3;
using cy::Vec4;
using map::MapContent;
using map::MeshLibrary;
using map::MeshPart;

// --- The frame's constants -----------------------------------------------------------------------

/// The frame-texture slots the frame's own targets are bound at. The material textures take the
/// low slots the device's table hands out.
constexpr u32 kFirstFrameTextureSlot = 118;
constexpr u32 kGiDiffuseSlot = kFirstFrameTextureSlot;
constexpr u32 kGiSpecularSlot = 119;
constexpr u32 kOcclusionSlot = 120;
constexpr u32 kShadowSlot = 121;
/// The first instance placed, and the only one `LayeredGround` shades.
constexpr u32 kTerrainInstance = 0;
/// The lake's shallows, in metres: how much lower its opaque surface is drawn.
constexpr f32 kLakeShallows = 0.22F;
constexpr u32 kShadowExtent = 2048;
constexpr f32 kNear = 0.25F;
constexpr f32 kFar = 400.0F;
/// The output the frame resolves into: what a swapchain image is, and what a PNG holds.
constexpr rhi::Format kOutputFormat = rhi::Format::Rgba8Unorm;
/// Exposure: the frame holds illuminance in physical units under a 22 000 lux sun.
constexpr f32 kExposureStops = -11.0F;
/// The stills, at the frames render.h writes its own.
constexpr u64 kStills[] = {150, 250, 350, 420};
/// A battle's stills: the armies closing, the melee, the watchtower's fall, the barracks burning.
constexpr u64 kBattleStills[] = {180, 330, 960, 1150};
constexpr u64 kWarmFrames = 10;
/// The game's step: what the fog fades and the company's clips advance on.
constexpr f32 kFrameSeconds = 1.0F / 60.0F;
/// Blue, whose fog the frame draws, and the side the company's second group is drawn as.
constexpr cy::gameplay::TeamId kBlue = 1;
constexpr cy::gameplay::TeamId kCompanyRival = 3;
/// Units the frame has room for: the game's workers, the company, the camp's raiders.
constexpr u32 kMaxWorkers = 8;
constexpr u32 kCompanySize = 16;
constexpr u32 kRaiders = 2;
constexpr u32 kFigures = kMaxWorkers + kCompanySize + kRaiders;
/// ABI 1.16's battle: room for every unit it enlists, and red's two buildings.
constexpr u32 kBattleSlots = 48;
static_assert(kBattleSlots >= battle::kUnits, "the frame has a figure for every battle unit");
constexpr u32 kBattleFigures = kMaxWorkers + kBattleSlots + kRaiders;
/// The battle's topographic minimap's extent: half a metre a texel over the map.
constexpr u32 kTopoTexels = 256;
constexpr u32 kJoints = 8;
/// An instance's stable identity is this plus its index: what its draws carry, and what a
/// selection outline's mark names.
constexpr u64 kStableIdBase = 5000;
/// Where an unused figure or a hidden camp member waits: far under the map.
constexpr Vec3 kParked{16.0F, -200.0F, 16.0F};
/// Team colours, linear: neutral, blue, red, and the company's second group.
constexpr Vec3 kTeamColours[] = {Vec3{0.78F, 0.74F, 0.66F}, Vec3{0.10F, 0.24F, 0.70F},
                                 Vec3{0.70F, 0.10F, 0.07F}, Vec3{0.08F, 0.46F, 0.50F}};
constexpr u32 kTeams = 4;
/// The HUD's minimap fog: the atlas page game/Contract.swift names, its extent, and how often it is
/// composed again from blue's field (every sixth frame: a tenth of a second).
constexpr cy::u16 kMinimapFogPage = 2;
constexpr u32 kMinimapFogTexels = 64;
constexpr u64 kMinimapFogEvery = 6;
/// Tints a plant's variation byte is bucketed into, so a batch shares one.
constexpr u32 kTintBuckets = 3;
/// The square the foliage is batched in, metres.
constexpr f32 kBatchMetres = 32.0F;

/// The instances and draws the frame has room for beside the map's plants.
constexpr u32 kRigidInstances = 1024;
constexpr u32 kRigidDraws = 8192;
/// A plant's draws at most: two levels in a cross-fade, on screen and as casters, of two parts each
/// and, on the broadleaf, three.
constexpr u32 kDrawsPerPlant = 12;
/// WHAT A SPECIES' TINT IS MULTIPLIED BY, here and not in the plants' shared look. The map has no
/// sky to light a crown from above, and one as dark as that leaves it reads as a hole beside the
/// units: the fir most, whose needles are the darkest. The shrub's leaf is as red as it is green,
/// which over grass reads as dead.
[[nodiscard]] Vec3 plant_tint(const std::string& species) noexcept {
    if (species == "bush") {
        return Vec3{0.92F, 1.6F, 0.95F};
    }
    if (species == "pine") {
        return Vec3{1.65F, 1.95F, 1.65F};
    }
    return Vec3{1.4F, 1.4F, 1.4F};
}

/// HOW FINELY A TIER DRAWS ITS PLANTS. The player's camera is some thirty metres up, where a tree
/// is a tenth of the screen, and looks down on it: no tier draws the far cards, which are upright.
/// The lower tiers leave the finest level sooner, and the lowest casts with the cards alone.
[[nodiscard]] plants::Detail plant_detail(GroundTier tier) noexcept {
    switch (tier) {
        case GroundTier::High:
            return {1.0F, 1U, 1U};
        case GroundTier::Medium:
            return {0.8F, 1U, 1U};
        default:
            return {0.5F, 2U, 1U};
    }
}

[[nodiscard]] f64 since_ms(std::chrono::steady_clock::time_point start) noexcept {
    return std::chrono::duration<f64, std::milli>(std::chrono::steady_clock::now() - start).count();
}

void count_validation(rhi::ValidationSeverity severity, const char* message, void* user) noexcept {
    if (severity == rhi::ValidationSeverity::Error && user != nullptr) {
        ++*static_cast<u32*>(user);
        std::fprintf(stderr, "graphics validation error: %s\n", message != nullptr ? message : "");
    }
}

/// A rotation about +Y by `yaw` as map/map_meshes.cpp turns a point: +z goes to (sin, cos).
[[nodiscard]] Mat4 yaw_matrix(f32 yaw) noexcept {
    const f32 c = std::cos(yaw);
    const f32 s = std::sin(yaw);
    return Mat4::from_columns(Vec4{c, 0.0F, -s, 0.0F}, Vec4{0.0F, 1.0F, 0.0F, 0.0F},
                              Vec4{s, 0.0F, c, 0.0F}, Vec4{0.0F, 0.0F, 0.0F, 1.0F});
}

/// Tilts about the x and z axes: how a plant leans with the ground it stands on.
[[nodiscard]] Mat4 tilt_matrix(f32 about_x, f32 about_z) noexcept {
    const f32 cx = std::cos(about_x);
    const f32 sx = std::sin(about_x);
    const f32 cz = std::cos(about_z);
    const f32 sz = std::sin(about_z);
    const Mat4 x = Mat4::from_columns(Vec4{1.0F, 0.0F, 0.0F, 0.0F}, Vec4{0.0F, cx, sx, 0.0F},
                                      Vec4{0.0F, -sx, cx, 0.0F}, Vec4{0.0F, 0.0F, 0.0F, 1.0F});
    const Mat4 z = Mat4::from_columns(Vec4{cz, sz, 0.0F, 0.0F}, Vec4{-sz, cz, 0.0F, 0.0F},
                                      Vec4{0.0F, 0.0F, 1.0F, 0.0F}, Vec4{0.0F, 0.0F, 0.0F, 1.0F});
    return x * z;
}

[[nodiscard]] Mat4 placement_matrix(Vec3 position, f32 yaw, Vec3 scale) noexcept {
    return Mat4::from_translation(position) * yaw_matrix(yaw) * Mat4::from_scale(scale);
}

[[nodiscard]] Vec3 apply_point(const Mat4& m, Vec3 p) noexcept {
    const Vec4 r = m * Vec4{p.x, p.y, p.z, 1.0F};
    return Vec3{r.x, r.y, r.z};
}

[[nodiscard]] Vec3 apply_direction(const Mat4& m, Vec3 d) noexcept {
    const Vec4 r = m * Vec4{d.x, d.y, d.z, 0.0F};
    return cy::normalize(Vec3{r.x, r.y, r.z});
}

[[nodiscard]] Aabb transform_box(const Mat4& m, Vec3 low, Vec3 high) noexcept {
    Aabb out = Aabb::empty();
    for (u32 corner = 0; corner < 8U; ++corner) {
        const Vec3 p{(corner & 1U) != 0U ? high.x : low.x, (corner & 2U) != 0U ? high.y : low.y,
                     (corner & 4U) != 0U ? high.z : low.z};
        const Vec3 w = apply_point(m, p);
        out = Aabb::from_min_max(cy::cwise_min(out.min, w), cy::cwise_max(out.max, w));
    }
    return out;
}

/// Any unit vector perpendicular to `normal`: the frame encodes a tangent beside every normal, and
/// works out a normal map's own from the texture coordinates.
[[nodiscard]] Vec3 any_tangent(Vec3 normal) noexcept {
    const Vec3 axis = std::fabs(normal.y) < 0.9F ? Vec3{0.0F, 1.0F, 0.0F} : Vec3{1.0F, 0.0F, 0.0F};
    return cy::normalize(cy::cross(axis, normal));
}

// --- The geometry --------------------------------------------------------------------------------

/// One drawable mesh in the frame's streams: where its vertices and its parts' indices are.
struct DrawMesh {
    i32 vertex_offset = 0;
    std::vector<MeshPart> parts;  ///< first_index absolute in the frame's index buffer
    Vec3 low{0.0F, 0.0F, 0.0F};
    Vec3 high{0.0F, 0.0F, 0.0F};
    /// Null for anything that is not a plant.
    const plants::Mesh* plant = nullptr;
};

/// The frame's four streams and its indices, built on the host and uploaded once.
struct Streams {
    std::vector<Vec3> positions;
    std::vector<u16> normals;
    std::vector<Vec2> uvs;
    /// A plant's height and radius; nothing else on the map reads it.
    std::vector<Vec2> places;
    std::vector<u32> indices;

    void vertex(Vec3 position, Vec3 normal, Vec2 uv) {
        positions.push_back(position);
        u16 packed[4];
        pipeline::pack_normal_stream(normal, any_tangent(normal), packed);
        normals.insert(normals.end(), packed, packed + 4);
        uvs.push_back(uv);
        places.push_back(Vec2{0.0F, 0.0F});
    }

    /// Every mesh of `library`, each a `DrawMesh` in `out`, in the library's order.
    void add_library(const MeshLibrary& library, std::vector<DrawMesh>& out) {
        const auto vertex_base = static_cast<i32>(positions.size());
        const auto index_base = static_cast<u32>(indices.size());
        for (usize index = 0; index < library.positions.size(); ++index) {
            vertex(library.positions[index], library.normals[index], library.uvs[index]);
        }
        indices.insert(indices.end(), library.indices.begin(), library.indices.end());
        for (const map::MeshRange& range : library.meshes) {
            DrawMesh mesh;
            mesh.vertex_offset = vertex_base + static_cast<i32>(range.first_vertex);
            for (u32 part = range.first_part; part < range.first_part + range.part_count; ++part) {
                MeshPart placed = library.parts[part];
                placed.first_index += index_base;
                mesh.parts.push_back(placed);
            }
            mesh.low = range.min;
            mesh.high = range.max;
            out.push_back(std::move(mesh));
        }
    }
};

/// The scatter that is not a plant, merged: every one of a batch square, a species and a tint,
/// transformed into one
/// mesh about the square's centre. One draw a material of it rather than one a plant.
struct FoliageBatch {
    Vec3 origin;
    u32 species = 0;
    u32 bucket = 0;
    DrawMesh mesh;
};

void build_foliage(const MapContent& content, const plants::PlantDraw& plant_draw, Streams& streams,
                   std::vector<FoliageBatch>& out) {
    const map::FoliageData& foliage = content.foliage;
    const MeshLibrary& library = content.props;
    const f32 size = content.layout.size;
    const auto squares = static_cast<u32>(std::ceil(size / kBatchMetres));
    for (u32 square = 0; square < squares * squares; ++square) {
        const f32 min_x =
            content.layout.origin_x + (static_cast<f32>(square % squares) * kBatchMetres);
        const u32 row = square / squares;
        const f32 min_z = content.layout.origin_z + (static_cast<f32>(row) * kBatchMetres);
        for (u32 species = 0; species < foliage.species.size(); ++species) {
            if (plant_draw.drawn_as(foliage.species[species].name) != nullptr) {
                continue;
            }
            const map::MeshRange& range = library.meshes[foliage.species[species].mesh];
            for (u32 bucket = 0; bucket < kTintBuckets; ++bucket) {
                FoliageBatch batch;
                batch.origin =
                    Vec3{min_x + (kBatchMetres * 0.5F), 0.0F, min_z + (kBatchMetres * 0.5F)};
                batch.species = species;
                batch.bucket = bucket;
                batch.mesh.vertex_offset = static_cast<i32>(streams.positions.size());
                batch.mesh.low = Vec3{1e9F, 1e9F, 1e9F};
                batch.mesh.high = Vec3{-1e9F, -1e9F, -1e9F};
                // One run of indices a part (material), every plant's triangles appended to it.
                std::vector<std::vector<u32>> part_indices(range.part_count);
                u32 local = 0;
                for (const map::FoliagePlant& plant : foliage.plants) {
                    if (plant.species != species ||
                        (static_cast<u32>(plant.variation) % kTintBuckets) != bucket ||
                        plant.position.x < min_x || plant.position.x >= min_x + kBatchMetres ||
                        plant.position.z < min_z || plant.position.z >= min_z + kBatchMetres) {
                        continue;
                    }
                    const Vec3 at{plant.position.x - batch.origin.x, plant.position.y,
                                  plant.position.z - batch.origin.z};
                    const Mat4 place =
                        Mat4::from_translation(at) * tilt_matrix(plant.tilt_x, plant.tilt_z) *
                        yaw_matrix(plant.yaw) *
                        Mat4::from_scale(Vec3{plant.scale, plant.scale, plant.scale});
                    for (u32 vertex = 0; vertex < range.vertex_count; ++vertex) {
                        const u32 from = range.first_vertex + vertex;
                        const Vec3 p = apply_point(place, library.positions[from]);
                        streams.vertex(p, apply_direction(place, library.normals[from]),
                                       library.uvs[from]);
                        batch.mesh.low = cy::cwise_min(batch.mesh.low, p);
                        batch.mesh.high = cy::cwise_max(batch.mesh.high, p);
                    }
                    for (u32 part = 0; part < range.part_count; ++part) {
                        const MeshPart& source = library.parts[range.first_part + part];
                        for (u32 index = 0; index < source.index_count; ++index) {
                            part_indices[part].push_back(
                                local + library.indices[source.first_index + index]);
                        }
                    }
                    local += range.vertex_count;
                }
                if (local == 0) {
                    streams.positions.resize(static_cast<usize>(batch.mesh.vertex_offset));
                    streams.normals.resize(static_cast<usize>(batch.mesh.vertex_offset) * 4U);
                    streams.uvs.resize(static_cast<usize>(batch.mesh.vertex_offset));
                    streams.places.resize(static_cast<usize>(batch.mesh.vertex_offset));
                    continue;
                }
                for (u32 part = 0; part < range.part_count; ++part) {
                    MeshPart placed;
                    placed.first_index = static_cast<u32>(streams.indices.size());
                    placed.index_count = static_cast<u32>(part_indices[part].size());
                    placed.material = library.parts[range.first_part + part].material;
                    streams.indices.insert(streams.indices.end(), part_indices[part].begin(),
                                           part_indices[part].end());
                    batch.mesh.parts.push_back(placed);
                }
                out.push_back(std::move(batch));
            }
        }
    }
}

/// One of the frame's passes between two timestamps.
struct TimedPass {
    rendering::FrameTimestamps timer;
    rendering::FramePassCallback pass;

    void wrap(rendering::FramePassCallback& sink) noexcept {
        if (!timer.created() || sink.record == nullptr) {
            return;
        }
        timer.advance();
        pass = sink;
        sink.record = &TimedPass::record;
        sink.user = this;
    }

    /// The queries are reset here because the pass opens its rendering scope inside `pass`, and a
    /// reset is not allowed within one.
    static void record(const rendering::PassContext& context, void* user) noexcept {
        auto* self = static_cast<TimedPass*>(user);
        self->timer.reset(*context.commands);
        self->timer.stamp(*context.commands, 0);
        self->pass.record(context, self->pass.user);
        self->timer.stamp(*context.commands, 1);
        self->timer.complete();
    }

    /// The newest completed frame's, or zero.
    [[nodiscard]] f64 last_ms() const noexcept {
        u64 stamps[2] = {};
        const bool timed = timer.read(cy::Span<u64>(stamps)) && stamps[1] >= stamps[0];
        return timed ? static_cast<f64>(stamps[1] - stamps[0]) / 1.0e6 : 0.0;
    }
};

// --- The figures' poses --------------------------------------------------------------------------

/// What a figure the game does not animate is doing, and so which of the rig's clips it shows.
enum class Motion : u8 { Idle = 0, Walk, Attack, Fall };

/// The worker rig's clips sampled here, for the figures the game does not animate: the company,
/// whose units walk while the session moves them, the battle's soldiers, who also strike and fall,
/// and the camp's raiders, who stand.
class FigurePoser {
public:
    explicit FigurePoser(cy::Allocator& allocator) noexcept : allocator_(&allocator) {}

    [[nodiscard]] Status bind(const cy::animation::AnimationRig& rig) noexcept {
        rig_ = &rig;
        constexpr const char* kNames[] = {"worker_idle", "worker_walk", "worker_attack",
                                          "worker_die"};
        const cy::Span<const cy::animation::Clip* const> clips = rig.clips();
        for (const cy::animation::Clip* clip : clips) {
            for (u32 motion = 0; motion < 4U && clip != nullptr; ++motion) {
                if (clip->name() == cy::Name::intern(kNames[motion])) {
                    clips_[motion] = clip;
                }
            }
        }
        if (clips_[0] == nullptr || clips_[1] == nullptr) {
            return cy::fail(cy::ErrorCode::NotFound, "the worker rig has no idle or walk clip");
        }
        // A rig without the battle's two clips strikes and falls standing.
        clips_[2] = clips_[2] == nullptr ? clips_[0] : clips_[2];
        clips_[3] = clips_[3] == nullptr ? clips_[0] : clips_[3];
        const u16 joints = rig.skeleton().joint_count();
        local_.assign(joints, cy::Transform{});
        model_.assign(joints, cy::Transform{});
        return cy::ok();
    }

    /// The skinning matrices of `walking` or idle at `time`, into `out` (`kJoints` of them).
    void pose(bool walking, f32 time, Mat4* out) noexcept {
        pose(walking ? Motion::Walk : Motion::Idle, time, out);
    }

    /// The skinning matrices of `motion` at `time`, into `out`.
    void pose(Motion motion, f32 time, Mat4* out) noexcept {
        const cy::animation::Skeleton& skeleton = rig_->skeleton();
        const cy::animation::JointMask& mask = skeleton.retained(0);
        skeleton.reference_pose(cy::Span<cy::Transform>(local_.data(), local_.size()));
        cy::animation::ClipCursor cursor(*allocator_);
        cy::animation::SampleStats stats;
        const cy::animation::Clip* clip = clips_[static_cast<u32>(motion)];
        (void)clip->sample(time, mask, cursor,
                           cy::Span<cy::Transform>(local_.data(), local_.size()), stats);
        skeleton.to_model(cy::Span<const cy::Transform>(local_.data(), local_.size()), mask,
                          cy::Span<cy::Transform>(model_.data(), model_.size()));
        skeleton.to_skinning(cy::Span<const cy::Transform>(model_.data(), model_.size()), mask,
                             cy::Span<Mat4>(out, kJoints));
    }

private:
    cy::Allocator* allocator_;
    const cy::animation::AnimationRig* rig_ = nullptr;
    const cy::animation::Clip* clips_[4] = {};
    std::vector<cy::Transform> local_;
    std::vector<cy::Transform> model_;
};

/// A figure's heading, eased toward where it walks.
struct Heading {
    Vec3 last = kParked;
    f32 yaw = 0.0F;
    bool placed = false;

    /// Follow `at`; `wanted` overrides the walked direction when the source states one.
    void follow(Vec3 at, const f32* wanted) noexcept {
        f32 target = yaw;
        if (wanted != nullptr) {
            target = *wanted;
        } else if (placed) {
            const f32 dx = at.x - last.x;
            const f32 dz = at.z - last.z;
            if ((dx * dx) + (dz * dz) > 1e-6F) {
                target = std::atan2(dx, dz);
            }
        }
        f32 delta = target - yaw;
        while (delta > std::numbers::pi_v<f32>) {
            delta -= 2.0F * std::numbers::pi_v<f32>;
        }
        while (delta < -std::numbers::pi_v<f32>) {
            delta += 2.0F * std::numbers::pi_v<f32>;
        }
        yaw = placed ? yaw + (delta * 0.2F) : target;
        last = at;
        placed = true;
    }
};

}  // namespace

// --- The state -----------------------------------------------------------------------------------

struct MapRenderer::State {
    /// The side the frame is drawn for: its fog, its explored ground, its enemies hidden.
    cy::gameplay::TeamId viewer = kBlue;
    /// `video_from_match`: the frame the match's first tick ran on, and the next frame due after
    /// it.
    u64 match_frame = 0;
    u64 next_video_frame = 0;

    explicit State(cy::Allocator& memory) noexcept
        : allocator(&memory),
          assembly(memory),
          index(memory),
          graph(memory),
          program(memory),
          server(cy::system_allocator(cy::MemoryDomain::Gpu)),
          skins(memory),
          poser(memory),
          ui(memory),
          ui_buffer(memory),
          lights(memory),
          particles(memory),
          marks(memory),
          highlights(memory),
          present_graph(memory) {}

    /// One placed instance: a mesh, its world placement, its tint and how it draws.
    struct Instance {
        u32 mesh = 0;
        Mat4 world = Mat4::identity();
        Vec3 tint{1.0F, 1.0F, 1.0F};
        u32 team = 0;
        u32 index_slot = 0;
        /// A figure's skinned instance; invalid for a rigid mesh.
        rendering::skinning::SkinnedInstance skinned;
        std::vector<rendering::DrawSurface> surfaces;
        /// A plant's box, with room for its sway, its own place in the sway, and the level it was
        /// drawn at last.
        Aabb bounds;
        f32 wind_phase = 1.0F;
        u32 level = 0;
    };

    cy::Allocator* allocator;
    MapRenderOptions options;
    rhi::Device* device = nullptr;
    rhi::BackendSelection selection{};
    u32 validation_errors = 0;
    RtsHost* host = nullptr;

    rendering::assembly::FrameAssembly assembly;
    rendering::SpatialIndex index;
    rendering::RenderGraph graph;
    rendering::MaterialProgram program;
    pipeline::FramePipelines pipelines;
    pipeline::FrameBindings bindings;
    pipeline::FrameRecorder recorder;
    cy::render::RenderServer server;
    pipeline::MaterialTextureTable textures;
    LayeredGround layered;
    /// The lake's height as the ground is told it, and how much lower it is drawn: neither where
    /// the tier has no wet shore.
    f32 ground_water = rendering::layered::kNoWater;
    f32 lake_drop = 0.0F;
    /// The passes the ground, the plants and their shadows are drawn in.
    TimedPass opaque_time;
    TimedPass shadow_time;
    TimedPass depth_time;
    rendering::skinning::SkinnedScene skins;
    FigurePoser poser;
    rendering::occlusion::AmbientOcclusionPass occlusion;
    gi_gpu::GpuGiFrame gi;
    fow::FogOfWarPass fog;
    /// Blue's field over the host's whole grid, which covers the map: what the frame's stage and
    /// the minimap's fog both show.
    std::unique_ptr<fow::VisibilityField> field;
    std::vector<u32> minimap_fog;
    std::vector<u8> fog_states;
    /// Where the host's grid lies, and the level's square the minimap shows.
    fow::FogGridPlacement fog_placement;
    fow::MinimapRegion minimap_region;
    cy::ui::render::UiRenderer ui;
    cy::ui::PrimitiveBuffer ui_buffer;
    u32 ui_revision = 0xFFFF'FFFFU;

    // The plants: their materials and pipelines, and every shape drawn, where `DrawMesh::plant`
    // points.
    plants::PlantDraw plant_draw;
    std::deque<plants::Mesh> plant_meshes;
    plants::Detail plant_detail;
    /// What the picture and the sun's map hold: the cull is wider than either.
    cy::Frustum seen;
    cy::Frustum lit;

    // The geometry.
    std::vector<DrawMesh> meshes;
    std::vector<Instance> instances;
    std::vector<pipeline::InstanceTransform> rows;
    rhi::BufferHandle positions;
    rhi::BufferHandle normals;
    rhi::BufferHandle uvs;
    rhi::BufferHandle places;
    rhi::BufferHandle indices;
    rhi::BufferHandle readback;
    rhi::TextureHandle output;
    rhi::TextureHandle shadow_color;
    rhi::TextureHandle shadow_depth;
    rhi::TextureViewHandle shadow_view;

    // The materials: the map's, then the team colour's variants.
    u32 material_offsets[4] = {};
    u32 material_texture_offsets[4] = {pipeline::kNoMaterialTexture, pipeline::kNoMaterialTexture,
                                       pipeline::kNoMaterialTexture, pipeline::kNoMaterialTexture};
    std::vector<u32> material_slots;
    std::vector<bool> material_transparent;
    std::vector<bool> material_meets_ground;
    u32 team_material = map::kNoMaterial;
    u32 team_slots[kTeams] = {};
    std::vector<pipeline::MaterialTextureSlot> resident;
    cy::Array<cy::render::LightDescription> lights;

    // The figures: workers, the company, the raiders, in that order; then the watchtower and the
    // crate, rigid.
    u32 first_figure = 0;
    u32 watchtower = 0;
    u32 crate = 0;
    u32 worker_mesh_index_base = 0;
    i32 worker_uv_base = 0;
    std::vector<map::MeshPart> worker_parts;
    /// The figures the frame has room for: workers, the lockstep session's units, the raiders.
    u32 figures = kFigures;
    u32 lockstep_slots = kCompanySize;
    std::vector<Heading> headings;
    std::vector<Mat4> poses;
    f32 clock = 0.0F;

    // ABI 1.16's battle, when the host fights one: red's two buildings, the clock each fallen
    // figure fell at, the effects' particles and the lights the game's blasts hold, and the
    // topographic minimap over the whole map.
    bool battle = false;
    u32 battle_buildings[battle::kBuildingCount] = {};
    std::vector<f32> fell_at;
    rendering::particles::ParticleRenderer effect;
    cy::Array<rendering::particles::ParticleInstance> particles;
    std::unique_ptr<cy::rendering::minimap::TopographicMinimap> topo;
    std::vector<cy::rendering::minimap::MinimapIcon> icons;

    // `--play`: the marks the game made, as the world holds them (by entity) and as the frame
    // draws them (by the figure's stable identity); the outline pass; the window's present pass.
    rendering::selection::HighlightSet marks;
    rendering::selection::HighlightSet highlights;
    rendering::selection::OutlinePass outline;
    cy::ecs::ComponentTypeId highlight_component = cy::ecs::kInvalidComponent;
    PresentPass presenter;
    const PresentTarget* present = nullptr;
    rendering::RenderGraph present_graph;
    f64 last_present_ms = 0.0;

    // The view.
    Mat4 view = Mat4::identity();
    Mat4 relative_view = Mat4::identity();
    Mat4 projection = Mat4::identity();
    Vec3 eye{0.0F, 0.0F, 0.0F};
    /// Where the layer map's square starts, metres.
    f64 ground_corner_x = 0.0;
    f64 ground_corner_z = 0.0;
    Vec3 forward{0.0F, 0.0F, -1.0F};
    Vec3 focus{16.0F, 0.0F, 16.0F};
    f32 fov = 0.9F;
    Mat4 shadow_to_clip = Mat4::identity();
    f32 shadow_radius = 40.0F;
    rendering::FrameResourceRead opaque_reads[1];
    rendering::ResourceId shadow_resource = rendering::kInvalidResource;
    f32 company_x = 0.0F;
    f32 company_z = 0.0F;
    Vec3 sun_travel{-0.28F, -0.82F, -0.50F};
    f32 sun_lux = 22000.0F;
    const map::TerrainData* terrain = nullptr;
    map::TerrainData terrain_copy;

    // What the report says.
    MapRenderReport report;
    f64 last_record_ms = 0.0;
    f64 last_assemble_ms = 0.0;
    f64 last_wait_ms = 0.0;

    /// THE FRAMES STILL ON THE DEVICE, newest first. `render` submits a frame and returns without
    /// waiting, and the host simulates, prepares and records the next one while it draws: waiting
    /// for it first left the device idle for the whole of that recording. What the host writes has
    /// a copy a frame slot or is staged (`GpuGiSceneDescription::frames_ahead`), and what the
    /// device writes is ordered on the device (`ExecuteOptions::wait_previous_submissions`), so
    /// the host waits only for the frame BEFORE the newest — `settle_oldest`, before the GI's
    /// update retires it and before a window reuses its acquire semaphore. `settle` waits for both:
    /// a frame whose pixels are read, and the end.
    struct InFlight {
        u64 frame[rhi::kQueueKindCount] = {};
        u64 present = 0;
        bool pending = false;
    };
    static constexpr u32 kFramesAhead = MapRenderer::kFramesInFlight - 1U;
    InFlight in_flight[kFramesAhead + 1U];
    /// Waited in `settle` since `frame` last took them: for the frame's own work, and for the
    /// present pass behind it (the compositor's time, never the frame's).
    f64 settled_wait_ms = 0.0;
    f64 settled_present_ms = 0.0;
    /// The newest completed frame's device costs.
    f64 settled_gi_ms = 0.0;
    f64 settled_fog_ms = 0.0;
    f64 settled_opaque_ms = 0.0;
    f64 settled_shadow_ms = 0.0;
    f64 settled_depth_ms = 0.0;

    [[nodiscard]] Status wait_queue(rhi::QueueKind queue, u64 value) const noexcept {
        constexpr u64 kSettleTimeoutNs = 10'000'000'000ULL;
        return value == 0U ? cy::ok() : device->wait_timeline(queue, value, kSettleTimeoutNs);
    }

    [[nodiscard]] Status settle() noexcept {
        Status settled = settle_oldest();
        return settled ? settle(in_flight[0]) : settled;
    }

    [[nodiscard]] Status settle_oldest() noexcept { return settle(in_flight[kFramesAhead]); }

    [[nodiscard]] Status settle(InFlight& oldest) noexcept {
        if (!oldest.pending) {
            return cy::ok();
        }
        oldest.pending = false;
        const auto started = std::chrono::steady_clock::now();
        Status waited = cy::ok();
        for (u32 queue = 0; queue < rhi::kQueueKindCount && waited; ++queue) {
            waited = wait_queue(static_cast<rhi::QueueKind>(queue), oldest.frame[queue]);
        }
        settled_wait_ms += since_ms(started);
        const auto presented = std::chrono::steady_clock::now();
        if (waited) {
            waited = wait_queue(rhi::QueueKind::Graphics, oldest.present);
        }
        settled_present_ms += since_ms(presented);
        return waited;
    }

    /// The newest completed frame's device costs: the timers keep a pool a frame in flight.
    void read_device_costs() noexcept {
        const gi_gpu::GpuGiCost cost = gi.last_cost();
        settled_gi_ms = options.gi && cost.any() ? cost.total_ms() : 0.0;
        const f64 fog_ms = options.fog ? fog.last_device_ms() : -1.0;
        settled_fog_ms = fog_ms > 0.0 ? fog_ms : 0.0;
        settled_opaque_ms = opaque_time.last_ms();
        settled_shadow_ms = shadow_time.last_ms();
        settled_depth_ms = depth_time.last_ms();
    }
    std::vector<u32> pixels;
    u64 frame = 0;

    // --- Building ------------------------------------------------------------------------------

    [[nodiscard]] Status create_device() noexcept {
        (void)rhi::vulkan::register_vulkan_backend();
        (void)rhi::null::register_null_backend();
        rhi::DeviceDescription description;
        description.application_name = "cy_sample_rts-api map";
        description.enable_validation = options.validation;
        cy::Allocator& gpu = cy::system_allocator(cy::MemoryDomain::Gpu);
        cy::Expected<rhi::Device*, cy::Error> made =
            rhi::create_device(gpu, "vulkan", description, selection);
        if (!made || made.value()->capabilities().backend() != rhi::BackendKind::Vulkan) {
            if (made) {
                rhi::destroy_device(gpu, made.value());
            }
            return cy::fail(cy::ErrorCode::Unavailable,
                            "no requested graphics device on this machine");
        }
        device = made.value();
        device->set_validation_callback(&count_validation, &validation_errors);
        return cy::ok();
    }

    [[nodiscard]] Status create_frame(u32 material_count, u32 plant_count) noexcept {
        rendering::assembly::AssemblyDescription description;
        description.width = options.width;
        description.height = options.height;
        description.near_plane = kNear;
        description.far_plane = kFar;
        description.clusters = rendering::ClusterGridConfig{32, 18, 32};
        description.material_capacity = material_count;
        description.max_draws = kRigidDraws + (plant_count * kDrawsPerPlant);
        description.max_instances = kRigidInstances + plant_count;
        description.gpu_culling = false;
        description.post.temporal_antialiasing = true;
        description.post.ambient_occlusion = options.ambient_occlusion;
        description.global_illumination = options.gi;
        description.fog_of_war = options.fog;
        description.selection_outlines = options.outlines;
        if (Status made = assembly.initialize(description); !made) {
            return made;
        }
        if (Status attached = assembly.attach_device(*device); !attached) {
            return attached;
        }
        pipeline::PipelineSetup setup;
        setup.material_anisotropy = cy::rendering::layered::ground_anisotropy(options.ground);
        setup.color_format = description.color_format;
        setup.depth_format = description.depth_format;
        setup.output_format = kOutputFormat;
        setup.prepass_normal = true;
        setup.prepass_velocity = true;
        setup.skinned = true;
        if (Status made = pipelines.initialize(*device, setup); !made) {
            return made;
        }
        cy::Expected<rendering::ClusterGrid, cy::Error> grid =
            rendering::make_cluster_grid(description.clusters, options.width, options.height,
                                         description.near_plane, description.far_plane);
        if (!grid) {
            return cy::make_unexpected(grid.error());
        }
        // A battle's blasts flash lights of their own beside the sun.
        const u32 light_capacity = battle ? 16U + kBattleLightCapacity : 16U;
        const pipeline::BindingCapacity capacity = pipeline::BindingCapacity::for_grid(
            *grid, description.max_draws, description.max_instances, description.material_capacity,
            light_capacity);
        if (Status made = bindings.initialize(*device, pipelines, capacity); !made) {
            return made;
        }
        if (Status made = recorder.initialize(pipelines, bindings); !made) {
            return made;
        }
#if defined(CY_RTS_API_EFFECTS)
        return battle ? effect.initialize(*device, pipelines, kBattleParticleRing) : cy::ok();
#else
        return cy::ok();
#endif
    }

    [[nodiscard]] Status upload_buffer(const char* name, const void* data, u64 bytes,
                                       rhi::BufferUsage usage,
                                       rhi::BufferHandle& out) const noexcept {
        rhi::BufferDescription description;
        description.name = name;
        description.size = std::max<u64>(bytes, 16U);
        description.usage = usage;
        description.memory = rhi::MemoryUse::Upload;
        cy::Expected<rhi::BufferHandle, cy::Error> made = device->create_buffer(description);
        if (!made) {
            return cy::make_unexpected(made.error());
        }
        out = *made;
        void* mapped = device->buffer_mapped_pointer(out);
        if (mapped == nullptr) {
            return cy::fail(cy::ErrorCode::Internal, "a map buffer is not mapped");
        }
        std::memcpy(mapped, data, bytes);
        return cy::ok();
    }

    /// The textures: the baked albedo and the content's, resident in the device's table.
    [[nodiscard]] Status create_textures(const MapContent& content,
                                         std::vector<u32>& slot_of_texture) noexcept {
        cy::render::RenderServerConfig config;
        config.debug_primitive_capacity = 16;
        config.debug_label_capacity = 4;
        if (Status configured = server.configure(config); !configured) {
            return configured;
        }
        if (Status initialized = server.initialize(); !initialized) {
            return initialized;
        }
        rhi::SamplerDescription sampler;
        sampler.name = "map material sampler";
        if (Status made = textures.initialize(*device, *allocator, sampler); !made) {
            return made;
        }
        std::vector<const map::TextureData*> sources;
        sources.reserve(content.textures.size() + 1U);
        for (const map::TextureData& texture : content.textures) {
            sources.push_back(&texture);
        }
        sources.push_back(&content.albedo);
        const auto first_layer = sources.size();
        map::LayerSet decoded;
        append_layer_textures(content.layers, decoded, sources);
        std::vector<pipeline::TextureUpload> uploads;
        std::vector<cy::render::TextureHandle> handles;
        const auto add = [&](const char* name, cy::render::TextureFormat format, u32 width,
                             u32 height, u32 mips, const std::vector<u8>& bytes) -> Status {
            cy::render::TextureRecord record;
            record.name = cy::Name::intern(name);
            record.format = format;
            record.usage_class = cy::render::TextureUsageClass::Color;
            record.width = width;
            record.height = height;
            record.mip_levels = static_cast<u8>(mips);
            const cy::Expected<cy::render::TextureHandle, cy::Error> handle =
                server.create_texture(record);
            if (!handle) {
                return cy::make_unexpected(handle.error());
            }
            handles.push_back(*handle);
            uploads.push_back(
                pipeline::TextureUpload{*handle, cy::Span<const u8>(bytes.data(), bytes.size())});
            return cy::ok();
        };
        for (const map::TextureData* texture : sources) {
            if (Status added = add("map texture", texture_format(*texture), texture->width,
                                   texture->height, texture->mips, texture->pixels);
                !added) {
                return added;
            }
        }
        // Last, so that the ground's own stay adjacent.
        for (const plants::Image& image : plant_draw.set().images) {
            if (Status added =
                    add("plant texture", plants::texture_format(image), image.width, image.height,
                        rendering::foliage::mip_count(image.width, image.height), image.mips);
                !added) {
                return added;
            }
            report.plant_bytes += image.mips.size();
        }
        if (Status uploaded = textures.upload(
                server, cy::Span<const pipeline::TextureUpload>(uploads.data(), uploads.size()));
            !uploaded) {
            return uploaded;
        }
        for (const cy::render::TextureHandle handle : handles) {
            slot_of_texture.push_back(textures.slot_of(handle));
        }
        resident.resize(textures.resident());
        (void)textures.slots(
            cy::Span<pipeline::MaterialTextureSlot>(resident.data(), resident.size()));
        create_ground(content, cy::Span<const u32>(slot_of_texture.data() + first_layer,
                                                   sources.size() - first_layer));
        recorder.set_draw_pipeline(&State::select_pipeline, this);
        plant_detail = sample::rts::plant_detail(options.ground);
        return cy::ok();
    }

    [[nodiscard]] static cy::render::TextureFormat texture_format(
        const map::TextureData& texture) noexcept {
        switch (texture.format) {
            case map::PixelFormat::Bc7:
                return texture.srgb ? cy::render::TextureFormat::Bc7Srgb
                                    : cy::render::TextureFormat::Bc7Unorm;
            case map::PixelFormat::Bc5:
                return cy::render::TextureFormat::Bc5Unorm;
            case map::PixelFormat::Rgba8:
                break;
        }
        return texture.srgb ? cy::render::TextureFormat::Rgba8Srgb
                            : cy::render::TextureFormat::Rgba8Unorm;
    }

    /// Settle the tier the ground is drawn at, and for a layered one add what it reads: the layers'
    /// textures in their own order, then the layer map's indices and weights. `decoded` holds them
    /// where the device samples no blocks, at half the edge, which is the memory the blocks took
    /// and a little more.
    void append_layer_textures(const map::LayerSet& cooked, map::LayerSet& decoded,
                               std::vector<const map::TextureData*>& sources) {
        const bool blocks = !options.uncompressed_ground &&
                            cy::rendering::layered::samples_layer_blocks(device->capabilities());
        if (!blocks) {
            decoded = cooked;
            if (Status made = map::uncompress_layers(1, decoded); !made) {
                note_ground({GroundTier::Baked, made.error().message});
                return;
            }
        }
        report.ground_blocks = blocks;
        const map::LayerSet& layers = blocks ? cooked : decoded;
        const auto needed = static_cast<u32>(layers.textures.size()) + 2U;
        const auto taken = static_cast<u32>(sources.size());
        const u32 used = taken + static_cast<u32>(plant_draw.set().images.size());
        const u32 room = kFirstFrameTextureSlot - std::min(used, kFirstFrameTextureSlot);
        const GroundChoice choice =
            choose_ground(options.ground, needed, room,
                          device->capabilities().limits().max_bound_descriptor_sets);
        note_ground(choice);
        if (choice.tier == GroundTier::Baked) {
            return;
        }
        for (const map::TextureData& texture : layers.textures) {
            sources.push_back(&texture);
            report.ground_bytes += texture.pixels.size();
        }
        sources.push_back(&layers.indices);
        sources.push_back(&layers.weights);
    }

    void note_ground(const GroundChoice& choice) noexcept {
        report.ground = choice.tier;
        if (choice.reason != nullptr) {
            std::fprintf(stderr, "rts map ground: drawn baked rather than %s: %s\n",
                         ground_tier_name(options.ground), choice.reason);
        }
    }

    /// How the lake meets a layered ground: its surface is opaque, so it is drawn lower than it
    /// lies and the ground in between takes on its look.
    [[nodiscard]] static ShoreLook lake_shore(const map::MapLayout& layout) noexcept {
        ShoreLook shore;
        shore.shallows_metres = kLakeShallows;
        const u32 water = layout.material("water");
        if (water != map::kNoMaterial) {
            shore.water_colour = layout.materials[water].base_colour;
            shore.water_roughness = layout.materials[water].roughness;
        }
        return shore;
    }

    /// `slots` are `append_layer_textures`' own, in its order. A ground that cannot be made leaves
    /// the baked one, which is always there, and says why.
    void create_ground(const MapContent& content, cy::Span<const u32> slots) noexcept {
        const map::LayerSet& layers = content.layers;
        if (report.ground == GroundTier::Baked) {
            return;
        }
        for (usize at = 1; at < slots.size(); ++at) {
            if (slots[at] != slots[0] + at) {
                note_ground({GroundTier::Baked, "the layers' textures are not in adjacent slots"});
                return;
            }
        }
        map::LayerSlots placed;
        placed.first_texture = slots[0];
        placed.indices = slots[slots.size() - 2U];
        placed.weights = slots[slots.size() - 1U];
        cy::Array<u32> table(*allocator);
        const u32 features = ground_tier_features(report.ground);
        const ShoreLook shore = lake_shore(content.layout);
        Status made = map::pack_layers(layers, placed, features, shore, content.terrain, table);
        if (made) {
            made = layered.create(*device, pipelines, table.span());
        }
        if (!made) {
            note_ground({GroundTier::Baked, made.error().message});
            return;
        }
        if ((features & rendering::layered::kLayerWetShore) != 0U) {
            ground_water = content.layout.water_level;
            lake_drop = shore.shallows_metres;
        }
        ground_corner_x = static_cast<f64>(layers.origin_x);
        ground_corner_z = static_cast<f64>(layers.origin_z);
    }

    /// Whether a part's material says that what is drawn in it stands on the terrain.
    [[nodiscard]] bool meets_ground(u32 instance, u32 part) const noexcept {
        if (instance >= instances.size()) {
            return false;
        }
        const std::vector<MeshPart>& parts = meshes[instances[instance].mesh].parts;
        return part < parts.size() && material_meets_ground[parts[part].material];
    }

    [[nodiscard]] const plants::Mesh* plant_of(u32 instance) const noexcept {
        return instance < instances.size() ? meshes[instances[instance].mesh].plant : nullptr;
    }

    /// The ground's draw in the opaque pass is the layered variant's, and a part whose material
    /// meets the ground takes the variant that does. A plant's draws are the plants' in every pass.
    /// Every other draw, and every other depth and shadow, are the frame's own.
    static bool select_pipeline(pipeline::FramePipelineKind kind, const cy::render::DrawItem& item,
                                const rendering::GpuDrawInstance& draw, void* user,
                                pipeline::DrawPipelineSelection& out) noexcept {
        const auto* self = static_cast<const State*>(user);
        if (const plants::Mesh* plant = self->plant_of(draw.instance_slot)) {
            return self->plant_draw.select(kind, plant->parts[item.surface].leaf, out);
        }
        if (kind != pipeline::FramePipelineKind::Opaque || !self->layered.ready()) {
            return false;
        }
        if (draw.instance_slot == kTerrainInstance) {
            self->layered.select(out);
            return true;
        }
        return self->meets_ground(draw.instance_slot, item.surface) &&
               self->layered.select_standing(out);
    }

    void time_passes(rendering::assembly::FrameSinks& sinks) noexcept {
        opaque_time.wrap(sinks.passes[static_cast<usize>(rendering::FramePassKind::Opaque)]);
        shadow_time.wrap(sinks.passes[static_cast<usize>(rendering::FramePassKind::Shadow)]);
        depth_time.wrap(sinks.passes[static_cast<usize>(rendering::FramePassKind::DepthPrepass)]);
    }

    [[nodiscard]] Status set_material(u32 slot, Vec3 colour, f32 roughness, f32 metallic,
                                      Vec3 emission, u32 texture) noexcept {
        const rendering::StandardParameters ids;
        rendering::MaterialTable& table = assembly.materials();
        if (Status defaults = rendering::apply_standard_defaults(program, table, slot, ids);
            !defaults) {
            return defaults;
        }
        if (Status set = table.set_color(program, slot, ids.base_color_factor,
                                         Vec4{colour.x, colour.y, colour.z, 1.0F});
            !set) {
            return set;
        }
        if (Status set = table.set_float(program, slot, ids.roughness_factor, roughness); !set) {
            return set;
        }
        if (Status set = table.set_float(program, slot, ids.metallic_factor, metallic); !set) {
            return set;
        }
        if (Status set = table.set_color(program, slot, ids.emission_color,
                                         Vec4{emission.x, emission.y, emission.z, 1.0F});
            !set) {
            return set;
        }
        return table.set_texture(program, slot, ids.base_color_texture, texture);
    }

    /// A material's normals, and its occlusion, roughness and metalness.
    [[nodiscard]] Status set_relief(u32 slot, u32 normal, u32 data) noexcept {
        const rendering::StandardParameters ids;
        rendering::MaterialTable& table = assembly.materials();
        if (Status set = table.set_texture(program, slot, ids.normal_texture, normal); !set) {
            return set;
        }
        return table.set_texture(program, slot, ids.orm_texture, data);
    }

    [[nodiscard]] Status create_materials(const MapContent& content,
                                          const std::vector<u32>& slot_of_texture) noexcept {
        if (Status described = rendering::describe_standard_material(
                program, cy::Name::intern("standard"), cy::render::ShadingModel::Lit,
                cy::render::BlendMode::Opaque);
            !described) {
            return described;
        }
        const rendering::StandardParameters ids;
        const rendering::ParameterId wanted[4] = {ids.base_color_factor, ids.roughness_factor,
                                                  ids.metallic_factor, ids.emission_color};
        for (u32 word = 0; word < 4U; ++word) {
            const rendering::MaterialParameter* parameter = program.find(wanted[word]);
            if (parameter == nullptr) {
                return cy::fail(cy::ErrorCode::NotFound,
                                "the standard material lacks a parameter the frame reads");
            }
            material_offsets[word] = parameter->offset / 4U;
        }
        const rendering::MaterialParameter* texture = program.find(ids.base_color_texture);
        if (texture == nullptr) {
            return cy::fail(cy::ErrorCode::NotFound, "the standard material has no texture slot");
        }
        material_texture_offsets[0] = texture->offset / 4U;
        const rendering::ParameterId relief[] = {ids.normal_texture, ids.orm_texture};
        for (u32 word = 0; word < std::size(relief); ++word) {
            const rendering::MaterialParameter* parameter = program.find(relief[word]);
            if (parameter == nullptr) {
                return cy::fail(cy::ErrorCode::NotFound,
                                "the standard material lacks a texture the map has");
            }
            material_texture_offsets[word + 1U] = parameter->offset / 4U;
        }

        rendering::MaterialTable& table = assembly.materials();
        const map::MapLayout& layout = content.layout;
        const auto texture_slot = [&](u32 which) -> u32 {
            if (which == map::kNoTexture) {
                return pipeline::kNoMaterialTexture;
            }
            if (which == map::kAlbedoTexture) {
                // After the content's; a layered ground's own textures follow it.
                return slot_of_texture[content.textures.size()];
            }
            return which < content.textures.size() ? slot_of_texture[which]
                                                   : pipeline::kNoMaterialTexture;
        };
        for (const map::MapMaterial& material : layout.materials) {
            cy::Expected<u32, cy::Error> slot = table.allocate();
            if (!slot) {
                return cy::make_unexpected(slot.error());
            }
            material_slots.push_back(*slot);
            material_transparent.push_back(material.blend == map::Blend::Transparent);
            material_meets_ground.push_back(material.meets_ground);
            if (Status set =
                    set_material(*slot, material.base_colour, material.roughness, material.metallic,
                                 material.emission, texture_slot(material.texture));
                !set) {
                return set;
            }
            if (Status set =
                    set_relief(*slot, texture_slot(material.normal), texture_slot(material.data));
                !set) {
                return set;
            }
        }
        team_material = layout.material("team");
        for (u32 team = 0; team < kTeams; ++team) {
            cy::Expected<u32, cy::Error> slot = table.allocate();
            if (!slot) {
                return cy::make_unexpected(slot.error());
            }
            team_slots[team] = *slot;
            const map::MapMaterial* base =
                team_material == map::kNoMaterial ? nullptr : &layout.materials[team_material];
            if (Status set = set_material(*slot, kTeamColours[team],
                                          base == nullptr ? 0.8F : base->roughness, 0.0F,
                                          Vec3{0.0F, 0.0F, 0.0F}, pipeline::kNoMaterialTexture);
                !set) {
                return set;
            }
        }
        const usize images = plant_draw.set().images.size();
        return plant_draw.create(
            *device, pipelines, program, table,
            cy::Span<const u32>(slot_of_texture.data() + (slot_of_texture.size() - images),
                                images));
    }

    /// The instance's surfaces: one a part, its material the map's or its team's colour.
    void fill_surfaces(Instance& instance, const std::vector<map::MeshPart>& parts) {
        instance.surfaces.clear();
        for (usize part = 0; part < parts.size(); ++part) {
            rendering::DrawSurface surface;
            const u32 material = parts[part].material;
            surface.material =
                material == team_material ? team_slots[instance.team] : material_slots[material];
            surface.mesh = instance.mesh;
            surface.surface = static_cast<u32>(part);
            surface.blend = material_transparent[material] ? cy::render::BlendMode::Translucent
                                                           : cy::render::BlendMode::Opaque;
            instance.surfaces.push_back(surface);
        }
    }

    [[nodiscard]] Status add_instance(u32 mesh, const Mat4& world, Vec3 tint, u32 team) noexcept {
        Instance instance;
        instance.mesh = mesh;
        instance.world = world;
        instance.tint = tint;
        instance.team = team;
        fill_surfaces(instance, meshes[mesh].parts);
        rendering::SpatialEntry entry;
        entry.bounds = transform_box(world, meshes[mesh].low, meshes[mesh].high);
        entry.stable_id = kStableIdBase + instances.size();
        entry.gpu_slot = static_cast<u32>(instances.size());
        entry.radius = cy::length(entry.bounds.max - entry.bounds.min) * 0.5F;
        constexpr Vec3 kSway{0.5F, 0.5F, 0.5F};
        instance.bounds = Aabb{entry.bounds.min - kSway, entry.bounds.max + kSway};
        cy::Expected<u32, cy::Error> slot = index.insert(entry);
        if (!slot) {
            return cy::make_unexpected(slot.error());
        }
        instance.index_slot = *slot;
        instances.push_back(std::move(instance));
        return cy::ok();
    }

    /// The trees and bushes, an instance each so that each has its own level and its own sway. A
    /// plant stands where the map's does and is no larger than the kit's was, so that a crown hides
    /// no more of a unit.
    [[nodiscard]] Status add_plants(const MapContent& content, Streams& streams) noexcept {
        const plants::Streams to{&streams.positions, &streams.normals, &streams.uvs,
                                 &streams.places, &streams.indices};
        const map::FoliageData& forest = content.foliage;
        for (u32 which = 0; which < forest.species.size(); ++which) {
            const map::FoliageSpecies& kind = forest.species[which];
            const map::MeshRange& kit = content.props.meshes[kind.mesh];
            const auto first = static_cast<u32>(meshes.size());
            std::vector<Vec3> fits;
            for (plants::Mesh& shape : plant_draw.append(kind.name, to)) {
                DrawMesh mesh;
                mesh.vertex_offset = shape.vertex_offset;
                mesh.low = shape.low;
                mesh.high = shape.high;
                fits.push_back(plants::scale_to_fill(shape.low, shape.high, kit.min, kit.max));
                mesh.plant = &plant_meshes.emplace_back(std::move(shape));
                meshes.push_back(std::move(mesh));
            }
            if (Status placed = place_plants(forest, which, first, fits); !placed) {
                return placed;
            }
        }
        return cy::ok();
    }

    /// Every plant of species `which`, as one of the shapes from mesh `first`.
    [[nodiscard]] Status place_plants(const map::FoliageData& forest, u32 which, u32 first,
                                      const std::vector<Vec3>& fits) noexcept {
        const map::FoliageSpecies& kind = forest.species[which];
        for (const map::FoliagePlant& plant : forest.plants) {
            if (plant.species != which || fits.empty()) {
                continue;
            }
            const u32 shape = plant.variation % static_cast<u32>(fits.size());
            const f32 shade = static_cast<f32>(plant.variation) / 255.0F;
            const Mat4 world = plants::plant_placement(plant.position, plant.tilt_x, plant.tilt_z,
                                                       plant.yaw, plant.scale) *
                               Mat4::from_scale(fits[shape]);
            const Vec3 tint = kind.tint_a + ((kind.tint_b - kind.tint_a) * shade);
            if (Status placed = add_instance(first + shape, world,
                                             cy::cwise_mul(tint, plant_tint(kind.name)), 0);
                !placed) {
                return placed;
            }
            instances.back().wind_phase = rendering::foliage::instance_phase(plant.yaw);
            report.grown += 1;
        }
        return cy::ok();
    }

    [[nodiscard]] Status create_geometry(const MapContent& content) noexcept {
        Streams streams;
        // The ground, then the kit: mesh 0 is the terrain and the kit follows in its own order.
        streams.add_library(content.ground, meshes);
        const auto kit = static_cast<u32>(meshes.size());
        streams.add_library(content.props, meshes);
        std::vector<FoliageBatch> batches;
        build_foliage(content, plant_draw, streams, batches);

        // THE INSTANCES: the terrain first, then the plants as their geometry is added; the
        // placements, the scatter, the figures, the camp's tower and the crate follow below.
        if (Status placed = add_instance(0, Mat4::identity(), Vec3{1.0F, 1.0F, 1.0F}, 0); !placed) {
            return placed;
        }
        if (Status planted = add_plants(content, streams); !planted) {
            return planted;
        }

        // THE WORKER: its UVs in the frame's stream — the skinning pass leaves them alone — and
        // its indices in the frame's index buffer; its positions and frames are the skinning
        // pass's own.
        const map::SkinnedMesh& worker = content.worker;
        worker_uv_base = static_cast<i32>(streams.positions.size());
        for (usize vertex = 0; vertex < worker.positions.size(); ++vertex) {
            streams.vertex(worker.positions[vertex], worker.normals[vertex], worker.uvs[vertex]);
        }
        worker_mesh_index_base = static_cast<u32>(streams.indices.size());
        streams.indices.insert(streams.indices.end(), worker.indices.begin(), worker.indices.end());
        for (const map::MeshPart& part : worker.parts) {
            map::MeshPart placed = part;
            placed.first_index += worker_mesh_index_base;
            worker_parts.push_back(placed);
        }

        if (Status made = upload_buffer("map positions", streams.positions.data(),
                                        streams.positions.size() * sizeof(Vec3),
                                        rhi::BufferUsage::Vertex, positions);
            !made) {
            return made;
        }
        if (Status made = upload_buffer("map normals", streams.normals.data(),
                                        streams.normals.size() * sizeof(u16),
                                        rhi::BufferUsage::Vertex, normals);
            !made) {
            return made;
        }
        if (Status made =
                upload_buffer("map uvs", streams.uvs.data(), streams.uvs.size() * sizeof(Vec2),
                              rhi::BufferUsage::Vertex, uvs);
            !made) {
            return made;
        }
        if (Status made = upload_buffer("map places", streams.places.data(),
                                        streams.places.size() * sizeof(Vec2),
                                        rhi::BufferUsage::Vertex, places);
            !made) {
            return made;
        }
        if (Status made = upload_buffer("map indices", streams.indices.data(),
                                        streams.indices.size() * sizeof(u32),
                                        rhi::BufferUsage::Index, indices);
            !made) {
            return made;
        }
        report.triangles = static_cast<u32>(streams.indices.size() / 3U);
        report.plants = static_cast<u32>(content.foliage.plants.size());

        // THE SKINNED WORKER, once, and a figure of it for every unit the frame has room for.
        rendering::skinning::SkinnedSceneDescription description;
        description.max_mesh_vertices = static_cast<u32>(worker.positions.size());
        description.max_instance_vertices = static_cast<u32>(worker.positions.size()) * figures;
        description.max_pose_matrices = kJoints * figures * 2U;
        description.max_meshes = 1;
        description.max_instances = figures;
        if (Status made = skins.create(*device, description); !made) {
            return made;
        }
        std::vector<cy::render::PackedNormalTangent> frames;
        std::vector<cy::render::geometry::GpuSkinInfluence> influences;
        for (usize vertex = 0; vertex < worker.positions.size(); ++vertex) {
            frames.push_back(cy::render::pack_normal_tangent(
                worker.normals[vertex], any_tangent(worker.normals[vertex]), 1.0F));
            const u8 bones[4] = {worker.joints[vertex], 0, 0, 0};
            const u8 weights[4] = {255, 0, 0, 0};
            influences.push_back(cy::render::geometry::skin_influence(bones, weights));
        }
        rendering::skinning::SkinnedMeshDescription mesh;
        mesh.positions = cy::Span<const Vec3>(worker.positions.data(), worker.positions.size());
        mesh.frames = cy::Span<const cy::render::PackedNormalTangent>(frames.data(), frames.size());
        mesh.influences = cy::Span<const cy::render::geometry::GpuSkinInfluence>(influences.data(),
                                                                                 influences.size());
        mesh.bone_count = worker.joint_count;
        cy::Expected<rendering::skinning::SkinnedMeshId, cy::Error> added = skins.add_mesh(mesh);
        if (!added) {
            return cy::make_unexpected(added.error());
        }

        for (const map::Placement& placement : content.layout.placements) {
            Vec3 position = placement.position;
            if (placement.kind == map::PlacementKind::Water) {
                position.y -= lake_drop;
            }
            const Mat4 world = placement_matrix(position, placement.yaw, placement.scale);
            if (Status placed = add_instance(kit + placement.mesh, world, placement.tint,
                                             std::min<u32>(placement.team, kTeams - 1U));
                !placed) {
                return placed;
            }
        }
        for (FoliageBatch& batch : batches) {
            const map::FoliageSpecies& species = content.foliage.species[batch.species];
            const f32 t = (static_cast<f32>(batch.bucket) + 0.5F) / static_cast<f32>(kTintBuckets);
            const Vec3 tint = species.tint_a + ((species.tint_b - species.tint_a) * t);
            meshes.push_back(std::move(batch.mesh));
            if (Status placed = add_instance(static_cast<u32>(meshes.size() - 1U),
                                             Mat4::from_translation(batch.origin), tint, 0);
                !placed) {
                return placed;
            }
        }
        // A figure's mesh: the worker's parts, which the geometry lookup draws from the skinning
        // pass's output, and a generous box — a posed figure stays inside two metres.
        DrawMesh figure;
        figure.parts = worker_parts;
        figure.low = Vec3{-0.8F, 0.0F, -0.8F};
        figure.high = Vec3{0.8F, 2.2F, 0.8F};
        meshes.push_back(figure);
        const auto figure_mesh = static_cast<u32>(meshes.size() - 1U);
        first_figure = static_cast<u32>(instances.size());
        for (u32 which = 0; which < figures; ++which) {
            const u32 team = figure_team(which);
            if (Status placed = add_instance(figure_mesh, Mat4::from_translation(kParked),
                                             Vec3{1.0F, 1.0F, 1.0F}, team);
                !placed) {
                return placed;
            }
            cy::Expected<rendering::skinning::SkinnedInstance, cy::Error> skinned =
                skins.add_instance(*added);
            if (!skinned) {
                return cy::make_unexpected(skinned.error());
            }
            instances.back().skinned = *skinned;
        }
        const u32 tower_mesh = kit + content.props.find("watchtower");
        const u32 crate_mesh = kit + content.props.find("crate");
        if (tower_mesh < kit || crate_mesh < kit) {
            return cy::fail(cy::ErrorCode::NotFound, "the map's kit has no watchtower or crate");
        }
        watchtower = static_cast<u32>(instances.size());
        if (Status placed = add_instance(tower_mesh, Mat4::from_translation(kParked),
                                         Vec3{1.0F, 1.0F, 1.0F}, 2);
            !placed) {
            return placed;
        }
        crate = static_cast<u32>(instances.size());
        if (Status placed = add_instance(crate_mesh, Mat4::from_translation(kParked),
                                         Vec3{1.0F, 1.0F, 1.0F}, 0);
            !placed) {
            return placed;
        }
        if (battle) {
            // Red's buildings, drawn from the kit where the session placed them.
            const u32 barracks_mesh = kit + content.props.find("barracks");
            const u32 meshes_of[battle::kBuildingCount] = {tower_mesh, barracks_mesh};
            for (u32 building = 0; building < battle::kBuildingCount; ++building) {
                battle_buildings[building] = static_cast<u32>(instances.size());
                if (Status placed =
                        add_instance(meshes_of[building], Mat4::from_translation(kParked),
                                     Vec3{1.0F, 1.0F, 1.0F}, 2);
                    !placed) {
                    return placed;
                }
            }
        }
        rows.resize(instances.size());
        poses.assign(static_cast<usize>(figures) * kJoints, Mat4::identity());
        headings.assign(figures, Heading{});
        fell_at.assign(figures, -1.0F);
        report.instances = static_cast<u32>(instances.size());

        pipeline::GeometrySource source;
        source.streams[pipeline::kPositionStream] = positions;
        source.streams[pipeline::kNormalStream] = normals;
        source.streams[pipeline::kUvStream] = uvs;
        source.lightmap_uvs = places;
        source.geometry = &State::geometry;
        source.user = this;
        recorder.set_geometry(source);
        return cy::ok();
    }

    /// The side figure `which` is drawn as: blue's workers; the company's two groups, or each
    /// battle unit's own team; red's raiders.
    [[nodiscard]] u32 figure_team(u32 which) const noexcept {
        if (which < kMaxWorkers) {
            return 1;
        }
        if (which >= kMaxWorkers + lockstep_slots) {
            return 2;
        }
        const u32 member = which - kMaxWorkers;
        if (!battle) {
            return member >= kCompanySize / 2U ? 3U : 1U;
        }
        const cy::game_backend::LockstepSession* session = host->lockstep();
        if (session == nullptr) {
            return 1;
        }
        const auto state = session->combatant(member);
        return state && state->armed && state->team == battle::kRed ? 2U : 1U;
    }

    [[nodiscard]] Status create_targets() noexcept {
        rhi::BufferDescription host_copy;
        host_copy.name = "map readback";
        host_copy.size = u64{options.width} * options.height * 4U;
        host_copy.usage = rhi::BufferUsage::TransferDestination;
        host_copy.memory = rhi::MemoryUse::Readback;
        cy::Expected<rhi::BufferHandle, cy::Error> buffer = device->create_buffer(host_copy);
        if (!buffer) {
            return cy::make_unexpected(buffer.error());
        }
        readback = *buffer;
        rhi::TextureDescription out;
        out.name = "map output";
        out.format = kOutputFormat;
        out.extent = rhi::Extent3D{options.width, options.height, 1};
        // Sampled too, for the window's present pass, which draws it onto the swapchain image.
        out.usage = rhi::TextureUsage::ColorAttachment | rhi::TextureUsage::TransferSource |
                    rhi::TextureUsage::Sampled;
        cy::Expected<rhi::TextureHandle, cy::Error> made = device->create_texture(out);
        if (!made) {
            return cy::make_unexpected(made.error());
        }
        output = *made;
        if (!options.shadows) {
            return cy::ok();
        }
        rhi::TextureDescription colour;
        colour.name = "map shadow map";
        colour.format = rhi::Format::R32Sfloat;
        colour.extent = rhi::Extent3D{kShadowExtent, kShadowExtent, 1};
        colour.usage = rhi::TextureUsage::ColorAttachment | rhi::TextureUsage::Sampled;
        cy::Expected<rhi::TextureHandle, cy::Error> map_colour = device->create_texture(colour);
        if (!map_colour) {
            return cy::make_unexpected(map_colour.error());
        }
        shadow_color = *map_colour;
        rhi::TextureDescription depth;
        depth.name = "map shadow depth";
        depth.format = rhi::Format::D32Sfloat;
        depth.extent = rhi::Extent3D{kShadowExtent, kShadowExtent, 1};
        depth.usage = rhi::TextureUsage::DepthStencilAttachment;
        cy::Expected<rhi::TextureHandle, cy::Error> map_depth = device->create_texture(depth);
        if (!map_depth) {
            return cy::make_unexpected(map_depth.error());
        }
        shadow_depth = *map_depth;
        rhi::TextureViewDescription view_description;
        view_description.texture = shadow_color;
        cy::Expected<rhi::TextureViewHandle, cy::Error> made_view =
            device->create_texture_view(view_description);
        if (!made_view) {
            return cy::make_unexpected(made_view.error());
        }
        shadow_view = *made_view;
        return cy::ok();
    }

    /// `--play`'s selection outlines: the engine's component registered in the host's world, so
    /// the game finds it by name, and the pass over the frame's pipelines.
    [[nodiscard]] Status create_outlines(RtsHost& from) noexcept {
        auto registered = rendering::selection::register_selection_highlight(from.world());
        if (!registered) {
            return cy::make_unexpected(registered.error());
        }
        highlight_component = *registered;
        if (!rendering::selection::OutlinePass::supported(*device)) {
            return cy::fail(cy::ErrorCode::Unsupported,
                            "the device cannot draw selection outlines");
        }
        rendering::selection::OutlinePassDescription description;
        description.width = options.width;
        description.height = options.height;
        return outline.create(*device, pipelines, description);
    }

    // --- The frame's lookups ---------------------------------------------------------------------

    static cy::Span<const rendering::DrawSurface> surfaces(
        const rendering::VisibleInstance& visible, void* user) noexcept {
        auto* self = static_cast<State*>(user);
        if (visible.gpu_slot >= self->instances.size()) {
            return {};
        }
        Instance& instance = self->instances[visible.gpu_slot];
        if (const plants::Mesh* plant = self->meshes[instance.mesh].plant) {
            const plants::Sight sight{
                self->seen.intersects(instance.bounds),
                self->options.shadows && self->lit.intersects(instance.bounds)};
            plants::choose_draws(*plant, visible.coverage, sight, self->plant_detail,
                                 instance.level, instance.surfaces);
        }
        return {instance.surfaces.data(), instance.surfaces.size()};
    }

    static bool geometry(const cy::render::DrawItem& item, const rendering::GpuDrawInstance& draw,
                         void* user, pipeline::DrawGeometry& out) noexcept {
        auto* self = static_cast<State*>(user);
        if (draw.instance_slot >= self->instances.size()) {
            return false;
        }
        const Instance& instance = self->instances[draw.instance_slot];
        const DrawMesh& mesh = self->meshes[instance.mesh];
        if (mesh.plant != nullptr) {
            const plants::DrawPart& part = mesh.plant->parts[item.surface];
            out.indices = self->indices;
            out.wide_indices = true;
            out.index_count = part.index_count;
            out.first_index = part.first_index;
            out.vertex_offset = mesh.vertex_offset;
            return true;
        }
        if (item.surface >= mesh.parts.size()) {
            return false;
        }
        const map::MeshPart& part = mesh.parts[item.surface];
        if (instance.skinned.valid()) {
            rendering::skinning::SkinnedDrawMesh skinned;
            skinned.indices = self->indices;
            skinned.wide_indices = true;
            skinned.index_count = part.index_count;
            skinned.first_index = part.first_index;
            skinned.static_vertex_offset = self->worker_uv_base;
            return rendering::skinning::skinned_draw_geometry(self->skins, instance.skinned,
                                                              skinned, out);
        }
        out.indices = self->indices;
        out.wide_indices = true;
        out.index_count = part.index_count;
        out.first_index = part.first_index;
        out.vertex_offset = mesh.vertex_offset;
        return true;
    }

    // --- One frame -------------------------------------------------------------------------------

    void set_camera(RtsHost& from) noexcept {
        const f32 aspect = static_cast<f32>(options.width) / static_cast<f32>(options.height);
        if (options.view == MapView::Game) {
            eye = from.camera_position();
            forward = cy::normalize(from.camera_forward());
            fov = from.camera_fov();
            focus = from.camera_focus();
        } else if (options.view == MapView::Fixed) {
            eye = options.eye;
            focus = options.target;
            forward = cy::normalize(focus - eye);
            fov = 0.9F;
        } else if (battle) {
            // A slow half orbit round the battle, low enough to see the blows and the blasts.
            const f32 t = static_cast<f32>(frame) / static_cast<f32>(battle::kTicks);
            const f32 angle = -0.5F + (1.4F * t);
            focus = Vec3{14.0F + (10.0F * t), 0.0F, -41.0F};
            const Vec3 offset{std::sin(angle) * 24.0F, 26.0F, std::cos(angle) * 24.0F};
            eye = focus + offset;
            forward = cy::normalize(focus - eye);
            fov = 0.8F;
        } else {
            // A slow orbit over the level and the company's field, looking down as an RTS does,
            // steep enough that the map's edge never comes into the frame.
            const f32 t = static_cast<f32>(frame) / 420.0F;
            const f32 angle = 0.15F + (0.8F * t);
            focus = Vec3{16.0F - (2.0F * t), 0.0F, 14.0F - (34.0F * t)};
            const Vec3 offset{std::sin(angle) * 26.0F, 46.0F, std::cos(angle) * 26.0F};
            eye = focus + offset;
            forward = cy::normalize(focus - eye);
            fov = 0.85F;
        }
        view = cy::look_at(eye, eye + forward, Vec3{0.0F, 1.0F, 0.0F});
        relative_view = cy::look_at(Vec3{0.0F, 0.0F, 0.0F}, forward, Vec3{0.0F, 1.0F, 0.0F});
        projection = cy::perspective_reversed_z(fov, aspect, kNear, kFar);

        // THE SUN'S MAP follows the ground the camera frames: an orthographic box over it, a
        // camera-relative transform as the frame's rows are.
        shadow_radius = options.view == MapView::Game ? 40.0F : 72.0F;
        const Vec3 travel = cy::normalize(sun_travel);
        const Vec3 centre = focus - eye;
        const Vec3 light_eye = centre - (travel * (shadow_radius * 2.5F));
        const Mat4 light_view = cy::look_at(light_eye, centre, Vec3{0.0F, 1.0F, 0.0F});
        const Mat4 light_projection =
            cy::orthographic_reversed_z(-shadow_radius, shadow_radius, -shadow_radius,
                                        shadow_radius, 0.5F, shadow_radius * 5.0F);
        shadow_to_clip = light_projection * light_view;
        seen = cy::Frustum::from_view_projection(projection * view);
        lit =
            cy::Frustum::from_view_projection(shadow_to_clip * Mat4::from_translation(eye * -1.0F));
    }

    void place_rows() noexcept {
        for (usize slot = 0; slot < instances.size(); ++slot) {
            const Instance& instance = instances[slot];
            pipeline::InstanceTransform& row = rows[slot];
            for (u32 column = 0; column < 4U; ++column) {
                row.row0[column] = instance.world.at(0, column);
                row.row1[column] = instance.world.at(1, column);
                row.row2[column] = instance.world.at(2, column);
            }
            row.row0[3] -= eye.x;
            row.row1[3] -= eye.y;
            row.row2[3] -= eye.z;
            row.tint[0] = instance.tint.x;
            row.tint[1] = instance.tint.y;
            row.tint[2] = instance.tint.z;
            row.tint[3] = instance.wind_phase;
        }
    }

    [[nodiscard]] Status move(u32 slot, const Mat4& world) noexcept {
        Instance& instance = instances[slot];
        instance.world = world;
        const DrawMesh& mesh = meshes[instance.mesh];
        return index.update(instance.index_slot, transform_box(world, mesh.low, mesh.high));
    }

    /// The ground a figure stands on: the level's floor inside it, the cooked terrain outside.
    [[nodiscard]] f32 ground(f32 x, f32 z) const noexcept {
        return terrain == nullptr ? 0.0F : terrain->height_at(x, z);
    }

    /// Every figure where its source put it, and its pose for this frame.
    [[nodiscard]] Status place_figures(RtsHost& from) noexcept {
        clock += kFrameSeconds;
        report.enemies_shown = 0;
        report.enemies_hidden = 0;
        for (u32 which = 0; which < figures; ++which) {
            Mat4* pose = poses.data() + (static_cast<usize>(which) * kJoints);
            Vec3 at = kParked;
            const f32* heading = nullptr;
            f32 stated = 0.0F;
            if (which < kMaxWorkers) {
                place_worker(from, which, pose, at);
            } else if (which < kMaxWorkers + lockstep_slots) {
                heading = place_lockstep(from, which, pose, at, stated);
            } else {
                poser.pose(false, clock + static_cast<f32>(which), pose);
                at = camp_position(from, which - (kMaxWorkers + lockstep_slots));
                ++(at.y == kParked.y ? report.enemies_hidden : report.enemies_shown);
                stated = std::atan2(16.0F - at.x, 16.0F - at.z);
                heading = &stated;
            }
            headings[which].follow(at, heading);
            if (Status moved = move(first_figure + which,
                                    Mat4::from_translation(at) * yaw_matrix(headings[which].yaw));
                !moved) {
                return moved;
            }
        }
        // THE POSES, uploaded whole: a few dozen figures of eight joints is a few kilobytes.
        if (Status uploaded = skins.upload_poses(cy::Span<const Mat4>(poses.data(), poses.size()),
                                                 0, static_cast<u32>(poses.size()));
            !uploaded) {
            return uploaded;
        }
        for (u32 which = 0; which < figures; ++which) {
            if (Status set =
                    skins.set_pose(instances[first_figure + which].skinned, which * kJoints);
                !set) {
                return set;
            }
        }
        return cy::ok();
    }

    /// A worker of the game's: where its node stands, posed by the engine's animation system.
    void place_worker(RtsHost& from, u32 which, Mat4* pose, Vec3& at) noexcept {
        if (which >= from.unit_count()) {
            poser.pose(false, clock, pose);
            return;
        }
        const CyEntity unit = from.unit(which);
        at = from.unit_position(unit);
        const cy::Span<const Mat4> animated = from.unit_pose(unit);
        if (animated.size() >= kJoints) {
            std::copy(animated.begin(), animated.begin() + kJoints, pose);
        } else {
            poser.pose(false, clock, pose);
        }
    }

    /// A unit of the lockstep session, on its field: walking or standing — and in a battle
    /// striking, or fallen where it fell — drawn by blue's fog. Returns the heading it states.
    [[nodiscard]] const f32* place_lockstep(RtsHost& from, u32 which, Mat4* pose, Vec3& at,
                                            f32& stated) noexcept {
        const u32 member = which - kMaxWorkers;
        cy::game_backend::LockstepUnitState unit;
        if (!from.company_unit(member, unit)) {
            poser.pose(false, clock, pose);
            return nullptr;
        }
        const auto one = static_cast<f64>(cy::detmath::Fixed::kOneRaw);
        const f32 x = static_cast<f32>(static_cast<f64>(unit.position.x.raw) / one) + company_x;
        const f32 z = static_cast<f32>(static_cast<f64>(unit.position.y.raw) / one) + company_z;
        at = Vec3{x, ground(x, z), z};
        if (!company_shown(from, member, at)) {
            at = kParked;
        }
        const f64 turn = static_cast<f64>(unit.heading.raw) / 4294967296.0;
        const f32 h = static_cast<f32>(turn * 2.0 * std::numbers::pi);
        stated = std::atan2(std::cos(h), std::sin(h));
        const f32 phase = clock + (0.13F * static_cast<f32>(which));
        const Motion motion = battle ? battle_motion(from, member, unit) : idle_or_walk(unit);
        if (motion == Motion::Fall) {
            fell_at[which] = fell_at[which] < 0.0F ? clock : fell_at[which];
            poser.pose(Motion::Fall, clock - fell_at[which], pose);
            return &headings[which].yaw;
        }
        poser.pose(motion, phase, pose);
        if (motion == Motion::Attack) {
            // Facing what it strikes.
            stated = attack_heading(from, member, at, stated);
            return &stated;
        }
        return unit.moving ? &stated : nullptr;
    }

    [[nodiscard]] static Motion idle_or_walk(
        const cy::game_backend::LockstepUnitState& unit) noexcept {
        return unit.moving ? Motion::Walk : Motion::Idle;
    }

    /// What a battle unit is doing, from its combat state.
    [[nodiscard]] static Motion battle_motion(
        const RtsHost& from, u32 member, const cy::game_backend::LockstepUnitState& unit) noexcept {
        const auto fighter = from.lockstep()->combatant(member);
        if (!fighter || !fighter->armed) {
            return idle_or_walk(unit);
        }
        if (!fighter->alive) {
            return Motion::Fall;
        }
        if (fighter->engaged) {
            return Motion::Attack;
        }
        return idle_or_walk(unit);
    }

    /// The yaw that faces a striking unit's target, or `otherwise`.
    [[nodiscard]] static f32 attack_heading(const RtsHost& from, u32 member, Vec3 at,
                                            f32 otherwise) noexcept {
        const cy::game_backend::LockstepSession* session = from.lockstep();
        const auto fighter = session->combatant(member);
        if (!fighter || !fighter->target.some()) {
            return otherwise;
        }
        cy::detmath::FixedVec2 target;
        if (fighter->target.kind == cy::game_backend::LockstepTargetKind::Structure) {
            const auto building = session->structure(fighter->target.index);
            if (!building) {
                return otherwise;
            }
            target = building->position;
        } else {
            const auto enemy = session->unit(fighter->target.index);
            if (!enemy) {
                return otherwise;
            }
            target = enemy->position;
        }
        const Vec3 there = field_to_level(target);
        return std::atan2(there.x - at.x, there.z - at.z);
    }

    /// Red's buildings where the session placed them: drawn where the viewer has explored,
    /// darkened as they are damaged, and sunk and tilted once they fall.
    [[nodiscard]] Status place_buildings(const RtsHost& from) noexcept {
        const cy::game_backend::LockstepSession* session = from.lockstep();
        if (session == nullptr) {
            return cy::ok();
        }
        for (u32 building = 0; building < battle::kBuildingCount; ++building) {
            const auto state = session->structure(building);
            Mat4 world = Mat4::from_translation(kParked);
            Vec3 tint{1.0F, 1.0F, 1.0F};
            if (state) {
                Vec3 at = field_to_level(state->position);
                at.y = ground(at.x, at.z);
                const bool explored =
                    !options.fog || from.fog().grid().at(viewer, fog_raw(at.x), fog_raw(at.z)) !=
                                        gfog::CellState::Unexplored;
                const f32 left = state->max_health == 0 ? 0.0F
                                                        : static_cast<f32>(state->health) /
                                                              static_cast<f32>(state->max_health);
                const f32 shade = 0.35F + (0.65F * left);
                tint = Vec3{shade, shade * 0.95F, shade * 0.9F};
                Mat4 placed = Mat4::from_translation(at);
                if (!state->standing) {
                    // A ruin: two thirds sunk into the ground, leaning, charred.
                    placed = Mat4::from_translation(Vec3{at.x, at.y - 2.2F, at.z}) *
                             tilt_matrix(0.32F, -0.18F);
                    tint = Vec3{0.18F, 0.16F, 0.15F};
                }
                world = explored ? placed : Mat4::from_translation(kParked);
            }
            instances[battle_buildings[building]].tint = tint;
            if (Status moved = move(battle_buildings[building], world); !moved) {
                return moved;
            }
        }
        return cy::ok();
    }

    /// Whether company unit `member` is drawn: the viewer's own always are; another side's only
    /// where the viewer sees it now. Counted for the report.
    [[nodiscard]] bool company_shown(const RtsHost& from, u32 member, Vec3 at) noexcept {
        cy::gameplay::TeamId owner = member < kCompanySize / 2U ? kBlue : kCompanyRival;
        if (battle) {
            owner = figure_team(kMaxWorkers + member) == 2U ? battle::kRed : kBlue;
        }
        if (owner == viewer) {
            return true;
        }
        const bool shown = !options.fog || shown_by_fog(from.fog().grid(), viewer, owner, at);
        ++(shown ? report.enemies_shown : report.enemies_hidden);
        return shown;
    }

    /// Where camp member `index` is drawn by blue's sight: where it stands, where blue last saw it,
    /// or nowhere.
    [[nodiscard]] Vec3 camp_position(const RtsHost& from, u32 member) const noexcept {
        if (!options.fog) {
            return Vec3{kCamp[member].at.x, ground(kCamp[member].at.x, kCamp[member].at.z),
                        kCamp[member].at.z};
        }
        const gfog::FogOfWar& grid = from.fog().grid();
        switch (grid.sight(viewer, from.camp(member))) {
            case gfog::UnitSight::Visible:
                return Vec3{kCamp[member].at.x, 0.0F, kCamp[member].at.z};
            case gfog::UnitSight::Ghost: {
                const gfog::FogGhost* ghost = grid.ghost(viewer, from.camp(member));
                return Vec3{static_cast<f32>(static_cast<f64>(ghost->x_raw) / 4294967296.0), 0.0F,
                            static_cast<f32>(static_cast<f64>(ghost->z_raw) / 4294967296.0)};
            }
            case gfog::UnitSight::Hidden:
                break;
        }
        return kParked;
    }

    /// The viewer's field: the host's grid as it is, every cell of the map the simulation's.
    [[nodiscard]] Status fog_field(const RtsHost& from) noexcept {
        const gfog::FogOfWar& grid = from.fog().grid();
        if (Status written =
                grid.write_states(viewer, cy::Span<cy::u8>(fog_states.data(), fog_states.size()));
            !written) {
            return written;
        }
        if (Status set =
                field->set_states(cy::Span<const u8>(fog_states.data(), fog_states.size()));
            !set) {
            return set;
        }
        if (frame == 0) {
            field->snap();
        } else {
            field->advance(kFrameSeconds);
        }
        return cy::ok();
    }

    /// The minimap's fog: blue's field over the level, composed into the atlas page the game's HUD
    /// shows on its minimap (ABI 1.10), as `render.rts_api_hud` composes it.
    [[nodiscard]] Status minimap_page(const RtsHost& from) noexcept {
        if (!options.fog || field == nullptr || frame % kMinimapFogEvery != 0U) {
            return cy::ok();
        }
        if (topo != nullptr) {
            return topographic_page(from);
        }
        // The frame's own field over the level's square, the minimap's map: the two never disagree.
        if (Status composed = fow::compose_minimap_fog(
                field->texels(), field->width(), field->height(), fog_placement, minimap_region,
                kMinimapFogTexels, kMinimapFogTexels, fow::MinimapFogStyle{},
                cy::Span<u32>(minimap_fog.data(), minimap_fog.size()));
            !composed) {
            return composed;
        }
        return ui.upload_atlas(kMinimapFogPage, rhi::Format::Rgba8Unorm, kMinimapFogTexels,
                               kMinimapFogTexels,
                               cy::Span<const u8>(reinterpret_cast<const u8*>(minimap_fog.data()),
                                                  minimap_fog.size() * sizeof(u32)));
    }

    /// ABI 1.16: what the battle adds to a frame — red's buildings, the lights the game's blasts
    /// flash, and the particles its effects throw.
    [[nodiscard]] Status battle_frame(const RtsHost& from) noexcept {
        if (Status placed = place_buildings(from); !placed) {
            return placed;
        }
        if (Status sized = lights.resize(1); !sized) {
            return sized;
        }
        if (Status appended = from.battle()->append_lights(lights); !appended) {
            return appended;
        }
        report.lights_peak = std::max(report.lights_peak, static_cast<u32>(lights.size() - 1U));
        particles.clear();
#if defined(CY_RTS_API_EFFECTS)
        return from.battle()->publish_particles(eye, particles);
#else
        return cy::ok();
#endif
    }

    /// The particles, drawn by the frame's transparent pass.
    [[nodiscard]] Status attach_effects(u32 slot) noexcept {
        recorder.clear_extensions();
        effect.reset_report();
        if (particles.empty()) {
            return cy::ok();
        }
        if (Status uploaded = effect.upload(slot, particles.span()); !uploaded) {
            return uploaded;
        }
        return recorder.add_extension(effect.extension());
    }

    /// ABI 1.16: the battle's minimap — the map baked from above, blue's fog over it, and the units
    /// and buildings blue may see as icons — on the page the game's HUD shows.
    [[nodiscard]] Status topographic_page(const RtsHost& from) noexcept {
        battle_icons(from);
        const auto started = std::chrono::steady_clock::now();
        if (Status composed = topo->compose(
                field->texels(), field->width(), field->height(), fog_placement,
                cy::Span<const cy::rendering::minimap::MinimapIcon>(icons.data(), icons.size()));
            !composed) {
            return composed;
        }
        report.minimap_ms += since_ms(started);
        report.minimap_composed += 1;
        const cy::Span<const u32> image = topo->image();
        const cy::Span<const u8> bytes(reinterpret_cast<const u8*>(image.data()),
                                       image.size() * 4U);
        // Made once; from then on replaced inside the frame's own graph, in the page it has, so a
        // minimap redrawn while the battle runs costs the frame nothing but its copy. With
        // `--minimap-upload` the page is made anew each time, which costs a texture and its view.
        if (!ui.has_atlas(kMinimapFogPage) || options.minimap_upload) {
            return ui.upload_atlas(kMinimapFogPage, rhi::Format::Rgba8Unorm, kTopoTexels,
                                   kTopoTexels, bytes);
        }
        return ui.stage_atlas(kMinimapFogPage, bytes);
    }

    /// The icons the viewer's minimap shows: its own side's units always; the enemy's only where it
    /// sees them now; red's buildings where it has explored, a ruin once fallen.
    void battle_icons(const RtsHost& from) noexcept {
        using cy::rendering::minimap::IconShape;
        using cy::rendering::minimap::MinimapIcon;
        constexpr u32 kBlueIcon = 0x2F6BFFU;
        constexpr u32 kRedIcon = 0xE5392BU;
        icons.clear();
        const gfog::FogOfWar& grid = from.fog().grid();
        for (u32 worker = 0; worker < from.unit_count(); ++worker) {
            const Vec3 at = from.unit_position(from.unit(worker));
            icons.push_back(MinimapIcon{at.x, at.z, kBlueIcon, IconShape::Dot, 2.2F, true});
        }
        const cy::game_backend::LockstepSession* session = from.lockstep();
        for (u32 building = 0; session != nullptr && building < session->structures(); ++building) {
            const auto state = session->structure(building);
            const Vec3 at = field_to_level(state->position);
            if (grid.at(viewer, fog_raw(at.x), fog_raw(at.z)) == gfog::CellState::Unexplored) {
                continue;
            }
            icons.push_back(MinimapIcon{at.x, at.z, state->standing ? kRedIcon : 0x3A3530U,
                                        IconShape::Square, 3.5F, true});
        }
        for (u32 unit = 0; session != nullptr && unit < session->units(); ++unit) {
            const auto fighter = session->combatant(unit);
            const auto state = session->unit(unit);
            if (!fighter || !state || !fighter->alive) {
                continue;
            }
            const Vec3 at = field_to_level(state->position);
            const bool red = fighter->team == battle::kRed;
            if (fighter->team != viewer && !shown_by_fog(grid, viewer, fighter->team, at)) {
                continue;
            }
            icons.push_back(
                MinimapIcon{at.x, at.z, red ? kRedIcon : kBlueIcon, IconShape::Dot, 1.6F, true});
        }
    }

    /// Bake the battle's minimap from the map: its heights, its painted colours, its roads and its
    /// lake (map/map_minimap.h).
    [[nodiscard]] Status bake_topographic(const MapContent& content) noexcept {
        const map::MinimapBake bake = map::minimap_bake(content, minimap_region, kTopoTexels);
        topo = std::make_unique<cy::rendering::minimap::TopographicMinimap>(*allocator);
        const auto started = std::chrono::steady_clock::now();
        const Status baked = topo->bake(bake.input, bake.style);
        report.minimap_bake_ms = since_ms(started);
        return baked;
    }

    // --- The frame's hooks, in the order the frame runs them -------------------------------------

    [[nodiscard]] Status before_assemble(rendering::assembly::AssemblyView& assembly_view,
                                         rendering::assembly::FrameSinks& sinks) noexcept {
        if (Status declared = skins.declare(graph, frame); !declared) {
            return declared;
        }
        const cy::Span<const rendering::ResourceId> reads = skins.vertex_reads();
        if (options.outlines) {
            // The outlined figures are skinned: the mask draws them from the skinning pass's
            // output, so it is ordered after it.
            if (Status set = outline.set_vertex_reads(reads); !set) {
                return set;
            }
            sinks.selection_outlines = outline.stage(recorder);
        }
        for (const rendering::FramePassKind kind :
             {rendering::FramePassKind::DepthPrepass, rendering::FramePassKind::Shadow,
              rendering::FramePassKind::Opaque, rendering::FramePassKind::Transparent}) {
            sinks.passes[static_cast<usize>(kind)].vertex_reads = reads;
        }
        if (options.shadows) {
            rendering::TextureRequest request;
            request.name = "map shadow map";
            request.format = rhi::Format::R32Sfloat;
            request.width = kShadowExtent;
            request.height = kShadowExtent;
            assembly_view.shadow_color =
                graph.import_texture(request, shadow_color, rhi::ImageUse::Undefined);
            request.name = "map shadow depth";
            request.format = rhi::Format::D32Sfloat;
            assembly_view.shadow_depth =
                graph.import_texture(request, shadow_depth, rhi::ImageUse::Undefined);
            recorder.set_shadow_targets(assembly_view.shadow_color, assembly_view.shadow_depth,
                                        kShadowExtent);
            const auto shadow = static_cast<usize>(rendering::FramePassKind::Shadow);
            sinks.passes[shadow] = recorder.sinks().passes[shadow];
            sinks.passes[shadow].vertex_reads = reads;
            opaque_reads[0] = rendering::FrameResourceRead{assembly_view.shadow_color,
                                                           rhi::Access::FragmentSampledRead};
            sinks.passes[static_cast<usize>(rendering::FramePassKind::Opaque)].reads =
                cy::Span<const rendering::FrameResourceRead>(opaque_reads, 1);
        }
        if (options.ambient_occlusion) {
            rendering::occlusion::GtaoView gtao;
            gtao.projection = projection;
            gtao.relative_to_view = relative_view;
            gtao.width = options.width;
            gtao.height = options.height;
            if (Status set = occlusion.set_view(gtao); !set) {
                return set;
            }
            assembly_view.ambient_occlusion = occlusion.import_target(graph);
            sinks.ambient_occlusion = occlusion.stage();
        }
        if (options.fog) {
            fow::FogOfWarFrame frame_fog;
            frame_fog.view.projection = projection;
            frame_fog.view.relative_view = relative_view;
            frame_fog.view.eye = eye;
            // The engine's style: explored ground greyed and dimmed, never-explored ground black.
            frame_fog.placement = fog_placement;
            frame_fog.field = field.get();
            if (Status set = fog.set_frame(frame_fog); !set) {
                return set;
            }
            sinks.fog_of_war = fog.stage();
        }
        if (options.hud && ui.ready()) {
            sinks.ui = ui.stage();
        }
        if (!options.gi) {
            return cy::ok();
        }
        gi_gpu::GpuGiFrameView gi_view;
        gi_view.eye = eye;
        gi_view.world_to_clip = projection * view;
        gi_view.projection = projection;
        gi_view.relative_to_view = relative_view;
        gi_gpu::GpuGiFrameTargets targets;
        if (Status prepared = gi.prepare(graph, gi_view, host->illumination().frame(), targets);
            !prepared) {
            return prepared;
        }
        assembly_view.screen_space_gi = targets.diffuse;
        assembly_view.screen_space_gi_specular = targets.specular;
        sinks.screen_space_gi = gi.stage();
        return cy::ok();
    }

    [[nodiscard]] Status before_upload(pipeline::FrameUpload& upload) noexcept {
        std::vector<pipeline::MaterialTextureSlot> slots = resident;
        if (options.ambient_occlusion) {
            rendering::occlusion::GtaoView gtao;
            gtao.projection = projection;
            gtao.relative_to_view = relative_view;
            gtao.width = options.width;
            gtao.height = options.height;
            gtao.jitter = Vec2{upload.view.temporal_jitter[0], upload.view.temporal_jitter[1]};
            if (Status set = occlusion.set_view(gtao); !set) {
                return set;
            }
            slots.push_back(pipeline::MaterialTextureSlot{kOcclusionSlot, occlusion.target_view()});
            rendering::occlusion::write_occlusion_control(
                kOcclusionSlot, occlusion.settings().shared, upload.view.occlusion_control);
        }
        if (options.shadows) {
            u32 sun = static_cast<u32>(upload.lights.size());
            for (usize light = 0; light < upload.lights.size(); ++light) {
                if (upload.lights[light].kind == rendering::kGpuLightDirectional) {
                    sun = static_cast<u32>(light);
                }
            }
            for (u32 row = 0; row < 4U; ++row) {
                for (u32 column = 0; column < 4U; ++column) {
                    upload.view.shadow_to_clip[(row * 4U) + column] =
                        shadow_to_clip.at(row, column);
                }
            }
            upload.view.shadow_control[0] = kShadowSlot;
            upload.view.shadow_control[1] = sun;
            upload.view.shadow_control[2] = kShadowExtent;
            upload.view.shadow_control[3] = 1U;
            rendering::SoftShadowSettings soft;
            soft.quality = rendering::ShadowQuality::High;
            soft.max_radius_texels = 8.0F;
            rendering::DirectionalShadowFootprint footprint;
            footprint.depth_range_metres = (shadow_radius * 5.0F) - 0.5F;
            footprint.width_metres = shadow_radius * 2.0F;
            footprint.extent = kShadowExtent;
            rendering::write_soft_shadow_words(
                pipeline::kSoftShadowPcss, pipeline::kNoMaterialTexture,
                rendering::make_pcss_shape(soft, footprint), upload.view.soft_shadow_control,
                upload.view.soft_shadow_shape);
            slots.push_back(pipeline::MaterialTextureSlot{kShadowSlot, shadow_view});
        }
        if (options.gi) {
            gi.set_jitter(Vec2{upload.view.temporal_jitter[0], upload.view.temporal_jitter[1]});
            slots.push_back(pipeline::MaterialTextureSlot{kGiDiffuseSlot, gi.diffuse_view()});
            slots.push_back(pipeline::MaterialTextureSlot{kGiSpecularSlot, gi.specular_view()});
            if (gi.composites()) {
                gi.write_control(kGiDiffuseSlot, kGiSpecularSlot, upload.view.gi_control);
            }
        }
        return bindings.set_material_textures(
            cy::Span<const pipeline::MaterialTextureSlot>(slots.data(), slots.size()));
    }

    struct Capture {
        rendering::ResourceId output = rendering::kInvalidResource;
        rhi::BufferHandle buffer;
        u32 width = 0;
        u32 height = 0;
    };
    Capture capture;

    static void record_capture(const rendering::PassContext& context, void* user) noexcept {
        auto* copy = static_cast<Capture*>(user);
        rhi::BufferTextureCopy region;
        region.texture_extent = rhi::Extent3D{copy->width, copy->height, 1};
        context.commands->copy_texture_to_buffer(
            context.executor->texture(copy->output), copy->buffer,
            cy::Span<const rhi::BufferTextureCopy>(&region, 1));
    }

    [[nodiscard]] Status render(bool read_back, rendering::assembly::AssemblyReport& out) noexcept {
        const auto assembling = std::chrono::steady_clock::now();
        cy::Expected<u32, cy::Error> began = device->begin_frame();
        if (!began) {
            return cy::make_unexpected(began.error());
        }
        const u32 slot = *began;
        graph.reset();
        if (battle) {
            if (Status attached = attach_effects(slot); !attached) {
                (void)device->end_frame();
                return attached;
            }
        }
        rendering::assembly::AssemblyView frame_view;
        frame_view.fov_y_radians = fov;
        frame_view.view = view;
        frame_view.projection = projection;
        // THE CULL LOOKS WIDER THAN THE PICTURE, so a tree just off the bottom of the screen still
        // casts its shadow into it: the shadow pass draws the opaque list the cull produced.
        const f32 aspect = static_cast<f32>(options.width) / static_cast<f32>(options.height);
        const Mat4 wide =
            cy::perspective_reversed_z(std::min(fov * 1.6F, 2.6F), aspect, kNear, kFar);
        frame_view.cull.frustum = cy::Frustum::from_view_projection(wide * view);
        frame_view.cull.camera_position = eye;
        frame_view.cull.camera_forward = forward;
        frame_view.cull.fov_y_radians = fov;
        frame_view.lights = lights.span();
        frame_view.sun_direction = cy::normalize(sun_travel * -1.0F);
        rendering::TextureRequest request;
        request.name = "map output";
        request.format = kOutputFormat;
        request.width = options.width;
        request.height = options.height;
        request.extra_usage = rhi::TextureUsage::TransferSource;
        frame_view.output = graph.import_texture(request, output, rhi::ImageUse::Undefined);

        if (Status bound = recorder.bind(assembly); !bound) {
            return bound;
        }
        rendering::assembly::FrameSinks sinks = recorder.sinks();
        sinks.surfaces = &State::surfaces;
        sinks.surfaces_user = this;
        if (Status hooked = before_assemble(frame_view, sinks); !hooked) {
            return hooked;
        }
        time_passes(sinks);
        if (layered.ready()) {
            layered.place(slot, eye_from_corner(eye, ground_corner_x, ground_corner_z),
                          ground_water);
        }
        plant_draw.place_wind(slot, frame);
        if (Status assembled = assembly.assemble(index, frame_view, sinks, graph, out);
            !assembled) {
            return assembled;
        }
        pipeline::GlobalsData globals;
        globals.exposure_stops = kExposureStops;
        pipeline::FrameUpload upload = pipeline::upload_for(
            assembly, out, projection * relative_view, relative_view,
            cy::Span<const pipeline::InstanceTransform>(rows.data(), rows.size()), globals,
            material_offsets);
        for (u32 word = 0; word < 4U; ++word) {
            upload.view.material_textures[word] = material_texture_offsets[word];
        }
        if (Status hooked = before_upload(upload); !hooked) {
            return hooked;
        }
        if (Status uploaded = bindings.upload(slot, upload); !uploaded) {
            return uploaded;
        }
        capture = Capture{assembly.resources().output, readback, options.width, options.height};
        if (read_back && capture.output != rendering::kInvalidResource) {
            rendering::BufferRequest capture_request;
            capture_request.name = "map capture";
            capture_request.size = u64{options.width} * options.height * 4U;
            capture_request.extra_usage = rhi::BufferUsage::TransferDestination;
            const rendering::ResourceId destination =
                graph.import_buffer(capture_request, readback);
            graph.add_pass("map capture", rhi::QueueKind::Graphics)
                .read(capture.output, rhi::Access::TransferRead)
                .write(destination, rhi::Access::TransferWrite)
                .record(&State::record_capture, &capture);
            graph.add_pass("map capture host", rhi::QueueKind::Graphics)
                .read(destination, rhi::Access::HostRead)
                .side_effect();
        }
        const bool presenting = present != nullptr && capture.output != rendering::kInvalidResource;
        if (presenting) {
            // The frame ends with its output ready to be sampled, which is the state the present
            // graph imports it in.
            graph.add_pass("map output for the window", rhi::QueueKind::Graphics)
                .read(capture.output, rhi::Access::FragmentSampledRead)
                .side_effect();
        }
        rendering::GraphExecutor executor(*allocator, *device);
        const auto submitted = std::chrono::steady_clock::now();
        last_assemble_ms = std::chrono::duration<f64, std::milli>(submitted - assembling).count();
        rendering::ExecuteOptions ordered;
        ordered.wait_previous_submissions = true;
        Status executed = assembly.execute(executor, graph, out, ordered);
        const auto recorded = std::chrono::steady_clock::now();
        last_record_ms = std::chrono::duration<f64, std::milli>(recorded - submitted).count();
        if (executed) {
            std::ranges::move_backward(std::begin(in_flight), std::end(in_flight) - 1,
                                       std::end(in_flight));
            in_flight[0] = InFlight{};
            std::ranges::copy(out.execution.timeline_signalled, std::begin(in_flight[0].frame));
            in_flight[0].pending = true;
        }
        if (executed && read_back) {
            executed = read_pixels();
        }
        executor.release();
        last_present_ms = 0.0;
        if (executed && presenting) {
            executed = present_onto_window();
        }
        if (Status ended = device->end_frame(); !ended && executed) {
            return ended;
        }
        return executed;
    }

    /// The frame's picture, waited for here rather than at the next frame: its pixels are this
    /// frame's.
    [[nodiscard]] Status read_pixels() noexcept {
        if (Status settled = settle(); !settled) {
            return settled;
        }
        const auto* mapped = static_cast<const u32*>(device->buffer_mapped_pointer(readback));
        if (mapped == nullptr) {
            return cy::fail(cy::ErrorCode::Internal, "the map readback is not mapped");
        }
        pixels.assign(mapped, mapped + (static_cast<usize>(options.width) * options.height));
        return cy::ok();
    }

    /// THE FRAME, THEN THE WINDOW, in two submissions. The frame's own graph knows nothing of the
    /// swapchain, so its cost — what `smoke.rts_api_play` holds to 16.7 ms — is the frame's alone;
    /// waiting for the presentation engine to hand an image back (which a compositor under load can
    /// hold for seconds) is this graph's, timed apart: its recording as `last_present_ms`, its
    /// device time by `settle` as `settled_present_ms`. Its one pass draws the output onto the
    /// acquired image, letterboxed, waiting for the acquire and signalling the present
    /// (`ExecuteOptions`).
    [[nodiscard]] Status present_onto_window() noexcept {
        const auto started = std::chrono::steady_clock::now();
        present_graph.reset();
        rendering::TextureRequest frame_request;
        frame_request.name = "map output";
        frame_request.format = kOutputFormat;
        frame_request.width = options.width;
        frame_request.height = options.height;
        frame_request.extra_usage = rhi::TextureUsage::Sampled;
        const rendering::ResourceId frame_output =
            present_graph.import_texture(frame_request, output, rhi::ImageUse::SampledRead);
        rendering::TextureRequest window;
        window.name = "window";
        window.format = present->format;
        window.width = present->width;
        window.height = present->height;
        window.extra_usage = rhi::TextureUsage::ColorAttachment;
        const rendering::ResourceId target =
            present_graph.import_swapchain_texture(window, present->image);
        presenter.declare(present_graph, frame_output, options.width, options.height, target,
                          present->width, present->height);
        rendering::ExecuteOptions execute_options;
        execute_options.wait_acquire = present->acquired;
        execute_options.signal_present = present->presented;
        execute_options.wait_previous_submissions = true;
        rendering::GraphExecutor executor(*allocator, *device);
        const auto executed =
            executor.execute(present_graph, rendering::CompileOptions{}, execute_options);
        Status done = cy::ok();
        if (executed) {
            in_flight[0].present =
                executed->timeline_signalled[static_cast<u32>(rhi::QueueKind::Graphics)];
            in_flight[0].pending = true;
        } else {
            done = cy::make_unexpected(executed.error());
        }
        executor.release();
        last_present_ms = since_ms(started);
        report.presented += done ? 1U : 0U;
        return done;
    }

    /// `--play`'s part of a frame: the window's present pass for its swapchain's format, and the
    /// outlines of what the game marked.
    [[nodiscard]] Status prepare_play(RtsHost& from, const PresentTarget* target) noexcept {
        present = target;
        if (target != nullptr && presenter.format() != target->format) {
            if (Status made = presenter.create(*device, target->format); !made) {
                return made;
            }
        }
        return options.outlines ? gather_outlines(from) : cy::ok();
    }

    /// The marks the game made on its soldiers' entities, as the figures that draw those soldiers:
    /// a battle unit's soldier is figure `kMaxWorkers + unit`, whose draws carry its instance's
    /// stable identity.
    [[nodiscard]] Status gather_outlines(RtsHost& from) noexcept {
        highlights.clear();
        report.outlined = 0;
        const cy::game_backend::LockstepSession* session = from.lockstep();
        if (!options.outlines || !battle || session == nullptr) {
            return outline.set_highlights(&highlights, rendering::selection::OutlineSettings{});
        }
        auto gathered =
            rendering::selection::gather_highlights(from.world(), highlight_component, marks);
        if (!gathered) {
            return cy::make_unexpected(gathered.error());
        }
        for (u32 unit = 0; unit < session->units() && unit < lockstep_slots; ++unit) {
            const auto state = session->unit(unit);
            const rendering::selection::HighlightMark* mark =
                state ? marks.find(state->entity) : nullptr;
            if (mark == nullptr) {
                continue;
            }
            const u32 instance = first_figure + kMaxWorkers + unit;
            if (Status marked = highlights.mark(kStableIdBase + instance, mark->kind, mark->colour);
                !marked) {
                return marked;
            }
            report.outlined += 1;
        }
        rendering::selection::OutlineSettings settings;
        settings.selected_width = 2;
        settings.hovered_width = 4;
        return outline.set_highlights(&highlights, settings);
    }

    [[nodiscard]] Status write_png(const std::string& path) noexcept {
        cy::render_test::Image image(cy::system_allocator(cy::MemoryDomain::Renderer));
        if (Status adopted =
                cy::render_test::adopt(image, cy::Span<const u32>(pixels.data(), pixels.size()),
                                       options.width, options.height);
            !adopted) {
            return adopted;
        }
        return cy::render_test::write_png(path.c_str(), image);
    }

    [[nodiscard]] Status draw_hud(RtsHost& from) noexcept {
        cy::ui::ElementStore* store = from.ui_store();
        if (!options.hud || store == nullptr) {
            ui.clear();
            return cy::ok();
        }
        cy::ui::TextPainter& text = from.ui_text();
        if (text.atlas_revision() != ui_revision) {
            const u32 extent = text.atlas_extent();
            if (Status uploaded =
                    ui.upload_atlas(1, rhi::Format::R8Unorm, extent, extent, text.atlas_pixels());
                !uploaded) {
                return uploaded;
            }
            ui_revision = text.atlas_revision();
        }
        if (Status page = minimap_page(from); !page) {
            return page;
        }
        const Vec2 viewport = RtsHost::ui_viewport();
        cy::ui::FlattenReport flattened{};
        if (Status flat = cy::ui::flatten(*store, cy::ui::Rect{0.0F, 0.0F, viewport.x, viewport.y},
                                          ui_buffer, flattened, &text);
            !flat) {
            return flat;
        }
        return ui.submit(ui_buffer, static_cast<f32>(options.width) / viewport.x);
    }
};

// --- The GI's boxes ------------------------------------------------------------------------------

std::vector<FieldBox> map_gi_boxes(const MapContent& content) {
    std::vector<FieldBox> boxes;
    for (const map::Placement& placement : content.layout.placements) {
        if ((placement.kind != map::PlacementKind::Building &&
             placement.kind != map::PlacementKind::Resource) ||
            placement.tag == "Barracks" || placement.tag == "Beacon") {
            continue;
        }
        const map::MeshRange& mesh = content.props.meshes[placement.mesh];
        const Aabb bounds =
            transform_box(placement_matrix(placement.position, placement.yaw, placement.scale),
                          mesh.min, mesh.max);
        FieldBox box;
        box.material = "map";
        box.centre = (bounds.min + bounds.max) * 0.5F;
        box.half = (bounds.max - bounds.min) * 0.5F;
        const u32 material =
            mesh.part_count > 0 ? content.props.parts[mesh.first_part].material : map::kNoMaterial;
        box.albedo = material < content.layout.materials.size()
                         ? content.layout.materials[material].base_colour * 0.8F
                         : Vec3{0.5F, 0.5F, 0.5F};
        box.card_spacing = 0.5F;
        boxes.push_back(box);
    }
    return boxes;
}

// --- The renderer --------------------------------------------------------------------------------

namespace {

/// The units the host's lockstep session enlisted, or none.
[[nodiscard]] u32 enlisted_units(RtsHost& host) noexcept {
    return host.lockstep() != nullptr ? host.lockstep()->units() : 0U;
}

}  // namespace

MapRenderer::MapRenderer(cy::Allocator& allocator) noexcept : allocator_(&allocator) {}

cy::Status MapRenderer::settle_oldest() noexcept {
    return state_ == nullptr || state_->device == nullptr ? cy::ok() : state_->settle_oldest();
}

MapRenderer::~MapRenderer() {
    if (state_ == nullptr) {
        return;
    }
    if (state_->host != nullptr) {
        state_->host->set_device_fence(nullptr, nullptr);
    }
    // THE DEVICE GOES LAST: everything that made a resource through it releases it first.
    rhi::Device* device = state_->device;
    if (device != nullptr) {
        (void)device->wait_idle();
        State& state = *state_;
        state.presenter.destroy();
        state.outline.destroy();
        state.ui.destroy();
        state.effect.shutdown();
        state.gi.destroy();
        state.fog.destroy();
        state.occlusion.destroy();
        state.skins.destroy();
        state.opaque_time.timer.destroy();
        state.shadow_time.timer.destroy();
        state.depth_time.timer.destroy();
        state.layered.destroy();
        state.textures.shutdown();
        state.plant_draw.destroy();
        state.bindings.shutdown();
        state.pipelines.shutdown();
        if (!state.shadow_view.is_null()) {
            device->destroy_texture_view(state.shadow_view);
        }
        for (rhi::TextureHandle* texture :
             {&state.output, &state.shadow_color, &state.shadow_depth}) {
            if (!texture->is_null()) {
                device->destroy_texture(*texture);
            }
        }
        for (rhi::BufferHandle* buffer : {&state.positions, &state.normals, &state.uvs,
                                          &state.places, &state.indices, &state.readback}) {
            if (!buffer->is_null()) {
                device->destroy_buffer(*buffer);
            }
        }
    }
    state_.reset();
    if (device != nullptr) {
        rhi::destroy_device(cy::system_allocator(cy::MemoryDomain::Gpu), device);
    }
}

cy::Status MapRenderer::start(RtsHost& host, const MapContent& content,
                              const MapRenderOptions& options) noexcept {
    state_ = std::make_unique<State>(*allocator_);
    State& state = *state_;
    state.options = options;
    state.host = &host;
    // The host's frame runs while the device draws the frame before, the GI's update included: it
    // retires what the frame before THAT gathered (`frames_ahead`), which is all it waits for.
    host.set_device_fence(
        [](void* user) noexcept { return static_cast<MapRenderer*>(user)->settle_oldest(); }, this);
    state.terrain_copy = content.terrain;
    state.terrain = &state.terrain_copy;
    state.minimap_region = fow::MinimapRegion{content.layout.base_min_x, content.layout.base_max_x,
                                              content.layout.base_min_z, content.layout.base_max_z};
    state.company_x = content.layout.company_x;
    state.company_z = content.layout.company_z;
    if (host.battle() != nullptr) {
        // ABI 1.16: a figure for every battle unit, and the minimap over the whole map.
        state.battle = true;
        // The strategy-stress armies (`--stress`) enlist more units than the battle's slots.
        state.lockstep_slots = std::max(kBattleSlots, enlisted_units(host));
        state.figures = kBattleFigures - kBattleSlots + state.lockstep_slots;
        const cy::Aabb whole = map::map_bounds(content);
        state.minimap_region =
            fow::MinimapRegion{whole.min.x, whole.max.x, whole.min.z, whole.max.z};
    }
    state.sun_travel = content.layout.sun_travel;
    state.sun_lux = content.layout.sun_lux;
    if (Status made = state.create_device(); !made) {
        return made;
    }
    if (!options.plants.empty() && !plants::PlantDraw::supported(*state.device)) {
        std::fprintf(stderr, "rts map plants: drawn as the kit's, this device cannot draw them\n");
    } else if (!options.plants.empty()) {
        const bool blocks = !options.uncompressed_plants &&
                            plants::samples_plant_blocks(state.device->capabilities());
        if (Status loaded = state.plant_draw.load(options.plants, blocks); !loaded) {
            return loaded;
        }
        state.report.plant_blocks = blocks;
    }
    const u32 materials = static_cast<u32>(content.layout.materials.size()) + kTeams +
                          state.plant_draw.material_count();
    const auto plant_count = static_cast<u32>(content.foliage.plants.size());
    if (Status made = state.create_frame(materials, plant_count); !made) {
        return made;
    }
    state.opaque_time.timer.create(*state.device, "rts opaque timestamps", 2, State::kFramesAhead);
    state.shadow_time.timer.create(*state.device, "rts shadow timestamps", 2, State::kFramesAhead);
    state.depth_time.timer.create(*state.device, "rts depth timestamps", 2, State::kFramesAhead);
    std::vector<u32> slot_of_texture;
    if (Status made = state.create_textures(content, slot_of_texture); !made) {
        return made;
    }
    if (Status made = state.create_materials(content, slot_of_texture); !made) {
        return made;
    }
    if (Status bound = state.poser.bind(host.worker_rig()); !bound) {
        return bound;
    }
    if (Status made = state.create_geometry(content); !made) {
        return made;
    }
    if (Status made = state.create_targets(); !made) {
        return made;
    }
    if (options.outlines) {
        if (Status made = state.create_outlines(host); !made) {
            return made;
        }
    }
    if (Status sized = state.lights.resize(1); !sized) {
        return sized;
    }
    state.lights[0].kind = cy::render::LightKind::Directional;
    state.lights[0].intensity = state.sun_lux;
    state.lights[0].transform.rotation =
        cy::Quat::look_rotation(cy::normalize(state.sun_travel), Vec3{0.0F, 1.0F, 0.0F});
    state.lights[0].color[0] = 1.0F;
    state.lights[0].color[1] = 0.96F;
    state.lights[0].color[2] = 0.88F;
    state.lights[0].stable_id = 1;

    if (options.ambient_occlusion) {
        rendering::occlusion::AmbientOcclusionPassDescription description;
        description.width = options.width;
        description.height = options.height;
        if (Status made = state.occlusion.create(*allocator_, *state.device, description); !made) {
            return made;
        }
        rendering::occlusion::GtaoSettings settings;
        settings.shared.radius = 1.6F;
        state.occlusion.set_settings(settings);
    }
    if (options.fog) {
        // The host's grid is the field, cell for cell; it must cover all the ground drawn, or the
        // ground off it would be fogged as never explored whatever blue had seen.
        const gfog::FogGridDescription& grid = host.fog().grid().description();
        const cy::Aabb covered = fog_grid_bounds(grid);
        const cy::Aabb drawn = map::map_bounds(content);
        if (covered.min.x > drawn.min.x || covered.min.z > drawn.min.z ||
            covered.max.x < drawn.max.x || covered.max.z < drawn.max.z) {
            return cy::fail(cy::ErrorCode::InvalidArgument,
                            "rts map: the fog of war's grid does not cover the map (run the host "
                            "with HostOptions::fog_bounds = map::map_bounds)");
        }
        state.fog_placement =
            fow::FogGridPlacement{covered.min.x, covered.min.z,
                                  (covered.max.x - covered.min.x) / static_cast<f32>(grid.width)};
        state.field = std::make_unique<fow::VisibilityField>(*allocator_);
        if (Status made = state.field->create(grid.width, grid.height); !made) {
            return made;
        }
        state.minimap_fog.assign(static_cast<usize>(kMinimapFogTexels) * kMinimapFogTexels, 0U);
        if (state.battle) {
            if (Status baked = state.bake_topographic(content); !baked) {
                return baked;
            }
        }
        state.fog_states.assign(static_cast<usize>(grid.width) * grid.height, 0U);
        if (Status made = state.fog.create(
                *allocator_, *state.device,
                fow::FogOfWarPassDescription{options.width, options.height, grid.width, grid.height,
                                             false, State::kFramesAhead});
            !made) {
            return made;
        }
    }
    if (options.hud) {
        cy::ui::render::UiRendererDescription description;
        description.width = options.width;
        description.height = options.height;
        description.output_format = kOutputFormat;
        if (Status made = state.ui.create(*state.device, description); !made) {
            return made;
        }
    }
    if (!options.gi) {
        return cy::ok();
    }
    if (!gi_gpu::GpuGiFrame::supported(*state.device)) {
        return cy::fail(cy::ErrorCode::Unsupported, "the device cannot run the GI");
    }
    gi_gpu::GpuGiFrameDescription gi;
    gi.width = options.width;
    gi.height = options.height;
    gi.hardware = false;
    gi.scene.frames_ahead = State::kFramesAhead;
    return state.gi.create(*allocator_, *state.device, host.illumination().system(), gi);
}

cy::rhi::Device* MapRenderer::device() const noexcept {
    return state_ == nullptr ? nullptr : state_->device;
}

cy::Status MapRenderer::frame(RtsHost& host, const PresentTarget* present) noexcept {
    State& state = *state_;
    // The frame before the last finishes on the device before its slot is written again. The wait
    // is this frame's cost: the time a whole frame of the host's did not cover.
    if (Status settled = state.settle_oldest(); !settled) {
        return settled;
    }
    const f64 waited_ms = std::exchange(state.settled_wait_ms, 0.0);
    const f64 present_waited_ms = std::exchange(state.settled_present_ms, 0.0);
    state.read_device_costs();
    state.frame = host.frames();
    // Whose fog the frame is drawn under: blue's offline, the player's side's online.
    state.viewer = host.viewer_team();
    if (Status prepared = state.prepare_play(host, present); !prepared) {
        return prepared;
    }
    const auto started = std::chrono::steady_clock::now();
    state.set_camera(host);
    if (Status placed = state.place_figures(host); !placed) {
        return placed;
    }
    const Vec3 crate = host.crate_position();
    if (Status moved = state.move(state.crate, Mat4::from_translation(crate)); !moved) {
        return moved;
    }
    const Vec3 tower = state.camp_position(host, 2);
    if (Status moved = state.move(state.watchtower, Mat4::from_translation(tower)); !moved) {
        return moved;
    }
    if (state.battle) {
        if (Status looked = state.battle_frame(host); !looked) {
            return looked;
        }
    }
    if (state.options.fog) {
        if (Status fogged = state.fog_field(host); !fogged) {
            return fogged;
        }
    }
    if (Status hud = state.draw_hud(host); !hud) {
        return hud;
    }
    state.place_rows();
    const bool still =
        state.options.stills &&
        (state.battle ? std::ranges::find(kBattleStills, state.frame) != std::end(kBattleStills)
                      : std::ranges::find(kStills, state.frame) != std::end(kStills));
    const u32 every = std::max<u32>(state.options.video_every, 1U);
    if (state.options.video_from_match && state.match_frame == 0 && host.ticks() > 0U) {
        state.match_frame = state.frame;
    }
    const u64 since_match = state.frame - state.match_frame;
    const bool video = !state.options.video_directory.empty() &&
                       (state.options.video_from_match
                            ? state.match_frame != 0 && since_match >= state.next_video_frame
                            : state.frame % every == 0U);
    rendering::assembly::AssemblyReport assembled{};
    const f64 prepared_ms = since_ms(started);
    if (Status rendered = state.render(still || video, assembled); !rendered) {
        return rendered;
    }
    // The frame's own cost: presenting it to a window is timed apart (`present_onto_window`). A
    // frame read back waited inside `render`, which `since_ms` already holds.
    state.last_wait_ms = waited_ms + std::exchange(state.settled_wait_ms, 0.0);
    const f64 present_ms =
        state.last_present_ms + present_waited_ms + std::exchange(state.settled_present_ms, 0.0);
    const f64 elapsed = since_ms(started) + waited_ms - present_ms + present_waited_ms;
    MapRenderReport& report = state.report;
    report.frames = state.frame;
    report.draws = state.recorder.report().draws();
    if (state.battle) {
        report.particles_peak = std::max(report.particles_peak, state.effect.report().particles);
    }
    report.skinned_draws = state.recorder.report().skinned_draws;
    // The device costs are the newest completed frame's: this one's timestamps are not written yet.
    report.last = MapFrameSample{state.frame > kWarmFrames && !still && !video,
                                 elapsed,
                                 prepared_ms,
                                 state.last_assemble_ms,
                                 state.last_record_ms,
                                 state.last_wait_ms,
                                 state.settled_gi_ms,
                                 state.settled_fog_ms,
                                 state.settled_opaque_ms,
                                 state.settled_shadow_ms,
                                 state.settled_depth_ms,
                                 report.draws,
                                 report.skinned_draws};
    if (report.last.timed) {
        report.timed += 1;
        report.frame_ms += elapsed;
        report.present_ms += present_ms;
        report.worst_ms = std::max(report.worst_ms, elapsed);
        report.game_ms += host.last_frame_ms();
        report.record_ms += state.last_record_ms;
        report.device_wait_ms += state.last_wait_ms;
        report.gi_device_ms += report.last.gi_device_ms;
        report.fog_device_ms += report.last.fog_device_ms;
        report.opaque_device_ms += report.last.opaque_device_ms;
        report.shadow_device_ms += report.last.shadow_device_ms;
        report.depth_device_ms += report.last.depth_device_ms;
    }
    if (video) {
        char name[64];
        // A frame the pacer did not draw is skipped, and the next drawn takes its number: the
        // video keeps the match's time.
        const u64 number = state.options.video_from_match ? since_match / every : state.frame;
        state.next_video_frame = ((since_match / every) + 1U) * every;
        (void)std::snprintf(name, sizeof(name), "/frame-%04llu.png",
                            static_cast<unsigned long long>(number));
        if (Status written = state.write_png(state.options.video_directory + name); !written) {
            return written;
        }
    }
    if (still) {
        char name[64];
        (void)std::snprintf(name, sizeof(name), "/rts-map-%03llu.png",
                            static_cast<unsigned long long>(state.frame));
        if (Status written = state.write_png(state.options.directory + name); !written) {
            return written;
        }
        std::fprintf(stderr, "wrote %s%s\n", state.options.directory.c_str(), name);
        report.stills += 1;
    }
    report.validation_errors = state.validation_errors;
    return cy::ok();
}

const MapRenderReport& MapRenderer::report() const noexcept {
    static const MapRenderReport kNone{};
    return state_ == nullptr ? kNone : state_->report;
}

void MapRenderer::print_report() const noexcept {
    if (state_ == nullptr) {
        return;
    }
    const MapRenderReport& report = state_->report;
    const f64 timed = static_cast<f64>(std::max<u64>(report.timed, 1));
    std::printf(
        "rts map render width=%u height=%u frames=%llu timed=%llu frame_ms=%.3f worst_ms=%.3f "
        "game_ms=%.3f record_ms=%.3f device_wait_ms=%.3f gi_device_ms=%.3f fog_device_ms=%.4f "
        "draws=%u skinned_draws=%u "
        "instances=%u triangles=%u plants=%u stills=%u validation_errors=%u enemies_shown=%u "
        "enemies_hidden=%u gi=%d fog=%d hud=%d ao=%d shadows=%d ground=%s "
        "opaque_device_ms=%.3f shadow_device_ms=%.3f depth_device_ms=%.3f grown=%u\n",
        state_->options.width, state_->options.height,
        static_cast<unsigned long long>(report.frames),
        static_cast<unsigned long long>(report.timed), report.frame_ms / timed, report.worst_ms,
        report.game_ms / timed, report.record_ms / timed, report.device_wait_ms / timed,
        report.gi_device_ms / timed, report.fog_device_ms / timed, report.draws,
        report.skinned_draws, report.instances, report.triangles, report.plants, report.stills,
        report.validation_errors, report.enemies_shown, report.enemies_hidden,
        state_->options.gi ? 1 : 0, state_->options.fog ? 1 : 0, state_->options.hud ? 1 : 0,
        state_->options.ambient_occlusion ? 1 : 0, state_->options.shadows ? 1 : 0,
        ground_tier_name(report.ground), report.opaque_device_ms / timed,
        report.shadow_device_ms / timed, report.depth_device_ms / timed, report.grown);
    std::printf("rts map ground texels=%s bytes=%llu\n", report.ground_blocks ? "blocks" : "rgba8",
                static_cast<unsigned long long>(report.ground_bytes));
    std::printf("rts map plants texels=%s bytes=%llu\n", report.plant_blocks ? "blocks" : "decoded",
                static_cast<unsigned long long>(report.plant_bytes));
    if (state_->battle) {
        const f64 composed = static_cast<f64>(std::max<u64>(report.minimap_composed, 1));
        std::printf(
            "rts map battle figures=%u particles_peak=%u lights_peak=%u minimap_texels=%u "
            "minimap_bake_ms=%.2f minimap_compose_ms=%.3f minimap_composed=%llu "
            "minimap_fog_passes=%llu minimap_reused=%llu\n",
            state_->figures, report.particles_peak, report.lights_peak, kTopoTexels,
            report.minimap_bake_ms, report.minimap_ms / composed,
            static_cast<unsigned long long>(report.minimap_composed),
            static_cast<unsigned long long>(state_->topo ? state_->topo->fog_passes() : 0U),
            static_cast<unsigned long long>(state_->topo ? state_->topo->reused() : 0U));
    }
}

}  // namespace sample::rts
