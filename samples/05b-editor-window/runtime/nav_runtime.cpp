// SPDX-License-Identifier: MIT
// The runtime host's navigation seam, change tracking and in-process requests. See nav_runtime.h.

#include "nav_runtime.h"

#include <cy/core/assets/file.h>
#include <cy/core/memory/hash.h>
#include <cy/editor/foliage_service.h>
#include <cy/editor/material_service.h>
#include <cy/editor/terrain_service.h>
#include <cy/scene/serialization/component_reader.h>
#include <cy/servers/render/picking.h>

#include <algorithm>
#include <cstring>
#include <utility>

#include "../../plants/plant_trunks.h"

namespace cy::sample::editor_window {

namespace ser = scene::serialization;
namespace nav = navigation;
using ser::ComponentReader;

namespace {

constexpr std::string_view kWorldType = "NavigationWorld";
constexpr std::string_view kSurfaceType = "NavMeshSurface";
constexpr std::string_view kMeshType = "MeshRenderer";
constexpr usize kFramesKept = 64;

/// A digest accumulated field by field, so padding never enters it.
class Digest {
public:
    Digest& add(u64 value) noexcept {
        value_ = hash_combine(value_, value);
        return *this;
    }
    Digest& add(f32 value) noexcept {
        u32 bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        return add(static_cast<u64>(bits));
    }
    Digest& add(Vec3 value) noexcept { return add(value.x).add(value.y).add(value.z); }
    Digest& add(const Aabb& value) noexcept { return add(value.min).add(value.max); }
    Digest& add(std::string_view value) noexcept {
        return add(hash_bytes(value.data(), value.size()));
    }
    [[nodiscard]] u64 value() const noexcept { return value_; }

private:
    u64 value_ = 0x9E37'79B9'7F4A'7C15ULL;
};

[[nodiscard]] Aabb link_bounds(const nav::NavLink& link) noexcept {
    return merge(Aabb::from_point(link.from), Aabb::from_point(link.to));
}

/// The Nav* contributions of one node, in `NavRole` order.
void describe_nav_node(const ser::World& world, const ser::WorldNode& node, const Mat4& matrix,
                       std::vector<NavNodeState>& out) {
    if (const auto surface = game_backend::navigation_surface(world, node, matrix)) {
        const nav::NavSurfaceVolume& volume = surface->value;
        out.push_back({node.identity, NavRole::Surface, surface->world, !volume.exclude,
                       Digest{}.add(volume.bounds).add(u64{volume.exclude}).value(),
                       volume.bounds});
    }
    if (const auto area = game_backend::navigation_area(world, node, matrix)) {
        const nav::NavAreaVolume& volume = area->value;
        out.push_back({node.identity, NavRole::Area, area->world, false,
                       Digest{}.add(volume.bounds).add(u64{volume.area}).add(volume.cost).value(),
                       volume.bounds});
    }
    if (const auto obstacle = game_backend::navigation_obstacle(world, node, matrix)) {
        const nav::NavObstacleShape& shape = obstacle->value;
        const u64 digest = Digest{}
                               .add(shape.centre)
                               .add(shape.radius)
                               .add(shape.height)
                               .add(shape.bounds)
                               .add(u64{shape.area})
                               .value();
        out.push_back(
            {node.identity, NavRole::Obstacle, obstacle->world, false, digest, shape.extent()});
    }
    if (const auto link = game_backend::navigation_link(world, node, matrix)) {
        const nav::NavLink& value = link->value;
        const u64 digest = Digest{}
                               .add(value.from)
                               .add(value.to)
                               .add(value.cost)
                               .add(u64{value.area})
                               .add(u64{value.bidirectional})
                               .add(value.requires_capabilities)
                               .add(value.action.text())
                               .value();
        out.push_back(
            {node.identity, NavRole::Link, link->world, false, digest, link_bounds(value)});
    }
}

// --- Payloads ---------------------------------------------------------------------------------

class Writer {
public:
    Writer& u8_(u8 value) {
        bytes.push_back(value);
        return *this;
    }
    Writer& u32_(u32 value) {
        for (u32 shift = 0; shift < 32; shift += 8) {
            bytes.push_back(static_cast<u8>((value >> shift) & 0xFFU));
        }
        return *this;
    }
    Writer& u64_(u64 value) {
        u32_(static_cast<u32>(value & 0xFFFF'FFFFU));
        return u32_(static_cast<u32>(value >> 32U));
    }
    Writer& f32_(f32 value) {
        u32 bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        return u32_(bits);
    }
    Writer& vec3(Vec3 value) { return f32_(value.x).f32_(value.y).f32_(value.z); }
    Writer& settings(const nav::NavBakeSettings& value) {
        f32_(value.agent_radius).f32_(value.agent_height).f32_(value.max_slope_degrees);
        f32_(value.step_height).f32_(value.cell_size).f32_(value.cell_height).f32_(value.tile_size);
        return u64_(value.layers).u64_(value.tags).u8_(static_cast<u8>(value.backend));
    }

    std::vector<u8> bytes;
};

/// Reads an event payload; a read past the end sets `overrun` and yields zero.
class Reader {
public:
    explicit Reader(Span<const u8> bytes) noexcept : bytes_(bytes) {}

    u8 u8_() noexcept { return take(1) ? bytes_[cursor_ - 1] : u8{0}; }
    u32 u32_() noexcept {
        if (!take(4)) {
            return 0;
        }
        u32 value = 0;
        for (u32 byte = 0; byte < 4; ++byte) {
            value |= static_cast<u32>(bytes_[cursor_ - 4 + byte]) << (byte * 8U);
        }
        return value;
    }
    i32 i32_() noexcept {
        const u32 bits = u32_();
        i32 value = 0;
        std::memcpy(&value, &bits, sizeof(value));
        return value;
    }
    u64 u64_() noexcept {
        const u64 low = u32_();
        return low | (static_cast<u64>(u32_()) << 32U);
    }
    f32 f32_() noexcept {
        const u32 bits = u32_();
        f32 value = 0.0F;
        std::memcpy(&value, &bits, sizeof(value));
        return value;
    }
    Vec3 vec3() noexcept {
        const f32 x = f32_();
        const f32 y = f32_();
        return Vec3{x, y, f32_()};
    }
    std::string text() {
        const u32 length = u32_();
        if (!take(length)) {
            return {};
        }
        return {reinterpret_cast<const char*>(bytes_.data() + cursor_ - length), length};
    }
    void coords(std::vector<nav::TileCoord>& out) {
        const u32 count = u32_();
        for (u32 index = 0; index < count && !overrun; ++index) {
            const i32 x = i32_();
            const i32 z = i32_();
            out.push_back(nav::TileCoord{x, z, i32_()});
        }
    }

    bool overrun = false;

private:
    bool take(usize count) noexcept {
        if (overrun || bytes_.size() - cursor_ < count) {
            overrun = true;
            return false;
        }
        cursor_ += count;
        return true;
    }

    Span<const u8> bytes_;
    usize cursor_ = 0;
};

[[nodiscard]] bool terminal(u32 kind) noexcept {
    return kind == CY_SERVICE_EVENT_COMPLETED || kind == CY_SERVICE_EVENT_FAILED ||
           kind == CY_SERVICE_EVENT_CANCELLED;
}

[[nodiscard]] Span<const u8> payload_of(const CyServiceEvent& event) noexcept {
    return {event.payload, static_cast<usize>(event.payload_size)};
}

using NodeKey = std::pair<u64, NavRole>;

[[nodiscard]] std::map<NodeKey, const NavNodeState*> index_nodes(
    const std::vector<NavNodeState>& nodes) {
    std::map<NodeKey, const NavNodeState*> out;
    for (const NavNodeState& node : nodes) {
        out.emplace(NodeKey{node.identity, node.role}, &node);
    }
    return out;
}

/// Every state that changed between the two lists: its old version (or null) and its new one.
[[nodiscard]] std::vector<std::pair<const NavNodeState*, const NavNodeState*>> changes_between(
    const std::vector<NavNodeState>& before, const std::vector<NavNodeState>& after) {
    std::map<NodeKey, const NavNodeState*> old = index_nodes(before);
    std::vector<std::pair<const NavNodeState*, const NavNodeState*>> out;
    for (const NavNodeState& next : after) {
        const auto found = old.find(NodeKey{next.identity, next.role});
        const NavNodeState* previous = found == old.end() ? nullptr : found->second;
        if (found != old.end()) {
            old.erase(found);
        }
        if (previous == nullptr || previous->digest != next.digest ||
            previous->world != next.world) {
            out.emplace_back(previous, &next);
        }
    }
    for (const auto& [key, removed] : old) {
        out.emplace_back(removed, nullptr);
    }
    return out;
}

void grow(std::map<u32, Aabb>& dirty, u32 world, const Aabb& bounds) {
    if (bounds.is_empty()) {
        return;
    }
    auto [entry, inserted] = dirty.emplace(world, bounds);
    if (!inserted) {
        entry->second = merge(entry->second, bounds);
    }
}

/// A mesh dirties every world whose including surface overlaps it, before or after the edit.
void grow_mesh(std::map<u32, Aabb>& dirty, const Aabb& mesh,
               const std::vector<NavNodeState>& before, const std::vector<NavNodeState>& after) {
    for (const std::vector<NavNodeState>* list : {&before, &after}) {
        for (const NavNodeState& state : *list) {
            if (state.role == NavRole::Surface && state.including &&
                state.bounds.intersects(mesh)) {
                grow(dirty, state.world, mesh);
            }
        }
    }
}

}  // namespace

// --- Change tracking --------------------------------------------------------------------------

std::vector<NavDirtyRegion> dirty_regions(const std::vector<NavNodeState>& before,
                                          const std::vector<NavNodeState>& after) {
    std::map<u32, Aabb> dirty;
    for (const auto& [previous, next] : changes_between(before, after)) {
        for (const NavNodeState* state : {previous, next}) {
            if (state == nullptr) {
                continue;
            }
            if (state->role == NavRole::Mesh) {
                grow_mesh(dirty, state->bounds, before, after);
            } else {
                grow(dirty, state->world, state->bounds);
            }
        }
    }
    std::vector<NavDirtyRegion> out;
    out.reserve(dirty.size());
    for (const auto& [world, region] : dirty) {
        out.push_back(NavDirtyRegion{world, region});
    }
    return out;
}

// --- AuthoredNavigationSource -----------------------------------------------------------------

AuthoredNavigationSource::AuthoredNavigationSource(Allocator& allocator,
                                                   std::string project) noexcept
    : allocator_(&allocator), sources_(allocator, project), sidecar_root_(std::move(project)) {}

AuthoredNavigationSource::~AuthoredNavigationSource() = default;

void AuthoredNavigationSource::record_frame(u64 frame, const render::View& view, Vec3 eye) {
    frames_.push_back(Frame{frame, NavOverlayView{view, eye}});
    if (frames_.size() > kFramesKept) {
        frames_.pop_front();
    }
}

const NavOverlayView* AuthoredNavigationSource::frame_view(u64 frame) const noexcept {
    if (frames_.empty()) {
        return nullptr;
    }
    if (frame == 0) {
        return &frames_.back().view;
    }
    for (const Frame& held : frames_) {
        if (held.identity == frame) {
            return &held.view;
        }
    }
    return nullptr;
}

Status AuthoredNavigationSource::describe(std::vector<NavNodeState>& out) noexcept {
    out.clear();
    if (world_ == nullptr) {
        return ok();
    }
    Array<Transform> stands(*allocator_);
    if (Status built = ser::world_transforms(*world_, stands); !built) {
        return built;
    }
    const Span<const ser::WorldNode> nodes = world_->nodes().span();
    for (usize row = 0; row < nodes.size(); ++row) {
        const ser::WorldNode& node = nodes[row];
        if (!node.live) {
            continue;
        }
        const Mat4 matrix = stands[row].to_matrix();
        const std::string reference = ComponentReader(*world_, node, kMeshType).text("mesh");
        if (!reference.empty() && stays_in_the_mesh(*world_, static_cast<u32>(row))) {
            const Aabb* loaded = sources_.mesh_bounds(reference);
            const Aabb bounds = loaded == nullptr ? Aabb{} : transformed(*loaded, matrix);
            out.push_back({node.identity, NavRole::Mesh, 0, false,
                           Digest{}.add(reference).add(bounds).value(), bounds});
        }
        describe_nav_node(*world_, node, matrix, out);
    }
    return ok();
}

Status AuthoredNavigationSource::worlds(Array<u32>& out) noexcept {
    if (world_ == nullptr) {
        return ok();
    }
    std::vector<u32> ids;
    for (const ser::WorldNode& node : world_->nodes()) {
        for (const std::string_view type : {kWorldType, kSurfaceType}) {
            const ComponentReader reader(*world_, node, type);
            if (node.live && reader.present()) {
                ids.push_back(reader.world_id());
            }
        }
    }
    std::ranges::sort(ids);
    const auto [first, last] = std::ranges::unique(ids);
    ids.erase(first, last);
    for (const u32 id : ids) {
        if (Status pushed = out.push_back(id); !pushed) {
            return pushed;
        }
    }
    return ok();
}

const terrain::RegionSnapshot* AuthoredNavigationSource::ground() const noexcept {
    const editor::TerrainPreview* preview =
        editor::MaterialService::terrain_preview(terrain_session_);
    return preview == nullptr ? nullptr : preview->snapshot();
}

u64 AuthoredNavigationSource::revision() const noexcept {
    const terrain::RegionSnapshot* built = ground();
    const editor::FoliagePreview* foliage =
        editor::MaterialService::foliage_preview(terrain_session_);
    // Each only grows, so their sum moves when either does.
    return (built == nullptr ? 0 : built->revision) +
           (foliage == nullptr ? 0 : foliage->painted().revision());
}

Status AuthoredNavigationSource::gather(u32 world, editor::NavSourceBuffers& out) noexcept {
    if (world_ == nullptr) {
        return fail(ErrorCode::NotFound, "no world is open");
    }
    const editor::TerrainPreview* terrain =
        editor::MaterialService::terrain_preview(terrain_session_);
    const editor::FoliagePreview* foliage =
        editor::MaterialService::foliage_preview(terrain_session_);
    // Until the editor has asked for them, no plant has a key.
    if (foliage == nullptr || foliage->keys().empty()) {
        return sources_.gather(*world_, {terrain, nullptr, nullptr}, world, out);
    }
    const game_backend::TrunkStand trunks =
        ::sample::plants::trunks_of(foliage->painted(), foliage->keys());
    return sources_.gather(*world_, {terrain, foliage, &trunks}, world, out);
}

Status AuthoredNavigationSource::obstacles(u32 world, Array<nav::NavObstacleShape>& out) noexcept {
    return world_ == nullptr ? ok()
                             : game_backend::gather_navigation(
                                   *world_, world, game_backend::navigation_obstacle, out);
}

Status AuthoredNavigationSource::links(u32 world, Array<nav::NavLink>& out) noexcept {
    return world_ == nullptr ? ok()
                             : game_backend::gather_navigation(*world_, world,
                                                               game_backend::navigation_link, out);
}

Status AuthoredNavigationSource::store_bake(u64 identity, Span<const u8> bytes,
                                            Array<char>& out_path) noexcept {
    const std::string relative = game_backend::navigation_sidecar(identity);
    const std::string directory = sidecar_root_ + "/navigation";
    const std::string path = sidecar_root_ + "/" + relative;
    if (Status made = assets::fs::create_directories(directory.c_str()); !made) {
        return made;
    }
    // Content-addressed: a sidecar already under this identity holds these bytes, so it is kept
    // rather than rewritten.
    if (!assets::fs::exists(path.c_str())) {
        if (Status written = assets::fs::write_atomic(path.c_str(), bytes.data(), bytes.size());
            !written) {
            return written;
        }
    }
    return out_path.append(Span<const char>(relative.data(), relative.size()));
}

Status AuthoredNavigationSource::load_bake(u64 identity, Array<u8>& out) noexcept {
    const std::string path = sidecar_root_ + "/" + game_backend::navigation_sidecar(identity);
    return assets::fs::read_whole(path.c_str(), out);
}

void AuthoredNavigationSource::bake_committed(u32) noexcept {
    editor::MaterialService::terrain_navigation_rebaked(terrain_session_);
}

Expected<Ray, Error> AuthoredNavigationSource::pick_ray(u32, u64 frame, f32 x, f32 y) noexcept {
    const NavOverlayView* held = frame_view(frame);
    if (held == nullptr) {
        return make_unexpected(
            Error{ErrorCode::Unavailable, "the runtime no longer holds that frame's view"});
    }
    // The view is camera-relative, as the renderer's is: the ray starts at the eye.
    Ray ray = render::ray_through_pixel(held->view, x, y);
    ray.origin = ray.origin + held->eye;
    return ray;
}

// --- NavigationDriver -------------------------------------------------------------------------

Status NavigationDriver::document_changed(AuthoredNavigationSource& source) {
    std::vector<NavNodeState> nodes;
    if (Status described = source.describe(nodes); !described) {
        return described;
    }
    std::vector<NavWorldRecord> records;
    if (source.bound() != nullptr) {
        Array<NavWorldRecord> read;
        if (Status status = game_backend::read_navigation_worlds(*source.bound(), read); !status) {
            return status;
        }
        records.assign(read.span().begin(), read.span().end());
    }
    queue_world_changes(records);
    for (const NavDirtyRegion& dirty : dirty_regions(nodes_, nodes)) {
        queue_update(dirty.world, dirty.region);
    }
    nodes_ = std::move(nodes);
    worlds_ = std::move(records);
    return ok();
}

void NavigationDriver::queue_clear(u32 world) {
    Writer writer;
    writer.u32_(world);
    queue_.push_back(Job{JobKind::Clear, world, std::move(writer.bytes)});
}

void NavigationDriver::queue_world_changes(const std::vector<NavWorldRecord>& next) {
    // A world whose recorded bake went away (the first bake undone, or the world removed) must
    // not keep answering queries on the mesh the service still holds for it.
    for (const NavWorldRecord& held : worlds_) {
        const auto now = std::ranges::find_if(
            next, [&](const NavWorldRecord& record) { return record.world == held.world; });
        if (held.bake_identity != 0 && (now == next.end() || now->bake_identity == 0)) {
            queue_clear(held.world);
        }
    }
    for (const NavWorldRecord& record : next) {
        const auto previous = std::ranges::find_if(
            worlds_, [&](const NavWorldRecord& held) { return held.world == record.world; });
        const bool known = previous != worlds_.end();
        if (record.bake_identity != 0 &&
            (!known || previous->bake_identity != record.bake_identity)) {
            Writer writer;
            writer.u32_(record.world)
                .settings(record.settings)
                .u64_(record.bake_identity)
                .u64_(record.source_fingerprint);
            queue_.push_back(Job{JobKind::Restore, record.world, std::move(writer.bytes)});
        }
        if (record.overlay != (known ? previous->overlay : 0U)) {
            Writer writer;
            writer.u32_(record.world).u32_(record.overlay);
            queue_.push_back(Job{JobKind::Overlay, record.world, std::move(writer.bytes)});
        }
    }
}

void NavigationDriver::queue_update(u32 world, const Aabb& region) {
    Writer writer;
    writer.u32_(world).vec3(region.min).vec3(region.max);
    for (Job& job : queue_) {
        if (job.kind == JobKind::Update && job.world == world) {
            // One queued update per world: widen it rather than rebuilding twice.
            Reader reader(Span<const u8>(job.payload.data(), job.payload.size()));
            (void)reader.u32_();
            const Vec3 low = reader.vec3();
            const Aabb merged = merge(Aabb::from_min_max(low, reader.vec3()), region);
            Writer widened;
            widened.u32_(world).vec3(merged.min).vec3(merged.max);
            job.payload = std::move(widened.bytes);
            return;
        }
    }
    queue_.push_back(Job{JobKind::Update, world, std::move(writer.bytes)});
}

void NavigationDriver::pump() noexcept {
    if (in_flight_ != 0 || backoff_ || queue_.empty()) {
        return;
    }
    current_ = std::move(queue_.front());
    queue_.pop_front();
    static constexpr const char* kOperations[] = {"navigation.status", "navigation.overlay.set",
                                                  "navigation.update", "navigation.clear"};
    const u64 id = kInternalRequest | next_request_++;
    const CyServiceRequest request{sizeof(CyServiceRequest),
                                   1,
                                   id,
                                   kOperations[static_cast<usize>(current_.kind)],
                                   current_.payload.data(),
                                   current_.payload.size()};
    if (service_->submit(session_, request) != CY_RESULT_OK) {
        // Refused outright (the service already holds a busy refusal): keep the job and retry it
        // on the next frame, as for a `navigation.busy` answer, rather than lose a restore or an
        // update until the next document change.
        last_failure_ = "the navigation service refused the runtime's request";
        queue_.push_front(std::move(current_));
        backoff_ = true;
        return;
    }
    in_flight_ = id;
}

bool NavigationDriver::observe(const CyServiceEvent& event) {
    if ((event.request_id & kInternalRequest) != 0) {
        if (event.request_id == in_flight_ && terminal(event.kind)) {
            finish_internal(event);
        }
        return true;
    }
    const auto query = queries_.find(event.request_id);
    if (query == queries_.end()) {
        return false;
    }
    if (event.kind == CY_SERVICE_EVENT_COMPLETED) {
        record_query(query->second, payload_of(event));
    }
    if (terminal(event.kind)) {
        queries_.erase(query);
    }
    return false;
}

void NavigationDriver::finish_internal(const CyServiceEvent& event) {
    in_flight_ = 0;
    Reader reader(payload_of(event));
    if (event.kind != CY_SERVICE_EVENT_COMPLETED) {
        (void)reader.u32_();
        const std::string code = reader.text();
        // The editor's request goes first; this one is retried on the next frame. So is a bake
        // restored before the terrain it is checked against has been evaluated.
        if (code == "navigation.busy" ||
            (code == "navigation.source.failed" && current_.kind == JobKind::Restore)) {
            queue_.push_front(std::move(current_));
            backoff_ = true;
            return;
        }
        last_failure_ = code;
        return;
    }
    if (current_.kind == JobKind::Restore) {
        restores_completed_ += 1;
        return;
    }
    if (current_.kind == JobKind::Clear) {
        clears_completed_ += 1;
        return;
    }
    if (current_.kind != JobKind::Update) {
        return;
    }
    NavUpdateResult result;
    result.world = reader.u32_();
    (void)reader.u64_();
    result.identity = reader.u64_();
    reader.coords(result.rebuilt);
    reader.coords(result.marked);
    if (!reader.overrun) {
        last_update_ = std::move(result);
        updates_completed_ += 1;
    }
}

void NavigationDriver::editor_request(u64 id, std::string_view operation, Span<const u8> payload) {
    const bool path = operation == "navigation.path.query";
    const bool flow = operation == "navigation.flowfield.query";
    if (!path && !flow) {
        return;
    }
    Reader reader(payload);
    Query query;
    query.flow = flow;
    query.world = reader.u32_();
    if (flow) {
        (void)reader.vec3();  // the target
        const Vec3 low = reader.vec3();
        query.region = Aabb::from_min_max(low, reader.vec3());
    }
    if (!reader.overrun) {
        queries_[id] = query;
    }
}

void NavigationDriver::record_query(const Query& query, Span<const u8> payload) {
    WorldOverlay& overlay = overlays_[query.world];
    Reader reader(payload);
    if (!query.flow) {
        (void)reader.u8_();  // found
        (void)reader.u8_();  // partial
        (void)reader.u8_();  // budget exceeded
        (void)reader.f32_();
        (void)reader.u32_();
        const u32 count = reader.u32_();
        overlay.path.clear();
        for (u32 index = 0; index < count && !reader.overrun; ++index) {
            overlay.path.push_back(reader.vec3());
            (void)reader.u8_();
        }
        return;
    }
    NavFlowOverlay& flow = overlay.flow;
    flow.region = query.region;
    flow.width = reader.u32_();
    flow.depth = reader.u32_();
    flow.cell = reader.f32_();
    (void)reader.u32_();
    flow.directions.clear();
    flow.reachable.clear();
    const usize cells = static_cast<usize>(flow.width) * flow.depth;
    for (usize index = 0; index < cells && !reader.overrun; ++index) {
        const f32 dx = reader.f32_();
        const f32 dz = reader.f32_();
        const bool pushed = flow.directions.push_back(Vec2{dx, dz}).has_value() &&
                            flow.reachable.push_back(reader.u8_()).has_value();
        if (!pushed) {
            break;
        }
    }
    overlay.has_flow = !reader.overrun && flow.directions.size() == cells;
}

void NavigationDriver::overlay_worlds(CyServiceSession navigation_session,
                                      std::vector<NavOverlayWorld>& out) const {
    out.clear();
    for (const NavWorldRecord& record : worlds_) {
        if (record.bake_identity == 0) {
            continue;  // the document records no accepted bake for this world
        }
        NavOverlayWorld world;
        world.world = record.world;
        world.mesh = editor::NavigationService::mesh(navigation_session, record.world);
        world.flags = editor::NavigationService::overlay(navigation_session, record.world);
        const auto overlay = overlays_.find(record.world);
        if (overlay != overlays_.end()) {
            world.path = Span<const Vec3>(overlay->second.path.data(), overlay->second.path.size());
            world.flow = overlay->second.has_flow ? &overlay->second.flow : nullptr;
        }
        out.push_back(world);
    }
}

void draw_editor_navigation(const NavigationDriver& driver, CyServiceSession navigation_session,
                            const NavOverlayView& view, const Canvas& canvas,
                            std::vector<NavOverlayWorld>& worlds) {
    driver.overlay_worlds(navigation_session, worlds);
    draw_navigation_overlays(canvas, view,
                             Span<const NavOverlayWorld>(worlds.data(), worlds.size()));
}

u32 drain_service_events(abi::EditorServiceBackend& service, CyServiceSession session,
                         NavigationDriver& driver, u32 limit, ServiceEventSink forward,
                         void* user) {
    driver.begin_frame();
    driver.pump();
    u32 polled = 0;
    while (polled < limit) {
        CyServiceEvent event{};
        bool present = false;
        if (service.poll(session, event, present) != CY_RESULT_OK || !present) {
            break;
        }
        polled += 1;
        if (!driver.observe(event) && forward != nullptr) {
            forward(user, event);
        }
        // A finished runtime request frees the service for the next one in the same frame.
        driver.pump();
    }
    return polled;
}

}  // namespace cy::sample::editor_window
