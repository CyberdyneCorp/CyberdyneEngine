// SPDX-License-Identifier: MIT
// `foliage.evaluate` through the C ABI the editor's live bridge reaches: strokes grow plants on the
// terrain the session holds, a later `terrain.evaluate` moves them without another request, another
// terrain's strokes grow nothing, and a request that means nothing changes nothing.

#include <cy/abi/cy_abi.h>
#include <cy/abi/host.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/editor/foliage_service.h>
#include <cy/editor/material_service.h>
#include <cy/editor/terrain_service.h>
#include <cy/test/test.h>

#include <algorithm>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

namespace {

using cy::u32;
using cy::u64;
using cy::u8;

constexpr u64 kTerrain = 0x51;

cy::Allocator& allocator() noexcept {
    return cy::system_allocator(cy::MemoryDomain::Scripting);
}

/// A request's bytes.
struct Bytes {
    std::vector<u8> data;

    Bytes& u8v(u8 value) {
        data.push_back(value);
        return *this;
    }
    Bytes& u32v(u32 value) {
        for (u32 byte = 0; byte < 4; ++byte) {
            data.push_back(static_cast<u8>(value >> (byte * 8U)));
        }
        return *this;
    }
    Bytes& u64v(u64 value) {
        return u32v(static_cast<u32>(value)).u32v(static_cast<u32>(value >> 32U));
    }
    Bytes& f32v(float value) {
        u32 bits = 0;
        std::memcpy(&bits, &value, 4);
        return u32v(bits);
    }
    Bytes& text(std::string_view value) {
        u32v(static_cast<u32>(value.size()));
        data.insert(data.end(), value.begin(), value.end());
        return *this;
    }
};

/// 128 m, level at 100 m, with one raise or hole stroke over the middle when `op` is not negative.
[[nodiscard]] std::vector<u8> terrain(int op = -1, u64 identity = kTerrain) {
    Bytes out;
    out.u32v(3).u64v(identity).u64v(0).u32v(2).f32v(128.0F).f32v(100.0F).u32v(op < 0 ? 0 : 1);
    if (op >= 0) {
        out.u64v(1).u64v(0).u8v(0).u8v(1).u8v(0).u8v(static_cast<u8>(op));
        out.f32v(30.0F).f32v(1.0F).f32v(0.0F).u32v(1).f32v(0.5F).f32v(0.5F).f32v(1.0F);
    }
    return out.data;
}

struct Stroke {
    u32 species = 0;
    u8 op = 0;
    u8 enabled = 1;
    float x = 0.5F;
    float radius = 20.0F;
    float density = 1.0F;
};

[[nodiscard]] std::vector<u8> foliage(const std::vector<Stroke>& strokes, u64 identity = kTerrain) {
    Bytes out;
    out.u32v(1).u64v(identity).u64v(0).u64v(42).u32v(2);
    out.text("fir").u8v(0).f32v(3.0F).f32v(0.8F).f32v(1.2F).f32v(3.0F);
    out.text("grass").u8v(1).f32v(0.0F).f32v(0.0F).f32v(0.0F).f32v(0.0F);
    out.u32v(static_cast<u32>(strokes.size()));
    for (const Stroke& stroke : strokes) {
        out.u32v(stroke.species).u8v(stroke.op).u8v(stroke.enabled);
        out.f32v(stroke.radius).f32v(0.5F).f32v(stroke.density);
        out.f32v(0.0F).f32v(90.0F).f32v(-1000.0F).f32v(1000.0F);
        out.u32v(1).f32v(stroke.x).f32v(0.5F).f32v(1.0F);
    }
    return out.data;
}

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

    /// The reply's bytes, or none when the request was refused, which leaves `refusal`.
    std::vector<u8> ask(const char* operation, const std::vector<u8>& payload) {
        const CyServiceRequest submitted{
            sizeof(CyServiceRequest), 1, ++request_, operation, payload.data(), payload.size()};
        CY_REQUIRE_EQ(api_->service_submit(&host_, session_, &submitted), CY_RESULT_OK);
        CyServiceEvent event{};
        bool present = false;
        CY_REQUIRE_EQ(api_->service_poll(&host_, session_, &event, &present), CY_RESULT_OK);
        CY_REQUIRE(present);
        refusal.clear();
        if (event.kind == static_cast<u32>(CY_SERVICE_EVENT_COMPLETED)) {
            return {event.payload, event.payload + event.payload_size};
        }
        refusal.assign(reinterpret_cast<const char*>(event.payload), event.payload_size);
        return {};
    }

