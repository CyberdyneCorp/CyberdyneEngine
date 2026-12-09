#pragma once
// The sparse signed distance field: camera-centred clipmaps, sphere tracing, sky visibility.
// Task 9.1.
//
// `rendering-global-illumination` — "Distance field representation".
//
// ================================================================================================
// THREE PROPERTIES, AND EACH ONE IS A DIFFERENT DECISION
// ================================================================================================
//
// **Clipmaps.** Levels of increasing extent and decreasing resolution, centred on the camera. Level
// 0 covers metres at fine spacing and the last covers kilometres coarsely, which is what makes a
// large world affordable: the number of voxels is constant and their meaning is not.
//
// **Scrolling, not rebuilding.** A level is a set of BRICKS keyed by their world brick coordinate,
// held in a hash. Moving the camera changes which keys the level needs; the ones it already has are
// kept untouched and only the newly exposed keys are solved. That is "clipmaps SHALL scroll with
// the camera, re-solving only newly exposed regions" implemented as the data structure rather than
// as a pass, and `ScrollReport::bricks_solved` is what makes it checkable — a rebuild would report
// every brick every frame.
//
// A toroidal index would be the conventional implementation and would be faster. It would also be
// the same number of re-solved bricks, and a keyed hash says what it is doing on the page.
//
// **Sparse.** A brick every one of whose voxels is further from a surface than the brick's own
// diagonal holds no information a constant could not: it is freed and remembered as empty, and
// `distance()` answers from the level's far value. An open sky above a landscape costs nothing.
//
// ================================================================================================
// PER-ASSET FIELDS COMPOSITE; A MOVING OBJECT IS A TRANSFORM
// ================================================================================================
//
// `AssetDistanceField` is what a cook produces once per asset: a dense grid in the asset's own
// space. The world field is the minimum over the placed instances of each asset's field, evaluated
// through the instance's inverse transform. So a door that opens is `move()` — an invalidation of
// the bricks it left and the bricks it entered — and never a regeneration of anything.

#include <cy/core/base/error.h>
#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/math/matrix.h>
#include <cy/core/math/shapes.h>
#include <cy/core/math/vec.h>
#include <cy/core/memory/array.h>
#include <cy/core/memory/hash_map.h>

namespace cy::jobs {
class JobSystem;
}

