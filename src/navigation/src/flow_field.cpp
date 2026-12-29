// Flow fields. See cy/navigation/flow_field.h for the argument, and in particular for what the
// affected set of an incremental regeneration is and why it is correct.

#include <cy/navigation/flow_field.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <utility>

namespace cy::navigation {
namespace {

constexpr f32 kUnreachable = math::kInfinity;
/// No budget: until there is nothing left.
constexpr u32 kAllOfIt = std::numeric_limits<u32>::max();
/// How many cells `go_back` passes over in the time that one is searched.
constexpr u32 kPassedForOne = 16;

/// The diagonal step's length, so a field over a uniform region produces straight lines rather than
/// staircases.
constexpr f32 kDiagonal = std::numbers::sqrt2_v<f32>;

struct Step {
    i32 dx;
    i32 dz;
    f32 length;
};

constexpr Step kSteps[8] = {{-1, 0, 1.0f},      {1, 0, 1.0f},        {0, -1, 1.0f},
                            {0, 1, 1.0f},       {-1, -1, kDiagonal}, {1, -1, kDiagonal},
                            {-1, 1, kDiagonal}, {1, 1, kDiagonal}};

/// The farthest first, so the max-heap is a min-heap on the cost. The tie-break is the cell index,
/// which is what makes the build deterministic — `navigation` requires that outright.
constexpr auto kFarthestFirst = [](const auto& a, const auto& b) noexcept {
    return a.cost != b.cost ? a.cost > b.cost : a.cell > b.cell;
};

/// A polygon seen from above.
struct Footprint {
    explicit Footprint(Span<const Vec3> polygon) noexcept
        : corners(polygon), lo{polygon[0].x, polygon[0].z}, hi{polygon[0].x, polygon[0].z} {
        for (const Vec3& corner : polygon) {
            lo = Vec2{std::min(lo.x, corner.x), std::min(lo.y, corner.z)};
            hi = Vec2{std::max(hi.x, corner.x), std::max(hi.y, corner.z)};
            height += corner.y / static_cast<f32>(polygon.size());
        }
    }

    /// Whether `point` is over it, its edges included, whichever way it is wound.
    [[nodiscard]] bool covers(Vec3 point) const noexcept {
        bool left = false;
        bool right = false;
        for (usize index = 0; index < corners.size(); ++index) {
            const Vec3& a = corners[index];
            const Vec3& b = corners[(index + 1) % corners.size()];
            const f32 side = ((b.x - a.x) * (point.z - a.z)) - ((b.z - a.z) * (point.x - a.x));
            left |= side > 0.0f;
            right |= side < 0.0f;
        }
        return !(left && right);
    }