    [[nodiscard]] const cy::foliage::PaintedFoliage& painted() const {
        return cy::editor::MaterialService::foliage_preview(session_)->painted();
    }

    std::string refusal;

private:
    cy::abi::Host host_;
    cy::editor::MaterialService service_;
    const CyInterface* api_ = nullptr;
    CyServiceSession session_ = nullptr;
    u64 request_ = 0;
};

[[nodiscard]] u32 word(const std::vector<u8>& bytes, std::size_t at) {
    CY_REQUIRE(at + 4 <= bytes.size());
    u32 value = 0;
    std::memcpy(&value, bytes.data() + at, 4);
    return value;
}

/// Where a species' four counts begin in a reply.
[[nodiscard]] constexpr std::size_t counts_of(std::size_t species) noexcept {
    return 28 + (species * 16);
}

/// The height of every plant, which on this ground is one of two.
[[nodiscard]] double lowest_plant(const cy::foliage::PaintedFoliage& painted) {
    double lowest = 1.0e9;
    for (const auto& cluster : painted.clusters()) {
        for (const auto& plant : cluster.plants.instances()) {
            lowest = std::min(lowest, cluster.plants.bounds().decode(plant).y);
        }
    }
    return lowest;
}

}  // namespace

CY_TEST_CASE("foliage.evaluate: strokes grow plants and grass, and the reply counts them") {
    Session session;
    CY_REQUIRE_FALSE(session.ask("terrain.evaluate", terrain()).empty());
    const std::vector<u8> reply =
        session.ask("foliage.evaluate", foliage({{.species = 0}, {.species = 1}}));
    CY_REQUIRE_EQ(reply.size(), counts_of(2));
    CY_CHECK_EQ(word(reply, 0), 1U);
    CY_CHECK_EQ(word(reply, 12), 1U);  // the terrain's generation
    CY_CHECK_EQ(word(reply, 24), 2U);
    CY_CHECK_EQ(word(reply, counts_of(0)), session.painted().plant_count());
    CY_CHECK_GT(word(reply, counts_of(0)), 60U);
    CY_CHECK_GT(word(reply, counts_of(1)), 600U);
    CY_CHECK_GT(session.painted().grass().size(), std::size_t{600});

    // A disabled stroke grows nothing, and one still being made grows like any other.
    CY_CHECK_EQ(word(session.ask("foliage.evaluate", foliage({{.enabled = 0}})), counts_of(0)), 0U);
    CY_CHECK_EQ(word(session.ask("foliage.evaluate", foliage({{.enabled = 2}})), counts_of(0)),
                word(reply, counts_of(0)));
}

CY_TEST_CASE("foliage.evaluate: a sculpt moves the plants without another request") {
    Session session;
    CY_REQUIRE_FALSE(session.ask("terrain.evaluate", terrain()).empty());
    CY_REQUIRE_FALSE(session.ask("foliage.evaluate", foliage({{.species = 0}})).empty());
    const u32 stood = session.painted().plant_count();
    CY_CHECK_NEAR(lowest_plant(session.painted()), 100.0, 0.05);

    CY_REQUIRE_FALSE(session.ask("terrain.evaluate", terrain(0)).empty());
    CY_CHECK_EQ(session.painted().plant_count(), stood);
    CY_CHECK_NEAR(lowest_plant(session.painted()), 104.0, 0.05);

    CY_REQUIRE_FALSE(session.ask("terrain.evaluate", terrain(5)).empty());
    CY_CHECK_EQ(session.painted().plant_count(), 0U);
    // The strokes are still held: filling the hole brings back what stood there.
    CY_REQUIRE_FALSE(session.ask("terrain.evaluate", terrain()).empty());
    CY_CHECK_EQ(session.painted().plant_count(), stood);
}