namespace cy::rendering::gi {

/// Voxels per brick edge. Four is the usual balance: a brick is 64 voxels, small enough that an
/// empty one is cheap to discover and large enough that the hash is not the cost.
inline constexpr u32 kBrickEdge = 4;
inline constexpr u32 kBrickVoxels = kBrickEdge * kBrickEdge * kBrickEdge;

/// Samples per brick edge: the voxel CORNERS, both faces included, so a brick shares its faces
/// with its neighbours and the field is continuous across them.
///
/// Four, one per voxel's near corner, was what a brick stored until issue #35's stage 4: a point
/// in a brick's last voxel then had no sample beyond it to interpolate toward, and read the
/// brick's last sample flat across the whole voxel. Measured: a 10 cm wall at a brick face read
/// 0.20 m away from every point of the quarter-metre voxel before it, so a ray leaving that voxel
/// toward the wall stepped through it and lit the sealed room behind it.
inline constexpr u32 kBrickSampleEdge = kBrickEdge + 1;
/// Floats per brick slot in `DistanceField::brick_pool()`.
inline constexpr u32 kBrickSamples = kBrickSampleEdge * kBrickSampleEdge * kBrickSampleEdge;

struct ClipmapSettings {
    /// Clipmap levels. Each doubles the previous level's extent at the same voxel count, so
    /// resolution halves and coverage grows geometrically: four levels from an 8 m level 0 reach
    /// 64 m, and eight reach a kilometre.
    u32 levels = 4;
    /// Voxels per level edge. A multiple of `kBrickEdge`.
    u32 resolution = 32;
    /// The world extent of level 0, in metres.
    f32 base_extent_metres = 8.0F;
    /// Sample, for each brick, only the placements whose distances can be its least: the ones
    /// whose grid it reaches, and the far ones whose bound is below what those answered. The same
    /// values; false samples every placement at every sample, the oracle `render_gi_pipeline` holds
    /// the culled solve to. Appended, so a brace-initialised settings block keeps its meaning.
    bool cull_far_placements = true;
};

/// What a cook produces for one asset: a dense signed distance grid in the asset's own space.
struct AssetDistanceField {
    /// Voxels per edge. The grid is `dimension^3`.
    u32 dimension = 0;
    /// The asset's local bounds the grid spans.
    Aabb bounds{};
    /// Distances in metres, negative inside. Indexed `((z * dimension) + y) * dimension + x`.
    Span<const f32> distances;
};

/// A box of a given half-extent, as a field. The fixture every test and every simple placement
/// needs, and the one shape whose exact distance is worth having in closed form.
[[nodiscard]] f32 box_distance(Vec3 point, Vec3 half_extents) noexcept;

/// The `index`-th of `count` directions of a deterministic cosine-weighted hemisphere sequence
/// around `normal` — the golden-ratio spiral `sky_visibility` casts. Public because a device
/// transcription of a gather must cast the same rays as the host one it is checked against.
[[nodiscard]] Vec3 hemisphere_direction(Vec3 normal, u32 index, u32 count) noexcept;

struct SphereTraceHit {
    bool hit = false;
    f32 t = 0.0F;
    Vec3 position{0.0F, 0.0F, 0.0F};
    Vec3 normal{0.0F, 1.0F, 0.0F};
    /// The closest the ray came to a surface along its whole march, in metres — what a sphere
    /// trace produces for free. A small value means the ray grazed something, and a grazing ray's
    /// hit (or miss) is the least certain thing the software tier produces, which is exactly what a
    /// confidence wants to be built on.
    ///
    /// It is an ABSOLUTE distance rather than a ratio against the distance travelled. A ratio was
    /// the first form and it was wrong: the field answers a conservative constant in empty space,
    /// so d/t falls as a clean ray travels and a long clean miss reported less certainty than a
    /// short grazing one.
    f32 closest_approach_metres = 0.0F;
    /// The trace ran out of steps before deciding. Not a hit and not a clean miss.
    bool exhausted = false;
};

struct ScrollReport {
    u32 bricks_solved = 0;
    u32 bricks_reused = 0;
    u32 bricks_freed = 0;
    u32 bricks_empty = 0;
    /// Placements sampled at every one of a brick's samples, summed over the bricks solved: the
    /// solve's cost. A brick in open air far from everything samples none.
    u32 placements_sampled = 0;
};

/// One brick whose stored state changed during a `scroll_to`: solved, re-solved or found empty.
///
/// The change journal a device mirror of the field consumes, so an upload is the bricks that moved
/// rather than the field. `slot` is the brick's index into `brick_pool()` — `kEmptyBrick` for a
/// brick that holds no surface and answers with its level's far value.
struct FieldBrickChange {
    u32 level = 0;
    i32 brick[3] = {0, 0, 0};
    u32 slot = 0;
};

/// One clipmap level's placement, as a device mirror needs it. `origin_brick` is the window's
/// lowest brick coordinate; the window is `window_bricks()` bricks along each axis.
struct FieldLevelView {
    f32 voxel_size = 0.0F;
    f32 brick_size = 0.0F;
    f32 far_distance = 0.0F;
    i32 origin_brick[3] = {0, 0, 0};
};

inline constexpr u32 kEmptyBrick = ~0U;

struct FieldDiagnostics {
    u32 levels = 0;
    u32 allocated_bricks = 0;
    /// Bricks known to contain no surface. They hold no storage, which is the sparsity.
    u32 empty_bricks = 0;
    u64 bytes = 0;
    ScrollReport last_scroll{};
};

/// The world's sparse signed distance field.
class DistanceField {
public:
    DistanceField() noexcept;

