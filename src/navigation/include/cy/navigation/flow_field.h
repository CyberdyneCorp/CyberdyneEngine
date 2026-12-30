#pragma once
// Flow fields: one computed field guiding many agents to a shared destination, instead of one path
// query each. M8.b task 6.2.
//
// `navigation` states the shape and the reason: "a GRID over a navigable region where each cell
// stores a direction toward a shared destination, so that many agents heading to the same place are
// guided by one computed field rather than by one path each", with "20,000 agents ordered to the
// same destination" guided by one field.
//
// ================================================================================================
// WHY A GRID RATHER THAN A FIELD OVER THE POLYGON GRAPH
// ================================================================================================
//
// A Dijkstra over the polygon graph is cheaper to build and it is NOT what the specification asks
// for, for a reason its own scenarios make plain: a polygon can be tens of metres across, so a
// per-polygon direction sends every agent inside it the same way regardless of where in it they
// stand, and "local avoidance still applies" then has to fight the field rather than refine it. The
// grid's resolution is the field's resolution, and it is a parameter.
//
// ================================================================================================
// INCREMENTAL REGENERATION, AND WHY THE AFFECTED SET IS WHAT IT IS
// ================================================================================================
//
// "the affected region of the field SHALL be regenerated INCREMENTALLY rather than the whole field
// recomputed." `regenerate` recomputes exactly two things:
//
//   * every cell whose integrated cost could have RISEN. A cell's shortest route rises only if that
//     route passed through a cell whose own cost changed, and any such cell's integration is at
//     least the smallest integration in the dirty region — so that value is the threshold, and
//     resetting every cell at or above it is a correct superset with no search to find it.
//   * every cell whose integrated cost could have FALLEN. Relaxation from the frontier — the
//     unreset cells that touch a reset one — reaches them, because a fall propagates outward from
//     the change like any other Dijkstra improvement.
//
// ================================================================================================
// A LITTLE AT A TIME
// ================================================================================================
//
// A field over a whole map takes many milliseconds, which is a pause when it is done between two
// frames. So the ground is sampled once for every field over it (`FlowGround`), and `begin`,
// `advance` and `follow` search in steps of so many cells. The search goes outward from the
// destination and a cell it has passed is as it will stay, so whoever stands on one can set off
// (`covers`). When the ground changes, those on their way keep the ways they have, less what is now
// blocked, until the new ones reach them (`take`). A count of cells and not of time: a run then
// does the same work in the same tick on every machine.
//
// `FlowFieldUpdate::cells_visited` is what makes "incrementally rather than the whole field" a
// measurement rather than a claim, and the test asserts it against the cell count.

#include <cy/core/base/expected.h>
#include <cy/core/memory/array.h>
#include <cy/navigation/navmesh.h>

namespace cy::navigation {

struct FlowFieldParams {
    /// The bounded region of interest. `navigation` requires one: a field over an open world is an
    /// unbounded allocation.
    Aabb region;
    f32 cell_size = 1.0f;
    /// How far above and below a cell's centre the mesh is sampled for the polygon under it.
    f32 sample_height = 2.0f;
    AreaMask areas = kAllAreas;
    NavAreaCosts costs = NavAreaCosts::uniform();
    /// A cell is walkable when its CENTRE is on the mesh, and a diagonal step needs both cells
    /// beside it, so a route on the field is a walk on the mesh. A cell no larger than what an
    /// agent keeps from a wall on both sides together (twice its radius) then never joins the two
    /// sides of one. Off, any part of the mesh within half a cell makes a cell walkable.
    bool centres_only = false;

    /// Written to `archive`, or read from it.
    template <class Archive>
    void keep(Archive& archive) noexcept {
        archive(region, cell_size, sample_height, areas, centres_only);
        costs.keep(archive);
    }
};

/// What a build or a regeneration cost.
struct FlowFieldUpdate {
    u32 cells = 0;          ///< the whole field
    u32 cells_reset = 0;    ///< cleared because their value could have risen
    u32 cells_visited = 0;  ///< popped from the priority queue
    u32 unreachable = 0;
    bool full_rebuild = false;
};

/// The cells of a region seen from above.
class FlowGrid {
public:
    explicit FlowGrid(const FlowFieldParams& params) noexcept;