    Span<const Vec3> corners;
    Vec2 lo;
    Vec2 hi;
    f32 height = 0.0f;
};

/// What is sampled into: `FlowGround`'s arrays, or a field's own.
struct Ground {
    const FlowFieldParams& params;
    const FlowGrid& grid;
    Span<f32> costs;
    Span<f32> taken;
};

/// `cells` from the polygons nearest to their centres.
void sample_nearest(const NavMesh& mesh, const Ground& ground,
                    const FlowGrid::Cells& cells) noexcept {
    const FlowFieldParams& params = ground.params;
    const Vec3 extents{params.cell_size * 0.5f, params.sample_height, params.cell_size * 0.5f};
    for (i32 z = cells.from_z; z < cells.to_z; ++z) {
        for (i32 x = cells.from_x; x < cells.to_x; ++x) {
            const u32 index = ground.grid.index(x, z);
            Vec3 nearest;
            const PolyRef ref =
                mesh.find_nearest(ground.grid.centre(index), extents, params.areas, nearest);
            const NavPoly* poly = mesh.poly(ref);
            const bool allowed =
                poly != nullptr && (area_bit(mesh.effective_area(ref)) & params.areas) != 0;
            ground.costs[index] =
                allowed ? params.costs.of(mesh.effective_area(ref)) * poly->cost : kUnreachable;
        }
    }
}

/// One polygon, into those of `cells` whose centres are on it.
void sample_polygon(const NavMesh& mesh, PolyRef ref, const Ground& ground,
                    const FlowGrid::Cells& cells) noexcept {
    const AreaType area = mesh.effective_area(ref);
    Vec3 corners[kMaxPolyVertices];
    const u32 count = mesh.poly_vertices(ref, corners, kMaxPolyVertices);
    if (count < 3 || (area_bit(area) & ground.params.areas) == 0) {
        return;
    }
    const FlowGrid& grid = ground.grid;
    const Footprint footprint({corners, count});
    const f32 middle = (grid.region.min.y + grid.region.max.y) * 0.5f;
    const f32 away = std::fabs(footprint.height - middle);
    if (away > ground.params.sample_height) {
        return;
    }
    const f32 cost = ground.params.costs.of(area) * mesh.poly(ref)->cost;
    const i32 to_x = std::min(grid.cell_x(footprint.hi.x) + 1, cells.to_x);
    const i32 to_z = std::min(grid.cell_z(footprint.hi.y) + 1, cells.to_z);
    for (i32 z = std::max(grid.cell_z(footprint.lo.y), cells.from_z); z < to_z; ++z) {
        for (i32 x = std::max(grid.cell_x(footprint.lo.x), cells.from_x); x < to_x; ++x) {
            const u32 cell = grid.index(x, z);
            if (away < ground.taken[cell] && footprint.covers(grid.centre(cell))) {
                ground.taken[cell] = away;
                ground.costs[cell] = cost;
            }
        }
    }
}

/// Polygon by polygon rather than cell by cell: each cell is then looked at once for each polygon
/// over it, instead of every polygon of its tile being looked at for each cell.
void sample_tile(const NavMesh& mesh, u32 slot, const Ground& ground,
                 const FlowGrid::Cells& cells) noexcept {
    const Aabb bounds = mesh.tile_bounds(slot);
    const FlowGrid::Cells under = ground.grid.touched(bounds);
    if (bounds.is_empty() || under.from_x >= cells.to_x || under.to_x <= cells.from_x ||
        under.from_z >= cells.to_z || under.to_z <= cells.from_z) {
        return;
    }
    for (u32 index = 0; index < mesh.tile_poly_count(slot); ++index) {
        sample_polygon(mesh, mesh.tile_poly(slot, index), ground, cells);
    }
}

/// All of `cells` anew.
void sample(const NavMesh& mesh, const Ground& ground, const FlowGrid::Cells& cells) noexcept {
    if (!ground.params.centres_only) {
        sample_nearest(mesh, ground, cells);
        return;
    }
    for (i32 z = cells.from_z; z < cells.to_z; ++z) {
        for (i32 x = cells.from_x; x < cells.to_x; ++x) {
            const u32 index = ground.grid.index(x, z);
            ground.costs[index] = kUnreachable;
            ground.taken[index] = math::kInfinity;
        }
    }
    for (u32 slot = 0; slot < mesh.tile_capacity(); ++slot) {
        sample_tile(mesh, slot, ground, cells);
    }
}

[[nodiscard]] FlowFieldParams with_cells(FlowFieldParams params) noexcept {
    params.cell_size = params.cell_size > 0.0f ? params.cell_size : 1.0f;
    return params;
}

}  // namespace

// --- The grid ------------------------------------------------------------------------------------

FlowGrid::FlowGrid(const FlowFieldParams& params) noexcept
    : region(params.region), cell_size(params.cell_size) {
    const Vec3 size = region.size();
    width = static_cast<u32>(std::max(1.0f, std::ceil(size.x / cell_size)));
    depth = static_cast<u32>(std::max(1.0f, std::ceil(size.z / cell_size)));
}

i32 FlowGrid::cell_x(f32 x) const noexcept {
    return static_cast<i32>(std::floor((x - region.min.x) / cell_size));
}

i32 FlowGrid::cell_z(f32 z) const noexcept {
    return static_cast<i32>(std::floor((z - region.min.z) / cell_size));
}

bool FlowGrid::outside(i32 x, i32 z) const noexcept {
    // `std::cmp_greater_equal` is the conversion-safe form; a `static_cast<u32>` on the coordinate
    // would compare the same bits and read as if the negative case had been handled elsewhere.
    return x < 0 || z < 0 || std::cmp_greater_equal(x, width) || std::cmp_greater_equal(z, depth);
}

Vec3 FlowGrid::centre(u32 index) const noexcept {
    const u32 x = index % width;
    const u32 z = index / width;
    return Vec3{region.min.x + ((static_cast<f32>(x) + 0.5f) * cell_size),
                (region.min.y + region.max.y) * 0.5f,
                region.min.z + ((static_cast<f32>(z) + 0.5f) * cell_size)};
}

FlowGrid::Cells FlowGrid::all() const noexcept {
    return Cells{0, 0, static_cast<i32>(width), static_cast<i32>(depth)};
}

FlowGrid::Cells FlowGrid::touched(const Aabb& bounds) const noexcept {
    if (bounds.is_empty()) {
        return Cells{};
    }
    return Cells{std::max(0, cell_x(bounds.min.x) - 1), std::max(0, cell_z(bounds.min.z) - 1),
                 std::min(static_cast<i32>(width), cell_x(bounds.max.x) + 2),
                 std::min(static_cast<i32>(depth), cell_z(bounds.max.z) + 2)};
}

// --- The ground ----------------------------------------------------------------------------------

FlowGround::FlowGround(Allocator& allocator, const FlowFieldParams& params) noexcept
    : params_(with_cells(params)), grid_(params_), costs_(allocator), taken_(allocator) {}

Status FlowGround::allocate(const NavMesh& mesh) noexcept {
    if (Status sized = costs_.resize(grid_.count()); !sized) {
        return sized;
    }
    if (Status sized = taken_.resize(grid_.count()); !sized) {
        return sized;
    }
    std::ranges::fill(costs_, kUnreachable);
    std::ranges::fill(taken_, math::kInfinity);
    mesh_version_ = mesh.version();
    return ok();
}

Expected<u32, Error> FlowGround::advance(const NavMesh& mesh, u32 budget) noexcept {
    if (complete_) {
        return u32{0};
    }
    if (costs_.empty()) {
        if (Status made = allocate(mesh); !made) {
            return make_unexpected(made.error());
        }
    }
    const Ground ground{params_, grid_, costs_.span(), taken_.span()};
    const FlowGrid::Cells all = grid_.all();
    const u32 last = params_.centres_only ? mesh.tile_capacity() : grid_.depth;
    u32 done = 0;
    for (; next_ < last && done < budget; ++next_) {
        if (params_.centres_only) {
            sample_tile(mesh, next_, ground, all);
            done += mesh.tile_poly_count(next_);
        } else {
            const auto row = static_cast<i32>(next_);
            sample_nearest(mesh, ground, FlowGrid::Cells{0, row, all.to_x, row + 1});
            done += grid_.width;
        }
    }
    complete_ = next_ >= last;
    return done;
}

Status FlowGround::follow(const NavMesh& mesh, const Aabb& dirty) noexcept {
    if (costs_.empty()) {
        return ok();  // not begun: it will be sampled as it is by then
    }
    sample(mesh, Ground{params_, grid_, costs_.span(), taken_.span()}, grid_.touched(dirty));
    mesh_version_ = mesh.version();
    return ok();
}

// --- The field -----------------------------------------------------------------------------------

FlowField::FlowField(Allocator& allocator, const FlowFieldParams& params) noexcept
    : params_(with_cells(params)),
      grid_(params_),
      cell_cost_(allocator),
      destinations_(allocator),
      ways_(allocator),
      next_(allocator) {}

Status FlowField::Search::clear(usize cells) noexcept {
    open.clear();
    Status sized = cost.resize(cells);
    sized = sized ? direction.resize(cells) : sized;
    sized = sized ? settled.resize(cells) : sized;
    if (sized) {
        std::ranges::fill(cost, kUnreachable);
        std::ranges::fill(direction, Vec2{});
        std::ranges::fill(settled, u8{0});
    }
    return sized;
}

void FlowField::Search::forget(u32 cell) noexcept {
    cost[cell] = kUnreachable;
    direction[cell] = Vec2{};
    settled[cell] = 0;
}

bool FlowField::passable(i32 x, i32 z) const noexcept {
    return !grid_.outside(x, z) && cell_cost_[grid_.index(x, z)] < kUnreachable;
}

bool FlowField::step_open(i32 x, i32 z, i32 dx, i32 dz) const noexcept {
    return !params_.centres_only || dx == 0 || dz == 0 ||
           (passable(x + dx, z) && passable(x, z + dz));
}

Status FlowField::open_cell(Search& search, u32 cell, f32 cost) noexcept {
    search.cost[cell] = cost;
    if (Status pushed = search.open.push_back(Open{cost, cell}); !pushed) {
        return pushed;
    }
    std::ranges::push_heap(search.open.span(), kFarthestFirst);
    return ok();
}

Status FlowField::open_destinations(Search& search) noexcept {
    for (const Vec3& destination : destinations_.span()) {
        const i32 x = cell_x(destination.x);
        const i32 z = cell_z(destination.z);
        if (!passable(x, z) || search.settled[grid_.index(x, z)] != 0) {
            continue;
        }
        if (Status opened = open_cell(search, grid_.index(x, z), 0.0f); !opened) {
            return opened;
        }
    }
    return ok();
}

Status FlowField::settle(Search& search, u32 cell) noexcept {
    const f32 here = search.cost[cell];
    const auto x = static_cast<i32>(cell % grid_.width);
    const auto z = static_cast<i32>(cell / grid_.width);
    // Whatever is nearer the destination is settled, so the way on from here is known as well.
    f32 best = here;
    const Step* way = nullptr;
    for (const Step& step : kSteps) {
        if (!passable(x + step.dx, z + step.dz) || !step_open(x, z, step.dx, step.dz)) {
            continue;
        }
        const u32 neighbour = grid_.index(x + step.dx, z + step.dz);
        if (search.settled[neighbour] != 0) {
            if (search.cost[neighbour] < best) {
                best = search.cost[neighbour];
                way = &step;
            }
            continue;
        }
        const f32 candidate = here + (step.length * params_.cell_size * cell_cost_[neighbour]);
        if (candidate + 1e-4f >= search.cost[neighbour]) {
            continue;
        }
        if (Status opened = open_cell(search, neighbour, candidate); !opened) {
            return opened;
        }
    }
    search.settled[cell] = 1;
    search.direction[cell] = way == nullptr ? Vec2{}
                                            : Vec2{static_cast<f32>(way->dx) / way->length,
                                                   static_cast<f32>(way->dz) / way->length};
    return ok();
}

f32 FlowField::nearest_way(const Search& search, const FlowGrid::Cells& cells) const noexcept {
    for (const Vec3& destination : destinations_.span()) {
        const i32 x = cell_x(destination.x);
        const i32 z = cell_z(destination.z);
        if (x >= cells.from_x && x < cells.to_x && z >= cells.from_z && z < cells.to_z) {
            return 0.0f;
        }
    }
    f32 nearest = kUnreachable;
    for (i32 z = cells.from_z; z < cells.to_z; ++z) {
        for (i32 x = cells.from_x; x < cells.to_x; ++x) {
            const u32 cell = grid_.index(x, z);
            if (search.settled[cell] != 0) {
                nearest = std::min(nearest, search.cost[cell]);
            }
        }
    }
    return nearest;
}

Expected<u32, Error> FlowField::go_back(Search& search, f32 limit) noexcept {
    u32 forgotten = 0;
    for (u32 cell = 0; cell < cell_count(); ++cell) {
        if (search.settled[cell] == 0 || search.cost[cell] >= limit) {
            search.forget(cell);
            ++forgotten;
        }
    }
    // From the edge of what is left, where a way that is still right meets one that is forgotten.
    search.open.clear();
    const auto at_edge = [&](u32 cell) {
        const auto x = static_cast<i32>(cell % grid_.width);
        const auto z = static_cast<i32>(cell / grid_.width);
        return std::ranges::any_of(kSteps, [&](const Step& step) {
            return passable(x + step.dx, z + step.dz) &&
                   search.settled[grid_.index(x + step.dx, z + step.dz)] == 0;
        });
    };
    for (u32 cell = 0; cell < cell_count(); ++cell) {
        if (search.settled[cell] != 0 && at_edge(cell)) {
            if (Status opened = open_cell(search, cell, search.cost[cell]); !opened) {
                return make_unexpected(opened.error());
            }
        }
    }
    for (const Open& edge : search.open.span()) {
        search.settled[edge.cell] = 0;
    }
    if (Status opened = open_destinations(search); !opened) {
        return make_unexpected(opened.error());
    }
    return forgotten;
}

Status FlowField::begin(const FlowGround& ground, Span<const Vec3> destinations) noexcept {
    destinations_.clear();
    cell_cost_.clear();
    Status kept = destinations_.append(destinations);
    kept = kept ? cell_cost_.append(ground.costs()) : kept;
    kept = kept ? ways_.clear(cell_count()) : kept;
    replacing_ = false;
    changed_from_ = math::kInfinity;
    mesh_version_ = ground.mesh_version();
    return kept ? open_destinations(ways_) : kept;
}

Expected<u32, Error> FlowField::advance(u32 budget, const Vec3* until) noexcept {
    u32 done = 0;
    if (changed_from_ < math::kInfinity && budget > 0) {
        if (!replacing_) {
            next_.cost.clear();
            next_.direction.clear();
            next_.settled.clear();
            Status copied = next_.cost.append(ways_.cost.span());
            copied = copied ? next_.direction.append(ways_.direction.span()) : copied;
            copied = copied ? next_.settled.append(ways_.settled.span()) : copied;
            if (!copied) {
                return make_unexpected(copied.error());
            }
            replacing_ = true;
        }
        if (const auto back = go_back(next_, changed_from_); !back) {
            return back;
        }
        changed_from_ = math::kInfinity;
        done = cell_count() / kPassedForOne;
    }
    Search& search = this->search();
    while (done < budget && !search.open.empty() && (until == nullptr || !covers(*until))) {
        std::ranges::pop_heap(search.open.span(), kFarthestFirst);
        const Open nearest = search.open[search.open.size() - 1];
        search.open.pop_back();
        ++done;
        // A shorter way to it was found since, or it has been blocked.
        if (search.settled[nearest.cell] != 0 || nearest.cost > search.cost[nearest.cell] ||
            cell_cost_[nearest.cell] >= kUnreachable) {
            continue;
        }
        if (Status settled = settle(search, nearest.cell); !settled) {
            return make_unexpected(settled.error());
        }
    }
    return done;
}

Status FlowField::follow(const FlowGround& ground, const Aabb& dirty) noexcept {
    mesh_version_ = ground.mesh_version();
    const FlowGrid::Cells cells = grid_.touched(dirty);
    changed_from_ = std::min(changed_from_, nearest_way(search(), cells));
    for (i32 z = cells.from_z; z < cells.to_z; ++z) {
        for (i32 x = cells.from_x; x < cells.to_x; ++x) {
            const u32 cell = grid_.index(x, z);
            cell_cost_[cell] = ground.costs()[cell];
            if (cell_cost_[cell] >= kUnreachable) {
                ways_.forget(cell);
            }
        }
    }
    return ok();
}

bool FlowField::complete() const noexcept {
    return changed_from_ >= math::kInfinity && search().open.empty();
}

bool FlowField::covers(Vec3 position) const noexcept {
    if (changed_from_ < math::kInfinity) {
        return false;
    }
    const i32 x = cell_x(position.x);
    const i32 z = cell_z(position.z);
    return search().open.empty() ||
           (!grid_.outside(x, z) && search().settled[grid_.index(x, z)] != 0);
}

void FlowField::take() noexcept {
    if (replacing_) {
        std::swap(ways_, next_);
        replacing_ = false;
    }
}

FlowFieldUpdate FlowField::report(u32 searched, u32 reset, bool full) const noexcept {
    FlowFieldUpdate update;
    update.cells = cell_count();
    update.cells_reset = reset;
    update.cells_visited = searched;
    update.unreachable = static_cast<u32>(std::ranges::count(ways_.settled, u8{0}));
    update.full_rebuild = full;
    return update;
}

Expected<FlowFieldUpdate, Error> FlowField::build(const NavMesh& mesh,
                                                  Span<const Vec3> destinations) noexcept {
    FlowGround ground(cell_cost_.allocator(), params_);
    if (const auto sampled = ground.advance(mesh, kAllOfIt); !sampled) {
        return make_unexpected(sampled.error());
    }
    if (Status begun = begin(ground, destinations); !begun) {
        return make_unexpected(begun.error());
    }
    const auto searched = advance(kAllOfIt);
    if (!searched) {
        return make_unexpected(searched.error());
    }
    return report(*searched, 0, true);
}

Expected<FlowFieldUpdate, Error> FlowField::regenerate(const NavMesh& mesh,
                                                       const Aabb& dirty) noexcept {
    if (ways_.cost.empty()) {
        return build(mesh, destinations_.span());
    }
    mesh_version_ = mesh.version();
    const FlowGrid::Cells cells = grid_.touched(dirty);
    const f32 limit = std::min(changed_from_, nearest_way(search(), cells));
    Array<f32> taken(cell_cost_.allocator());
    if (Status sized = taken.resize(cell_count()); !sized) {
        return make_unexpected(sized.error());
    }
    sample(mesh, Ground{params_, grid_, cell_cost_.span(), taken.span()}, cells);
    u32 reset = 0;
    if (limit < math::kInfinity) {
        const auto back = go_back(search(), limit);
        if (!back) {
            return make_unexpected(back.error());
        }
        reset = *back;
    }
    changed_from_ = math::kInfinity;
    const auto searched = advance(kAllOfIt);
    if (!searched) {
        return make_unexpected(searched.error());
    }
    take();
    return report(*searched, reset, false);
}

// --- What it says --------------------------------------------------------------------------------

Vec3 FlowField::direction_at(Vec3 position) const noexcept {
    const i32 x = cell_x(position.x);
    const i32 z = cell_z(position.z);
    if (grid_.outside(x, z) || ways_.direction.empty()) {
        return Vec3{};
    }
    const Vec2 direction = ways_.direction[grid_.index(x, z)];
    return Vec3{direction.x, 0.0f, direction.y};
}

f32 FlowField::cost_at(Vec3 position) const noexcept {
    const i32 x = cell_x(position.x);
    const i32 z = cell_z(position.z);
    if (grid_.outside(x, z) || ways_.settled.empty() || ways_.settled[grid_.index(x, z)] == 0) {
        return kUnreachable;
    }
    return ways_.cost[grid_.index(x, z)];
}

bool FlowField::reachable_at(Vec3 position) const noexcept {
    return cost_at(position) < kUnreachable;
}

bool FlowField::passable_at(Vec3 position) const noexcept {
    return passable(cell_x(position.x), cell_z(position.z));
}

Vec3 FlowField::centre_at(Vec3 position) const noexcept {
    const Vec3 corner = params_.region.min;
    return Vec3{corner.x + ((static_cast<f32>(cell_x(position.x)) + 0.5f) * params_.cell_size),
                position.y,
                corner.z + ((static_cast<f32>(cell_z(position.z)) + 0.5f) * params_.cell_size)};
}

bool FlowField::clear_line(Vec3 from, Vec3 to) const noexcept {
    // Cell to cell across the grid, by which edge the line leaves each through first.
    const i32 last_x = cell_x(to.x);
    const i32 last_z = cell_z(to.z);
    i32 x = cell_x(from.x);
    i32 z = cell_z(from.z);
    const i32 step_x = last_x > x ? 1 : -1;
    const i32 step_z = last_z > z ? 1 : -1;
    const f32 across = std::fabs(to.x - from.x);
    const f32 along = std::fabs(to.z - from.z);
    const Vec3 centre = centre_at(from);
    const f32 half = params_.cell_size * 0.5f;
    // How much of the line is behind the next edge on each axis.
    const f32 whole_x = across > 0.0f ? params_.cell_size / across : math::kInfinity;
    const f32 whole_z = along > 0.0f ? params_.cell_size / along : math::kInfinity;
    const f32 to_edge_x = half + ((centre.x - from.x) * static_cast<f32>(step_x));
    const f32 to_edge_z = half + ((centre.z - from.z) * static_cast<f32>(step_z));
    f32 next_x = across > 0.0f ? to_edge_x / across : math::kInfinity;
    f32 next_z = along > 0.0f ? to_edge_z / along : math::kInfinity;
    if (!reachable_at(from)) {
        return false;
    }
    i32 left = std::abs(last_x - x) + std::abs(last_z - z);
    for (; left > 0; --left) {
        // Out of steps on one axis: rounding must not carry the walk past the last cell.
        const bool sideways = z == last_z || (x != last_x && next_x < next_z);
        x += sideways ? step_x : 0;
        z += sideways ? 0 : step_z;
        next_x += sideways ? whole_x : 0.0f;
        next_z += sideways ? 0.0f : whole_z;
        // Reachable as the last one was: it is one straight step from it.
        if (!passable(x, z)) {
            return false;
        }
    }
    return true;
}

// --- The cache -----------------------------------------------------------------------------------

FlowFieldCache::FlowFieldCache(Allocator& allocator, const FlowFieldParams& params) noexcept
    : allocator_(&allocator), params_(params), fields_(allocator) {}

FlowFieldCache::~FlowFieldCache() {
    for (Entry* entry : fields_.span()) {
        destroy(entry);
    }
}

void FlowFieldCache::destroy(Entry* entry) noexcept {
    if (entry == nullptr) {
        return;
    }
    entry->~Entry();
    allocator_->deallocate(entry, sizeof(Entry), alignof(Entry));
}

Expected<FlowField*, Error> FlowFieldCache::acquire(const NavMesh& mesh,
                                                    Vec3 destination) noexcept {
    for (Entry* entry : fields_.span()) {
        if (distance_squared(entry->destination, destination) <=
            (params_.cell_size * params_.cell_size * 0.25f)) {
            entry->field.acquire();
            return &entry->field;
        }
    }
    void* storage = allocator_->allocate(sizeof(Entry), alignof(Entry));
    if (storage == nullptr) {
        return fail(ErrorCode::OutOfMemory, "no room for a flow field");
    }
    auto* entry = construct_at<Entry>(storage, *allocator_, params_, destination);
    const Vec3 targets[1] = {destination};
    if (Expected<FlowFieldUpdate, Error> built =
            entry->field.build(mesh, Span<const Vec3>(targets));
        !built) {
        destroy(entry);
        return make_unexpected(built.error());
    }
    if (Status pushed = fields_.push_back(entry); !pushed) {
        destroy(entry);
        return make_unexpected(pushed.error());
    }
    entry->field.acquire();
    return &entry->field;
}

void FlowFieldCache::release(FlowField* field) noexcept {
    if (field == nullptr) {
        return;
    }
    // Only a field this cache owns. Releasing a stranger's would decrement a count this cache does
    // not keep, and the mismatch would surface later as a field collected while it was still in
    // use — the hardest kind of lifetime bug to trace back to its cause.
    for (const Entry* entry : fields_.span()) {
        if (&entry->field == field) {
            field->release();
            return;
        }
    }
}

u32 FlowFieldCache::collect() noexcept {
    u32 removed = 0;
    usize index = 0;
    while (index < fields_.size()) {
        if (fields_[index]->field.users() == 0) {
            destroy(fields_[index]);
            fields_.remove_unordered(index);
            ++removed;
            continue;
        }
        ++index;
    }
    return removed;
}

u32 FlowFieldCache::regenerate(const NavMesh& mesh, const Aabb& dirty) noexcept {
    u32 updated = 0;
    for (Entry* entry : fields_.span()) {
        if (entry->field.regenerate(mesh, dirty)) {
            ++updated;
        }
    }
    return updated;
}

}  // namespace cy::navigation
