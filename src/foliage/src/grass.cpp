// Ground cover: patch descriptions in, blades out, nothing stored between. See grass.h for why the
// ratio is the requirement and why the expansion is written on the CPU.

#include <cy/foliage/grass.h>

#include <cy/core/math/scalar.h>

#include <cmath>

namespace cy::foliage {

u32 GrassPatch::full_blade_count() const noexcept {
    const f32 edge = edge_metres();
    const f32 area = edge * edge;
    return static_cast<u32>(area * static_cast<f32>(density));
}

GrassField::GrassField(Allocator& allocator) noexcept : patches_(allocator) {}

Status GrassField::add(ClusterId cluster, const ClusterBounds& bounds,
                       const GrassPatch& patch) noexcept {
    Entry entry;
    entry.cluster = cluster;
    entry.bounds = bounds;
    entry.patch = patch;
    return patches_.push_back(entry);
}

u64 GrassField::bytes() const noexcept {
    // The PATCH bytes, not the entry bytes: the bounds and the cluster identity are bookkeeping the
    // runtime holds, and what "persistent storage for ground cover" means is the descriptions.
    return static_cast<u64>(patches_.size()) * sizeof(GrassPatch);
}

u32 GrassField::evict(ClusterId cluster) noexcept {
    u32 removed = 0;
    for (usize index = patches_.size(); index > 0; --index) {
        if (patches_[index - 1].cluster == cluster) {
            patches_.remove_unordered(index - 1);
            ++removed;
        }
    }
    return removed;
}

namespace {

/// The last share of the distance, over which the falloff takes the remaining blades out; the share
/// of the standing blades that are shrinking at any distance; and the most a survivor widens.
/// `grass_common.slang` states the same three.
constexpr f32 kGrassEdgeShare = 0.2F;
constexpr f32 kGrassFadeShare = 0.25F;
constexpr f32 kGrassMaxWidening = 3.0F;
/// `grass_height_by_eye`: the share of the eye's height a near tip reaches, the least a blade is,
/// and the distances the limit holds to and is gone by.
constexpr f32 kGrassEyeShare = 0.6F;
constexpr f32 kGrassLeastHeightMetres = 0.02F;
constexpr f32 kGrassEyeNearMetres = 0.75F;
constexpr f32 kGrassEyeFarMetres = 3.5F;

/// The patch's origin is quantised against its CLUSTER, exactly as an instance is, so a patch and
/// the trees around it are addressed in one coordinate system.
[[nodiscard]] world::WorldVec3d origin_of(const GrassPatch& patch,
                                          const ClusterBounds& bounds) noexcept {
    FoliageInstance anchor;
    anchor.qx = patch.qx;
    anchor.qz = patch.qz;
    return bounds.decode(anchor);
}

/// The stream one patch expands in. Keyed by the patch's own stored seed, which the cooker derived
/// from the world seed and the patch's position — so a blade is a function of stable identifiers
/// and a meadow expands identically on every machine and in every frame.
[[nodiscard]] determinism::RandomStream patch_stream(const GrassPatch& patch) noexcept {
    const determinism::StreamId stream =
        determinism::substream(determinism::stream_id(kGrassStream), patch.seed);
    // Presentation: a blade's position is not authoritative state. It still has to be REPRODUCIBLE,
    // and it is — the purpose declares what the value is FOR, not whether it is derived.
    return {patch.seed, stream, determinism::StreamPurpose::Presentation};
}

enum : u64 {
    kBladeX = 0,
    kBladeZ,
    kBladeHeight,
    kBladeYaw,
    kBladeLean,
    kBladePhase,
    kDrawsPerBlade,
};

}  // namespace

u64 grass_draw_key(const GrassPatch& patch) noexcept {
    return patch_stream(patch).key(generation_point());
}

f32 grass_density_at(const GrassBudget& budget, f32 distance) noexcept {
    const f32 full = budget.full_density_metres;
    if (full <= 0.0F) {
        return 1.0F;
    }
    // The share that keeps the blades a pixel covers about level, and then the last of them out
    // over the final part of the distance.
    const f32 ratio = distance > full ? full / distance : 1.0F;
    const f32 share = math::max(ratio * std::sqrt(ratio), budget.min_density);
    const f32 edge =
        (budget.distance_metres - distance) / (budget.distance_metres * kGrassEdgeShare);
    return share * math::clamp(edge, 0.0F, 1.0F);
}

GrassPresence grass_presence(const GrassBudget& budget, f32 rank, f32 distance) noexcept {
    const f32 share = grass_density_at(budget, distance);
    if (share >= 1.0F) {
        return {};
    }
    GrassPresence presence;
    const f32 fade = share * kGrassFadeShare;
    presence.height_scale =
        fade > 0.0F ? math::clamp((share + fade - rank) / fade, 0.0F, 1.0F) : 0.0F;
    presence.width_scale =
        share > 0.0F ? math::min(1.0F / std::sqrt(share), kGrassMaxWidening) : kGrassMaxWidening;
    return presence;
}

f32 grass_height_by_eye(f32 height, f32 eye_above, f32 distance) noexcept {
    const f32 lowered =
        math::min(height, math::max(eye_above * kGrassEyeShare, kGrassLeastHeightMetres));
    const f32 clear = math::clamp(
        (distance - kGrassEyeNearMetres) / (kGrassEyeFarMetres - kGrassEyeNearMetres), 0.0F, 1.0F);
    return lowered + ((height - lowered) * clear);
}

namespace {

/// Blade `index` of a patch whose low corner is `origin`, as the patch alone describes it.
[[nodiscard]] GrassBlade derive_blade(const GrassPatch& patch, const world::WorldVec3d& origin,
                                      const determinism::RandomStream& draws, u32 index) noexcept {
    const auto draw = [&draws, index](u64 which) noexcept {
        return draws.unit_float(generation_point(), index,
                                (static_cast<u64>(index) * kDrawsPerBlade) + which);
    };
    const f32 edge = patch.edge_metres();
    const f32 along_x = draw(kBladeX) * edge;
    const f32 along_z = draw(kBladeZ) * edge;
    GrassBlade blade;
    blade.position.x = origin.x + static_cast<f64>(along_x);
    blade.position.z = origin.z + static_cast<f64>(along_z);
    // The patch stores the ground plane rather than querying terrain per blade: a terrain query
    // per blade would be a terrain query ten million times a frame, and the plane is exact for
    // a patch a few metres across.
    blade.position.y = static_cast<f64>(patch.base_height + (patch.height_dx * along_x) +
                                        (patch.height_dz * along_z));
    const f32 height_draw = (draw(kBladeHeight) * 2.0F) - 1.0F;
    blade.height_metres = (static_cast<f32>(patch.height_cm) +
                           (height_draw * static_cast<f32>(patch.height_variance_cm))) *
                          0.01F;
    blade.yaw =
        (static_cast<f32>(patch.orientation) * (math::kTwoPi / 256.0F)) +
        ((draw(kBladeYaw) - 0.5F) * static_cast<f32>(patch.spread_degrees) * math::kDegToRad);
    blade.lean = draw(kBladeLean) * 0.2F;
    blade.phase = draw(kBladePhase);
    return blade;
}

/// The SAME `InteractionField::sample()` an instanced plant calls. "Ground cover SHALL respond to
/// ... the interaction field LIKE OTHER FOLIAGE" is one function, not two.
void apply_interaction(const InteractionField* interaction, GrassBlade& blade) noexcept {
    if (interaction == nullptr) {
        return;
    }
    const InteractionSample sample = interaction->sample(blade.position);
    blade.flatten = sample.flatten;
    blade.push_x = sample.offset.x;
    blade.push_z = sample.offset.z;
}

}  // namespace

u32 GrassField::expand_patch(const GrassPatch& patch, const ClusterBounds& bounds,
                             f32 density_scale, u32 max_blades, const InteractionField* interaction,
                             Array<GrassBlade>& out) noexcept {
    const auto wanted = static_cast<u32>(static_cast<f32>(patch.full_blade_count()) *
                                         math::clamp(density_scale, 0.0F, 1.0F));
    const u32 count = math::min(wanted, max_blades);
    const world::WorldVec3d origin = origin_of(patch, bounds);
    const determinism::RandomStream draws = patch_stream(patch);
    for (u32 index = 0; index < count; ++index) {
        GrassBlade blade = derive_blade(patch, origin, draws, index);
        apply_interaction(interaction, blade);
        if (Status pushed = out.push_back(blade); !pushed) {
            return index;
        }
    }
    return count;
}

world::WorldVec3d GrassField::patch_origin(u32 index) const noexcept {
    world::WorldVec3d origin = origin_of(patches_[index].patch, patches_[index].bounds);
    origin.y = 0.0;
    return origin;
}

namespace {

[[nodiscard]] f64 planar_distance(const world::WorldVec3d& a, const world::WorldVec3d& b) noexcept {
    const f64 dx = a.x - b.x;
    const f64 dz = a.z - b.z;
    return std::sqrt((dx * dx) + (dz * dz));
}

[[nodiscard]] bool patch_visible(const CullView& view, const world::WorldVec3d& centre,
                                 f64 radius) noexcept {
    for (u32 plane = 0; plane < view.plane_count && plane < 6; ++plane) {
        const f64 distance = (view.planes[plane][0] * centre.x) +
                             (view.planes[plane][1] * centre.y) +
                             (view.planes[plane][2] * centre.z) + view.planes[plane][3];
        if (distance < -radius) {
            return false;
        }
    }
    return true;
}

/// A square's corner, in halves of its edge, rounded up.
constexpr f64 kSquareReach = 1.42;

/// Whether the whole of a patch's square lies past `reach` on the plane.
[[nodiscard]] bool out_of_reach(const world::WorldVec3d& eye, const world::WorldVec3d& origin,
                                f64 half, f64 reach) noexcept {
    const f64 dx = origin.x + half - eye.x;
    const f64 dz = origin.z + half - eye.z;
    const f64 limit = reach + (half * kSquareReach);
    return (dx * dx) + (dz * dz) > limit * limit;
}

/// A patch's bounding sphere: its square of ground on its plane, and the blades standing on it.
struct PatchSphere {
    world::WorldVec3d centre;
    f64 radius = 0.0;
    /// The square's own reach on the plane, which distance is measured to.
    f64 planar_radius = 0.0;
};

[[nodiscard]] PatchSphere patch_sphere(const GrassPatch& patch,
                                       const world::WorldVec3d& origin) noexcept {
    const f64 half = static_cast<f64>(patch.edge_metres()) * 0.5;
    const f64 rise = (std::abs(static_cast<f64>(patch.height_dx)) +
                      std::abs(static_cast<f64>(patch.height_dz))) *
                     half;
    const f64 blade = static_cast<f64>(patch.height_cm + patch.height_variance_cm) * 0.01;
    PatchSphere sphere;
    sphere.centre = world::WorldVec3d{
        origin.x + half,
        static_cast<f64>(patch.base_height) +
            (static_cast<f64>(patch.height_dx + patch.height_dz) * half) + (blade * 0.5),
        origin.z + half};
    sphere.planar_radius = half * kSquareReach;
    const f64 vertical = rise + (blade * 0.5);
    // A blade that leans leaves its square by up to its own length.
    const f64 planar = sphere.planar_radius + blade;
    sphere.radius = std::sqrt((planar * planar) + (vertical * vertical));
    return sphere;
}

/// A visible patch and how far it is, for the order the ceiling drops them in.
struct VisiblePatch {
    f32 distance = 0.0F;
    f32 nearest = 0.0F;
    u32 index = 0;
};

/// Nearest first, so that the ceiling drops the FAR ones. Truncating the array instead would leave
/// a straight edge across the meadow at whatever distance the budget ran out.
///
/// Counted into rings rather than compared: a dense view holds tens of thousands of patches, every
/// frame. A ring is two centimetres of a seventy-metre reach, and keeps the field's own order.
[[nodiscard]] Status sort_by_distance(Span<const VisiblePatch> found, f32 reach,
                                      Array<VisiblePatch>& sorted) noexcept {
    constexpr u32 kRings = 4096;
    u32 first[kRings + 1] = {};
    const f32 scale = static_cast<f32>(kRings) / math::max(reach, 1.0e-3F);
    const auto ring_of = [scale](const VisiblePatch& patch) noexcept {
        return static_cast<u32>(math::min(patch.distance * scale, static_cast<f32>(kRings) - 1.0F));
    };
    for (const VisiblePatch& patch : found) {
        ++first[ring_of(patch) + 1U];
    }
    for (u32 ring = 0; ring < kRings; ++ring) {
        first[ring + 1U] += first[ring];
    }
    if (Status sized = sorted.resize(found.size()); !sized) {
        return sized;
    }
    for (const VisiblePatch& patch : found) {
        sorted[first[ring_of(patch)]++] = patch;
    }
    return ok();
}

}  // namespace

Expected<GrassReport, Error> GrassField::plan(const GrassBudget& budget, const CullView& view,
                                              Array<GrassPlanEntry>& out) const noexcept {
    if (!budget.is_valid()) {
        return fail(ErrorCode::InvalidArgument, "grass budget must be positive");
    }
    GrassReport report;
    report.patches_considered = static_cast<u32>(patches_.size());
    report.bytes_stored = bytes();

    Array<VisiblePatch> visible(out.allocator());
    for (usize index = 0; index < patches_.size(); ++index) {
        const Entry& entry = patches_[index];
        const world::WorldVec3d origin = origin_of(entry.patch, entry.bounds);
        // Most of a field is out of reach, so that is settled without a square root.
        if (out_of_reach(view.eye, origin, static_cast<f64>(entry.patch.edge_metres()) * 0.5,
                         static_cast<f64>(budget.distance_metres))) {
            ++report.patches_beyond_distance;
            continue;
        }
        const PatchSphere sphere = patch_sphere(entry.patch, origin);
        if (!patch_visible(view, sphere.centre, sphere.radius)) {
            // "Blades SHALL be expanded ONLY WHERE VISIBLE": the patch's own bounds against the
            // view, before any blade is derived.
            ++report.patches_outside_view;
            continue;
        }
        const f64 distance = planar_distance(view.eye, sphere.centre);
        const f64 nearest = math::max(distance - sphere.planar_radius, 0.0);
        if (Status pushed = visible.push_back(VisiblePatch{
                static_cast<f32>(distance), static_cast<f32>(nearest), static_cast<u32>(index)});
            !pushed) {
            return make_unexpected(pushed.error());
        }
    }
    Array<VisiblePatch> nearest_first(out.allocator());
    if (Status sorted = sort_by_distance(visible.span(), budget.distance_metres, nearest_first);
        !sorted) {
        return make_unexpected(sorted.error());
    }

    const f32 scale = math::clamp(budget.density_scale, 0.0F, 1.0F);
    u32 remaining = budget.max_blades;
    for (const VisiblePatch& candidate : nearest_first) {
        const u32 full = patches_[candidate.index].patch.full_blade_count();
        report.blades_at_full_density += full;
        const auto ranked = static_cast<u32>(static_cast<f32>(full) * scale);
        if (ranked < budget.min_blades_per_patch) {
            // Expanding four blades costs a draw's overhead for four blades.
            ++report.patches_below_minimum;
            continue;
        }
        // What the falloff leaves at the patch's NEAREST point, the shrinking ones included: no
        // blade of it that stands is past this one.
        const f32 share = grass_density_at(budget, candidate.nearest) * (1.0F + kGrassFadeShare);
        const u32 wanted =
            math::min(ranked, static_cast<u32>(std::ceil(static_cast<f32>(ranked) * share)));
        if (wanted == 0) {
            ++report.patches_beyond_distance;
            continue;
        }
        const u32 allowed = math::min(wanted, remaining);
        if (allowed < wanted) {
            ++report.patches_over_budget;
        }
        if (allowed == 0) {
            continue;
        }
        if (Status pushed = out.push_back(GrassPlanEntry{candidate.index, allowed, ranked});
            !pushed) {
            return make_unexpected(pushed.error());
        }
        report.blades_expanded += allowed;
        remaining -= allowed;
        ++report.patches_expanded;
    }
    return report;
}

Expected<GrassReport, Error> GrassField::expand(const GrassBudget& budget, const CullView& view,
                                                const InteractionField* interaction,
                                                Array<GrassBlade>& out) const noexcept {
    Array<GrassPlanEntry> planned(out.allocator());
    Expected<GrassReport, Error> report = plan(budget, view, planned);
    if (!report) {
        return report;
    }
    report->blades_expanded = 0;
    for (const GrassPlanEntry& entry : planned) {
        const Entry& source = patches_[entry.patch];
        const world::WorldVec3d origin = origin_of(source.patch, source.bounds);
        const determinism::RandomStream draws = patch_stream(source.patch);
        for (u32 index = 0; index < entry.blades; ++index) {
            GrassBlade blade = derive_blade(source.patch, origin, draws, index);
            const f32 rank = (static_cast<f32>(index) + 0.5F) / static_cast<f32>(entry.ranked);
            const auto distance = static_cast<f32>(planar_distance(view.eye, blade.position));
            const GrassPresence presence = grass_presence(budget, rank, distance);
            if (presence.height_scale <= 0.0F) {
                continue;
            }
            blade.height_metres =
                grass_height_by_eye(blade.height_metres * presence.height_scale,
                                    static_cast<f32>(view.eye.y - blade.position.y), distance);
            blade.width_scale = presence.width_scale;
            apply_interaction(interaction, blade);
            if (Status pushed = out.push_back(blade); !pushed) {
                return make_unexpected(pushed.error());
            }
            ++report->blades_expanded;
        }
    }
    return report;
}

}  // namespace cy::foliage