    /// From the first column and row to before the last.
    struct Cells {
        i32 from_x = 0;
        i32 from_z = 0;
        i32 to_x = 0;
        i32 to_z = 0;
        [[nodiscard]] bool empty() const noexcept { return from_x >= to_x || from_z >= to_z; }
    };

    [[nodiscard]] u32 count() const noexcept { return width * depth; }
    [[nodiscard]] i32 cell_x(f32 x) const noexcept;
    [[nodiscard]] i32 cell_z(f32 z) const noexcept;
    [[nodiscard]] bool outside(i32 x, i32 z) const noexcept;
    /// Of a cell that is not outside.
    [[nodiscard]] u32 index(i32 x, i32 z) const noexcept {
        return (static_cast<u32>(z) * width) + static_cast<u32>(x);
    }
    [[nodiscard]] Vec3 centre(u32 index) const noexcept;
    [[nodiscard]] Cells all() const noexcept;
    /// The cells `bounds` touches and those beside them.
    [[nodiscard]] Cells touched(const Aabb& bounds) const noexcept;

    Aabb region;
    f32 cell_size = 1.0f;
    u32 width = 0;
    u32 depth = 0;
};

/// What it costs to cross each cell of a mesh: what every field over it for the same areas and
/// costs begins from, sampled once.
class FlowGround {
public:
    FlowGround(Allocator& allocator, const FlowFieldParams& params) noexcept;

    /// Sample more of `mesh`, a tile at a time, until some `budget` polygons are done. What it did.
    [[nodiscard]] Expected<u32, Error> advance(const NavMesh& mesh, u32 budget) noexcept;
    /// Whether all of it is sampled.
    [[nodiscard]] bool complete() const noexcept { return complete_; }
    /// Sample again where the mesh has changed. A field over it then has to `follow`.
    [[nodiscard]] Status follow(const NavMesh& mesh, const Aabb& dirty) noexcept;

    [[nodiscard]] const FlowFieldParams& params() const noexcept { return params_; }
    [[nodiscard]] const FlowGrid& grid() const noexcept { return grid_; }
    [[nodiscard]] Span<const f32> costs() const noexcept { return costs_.span(); }
    /// The version of the mesh it was last brought up to.
    [[nodiscard]] u32 mesh_version() const noexcept { return mesh_version_; }

    /// All of it, written to `archive` or read from it.
    template <class Archive>
    void keep(Archive& archive) noexcept {
        params_.keep(archive);
        archive(next_, complete_, mesh_version_);
        archive.bulk(costs_);
        archive.bulk(taken_);
        grid_ = FlowGrid(params_);
    }

private:
    [[nodiscard]] Status allocate(const NavMesh& mesh) noexcept;

    FlowFieldParams params_;
    FlowGrid grid_;
    Array<f32> costs_;  ///< traversal cost multiplier, or infinity where not navigable
    /// How far from the middle the polygon is that gave a cell its cost: the nearest one does.
    Array<f32> taken_;
    u32 next_ = 0;  ///< the tile to sample next, or the row
    u32 mesh_version_ = 0;
    bool complete_ = false;
};

/// A direction per cell toward the nearest destination, and the integrated cost that produced it.
///
/// Deterministic: `navigation` requires it outright ("Flow-field generation SHALL be
/// deterministic"), so the queue's tie-break is the cell index and nothing in the build reads a
/// clock, an address or an iteration order.
class FlowField {
public:
    FlowField(Allocator& allocator, const FlowFieldParams& params) noexcept;

    FlowField(const FlowField&) = delete;
    FlowField& operator=(const FlowField&) = delete;
    FlowField(FlowField&&) noexcept = default;
    FlowField& operator=(FlowField&&) noexcept = default;

    [[nodiscard]] const FlowFieldParams& params() const noexcept { return params_; }
    [[nodiscard]] u32 width() const noexcept { return grid_.width; }
    [[nodiscard]] u32 depth() const noexcept { return grid_.depth; }
    [[nodiscard]] u32 cell_count() const noexcept { return grid_.count(); }
    /// The mesh version the field was built against. A field older than the mesh is stale.
    [[nodiscard]] u32 mesh_version() const noexcept { return mesh_version_; }