CY_TEST_CASE("foliage.evaluate: strokes belong to their terrain, whichever arrives first") {
    Session session;
    const std::vector<u8> early = session.ask("foliage.evaluate", foliage({{.species = 0}}));
    CY_CHECK_EQ(word(early, 12), 0U);
    CY_CHECK_EQ(word(early, counts_of(0)), 0U);
    CY_REQUIRE_FALSE(session.ask("terrain.evaluate", terrain()).empty());
    CY_CHECK_GT(session.painted().plant_count(), 0U);

    CY_REQUIRE_FALSE(session.ask("terrain.evaluate", terrain(-1, kTerrain + 1)).empty());
    CY_CHECK_EQ(session.painted().plant_count(), 0U);
}

CY_TEST_CASE("foliage.evaluate: a request that means nothing is refused and changes nothing") {
    Session session;
    CY_REQUIRE_FALSE(session.ask("terrain.evaluate", terrain()).empty());
    CY_REQUIRE_FALSE(session.ask("foliage.evaluate", foliage({{.species = 0}})).empty());
    const u32 stood = session.painted().plant_count();
    const auto refused = [&](const std::vector<u8>& payload, std::string_view why) {
        const bool out = session.ask("foliage.evaluate", payload).empty() &&
                         session.refusal.find(why) != std::string::npos;
        CY_CHECK_EQ(session.painted().plant_count(), stood);
        return out;
    };
    const std::vector<u8> good = foliage({{.species = 0}});
    std::vector<u8> format = good;
    format.at(0) = 9;
    CY_CHECK(refused(format, "format is not 1"));
    CY_CHECK(refused({good.begin(), good.end() - 1}, "truncated"));
    // Sized once: GCC 13 under ThreadSanitizer reports a growing `push_back` here as an overflow.
    std::vector<u8> longer(good.size() + 1, 0);
    std::copy(good.begin(), good.end(), longer.begin());
    CY_CHECK(refused(longer, "bytes follow"));
    CY_CHECK(refused(foliage({{.species = 7}}), "names no species"));
    CY_CHECK(refused(foliage({{.op = 2}}), "operation"));
    CY_CHECK(refused(foliage({{.x = 1.5F}}), "outside the terrain"));
    CY_CHECK(refused(foliage({{.radius = 0.0F}}), "radius"));
    CY_CHECK(refused(foliage({{.density = 2.0F}}), "density"));
    CY_CHECK(session.ask("foliage.unknown", good).empty());
}

// The bytes the editor sends for four scripted strokes, held to what it sends by its own test
// (`cy-editor-services/src/foliage_engine/tests.rs`), so neither side can change the format alone.
CY_TEST_CASE("foliage.evaluate: the editor's committed request means what the editor meant") {
    std::ifstream input(std::string(CY_SOURCE_DIR) +
                            "/editor/crates/cy-editor-services/tests/fixtures/foliage.request",
                        std::ios::binary);
    CY_REQUIRE(input.good());
    const std::vector<u8> request{std::istreambuf_iterator<char>(input),
                                  std::istreambuf_iterator<char>()};
    Session session;
    CY_REQUIRE_FALSE(session.ask("terrain.evaluate", terrain(0)).empty());
    const std::vector<u8> reply = session.ask("foliage.evaluate", request);
    CY_REQUIRE_EQ(reply.size(), counts_of(5));
    // In the shipped list's order: fir, broadleaf, shrub, fern, grass.
    CY_CHECK_GT(word(reply, counts_of(0)), 0U);
    CY_CHECK_EQ(word(reply, counts_of(0) + 4), 0U);
    CY_CHECK_EQ(word(reply, counts_of(1)) + word(reply, counts_of(3)), 0U);
    CY_CHECK_GT(word(reply, counts_of(2)), 0U);
    CY_CHECK_GT(word(reply, counts_of(2) + 4), 0U);  // level ground only, over the mound's edge
    CY_CHECK_GT(word(reply, counts_of(4)), 0U);
}
