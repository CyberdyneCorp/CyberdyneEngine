// SPDX-License-Identifier: MIT
// `terrain.evaluate` through the C ABI the editor's live bridge reaches: the engine evaluates the
// editor's brush stack, a stroke changes only its footprint, sending the stack without it (an undo)
// answers the first reply's bytes again, holes reach rendering and collision, and every edited
// region is flagged stale for navigation. Issue #29, "Terrain (finish)".

#include <cy/abi/cy_abi.h>
#include <cy/abi/host.h>
#include <cy/core/assets/cooked.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/editor/material_service.h>
#include <cy/editor/terrain_service.h>
#include <cy/test/test.h>

#if defined(CY_EDITOR_TEST_HAS_IMPORT)
#    include <cy/import/heightfield.h>
#endif

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

namespace {

cy::Allocator& allocator() noexcept {
    return cy::system_allocator(cy::MemoryDomain::Scripting);
}

enum Op : cy::u8 { kRaise = 0, kLower, kSmooth, kFlatten, kPaint, kHole };

struct Dab {
    float x;
    float z;
    float pressure;
};

struct Stroke {
    cy::u64 id;
    Op op;
    bool enabled;
    cy::u8 layer;
    float radius;
    float strength;
    float falloff;
    std::vector<Dab> dabs;
};

void put_u32(std::vector<cy::u8>& out, cy::u32 value) {
    for (int byte = 0; byte < 4; ++byte) {
        out.push_back(static_cast<cy::u8>(value >> (byte * 8)));
    }
}

void put_u64(std::vector<cy::u8>& out, cy::u64 value) {
    put_u32(out, static_cast<cy::u32>(value));
    put_u32(out, static_cast<cy::u32>(value >> 32U));
}

void put_f32(std::vector<cy::u8>& out, float value) {
    cy::u32 bits = 0;
    std::memcpy(&bits, &value, 4);
    put_u32(out, bits);
}

std::vector<cy::u8> request(const std::vector<Stroke>& strokes, cy::u64 terrain = 0x29,
                            cy::u32 format = 1) {
    std::vector<cy::u8> out;
    put_u32(out, format);
    put_u64(out, terrain);
    put_u64(out, 0);
    put_u32(out, 2);       // tiles
    put_f32(out, 128.0F);  // extent: one metre between samples
    put_f32(out, 100.0F);  // base height
    put_u32(out, static_cast<cy::u32>(strokes.size()));
    for (const Stroke& stroke : strokes) {
        put_u64(out, stroke.id);
        put_u64(out, 0);
        // Format 2 names the kind here, and the brush after the layer.
        out.push_back(format == 1 ? static_cast<cy::u8>(stroke.op) : cy::u8{0});
        out.push_back(stroke.enabled ? 1 : 0);
        out.push_back(stroke.layer);
        if (format != 1) {
            out.push_back(stroke.op);
        }
        put_f32(out, stroke.radius);
        put_f32(out, stroke.strength);
        put_f32(out, stroke.falloff);
        put_u32(out, static_cast<cy::u32>(stroke.dabs.size()));
        for (const Dab& dab : stroke.dabs) {
            put_f32(out, dab.x);
            put_f32(out, dab.z);
            put_f32(out, dab.pressure);
        }
    }
    return out;
}

cy::u32 read_u32(const cy::u8* bytes) noexcept {
    return static_cast<cy::u32>(bytes[0]) | (static_cast<cy::u32>(bytes[1]) << 8U) |
           (static_cast<cy::u32>(bytes[2]) << 16U) | (static_cast<cy::u32>(bytes[3]) << 24U);
}

float read_f32(const cy::u8* bytes) noexcept {
    const cy::u32 bits = read_u32(bytes);
    float value = 0.0F;
    std::memcpy(&value, &bits, 4);
    return value;
}

/// The reply, decoded the way the editor's `TerrainEvaluation::decode` reads it.
struct Reply {
    cy::u64 generation = 0;
    cy::u32 edge = 0;
    cy::u32 triangles = 0;
    cy::u32 hole_quads = 0;
    cy::u32 collision_holes = 0;
    std::vector<float> stale;  // four per region
    std::vector<cy::u8> heights;
    std::vector<cy::u8> texels;
    std::vector<cy::u8> holes;

    [[nodiscard]] cy::u16 height(cy::u32 x, cy::u32 z) const noexcept {
        const std::size_t at = ((static_cast<std::size_t>(z) * edge) + x) * 2;
        return static_cast<cy::u16>(heights[at] | (heights[at + 1] << 8U));
    }
};

Reply decode(const CyServiceEvent& event) {
    Reply reply;
    const cy::u8* bytes = event.payload;
    CY_REQUIRE(event.payload_size >= 48U);
    CY_REQUIRE_EQ(read_u32(bytes), 1U);
    reply.generation = static_cast<cy::u64>(read_u32(bytes + 4)) |
                       (static_cast<cy::u64>(read_u32(bytes + 8)) << 32U);
    reply.edge = read_u32(bytes + 12);
    reply.triangles = read_u32(bytes + 28);
    reply.hole_quads = read_u32(bytes + 32);
    reply.collision_holes = read_u32(bytes + 36);
    const cy::u32 stale = read_u32(bytes + 40);
    std::size_t cursor = 44;
    for (cy::u32 index = 0; index < stale * 4; ++index) {
        reply.stale.push_back(read_f32(bytes + cursor));
        cursor += 4;
    }
    const std::size_t heights = static_cast<std::size_t>(reply.edge) * reply.edge * 2;
    const std::size_t quads = static_cast<std::size_t>(reply.edge - 1) * (reply.edge - 1);
    CY_REQUIRE_EQ(event.payload_size, cursor + heights + (quads * 8) + quads);
    reply.heights.assign(bytes + cursor, bytes + cursor + heights);
    cursor += heights;
    reply.texels.assign(bytes + cursor, bytes + cursor + (quads * 8));
    cursor += quads * 8;
    reply.holes.assign(bytes + cursor, bytes + cursor + quads);
    return reply;
}

/// One ABI session over the backend, as the hosted runtime holds it.
class Session {
public:
    Session() : host_(allocator()), service_(allocator()) {
        host_.bind_editor_service(&service_);
        api_ = cy_get_interface(CY_ABI_MAJOR, CY_ABI_MINOR);
        CY_REQUIRE(api_ != nullptr);
        CY_REQUIRE_EQ(api_->service_open(&host_, &session_), CY_RESULT_OK);
    }
    ~Session() { api_->service_close(&host_, session_); }
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    CyServiceEvent submit(const std::vector<cy::u8>& payload,
                          const char* operation = "terrain.evaluate") {
        const CyServiceRequest submitted{
            sizeof(CyServiceRequest), 1, ++request_, operation, payload.data(), payload.size()};
        CY_REQUIRE_EQ(api_->service_submit(&host_, session_, &submitted), CY_RESULT_OK);
        CyServiceEvent event{};
        bool present = false;
        CY_REQUIRE_EQ(api_->service_poll(&host_, session_, &event, &present), CY_RESULT_OK);
        CY_REQUIRE(present);
        return event;
    }

    Reply evaluate(const std::vector<Stroke>& strokes) {
        const CyServiceEvent event = submit(request(strokes));
        CY_REQUIRE_EQ(event.kind, static_cast<cy::u32>(CY_SERVICE_EVENT_COMPLETED));
        return decode(event);
    }