    /// Build from scratch against `destinations`. More than one is allowed and is what a field
    /// toward "any exit" is.
    [[nodiscard]] Expected<FlowFieldUpdate, Error> build(const NavMesh& mesh,
                                                         Span<const Vec3> destinations) noexcept;

    /// Recompute only what `dirty` could have changed. See the header for what that set is.
    [[nodiscard]] Expected<FlowFieldUpdate, Error> regenerate(const NavMesh& mesh,
                                                              const Aabb& dirty) noexcept;

    // --- A little at a time -------------------------------------------------------------------

    /// Start again over `ground`, which is complete and made with the same parameters.
    [[nodiscard]] Status begin(const FlowGround& ground, Span<const Vec3> destinations) noexcept;
    /// Search on, over `budget` cells at most, and no further than to where `until` is covered when
    /// it is given. How many it searched.
    [[nodiscard]] Expected<u32, Error> advance(u32 budget, const Vec3* until = nullptr) noexcept;
    /// `ground` has followed the mesh over `dirty`. What is blocked is so from now, and the ways
    /// round it are to be searched for.
    [[nodiscard]] Status follow(const FlowGround& ground, const Aabb& dirty) noexcept;
    /// Whether the search has nothing left.
    [[nodiscard]] bool complete() const noexcept;
    /// Whether the search has come to `position`, or is over: what `cost_at` says of it after
    /// `take` is then final.
    [[nodiscard]] bool covers(Vec3 position) const noexcept;
    /// Whether what the search has found since the ground changed is yet to be taken.
    [[nodiscard]] bool replacing() const noexcept {
        return replacing_ || changed_from_ < math::kInfinity;
    }
    /// Let the ways found since the ground changed be the field's.
    void take() noexcept;
    /// Whether `position` is on the ground, come by or not.
    [[nodiscard]] bool passable_at(Vec3 position) const noexcept;

    // --- What it says -------------------------------------------------------------------------

    /// The unit direction to follow from `position`, or the zero vector where the field has none.
    [[nodiscard]] Vec3 direction_at(Vec3 position) const noexcept;
    /// The integrated cost to the nearest destination, or infinity.
    [[nodiscard]] f32 cost_at(Vec3 position) const noexcept;
    [[nodiscard]] bool reachable_at(Vec3 position) const noexcept;
    /// Whether `from` is reachable and a straight walk to `to` crosses no blocked cell. Every cell
    /// on it is then reachable too.
    [[nodiscard]] bool clear_line(Vec3 from, Vec3 to) const noexcept;
    /// The centre of the cell `position` is in, at the position's own height.
    [[nodiscard]] Vec3 centre_at(Vec3 position) const noexcept;

    [[nodiscard]] i32 cell_x(f32 x) const noexcept { return grid_.cell_x(x); }
    [[nodiscard]] i32 cell_z(f32 z) const noexcept { return grid_.cell_z(z); }
    [[nodiscard]] Vec3 cell_centre(u32 index) const noexcept { return grid_.centre(index); }

    // --- Reference counting -------------------------------------------------------------------
    //
    // `navigation`: "reference counting so a field is released when no agent uses it", and its
    // scenario "the last agent following a field stops using it ... the field SHALL be released".
    // The count lives here and the release is `FlowFieldCache`'s, because a field does not know
    // who owns its storage.

    void acquire() noexcept { ++users_; }
    void release() noexcept {
        if (users_ != 0) {
            --users_;
        }
    }
    [[nodiscard]] u32 users() const noexcept { return users_; }

    /// All of it but who uses it, written to `archive` or read from it.
    /// The search is kept as far as it has come, which a new one would not come to in one step.
    template <class Archive>
    void keep(Archive& archive) noexcept {
        params_.keep(archive);
        archive(mesh_version_, replacing_, changed_from_);
        archive.bulk(cell_cost_);
        archive.bulk(destinations_);
        ways_.keep(archive);
        next_.keep(archive);
        grid_ = FlowGrid(params_);
    }

private:
    /// A cell the search has come to, and by how long a way.
    struct Open {
        f32 cost = 0.0f;
        u32 cell = 0;
    };