    [[nodiscard]] Status configure(const ClipmapSettings& settings) noexcept;
    [[nodiscard]] const ClipmapSettings& settings() const noexcept { return settings_; }

    // --- Placed geometry ------------------------------------------------------------------------

    /// Place an asset's field in the world. The field's samples are copied; the transform is not
    /// required to be rigid, but a non-uniform scale makes the composited distance conservative
    /// rather than exact, which is what a sphere trace needs it to be.
    [[nodiscard]] Status place(u64 id, const AssetDistanceField& field,
                               const Mat4& transform) noexcept;

    /// Move a placed instance. Invalidates the bricks it left and the bricks it entered, and
    /// nothing else — which is the door-opens scenario.
    [[nodiscard]] Status move(u64 id, const Mat4& transform) noexcept;
    void remove(u64 id) noexcept;
    [[nodiscard]] u32 placement_count() const noexcept;
    /// A placed instance's field as `place` copied it: its dimension, its local bounds and its
    /// samples, appended to `distances`. Refused for an id that is not placed.
    [[nodiscard]] Status copy_placement(u64 id, u32& dimension, Aabb& bounds,
                                        Array<f32>& distances) const noexcept;

    // --- The clipmaps ---------------------------------------------------------------------------

    /// Solve the bricks a scroll exposes on `jobs`' workers, null on the calling thread. Where
    /// they are solved changes nothing: each brick is solved from the placements alone and the
    /// bricks are stored in the window's order either way. `jobs` must outlive the field's scrolls.
    void set_job_system(jobs::JobSystem* jobs) noexcept { jobs_ = jobs; }

    /// Centre the clipmaps on `camera`, solving only newly exposed bricks.
    ///
    /// A scroll that moves no level's window and finds no invalidation pending changes nothing, so
    /// it does nothing: it reports what visiting every brick would have reported — all of them
    /// reused — without visiting them. `full` visits them anyway: the oracle the shortcut is held
    /// to (`render_gi_pipeline`).
    ScrollReport scroll_to(Vec3 camera, bool full = false) noexcept;

    /// Bumped by every `scroll_to` that solved or freed a brick: what `distance()` answers anywhere
    /// changed only when this moved. What the probe placement keys its own shortcut on.
    [[nodiscard]] u64 content_revision() const noexcept { return content_revision_; }

    /// Mark every brick overlapping `region` for re-solving at the next `scroll_to`.
    u32 invalidate(const Aabb& region) noexcept;

    // --- Queries --------------------------------------------------------------------------------

    /// Distance to the nearest surface, in metres. Positive outside. A point outside every level's
    /// coverage answers with the coarsest level's far value, which keeps a sphere trace marching
    /// rather than stopping.
    [[nodiscard]] f32 distance(Vec3 point) const noexcept;

    /// The finest level's voxel size, in metres. The scale everything about this field's accuracy
    /// is expressed in, and what a caller starting a ray on a surface must clear.
    [[nodiscard]] f32 voxel_size() const noexcept;

    /// Sphere trace, the software tier's intersection.
    ///
    /// `t_min` is where the march starts, and a caller whose ray ORIGINATES ON A SURFACE must set
    /// it. The field's hit test is "within half a voxel of something", so a ray leaving a wall at a
    /// grazing angle is still within half a voxel of that wall after its first step and reports a
    /// hit on the surface it started from. That defect cost every wall-lit surface in a room its
    /// direct lighting on the software tier, and the symptom — a room lit correctly by the hardware
    /// tier and black by the software one — looked like a tier disagreement rather than a bias.
    [[nodiscard]] SphereTraceHit sphere_trace(const Ray& ray, f32 max_distance,
                                              f32 t_min = 0.0F) const noexcept;