    /// The refusal's message, or an empty string when the request was accepted.
    std::string refusal(const std::vector<cy::u8>& payload,
                        const char* operation = "terrain.evaluate") {
        const CyServiceEvent event = submit(payload, operation);
        if (event.kind != static_cast<cy::u32>(CY_SERVICE_EVENT_FAILED)) {
            return {};
        }
        const cy::u32 code = read_u32(event.payload + 4);
        const cy::u8* detail = event.payload + 8 + code;
        return {reinterpret_cast<const char*>(detail + 4), read_u32(detail)};
    }

    [[nodiscard]] CyServiceSession raw() const noexcept { return session_; }

private:
    cy::abi::Host host_;
    cy::editor::MaterialService service_;
    const CyInterface* api_ = nullptr;
    CyServiceSession session_ = nullptr;
    cy::u64 request_ = 0;
};

Stroke stroke(cy::u64 id, Op op) {
    return Stroke{id,   op,   true, op == kPaint ? cy::u8{1} : cy::u8{0},
                  8.0F, 0.8F, 0.5F, {{0.4F, 0.3F, 1.0F}, {0.5F, 0.35F, 1.0F}, {0.6F, 0.4F, 0.7F}}};
}

/// Samples farther than the radius from every dab, in metres over the 128 m region.
bool outside(const Stroke& brush, cy::u32 x, cy::u32 z) noexcept {
    return std::ranges::all_of(brush.dabs, [&](const Dab& dab) {
        const double dx = static_cast<double>(x) - (static_cast<double>(dab.x) * 128.0);
        const double dz = static_cast<double>(z) - (static_cast<double>(dab.z) * 128.0);
        return std::sqrt((dx * dx) + (dz * dz)) >= static_cast<double>(brush.radius);
    });
}

}  // namespace

CY_TEST_CASE("terrain.evaluate: the engine answers the brush stack with its heights and texels") {
    Session session;
    const Reply flat = session.evaluate({});
    CY_CHECK_EQ(flat.edge, 129U);
    CY_CHECK_EQ(flat.generation, 1U);
    CY_CHECK_EQ(flat.triangles, 4U * 64U * 64U * 2U);
    CY_CHECK_EQ(flat.hole_quads, 0U);
    CY_CHECK(flat.stale.empty());
    CY_CHECK_EQ(flat.height(0, 0), flat.height(128, 128));  // no noise: one flat base

    for (const Op op : {kRaise, kLower}) {
        const Stroke brush = stroke(1, op);
        const Reply after = session.evaluate({brush});
        cy::u32 inside = 0;
        cy::u32 outside_changed = 0;
        for (cy::u32 z = 0; z < after.edge; ++z) {
            for (cy::u32 x = 0; x < after.edge; ++x) {
                if (after.height(x, z) == flat.height(x, z)) {
                    continue;
                }
                if (outside(brush, x, z)) {
                    ++outside_changed;
                } else {
                    ++inside;
                    CY_REQUIRE((op == kRaise) == (after.height(x, z) > flat.height(x, z)));
                }
            }
        }
        CY_CHECK_EQ(outside_changed, 0U);
        CY_CHECK_GT(inside, 100U);
    }
}

CY_TEST_CASE("terrain.evaluate: the stack without a stroke answers the earlier bytes exactly") {
    Session session;
    const std::vector<Stroke> base{stroke(1, kRaise), stroke(2, kPaint)};
    const Reply before = session.evaluate(base);
    for (const Op op : {kRaise, kLower, kSmooth, kFlatten, kPaint, kHole}) {
        std::vector<Stroke> stroked = base;
        stroked.push_back(stroke(3, op));
        stroked.back().dabs = {{0.45F, 0.33F, 1.0F}, {0.55F, 0.36F, 1.0F}};
        const Reply after = session.evaluate(stroked);
        const Reply undone = session.evaluate(base);
        CY_TEST_MESSAGE(static_cast<int>(op));
        const bool changed = (after.heights != before.heights) || (after.texels != before.texels) ||
                             (after.holes != before.holes);
        CY_CHECK(changed);
        CY_CHECK(undone.heights == before.heights);
        CY_CHECK(undone.texels == before.texels);
        CY_CHECK(undone.holes == before.holes);
        CY_CHECK_GT(undone.generation, after.generation);
    }
}

CY_TEST_CASE("terrain.evaluate: a hole stroke leaves rendering and collision open") {
    Session session;
    const Reply before = session.evaluate({});
    const Reply after = session.evaluate({stroke(1, kHole)});
    cy::u32 holes = 0;
    for (const cy::u8 hole : after.holes) {
        holes += hole;
    }
    CY_CHECK_GT(holes, 100U);
    CY_CHECK_EQ(after.hole_quads, holes);
    CY_CHECK_EQ(before.triangles - after.triangles, 2U * holes);
    CY_CHECK_GT(after.collision_holes, 0U);
    CY_CHECK(after.heights == before.heights);
}

CY_TEST_CASE("terrain.evaluate: every edited region is flagged stale for navigation") {
    Session session;
    CY_CHECK(session.evaluate({}).stale.empty());  // nothing baked yet to be stale against
    const Stroke brush = stroke(7, kRaise);
    const Reply stroked = session.evaluate({brush});
    CY_REQUIRE_EQ(stroked.stale.size(), 4U);
    // The stroke's reach: its dabs' extent plus the radius, in metres.
    CY_CHECK_NEAR(stroked.stale[0], (0.4F * 128.0F) - 8.0F, 0.001F);
    CY_CHECK_NEAR(stroked.stale[1], (0.3F * 128.0F) - 8.0F, 0.001F);
    CY_CHECK_NEAR(stroked.stale[2], (0.6F * 128.0F) + 8.0F, 0.001F);
    CY_CHECK_NEAR(stroked.stale[3], (0.4F * 128.0F) + 8.0F, 0.001F);

    // An unchanged stack marks nothing more; an undo marks the same region, already stale.
    CY_CHECK_EQ(session.evaluate({brush}).stale.size(), 4U);
    CY_CHECK_EQ(session.evaluate({}).stale.size(), 4U);

    // A second stroke elsewhere adds its own region.
    Stroke far = stroke(8, kLower);
    far.dabs = {{0.97F, 0.97F, 1.0F}};
    const Reply two = session.evaluate({far});
    CY_REQUIRE_EQ(two.stale.size(), 8U);
    CY_CHECK_EQ(two.stale[6], 128.0F);  // clipped to the region

    // A stroke present at the first evaluation marks nothing; removing it marks its reach.
    Session other;
    CY_CHECK(other.evaluate({brush}).stale.empty());
    CY_CHECK_EQ(other.evaluate({}).stale.size(), 4U);

    // The engine keeps the stale set for the host, which #28's rebake clears.
    const cy::editor::TerrainPreview* preview =
        cy::editor::MaterialService::terrain_preview(session.raw());
    CY_REQUIRE(preview != nullptr);
    CY_CHECK_EQ(preview->stale_navigation().size(), 2U);
    CY_CHECK_EQ(preview->generation(), two.generation);
}