    /// One Dijkstra over the cells, as far as it has come.
    struct Search {
        explicit Search(Allocator& allocator) noexcept
            : cost(allocator), direction(allocator), settled(allocator), open(allocator) {}

        [[nodiscard]] Status clear(usize cells) noexcept;
        void forget(u32 cell) noexcept;
        template <class Archive>
        void keep(Archive& archive) noexcept {
            archive.bulk(cost);
            archive.bulk(direction);
            archive.bulk(settled);
            archive.list(
                open, [] { return Open{}; },
                [&archive](Open& cell) { archive(cell.cost, cell.cell); });
        }

        Array<f32> cost;        ///< to the nearest destination; final where settled
        Array<Vec2> direction;  ///< XZ, unit length, zero where there is nowhere to go
        Array<u8> settled;
        Array<Open> open;  ///< a heap, the nearest first
    };

    [[nodiscard]] bool passable(i32 x, i32 z) const noexcept;
    /// Whether one step from a cell may be taken: `FlowFieldParams::centres_only`'s diagonals.
    [[nodiscard]] bool step_open(i32 x, i32 z, i32 dx, i32 dz) const noexcept;
    [[nodiscard]] Search& search() noexcept { return replacing_ ? next_ : ways_; }
    [[nodiscard]] const Search& search() const noexcept { return replacing_ ? next_ : ways_; }
    [[nodiscard]] static Status open_cell(Search& search, u32 cell, f32 cost) noexcept;
    [[nodiscard]] Status open_destinations(Search& search) noexcept;
    [[nodiscard]] Status settle(Search& search, u32 cell) noexcept;
    /// The shortest way that a change of the ground in `cells` could make longer or shorter.
    [[nodiscard]] f32 nearest_way(const Search& search,
                                  const FlowGrid::Cells& cells) const noexcept;
    /// Go back to where every way is shorter than `limit`. How many cells it forgot.
    [[nodiscard]] Expected<u32, Error> go_back(Search& search, f32 limit) noexcept;
    [[nodiscard]] FlowFieldUpdate report(u32 searched, u32 reset, bool full) const noexcept;

    FlowFieldParams params_;
    FlowGrid grid_;
    u32 mesh_version_ = 0;
    u32 users_ = 0;
    Array<f32> cell_cost_;  ///< `FlowGround::costs`
    Array<Vec3> destinations_;
    Search ways_;  ///< what the field says
    Search next_;  ///< what it will say, while `replacing_`
    bool replacing_ = false;
    /// What `advance` has to go back to first: the ground has changed at that distance.
    f32 changed_from_ = math::kInfinity;
};

/// Fields, keyed by their destination, so that twenty thousand agents ordered to one place share
/// one. A field whose last user releases it is destroyed on the next `collect()`.
class FlowFieldCache {
public:
    FlowFieldCache(Allocator& allocator, const FlowFieldParams& params) noexcept;
    ~FlowFieldCache();

    FlowFieldCache(const FlowFieldCache&) = delete;
    FlowFieldCache& operator=(const FlowFieldCache&) = delete;

    /// The field for `destination`, built if it does not exist. The caller holds a reference and
    /// must `release` it.
    [[nodiscard]] Expected<FlowField*, Error> acquire(const NavMesh& mesh,
                                                      Vec3 destination) noexcept;
    void release(FlowField* field) noexcept;
    /// Destroy every field with no users. Returns how many went.
    [[nodiscard]] u32 collect() noexcept;
    [[nodiscard]] u32 size() const noexcept { return static_cast<u32>(fields_.size()); }
    /// Regenerate every live field over `dirty`. What a tile rebuild or an obstacle calls.
    [[nodiscard]] u32 regenerate(const NavMesh& mesh, const Aabb& dirty) noexcept;

private:
    /// Heap-allocated one at a time, because callers hold `FlowField*` across acquisitions and an
    /// array that grew would move every field out from under them.
    struct Entry {
        Vec3 destination;
        FlowField field;

        Entry(Allocator& allocator, const FlowFieldParams& params, Vec3 target) noexcept
            : destination(target), field(allocator, params) {}
    };

    void destroy(Entry* entry) noexcept;

    Allocator* allocator_;
    FlowFieldParams params_;
    Array<Entry*> fields_;
};

}  // namespace cy::navigation