    /// The fraction of a cosine-weighted hemisphere around `normal` that reaches the sky, in
    /// [0, 1]. `rays` cone-traces are issued; the deterministic hemisphere sequence makes the
    /// answer reproducible, which a golden image needs.
    [[nodiscard]] f32 sky_visibility(Vec3 position, Vec3 normal, u32 rays) const noexcept;

    /// One of `sky_visibility`'s rays: ray `index` of `count`, in [0, 1]. `sky_visibility` is the
    /// mean of these over every index, and a per-pixel resolve walks the sequence one ray a frame
    /// (screen_resolve.h).
    [[nodiscard]] f32 sky_visibility_ray(Vec3 position, Vec3 normal, u32 index,
                                         u32 count) const noexcept;

    [[nodiscard]] const FieldDiagnostics& diagnostics() const noexcept { return diagnostics_; }

    // --- The mirror's view --------------------------------------------------------------------
    //
    // What a device copy of this field reads, and nothing it could write. `generation()` counts
    // `scroll_to` calls; `last_changes()` is every brick that call solved, so a mirror that saw
    // generation N-1 is current after applying it, and a mirror that missed one rebuilds from
    // `visit_bricks`. The field stays the authority: a mirror never solves a brick itself.

    [[nodiscard]] u64 generation() const noexcept { return generation_; }
    [[nodiscard]] Span<const FieldBrickChange> last_changes() const noexcept {
        return changes_.span();
    }
    /// Bricks along each axis of one level's window: `resolution / kBrickEdge`.
    [[nodiscard]] u32 window_bricks() const noexcept { return settings_.resolution / kBrickEdge; }
    [[nodiscard]] u32 level_count() const noexcept { return static_cast<u32>(levels_.size()); }
    [[nodiscard]] FieldLevelView level_view(u32 level) const noexcept;
    /// The box every brick of every level lies in — the union of the levels' windows — grown by
    /// one of the coarsest level's bricks each way. Outside it every level answers its far value,
    /// which is never below the surface threshold, so a march finds nothing there. Empty (min above
    /// max) when the field has no level.
    [[nodiscard]] Aabb reach_bounds() const noexcept;
    /// Every brick's samples, `kBrickSamples` floats per slot, indexed `((z * 5) + y) * 5 + x`.
    [[nodiscard]] Span<const f32> brick_pool() const noexcept { return brick_pool_.span(); }
    [[nodiscard]] u32 brick_slot_count() const noexcept {
        return static_cast<u32>(brick_pool_.size() / kBrickSamples);
    }
    /// Every brick a level holds, as a change record: what a mirror that missed a generation
    /// rebuilds from. `fn(const FieldBrickChange&)`.
    template <class Fn>
    void visit_bricks(Fn&& fn) const {
        for (u32 index = 0; index < levels_.size(); ++index) {
            for (const auto& entry : levels_[index].bricks) {
                FieldBrickChange change;
                change.level = index;
                decode_brick_key(entry.key, change.brick);
                change.slot = entry.value.empty ? kEmptyBrick : entry.value.slot;
                fn(change);
            }
        }
    }

private:
    struct Placement {
        u64 id = 0;
        Mat4 transform = Mat4::identity();
        Mat4 inverse = Mat4::identity();
        u32 dimension = 0;
        Aabb local_bounds{};
        /// `local_bounds` a grid spacing wider: a local point inside is answered by the grid.
        Aabb grid_bounds{};
        Aabb world_bounds{};
        Array<f32> distances;
        /// The smallest distance stored anywhere on the grid's boundary shell. See
        /// `sample_placements` for what it is for and why it is a valid bound.
        f32 boundary_min = 0.0F;
        bool live = false;
    };

    /// A placement a brick does not reach, and the least any of its answers in that brick can be.
    struct FarPlacement {
        f32 bound = 0.0F;
        u32 index = 0;
    };

    struct Brick {
        /// `kEmptySlot` for a brick known to hold no surface: it carries no storage.
        u32 slot = 0;
        bool empty = false;
        bool stale = false;
    };