CY_TEST_CASE("terrain.evaluate: a navigation rebake consumes the stale regions") {
    Session session;
    CY_CHECK_FALSE(cy::editor::MaterialService::terrain_navigation_stale(session.raw()));
    (void)session.evaluate({});
    const Stroke brush = stroke(7, kRaise);
    CY_REQUIRE_EQ(session.evaluate({brush}).stale.size(), 4U);
    CY_CHECK(cy::editor::MaterialService::terrain_navigation_stale(session.raw()));

    cy::editor::MaterialService::terrain_navigation_rebaked(session.raw());
    CY_CHECK_FALSE(cy::editor::MaterialService::terrain_navigation_stale(session.raw()));
    // The same stack after the rebake is not stale again: nothing changed since.
    CY_CHECK(session.evaluate({brush}).stale.empty());
    // A later edit is: removing the stroke marks its reach once more.
    CY_CHECK_EQ(session.evaluate({}).stale.size(), 4U);

    // A session that never evaluated a terrain has nothing to consume.
    cy::editor::MaterialService::terrain_navigation_rebaked(nullptr);
    CY_CHECK_FALSE(cy::editor::MaterialService::terrain_navigation_stale(nullptr));
}

CY_TEST_CASE("terrain.evaluate: flatten levels toward the ground under its first dab") {
    Session session;
    // Not named `raise`: on non-x86 Linux doctest breaks into the debugger with raise(SIGTRAP).
    Stroke mound = stroke(1, kRaise);
    mound.radius = 20.0F;
    mound.strength = 1.0F;
    mound.falloff = 1.0F;  // soft all the way in, so the hill has a slope under the flatten
    mound.dabs = {{0.5F, 0.5F, 1.0F}};
    const Reply hill = session.evaluate({mound});
    Stroke flatten = stroke(2, kFlatten);
    flatten.strength = 1.0F;
    flatten.falloff = 0.0F;
    flatten.dabs = {{0.5F, 0.5F, 1.0F}, {0.56F, 0.5F, 1.0F}};
    const Reply level = session.evaluate({mound, flatten});
    const cy::u16 target = hill.height(64, 64);
    // Inside the flatten's hard disc every sample is the ground under its first dab.
    CY_CHECK_EQ(level.height(64, 64), target);
    CY_CHECK_EQ(level.height(70, 64), target);
    CY_CHECK_NE(hill.height(70, 64), target);
}

CY_TEST_CASE("terrain.evaluate: a malformed request is refused by name and changes nothing") {
    Session session;
    const Reply first = session.evaluate({stroke(1, kRaise)});
    for (const std::vector<cy::u8>& bad : {std::vector<cy::u8>{1, 0, 0},
                                           [] {
                                               std::vector<cy::u8> out =
                                                   request({stroke(1, kRaise)});
                                               out.push_back(0);  // trailing byte
                                               return out;
                                           }(),
                                           [] {
                                               Stroke outside_region = stroke(1, kRaise);
                                               outside_region.dabs = {{1.5F, 0.5F, 1.0F}};
                                               return request({outside_region});
                                           }(),
                                           [] {
                                               Stroke wide = stroke(1, kRaise);
                                               wide.radius = 0.0F;
                                               return request({wide});
                                           }()}) {
        const CyServiceEvent event = session.submit(bad);
        CY_CHECK_EQ(event.kind, static_cast<cy::u32>(CY_SERVICE_EVENT_FAILED));
        CY_REQUIRE(event.payload_size >= 8U);
        const std::string_view code(reinterpret_cast<const char*>(event.payload + 8),
                                    read_u32(event.payload + 4));
        CY_CHECK_EQ(code, std::string_view("terrain.evaluate"));
    }
    const Reply next = session.evaluate({stroke(1, kRaise)});
    CY_CHECK_EQ(next.generation, first.generation + 1);
    CY_CHECK(next.heights == first.heights);
}

// --- Request format 2: the generator modifiers, the terrain's size, and imported heightmaps
// -------

namespace {

/// One format-2 modifier: its kind and the bytes after the common fields.
struct Record {
    cy::u64 id;
    cy::u8 kind;
    std::vector<cy::u8> body;
    cy::u8 layer = 0;
    bool enabled = true;
};

struct Size {
    cy::u32 tiles = 2;
    float extent = 128.0F;
};

std::vector<cy::u8> records(const std::vector<Record>& modifiers, Size size = {}) {
    std::vector<cy::u8> out;
    put_u32(out, 2);
    put_u64(out, 0x29);
    put_u64(out, 0);
    put_u32(out, size.tiles);
    put_f32(out, size.extent);
    put_f32(out, 0.0F);
    put_u32(out, static_cast<cy::u32>(modifiers.size()));
    for (const Record& modifier : modifiers) {
        put_u64(out, modifier.id);
        put_u64(out, 0);
        out.push_back(modifier.kind);
        out.push_back(modifier.enabled ? 1 : 0);
        out.push_back(modifier.layer);
        out.insert(out.end(), modifier.body.begin(), modifier.body.end());
    }
    return out;
}

Record brush(cy::u64 id, const Stroke& stroke) {
    Record out{id, 0, {static_cast<cy::u8>(stroke.op)}, stroke.layer};
    put_f32(out.body, stroke.radius);
    put_f32(out.body, stroke.strength);
    put_f32(out.body, stroke.falloff);
    put_u32(out.body, static_cast<cy::u32>(stroke.dabs.size()));
    for (const Dab& dab : stroke.dabs) {
        put_f32(out.body, dab.x);
        put_f32(out.body, dab.z);
        put_f32(out.body, dab.pressure);
    }
    return out;
}

Record noise(cy::u64 id, cy::u64 seed, float amplitude = 6.0F, float period = 32.0F,
             cy::u32 octaves = 3) {
    Record out{id, 1, {}};
    put_u64(out.body, seed);
    put_f32(out.body, amplitude);
    put_f32(out.body, period);
    put_u32(out.body, octaves);
    return out;
}

Record erosion(cy::u64 id, float strength, cy::u32 passes) {
    Record out{id, 2, {}};
    put_f32(out.body, strength);
    put_u32(out.body, passes);
    return out;
}

Record crater(cy::u64 id, float x, float z, float radius, float amplitude) {
    Record out{id, 3, {}};
    for (const float value : {x, z, radius, amplitude}) {
        put_f32(out.body, value);
    }
    return out;
}

struct Height {
    bool stated = false;
    float metres = 0.0F;
};

Record road(cy::u64 id, float width, Height height, const std::vector<std::array<float, 2>>& points,
            cy::u8 layer = 0) {
    Record out{id, 4, {}, layer};
    put_f32(out.body, width);
    out.body.push_back(height.stated ? 1 : 0);
    put_f32(out.body, height.metres);
    put_u32(out.body, static_cast<cy::u32>(points.size()));
    for (const std::array<float, 2>& point : points) {
        put_f32(out.body, point[0]);
        put_f32(out.body, point[1]);
    }
    return out;
}

Record roadbed(cy::u64 id, float width, float shoulder, Height height,
               const std::vector<std::array<float, 2>>& points, cy::u8 layer = 0) {
    Record out{id, 6, {}, layer};
    put_f32(out.body, width);
    put_f32(out.body, shoulder);
    const Record rest = road(id, width, height, points);
    for (std::size_t at = 4; at < rest.body.size(); ++at) {
        out.body.push_back(rest.body[at]);
    }
    return out;
}

/// `stack` with the modifier at `live` marked as an edit still being made.
std::vector<cy::u8> being_made(const std::vector<Record>& stack, std::size_t live) {
    std::vector<cy::u8> out = records(stack);
    out[0] = 3;
    std::size_t at = 36;
    for (std::size_t index = 0; index < live; ++index) {
        at += 19 + stack[index].body.size();
    }
    out[at + 17] = 2;
    return out;
}

Reply evaluate(Session& session, const std::vector<Record>& modifiers, Size size = {}) {
    const CyServiceEvent event = session.submit(records(modifiers, size));
    CY_REQUIRE_EQ(event.kind, static_cast<cy::u32>(CY_SERVICE_EVENT_COMPLETED));
    return decode(event);
}

/// A stored height in metres: the region quantises [-512, 1536].
float metres(const Reply& reply, cy::u32 x, cy::u32 z) {
    return -512.0F + (static_cast<float>(reply.height(x, z)) / 65535.0F * 2048.0F);
}

double roughness(const Reply& reply) {
    double total = 0.0;
    for (cy::u32 z = 0; z < reply.edge; ++z) {
        for (cy::u32 x = 0; x + 1 < reply.edge; ++x) {
            const double step = static_cast<double>(reply.height(x + 1, z)) - reply.height(x, z);
            total += step * step;
        }
    }
    return total;
}

/// The cooked terrain asset for a grid of `edge` samples over [-100, 156] metres, wrapped as the
/// importer wraps it.
std::vector<cy::u8> cooked_heightmap(cy::u32 edge, cy::u16 step,
                                     cy::assets::AssetKind kind = cy::assets::AssetKind::Terrain) {
    std::vector<cy::u8> payload;
    const cy::u32 tiles = (edge - 1) / 64;
    for (const cy::u32 value : {1U, edge, edge, 64U, tiles, tiles}) {
        put_u32(payload, value);
    }
    put_f32(payload, 2.0F);
    put_f32(payload, -100.0F);
    put_f32(payload, 156.0F);
    put_u32(payload, 0);
    for (cy::u32 z = 0; z < edge; ++z) {
        for (cy::u32 x = 0; x < edge; ++x) {
            const auto value = static_cast<cy::u16>(((x * 3) + z) * step);
            payload.push_back(static_cast<cy::u8>(value & 0xFFU));
            payload.push_back(static_cast<cy::u8>(value >> 8U));
        }
    }
    cy::Array<cy::u8> asset(allocator());
    CY_REQUIRE(cy::assets::write_cooked_asset(
                   kind, cy::assets::VariantKey{},
                   cy::Span<const cy::u8>(payload.data(), payload.size()), asset)
                   .has_value());
    return {asset.begin(), asset.end()};
}

std::vector<cy::u8> put_request(const std::vector<cy::u8>& asset) {
    std::vector<cy::u8> out;
    put_u32(out, 1);
    out.insert(out.end(), asset.begin(), asset.end());
    return out;
}

/// The content hash the cooked header records, which is how a stack names the grid.
std::vector<cy::u8> content_of(const std::vector<cy::u8>& asset) {
    const auto header = cy::assets::read_cooked_header(asset.data(), asset.size());
    CY_REQUIRE(header.has_value());
    const cy::assets::ContentHash& hash = header.value().content;
    return {std::begin(hash.bytes), std::end(hash.bytes)};
}

std::vector<cy::u8> read_fixture(const std::string& path) {
    std::ifstream input(path, std::ios::binary);
    CY_REQUIRE(input.good());
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

/// Hold a committed reply to `reply`, or rewrite it with `CY_TERRAIN_FIXTURE=write`.
void hold_fixture(const std::string& path, const std::vector<cy::u8>& reply) {
    const char* mode = std::getenv("CY_TERRAIN_FIXTURE");
    if (mode == nullptr || std::string_view(mode) != "write") {
        CY_CHECK(read_fixture(path) == reply);
        return;
    }
    std::ofstream output(path, std::ios::binary);
    output.write(reinterpret_cast<const char*>(reply.data()),
                 static_cast<std::streamsize>(reply.size()));
    CY_REQUIRE(output.good());
}

Record heightmap(cy::u64 id, const std::vector<cy::u8>& asset) {
    return Record{id, 5, content_of(asset)};
}

}  // namespace

CY_TEST_CASE("terrain.evaluate: format 2 evaluates a brush stack to format 1's bytes") {
    Session session;
    const std::vector<Stroke> strokes{stroke(1, kRaise), stroke(2, kSmooth), stroke(3, kPaint),
                                      stroke(4, kFlatten), stroke(5, kHole)};
    std::vector<Record> modifiers;
    modifiers.reserve(strokes.size());
    for (const Stroke& each : strokes) {
        modifiers.push_back(brush(each.id, each));
    }
    std::vector<cy::u8> old = request(strokes);
    std::vector<cy::u8> now = records(modifiers);
    // The same base height, which the two builders do not share.
    std::copy_n(old.begin() + 28, 4, now.begin() + 28);
    const Reply first = decode(session.submit(old));
    const Reply second = decode(session.submit(now));
    CY_CHECK(first.heights == second.heights);
    CY_CHECK(first.texels == second.texels);
    CY_CHECK(first.holes == second.holes);
}

CY_TEST_CASE("terrain.evaluate: a stroke in progress shows its ground and marks nothing stale") {
    const auto in_progress = [](std::vector<Record> stack, const Stroke& live, cy::u32 format) {
        stack.push_back(brush(0, live));
        std::vector<cy::u8> out = records(stack);
        out[0] = static_cast<cy::u8>(format);
        // The live record is the last one, and its enabled byte follows its identity and kind.
        const std::size_t record = 16 + 3 + stack.back().body.size();
        out[out.size() - record + 17] = 2;
        return out;
    };
    Session session;
    const Record hill = brush(1, stroke(1, kRaise));
    const Stroke cut = stroke(2, kHole);
    CY_CHECK(evaluate(session, {hill}).stale.empty());

    const Reply drawing = decode(session.submit(in_progress({hill}, cut, 3)));
    CY_CHECK(drawing.hole_quads > 0U);
    CY_CHECK(drawing.stale.empty());

    // Abandoned, nothing was ever stale. Recorded, it answers the ground it showed and marks it.
    CY_CHECK(evaluate(session, {hill}).stale.empty());
    const Reply recorded = evaluate(session, {hill, brush(2, cut)});
    CY_CHECK(recorded.heights == drawing.heights);
    CY_CHECK(recorded.holes == drawing.holes);
    CY_CHECK_EQ(recorded.stale.size(), 4U);

    // Format 2 has no such state, and only a brush can be drawn.
    CY_CHECK(session.refusal(in_progress({hill}, cut, 2)).find("enable state") !=
             std::string::npos);
    std::vector<cy::u8> crater_live = records({crater(1, 0.5F, 0.5F, 8.0F, 4.0F)});
    crater_live[0] = 3;
    crater_live[36 + 17] = 2;
    CY_CHECK(session.refusal(crater_live).find("in progress") != std::string::npos);
}

namespace {

/// `payload` as a format 4 request from a caller holding `held`.
std::vector<cy::u8> holding(const std::vector<cy::u8>& payload, cy::u64 held) {
    std::vector<cy::u8> out;
    put_u32(out, 4);
    put_u64(out, held);
    out.insert(out.end(), payload.begin() + 4, payload.end());
    return out;
}

/// The caller of format 4: the evaluation it holds, changed by each reply it takes.
struct Holder {
    Reply held;
    cy::u32 tiles_sent = 0;
    std::size_t bytes = 0;