    /// One placement's answer at `point`: the distance its grid stores, or the bound outside it.
    [[nodiscard]] static f32 sample_placement(const Placement& placement, Vec3 point) noexcept;
    /// Whether a brick whose box in the placement's own space is `box` has a sample the
    /// placement's grid answers.
    [[nodiscard]] static bool brick_reaches(const Placement& placement, const Aabb& box) noexcept;
    /// No sample of a brick whose box in the placement's own space is `box`, and that does not
    /// reach the placement's grid, is answered below this.
    [[nodiscard]] static f32 brick_lower_bound(const Placement& placement,
                                               const Aabb& box) noexcept;

    struct Level {
        f32 voxel_size = 0.0F;
        f32 brick_size = 0.0F;
        /// The far value a query outside an allocated brick answers with.
        f32 far_distance = 0.0F;
        i32 origin_brick[3] = {0, 0, 0};
        HashMap<u64, Brick> bricks;
        bool centred = false;

        Level() noexcept = default;
    };

    static void decode_brick_key(u64 key, i32 (&brick)[3]) noexcept;
    void record_change(const Level& level, i32 bx, i32 by, i32 bz, const Brick& brick) noexcept;
    [[nodiscard]] f32 sample_placements(Vec3 point) const noexcept;
    [[nodiscard]] u32 find_placement(u64 id) const noexcept;
    /// A brick of a level's window that a scroll must solve.
    struct PendingBrick {
        i32 brick[3] = {0, 0, 0};
        u32 level = 0;
    };
    /// The brick's samples into `voxels` (`kBrickSamples` of them), from the placements that can
    /// answer them; `far` is scratch. The placements sampled. Reads the field and nothing else, so
    /// any number run at once.
    [[nodiscard]] u32 solve_voxels(const Level& level, const PendingBrick& at, f32* voxels,
                                   Array<FarPlacement>& far) const noexcept;
    /// A brick whose least sample is at least this holds no surface and is not stored.
    [[nodiscard]] static f32 empty_threshold(const Level& level) noexcept;
    /// `voxels` stored as `brick`'s, or the brick freed as empty.
    [[nodiscard]] Status store_brick(const Level& level, const f32* voxels, Brick& brick) noexcept;
    void retire_departed(Level& level, i32 half, ScrollReport& report) noexcept;
    void gather_pending(u32 index, i32 half, ScrollReport& report) noexcept;
    void solve_pending() noexcept;
    void commit_pending(Level& level, usize begin, usize end, ScrollReport& report) noexcept;
    void free_brick(Brick& brick) noexcept;
    [[nodiscard]] f32 sample_level(const Level& level, Vec3 point) const noexcept;
    void account() noexcept;

    ClipmapSettings settings_{};
    Array<Level> levels_;
    Array<Placement> placements_;
    /// Brick storage, `kBrickSamples` floats each, with a free list. One pool for every level: a
    /// brick is the same size everywhere and a per-level pool would fragment four ways.
    Array<f32> brick_pool_;
    Array<u32> free_bricks_;
    /// A scroll's bricks to solve, every level's in level order, their samples and the placements
    /// each sampled: kept between scrolls, so a scroll does not allocate them again.
    Array<PendingBrick> pending_;
    Array<f32> solved_;
    Array<u32> solved_sampled_;
    jobs::JobSystem* jobs_ = nullptr;
    Array<Aabb> pending_invalidations_;
    Array<FieldBrickChange> changes_;
    u64 generation_ = 0;
    u64 content_revision_ = 0;
    /// Every brick of every window is solved and nothing is pending: a scroll that moves no window
    /// is `steady_` again, and nothing else.
    bool window_complete_ = false;
    ScrollReport steady_{};
    FieldDiagnostics diagnostics_{};

    static constexpr u32 kEmptySlot = kEmptyBrick;
};

}  // namespace cy::rendering::gi