    void take(const CyServiceEvent& event) {
        CY_REQUIRE_EQ(event.kind, static_cast<cy::u32>(CY_SERVICE_EVENT_COMPLETED));
        bytes = event.payload_size;
        if (read_u32(event.payload) == 1U) {
            held = decode(event);
            tiles_sent = (held.edge / 64) * (held.edge / 64);
            return;
        }
        const cy::u8* at = event.payload;
        CY_REQUIRE_EQ(read_u32(at), 2U);
        CY_REQUIRE_EQ(read_u32(at + 12), static_cast<cy::u32>(held.generation));
        CY_REQUIRE_EQ(read_u32(at + 20), held.edge);
        held.generation = read_u32(at + 4);
        held.triangles = read_u32(at + 36);
        held.hole_quads = read_u32(at + 40);
        held.collision_holes = read_u32(at + 44);
        const cy::u32 stale = read_u32(at + 48);
        at += 52;
        held.stale.clear();
        for (cy::u32 index = 0; index < stale * 4; ++index, at += 4) {
            held.stale.push_back(read_f32(at));
        }
        tiles_sent = read_u32(at);
        at += 4;
        for (cy::u32 index = 0; index < tiles_sent; ++index) {
            at = write_tile(at);
        }
        CY_REQUIRE(at == event.payload + event.payload_size);
    }

private:
    const cy::u8* write_tile(const cy::u8* at) {
        const std::size_t quads = held.edge - 1;
        const cy::u32 slot = read_u32(at);
        at += 4;
        const std::size_t x = (slot % (quads / 64)) * 64;
        const std::size_t z = (slot / (quads / 64)) * 64;
        for (std::size_t row = z; row <= z + 64; ++row, at += 130) {
            std::copy_n(at, 130,
                        held.heights.begin() + static_cast<long>(((row * held.edge) + x) * 2));
        }
        for (std::size_t row = z; row < z + 64; ++row, at += 512) {
            std::copy_n(at, 512, held.texels.begin() + static_cast<long>(((row * quads) + x) * 8));
        }
        for (std::size_t row = z; row < z + 64; ++row, at += 64) {
            std::copy_n(at, 64, held.holes.begin() + static_cast<long>((row * quads) + x));
        }
        return at;
    }
};

void check_same_lattice(const Reply& held, const Reply& whole) {
    CY_CHECK_EQ(held.edge, whole.edge);
    CY_CHECK_EQ(held.triangles, whole.triangles);
    CY_CHECK_EQ(held.hole_quads, whole.hole_quads);
    CY_CHECK_EQ(held.collision_holes, whole.collision_holes);
    CY_CHECK(held.heights == whole.heights);
    CY_CHECK(held.texels == whole.texels);
    CY_CHECK(held.holes == whole.holes);
}

/// A position or a number in [0, 1), the same on every host.
class Dice {
public:
    explicit Dice(cy::u32 seed) : state_(seed) {}
    cy::u32 below(cy::u32 bound) {
        state_ = (state_ * 1664525U) + 1013904223U;
        return (state_ >> 8U) % bound;
    }
    float unit() { return static_cast<float>(below(1000)) / 1000.0F; }

private:
    cy::u32 state_;
};

Record random_record(Dice& dice, cy::u64 id) {
    const cy::u32 kind = dice.below(13);
    if (kind == 0) {
        return noise(id, dice.below(2), 4.0F, 24.0F, 1);
    }
    if (kind == 1) {
        return erosion(id, 0.5F, 1 + dice.below(4));
    }
    if (kind == 2) {
        return crater(id, dice.unit(), dice.unit(), 6.0F + (dice.unit() * 20.0F), -5.0F);
    }
    if (kind == 3) {
        // Levelled to the ground under its first point, as a flatten is.
        return road(id, 6.0F, {}, {{dice.unit(), dice.unit()}, {dice.unit(), dice.unit()}}, 1);
    }
    if (kind == 4) {
        return roadbed(
            id, 5.0F, 4.0F, {},
            {{dice.unit(), dice.unit()}, {dice.unit(), dice.unit()}, {dice.unit(), dice.unit()}},
            2);
    }
    Stroke drawn = stroke(id, static_cast<Op>(dice.below(6)));
    drawn.radius = 3.0F + (dice.unit() * 12.0F);
    drawn.dabs = {{dice.unit(), dice.unit(), 1.0F}, {dice.unit(), dice.unit(), 0.5F}};
    return brush(id, drawn);
}

/// Random edits to one stack. Every reply the caller takes must leave it holding what a session
/// that has seen nothing answers in full; some replies it never sees.
void random_requests(cy::u32 seed) {
    Dice dice(seed);
    Session session;
    Holder holder;
    std::vector<Record> stack;
    cy::u32 whole_replies = 0;
    constexpr cy::u32 kRequests = 24;
    for (cy::u32 step = 0; step < kRequests; ++step) {
        CY_TEST_INFO(seed << ": request " << step);
        const cy::u32 what = dice.below(6);
        if (stack.empty() || what < 3) {
            stack.insert(stack.begin() + dice.below(static_cast<cy::u32>(stack.size()) + 1),
                         random_record(dice, step + 1));
        } else if (what == 3) {
            stack.erase(stack.begin() + dice.below(static_cast<cy::u32>(stack.size())));
        } else if (what == 4) {
            Record& toggled = stack[dice.below(static_cast<cy::u32>(stack.size()))];
            toggled.enabled = !toggled.enabled;
        } else {
            std::ranges::rotate(stack, stack.begin() + 1);
        }
        const std::vector<cy::u8> payload = records(stack, {3, 192.0F});
        const CyServiceEvent event = session.submit(holding(payload, holder.held.generation));
        if (dice.below(5) == 0) {
            continue;
        }
        holder.take(event);
        whole_replies += (holder.tiles_sent == 9U) ? 1U : 0U;
        Session fresh;
        check_same_lattice(holder.held, decode(fresh.submit(payload)));
    }
    CY_CHECK_LT(whole_replies, kRequests / 2);
}

}  // namespace

CY_TEST_CASE("terrain.evaluate: a flatten levels again when the ground under it changes") {
    Stroke mound = stroke(1, kRaise);
    mound.dabs = {{0.5F, 0.5F, 1.0F}};
    Stroke level = stroke(2, kFlatten);
    level.dabs = {{0.5F, 0.5F, 1.0F}, {0.6F, 0.5F, 1.0F}};
    Session session;
    const Reply high = session.evaluate({mound, level});
    mound.strength = 0.2F;
    const Reply low = session.evaluate({mound, level});
    Session fresh;
    check_same_lattice(low, fresh.evaluate({mound, level}));
    CY_CHECK(low.heights != high.heights);
}

CY_TEST_CASE("terrain.evaluate: format 4's changed tiles leave the caller the whole answer") {
    random_requests(1);
}

CY_TEST_CASE("terrain.evaluate: format 4's changed tiles, from a second run of edits") {
    random_requests(2);
}

CY_TEST_CASE("terrain.evaluate: format 4 answers whole to a caller holding nothing of use") {
    Session session;
    Holder holder;
    const Record hill = brush(1, stroke(1, kRaise));
    const std::vector<cy::u8> small = records({hill}, {3, 192.0F});
    holder.take(session.submit(holding(small, 0)));
    CY_CHECK_EQ(holder.tiles_sent, 9U);
    const std::size_t whole = holder.bytes;

    // The same stack again changes nothing, and one dab more changes its own tiles.
    holder.take(session.submit(holding(small, holder.held.generation)));
    CY_CHECK_EQ(holder.tiles_sent, 0U);
    Stroke dab = stroke(2, kPaint);
    dab.dabs = {{0.9F, 0.9F, 1.0F}};
    holder.take(session.submit(
        holding(records({hill, brush(2, dab)}, {3, 192.0F}), holder.held.generation)));
    CY_CHECK_EQ(holder.tiles_sent, 1U);
    CY_CHECK_LT(holder.bytes, whole / 8);

    // A generation this session never reached, another size and another terrain.
    holder.take(session.submit(holding(small, 1000)));
    CY_CHECK_EQ(holder.tiles_sent, 9U);
    holder.take(session.submit(holding(records({hill}, {3, 256.0F}), holder.held.generation)));
    CY_CHECK_EQ(holder.tiles_sent, 9U);
    std::vector<cy::u8> other = records({hill}, {3, 256.0F});
    other[4] ^= 0xFFU;
    holder.take(session.submit(holding(other, holder.held.generation)));
    CY_CHECK_EQ(holder.tiles_sent, 9U);

    // The formats before it are always answered whole.
    CY_CHECK_EQ(read_u32(session.submit(other).payload), 1U);
    CY_CHECK(session.refusal({4, 0, 0, 0, 1, 0}).find("header is truncated") != std::string::npos);
    CY_CHECK(session.refusal({5, 0, 0, 0}).find("request format") != std::string::npos);
}

CY_TEST_CASE("terrain.evaluate: noise raises relief and erosion wears it down") {
    Session session;
    const Reply hills = evaluate(session, {noise(1, 7)});
    CY_CHECK_GT(roughness(hills), 0.0);
    // Three octaves of six metres reach at most 6 + 3 + 1.5 metres from the base.
    for (cy::u32 at = 0; at < hills.edge; ++at) {
        CY_REQUIRE(std::fabs(metres(hills, at, at)) <= 10.6F);
    }
    const Reply worn = evaluate(session, {noise(1, 7), erosion(2, 1.0F, 16)});
    CY_CHECK_LT(roughness(worn), roughness(hills) * 0.8);
    // The terrain's own edge is worn like its middle: the surface continues past it.
    CY_CHECK_LT(std::fabs(metres(worn, 0, 40) - metres(hills, 0, 40)), 2.0F);

    // A seed is which hills, and they stay put when a modifier is slipped in beneath them.
    CY_CHECK(evaluate(session, {noise(1, 8)}).heights != hills.heights);
    const Record flat = crater(9, 0.5F, 0.5F, 1.0F, 0.0F);
    CY_CHECK(evaluate(session, {flat, noise(1, 7)}).heights == hills.heights);
}

CY_TEST_CASE("terrain.evaluate: a crater digs and a mound rises inside its radius only") {
    Session session;
    const Reply dug = evaluate(session, {crater(1, 0.25F, 0.5F, 10.0F, -5.0F)});
    CY_CHECK_NEAR(metres(dug, 32, 64), -5.0F, 0.05F);
    CY_CHECK_NEAR(metres(dug, 43, 64), 0.0F, 0.05F);
    CY_REQUIRE_EQ(dug.stale.size(), 0U);
    const Reply raised = evaluate(session, {crater(1, 0.25F, 0.5F, 10.0F, 5.0F)});
    CY_CHECK_NEAR(metres(raised, 32, 64), 5.0F, 0.05F);
    CY_REQUIRE_EQ(raised.stale.size(), 4U);
    CY_CHECK_NEAR(raised.stale[0], 22.0F, 0.001F);
    CY_CHECK_NEAR(raised.stale[3], 74.0F, 0.001F);
}

CY_TEST_CASE("terrain.evaluate: a road levels its corridor and writes its layer") {
    Session session;
    const std::vector<std::array<float, 2>> path{{0.25F, 0.5F}, {0.75F, 0.5F}};
    const Reply stated = evaluate(session, {road(1, 8.0F, {true, 12.0F}, path, 3)});
    CY_CHECK_NEAR(metres(stated, 64, 64), 12.0F, 0.05F);
    CY_CHECK_NEAR(metres(stated, 64, 70), 0.0F, 0.05F);
    const auto layer = [](const Reply& reply, cy::u32 x, cy::u32 z) {
        return reply.texels[((static_cast<std::size_t>(z) * (reply.edge - 1)) + x) * 8];
    };
    CY_CHECK_EQ(layer(stated, 64, 64), 3);
    CY_CHECK_EQ(layer(stated, 64, 80), 0);

    // Without a stated height it levels to the ground under its first point, which the crater
    // beneath it lowered.
    const Record pit = crater(1, 0.25F, 0.5F, 20.0F, -8.0F);
    const Reply grounded = evaluate(session, {pit, road(2, 8.0F, {}, path)});
    CY_CHECK_NEAR(metres(grounded, 90, 64), -8.0F, 0.1F);
}

CY_TEST_CASE("terrain.evaluate: a roadbed stands on the ground under each of its points") {
    Session session;
    const std::vector<std::array<float, 2>> path{{0.2F, 0.5F}, {0.5F, 0.5F}, {0.8F, 0.5F}};
    // A mound under the last point and a pit under the first, both on the middle point's tiles.
    const Record pit = crater(1, 0.2F, 0.5F, 12.0F, -6.0F);
    const Record mound = crater(2, 0.8F, 0.5F, 12.0F, 9.0F);
    const Reply over = evaluate(session, {pit, mound, roadbed(3, 8.0F, 6.0F, {}, path, 2)});
    CY_CHECK_NEAR(metres(over, 26, 64), -6.0F, 0.25F);
    CY_CHECK_NEAR(metres(over, 64, 64), 0.0F, 0.1F);
    CY_CHECK_NEAR(metres(over, 102, 64), 9.0F, 0.25F);
    // Level across, where the ground falls away from the mound's middle.
    CY_CHECK_NEAR(metres(over, 102, 61), metres(over, 102, 64), 0.05F);
    // Ground beneath a road is read again when it changes, and a session that saw it change answers
    // what one that did not does.
    const Record deeper = crater(1, 0.2F, 0.5F, 12.0F, -10.0F);
    const std::vector<Record> changed{deeper, mound, roadbed(3, 8.0F, 6.0F, {}, path, 2)};
    const Reply after = evaluate(session, changed);
    CY_CHECK_NEAR(metres(after, 26, 64), -10.0F, 0.25F);
    Session fresh;
    CY_CHECK(evaluate(fresh, changed).heights == after.heights);
    // A stated height holds all along it.
    const Reply level = evaluate(session, {pit, mound, roadbed(3, 8.0F, 6.0F, {true, 4.0F}, path)});
    for (const cy::u32 x : {26U, 45U, 64U, 83U, 102U}) {
        CY_CHECK_NEAR(metres(level, x, 64), 4.0F, 0.05F);
    }
}

CY_TEST_CASE("terrain.evaluate: a road being moved shows its ground and marks nothing stale") {
    Session session;
    const Record hill = crater(1, 0.5F, 0.3F, 20.0F, 6.0F);
    const Record before = roadbed(2, 6.0F, 4.0F, {}, {{0.2F, 0.6F}, {0.8F, 0.6F}});
    const Record after = roadbed(2, 6.0F, 4.0F, {}, {{0.2F, 0.6F}, {0.8F, 0.3F}});
    // Levels to the ground the road leaves it, so the road's move moves it too.
    Stroke plateau = stroke(3, kFlatten);
    plateau.dabs = {{0.7F, 0.6F, 1.0F}};
    const std::vector<Record> recorded{hill, before, brush(3, plateau)};
    const std::vector<Record> moved{hill, after, brush(3, plateau)};
    CY_CHECK(evaluate(session, recorded).stale.empty());

    const Reply moving = decode(session.submit(being_made(moved, 1)));
    CY_CHECK(moving.stale.empty());
    CY_CHECK(moving.heights != evaluate(session, recorded).heights);
    // Let go where it was, nothing was ever stale. Recorded where it went, both places are.
    CY_CHECK(evaluate(session, recorded).stale.empty());
    CY_CHECK(decode(session.submit(being_made(moved, 1))).stale.empty());
    const Reply kept = evaluate(session, moved);
    CY_CHECK(kept.heights == moving.heights);
    CY_CHECK_GE(kept.stale.size(), 2U);
}

CY_TEST_CASE("terrain.evaluate: a road from an earlier document can be moved too") {
    Session session;
    const Record before = road(1, 8.0F, {true, 5.0F}, {{0.2F, 0.6F}, {0.8F, 0.6F}});
    const Record after = road(1, 8.0F, {true, 5.0F}, {{0.2F, 0.6F}, {0.8F, 0.3F}});
    CY_CHECK(evaluate(session, {before}).stale.empty());
    const Reply moving = decode(session.submit(being_made({after}, 0)));
    CY_CHECK(moving.stale.empty());
    CY_CHECK(evaluate(session, {after}).heights == moving.heights);
}

CY_TEST_CASE("terrain.evaluate: the terrain's size is the request's") {
    Session session;
    const Record mound = crater(1, 0.5F, 0.5F, 10.0F, 5.0F);
    const Reply small = evaluate(session, {mound});
    CY_CHECK_EQ(small.edge, 129U);
    const Reply large = evaluate(session, {mound}, {4, 512.0F});
    CY_CHECK_EQ(large.edge, 257U);
    CY_CHECK_NEAR(metres(large, 128, 128), 5.0F, 0.05F);  // still the middle
    // Everything moved, so navigation is stale everywhere.
    CY_REQUIRE_EQ(large.stale.size(), 4U);
    CY_CHECK_EQ(large.stale[0], 0.0F);
    CY_CHECK_EQ(large.stale[3], 512.0F);

    CY_CHECK(session.refusal(records({}, {17, 128.0F})).find("sixteen") != std::string::npos);
    CY_CHECK(session.refusal(records({}, {2, 0.0F})).find("extent") != std::string::npos);
}

CY_TEST_CASE("terrain.evaluate: a stack stands on an imported heightmap it names by content") {
    Session session;
    const std::vector<cy::u8> asset = cooked_heightmap(129, 100);
    const Record ground = heightmap(1, asset);
    CY_CHECK(session.refusal(records({ground}, {2, 256.0F})).find("does not hold") !=
             std::string::npos);

    const CyServiceEvent held = session.submit(put_request(asset), "terrain.heightmap.put");
    CY_REQUIRE_EQ(held.kind, static_cast<cy::u32>(CY_SERVICE_EVENT_COMPLETED));
    CY_REQUIRE_EQ(held.payload_size, 40U);
    CY_CHECK_EQ(read_u32(held.payload + 4), 1U);
    CY_CHECK(std::vector<cy::u8>(held.payload + 8, held.payload + 40) == content_of(asset));

    const Reply reply = evaluate(session, {ground}, {2, 256.0F});
    for (const std::array<cy::u32, 2> at : {std::array<cy::u32, 2>{0, 0}, {5, 9}, {128, 128}}) {
        const float stored = static_cast<float>(((at[0] * 3) + at[1]) * 100) / 65535.0F;
        CY_CHECK_NEAR(metres(reply, at[0], at[1]), -100.0F + (stored * 256.0F), 0.04F);
    }
    // A stroke stacks on it, and a stack without it is flat again.
    const Reply stroked =
        evaluate(session, {ground, crater(2, 0.5F, 0.5F, 20.0F, 7.0F)}, {2, 256.0F});
    CY_CHECK_NEAR(metres(stroked, 64, 64) - metres(reply, 64, 64), 7.0F, 0.08F);
    CY_CHECK_NEAR(metres(evaluate(session, {}, {2, 256.0F}), 64, 64), 0.0F, 0.05F);
}

CY_TEST_CASE("terrain.heightmap.put: a damaged or foreign asset is refused and none is dropped") {
    Session session;
    const char* put = "terrain.heightmap.put";
    const std::vector<cy::u8> asset = cooked_heightmap(65, 3);
    CY_CHECK(session.refusal(put_request(asset), put).empty());
    std::vector<cy::u8> corrupt = asset;
    corrupt.pop_back();
    corrupt.push_back(0x7F);  // the last sample's high byte is zero
    CY_CHECK(session.refusal(put_request(corrupt), put).find("recorded hash") != std::string::npos);
    CY_CHECK(session.refusal(put_request({1, 2, 3}), put).find("shorter") != std::string::npos);
    CY_CHECK(session.refusal({9, 0, 0, 0}, put).find("format") != std::string::npos);
    const std::vector<cy::u8> texture = cooked_heightmap(65, 3, cy::assets::AssetKind::Texture);
    CY_CHECK(session.refusal(put_request(texture), put).find("not a terrain") != std::string::npos);
    CY_CHECK_EQ(evaluate(session, {heightmap(1, asset)}, {1, 128.0F}).edge, 65U);

    // The session holds eight and drops the oldest, saying which it holds.
    for (cy::u16 step = 10; step < 18; ++step) {
        CY_REQUIRE(session.refusal(put_request(cooked_heightmap(65, step)), put).empty());
    }
    const CyServiceEvent held =
        session.submit(put_request(cooked_heightmap(65, 10)), "terrain.heightmap.put");
    CY_REQUIRE_EQ(held.kind, static_cast<cy::u32>(CY_SERVICE_EVENT_COMPLETED));
    CY_CHECK_EQ(read_u32(held.payload + 4), 8U);
    const std::vector<cy::u8> newest(held.payload + 232, held.payload + 264);
    CY_CHECK(newest == content_of(cooked_heightmap(65, 10)));  // the eighth hash
    CY_CHECK_FALSE(session.refusal(records({heightmap(1, asset)}, {1, 128.0F})).empty());
}

CY_TEST_CASE("terrain.evaluate: a generator record outside its limits is refused by name") {
    Session session;
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const std::vector<std::array<float, 2>> path{{0.1F, 0.1F}, {0.9F, 0.9F}};
    const std::vector<std::array<float, 2>> still{{0.5F, 0.5F}, {0.5F, 0.5F}};
    const std::vector<std::array<float, 2>> endless(257, {0.5F, 0.5F});
    struct Case {
        Record record;
        const char* names;
    };
    const std::vector<Case> cases{
        {noise(1, 0, nan), "noise"},
        {noise(1, 0, 6.0F, 0.0F), "noise"},
        {noise(1, 0, 6.0F, 32.0F, 13), "noise"},
        {erosion(1, 1.5F, 4), "erosion"},
        {erosion(1, 1.0F, 65), "erosion"},
        {crater(1, 1.2F, 0.5F, 5.0F, 1.0F), "crater"},
        {crater(1, 0.5F, 0.5F, 0.0F, 1.0F), "crater"},
        {road(1, 0.0F, {}, path), "road"},
        {road(1, 4.0F, {true, 5000.0F}, path), "road"},
        {road(1, 4.0F, {}, {{0.5F, 0.5F}}), "road"},
        {road(1, 4.0F, {}, still), "one place"},
        {road(1, 4.0F, {}, endless), "road"},
        {roadbed(1, 4.0F, -1.0F, {}, path), "shoulder"},
        {roadbed(1, 4.0F, nan, {}, path), "shoulder"},
        {roadbed(1, 0.0F, 2.0F, {}, path), "road"},
        {roadbed(1, 4.0F, 2.0F, {}, still), "one place"},
        {roadbed(1, 4.0F, 2.0F, {}, endless), "road"},
        {Record{1, 6, {1, 2, 3}}, "truncated"},
        {Record{1, 7, {}}, "unknown kind"},
        {Record{1, 5, {1, 2, 3}}, "heightmap"},
    };
    for (const Case& each : cases) {
        const std::string said = session.refusal(records({each.record}));
        CY_TEST_MESSAGE(said);
        CY_CHECK(said.find(each.names) != std::string::npos);
    }
}

#if defined(CY_EDITOR_TEST_HAS_IMPORT)
CY_TEST_CASE("terrain.heightmap.put: what the heightfield importer cooks is what is evaluated") {
    using namespace cy::import;
    std::vector<cy::u8> samples(static_cast<std::size_t>(65) * 65 * 2, 0);
    samples[2] = 0xFF;  // the second sample is the range's top
    samples[3] = 0xFF;
    ImportOptions options;
    const OptionsSchema schema = heightfield_options();
    const auto set = [&](const char* name, OptionValue value) {
        CY_REQUIRE(options.set(schema, name, value).has_value());
    };
    set("resolution-x", OptionValue::of_int(65));
    set("resolution-z", OptionValue::of_int(65));
    set("sample-format", OptionValue::of_enumeration("u16-le"));
    set("sample-metres", OptionValue::of_float(2.0));
    set("height-min-metres", OptionValue::of_float(-20.0));
    set("height-max-metres", OptionValue::of_float(80.0));
    ImportRequest source;
    source.source = cy::assets::VirtualPath::normalise("terrain/island.r16").value();
    source.bytes = cy::Span<const cy::u8>(samples.data(), samples.size());
    source.options = &options;
    ImportResult result;
    HeightfieldImporter importer;
    CY_REQUIRE(importer.import(source, result).has_value());
    CY_REQUIRE_EQ(result.assets().size(), 1U);
    cy::Array<cy::u8> cooked(allocator());
    CY_REQUIRE(cy::assets::write_cooked_asset(result.assets()[0].kind, cy::assets::VariantKey{},
                                              result.assets()[0].payload.span(), cooked)
                   .has_value());
    const std::vector<cy::u8> asset(cooked.begin(), cooked.end());
    // The editor reads this file's headers too; its test reads the committed copy.
    hold_fixture(std::string(CY_SOURCE_DIR) +
                     "/editor/crates/cy-editor-services/tests/fixtures/terrain-heightmap.cyasset",
                 asset);

    Session session;
    CY_REQUIRE(session.refusal(put_request(asset), "terrain.heightmap.put").empty());
    const Reply reply = evaluate(session, {heightmap(1, asset)}, {1, 128.0F});
    CY_CHECK_NEAR(metres(reply, 0, 0), -20.0F, 0.04F);
    CY_CHECK_NEAR(metres(reply, 1, 0), 80.0F, 0.04F);
}
#endif

// The editor's panel snapshots draw this reply: the engine's answer to the requests the editor
// sends for its scripted strokes (`cy-editor-shell/tests/panel_snapshots.rs`, which checks the
// requests). This case holds the committed reply to what the engine computes, so the picture cannot
// drift from the engine. `CY_TERRAIN_FIXTURE=write` rewrites it instead.
CY_TEST_CASE("terrain.evaluate: the committed panel fixture is what the engine answers") {
    const std::string directory =
        std::string(CY_SOURCE_DIR) + "/editor/crates/cy-editor-shell/tests/fixtures/";
    Session session;
    const CyServiceEvent before =
        session.submit(read_fixture(directory + "terrain-tools-before.request"));
    CY_REQUIRE_EQ(before.kind, static_cast<cy::u32>(CY_SERVICE_EVENT_COMPLETED));
    const CyServiceEvent after = session.submit(read_fixture(directory + "terrain-tools.request"));
    CY_REQUIRE_EQ(after.kind, static_cast<cy::u32>(CY_SERVICE_EVENT_COMPLETED));
    const std::vector<cy::u8> reply(after.payload, after.payload + after.payload_size);
    const Reply decoded = decode(after);
    CY_CHECK_EQ(decoded.stale.size(), 4U);  // the last stroke, a hole, made its reach stale
    CY_CHECK_GT(decoded.hole_quads, 0U);
    hold_fixture(directory + "terrain-tools.reply", reply);
}

// The same for a terrain made by the generator modifiers, which also holds the editor's encoding of
// each record to what the engine reads.
CY_TEST_CASE("terrain.evaluate: the committed generator fixture is what the engine answers") {
    const std::string directory =
        std::string(CY_SOURCE_DIR) + "/editor/crates/cy-editor-shell/tests/fixtures/";
    Session session;
    const CyServiceEvent event =
        session.submit(read_fixture(directory + "terrain-generators.request"));
    CY_REQUIRE_EQ(event.kind, static_cast<cy::u32>(CY_SERVICE_EVENT_COMPLETED));
    const Reply decoded = decode(event);
    CY_CHECK_EQ(decoded.edge, 129U);
    CY_CHECK_GT(metres(decoded, 96, 92) - metres(decoded, 36, 38), 15.0F);  // mound above crater
    CY_CHECK_NEAR(metres(decoded, 22, 78), 2.0F, 0.1F);                     // on the road
    hold_fixture(directory + "terrain-generators.reply",
                 std::vector<cy::u8>(event.payload, event.payload + event.payload_size));
}

CY_TEST_CASE("terrain.evaluate: the surface is known by the strokes that shape it") {
    const auto authored = [](const std::vector<Stroke>& strokes, cy::u32 format = 1) {
        cy::editor::TerrainPreview preview(allocator());
        cy::Array<cy::u8> reply(allocator());
        const std::vector<cy::u8> sent = request(strokes, 0x29, format);
        CY_REQUIRE(preview.evaluate({sent.data(), sent.size()}, reply).has_value());
        return preview.authored();
    };
    const Stroke raise = stroke(1, kRaise);
    const cy::u64 raised = authored({raise});
    // As it was on x86-64, and is to be everywhere.
    CY_CHECK_EQ(raised, cy::u64{13018057415742217254U});
    CY_CHECK_EQ(authored({raise}, 2), raised);

    // Paint shapes nothing, and neither does a stroke switched off.
    Stroke off = stroke(3, kHole);
    off.enabled = false;
    CY_CHECK_EQ(authored({raise, stroke(2, kPaint), off}), raised);

    CY_CHECK_NE(authored({}), raised);
    CY_CHECK_NE(authored({raise, stroke(3, kHole)}), raised);
    CY_CHECK_NE(authored({stroke(3, kFlatten), raise}), authored({raise, stroke(3, kFlatten)}));
    Stroke changed = raise;
    changed.dabs[1].x = std::nextafter(changed.dabs[1].x, 1.0F);
    CY_CHECK_NE(authored({changed}), raised);
    changed = raise;
    changed.strength = 0.81F;
    CY_CHECK_NE(authored({changed}), raised);
    changed = raise;
    changed.falloff = 0.51F;
    CY_CHECK_NE(authored({changed}), raised);
    changed = raise;
    changed.radius = 8.1F;
    CY_CHECK_NE(authored({changed}), raised);
}
