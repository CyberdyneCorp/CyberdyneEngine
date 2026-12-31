// SPDX-License-Identifier: MIT
// See authored_rivers.h.

#include "authored_rivers.h"

#include <cy/core/math/scalar.h>
#include <cy/core/math/transform.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/scene/serialization/component_reader.h>
#include <cy/water/river.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>

namespace cy::sample::editor_window {
namespace {

namespace ser = cy::scene::serialization;

constexpr std::string_view kRiverType = "River";
constexpr f32 kFarthest = 1.0e6F;
/// The stations of a river are this far apart, or farther where it would have more than so many.
constexpr f32 kStationMetres = 1.0F;
constexpr f32 kMostStations = 1500.0F;
/// Water on a slope of this fall runs 1.4 times as fast as on the level, and at most so many times.
constexpr f32 kFallOfDoubleHead = 0.02F;
constexpr f32 kMostFaster = 3.0F;
constexpr f32 kSlowest = 0.05F;
/// White water is gone so far below what made it.
constexpr f32 kFoamCarried = 7.0F;
/// Within this of the level of the water it runs into, a river has joined it.
constexpr f32 kJoined = 0.06F;
/// The sea has a river where so much of its depth is under the sea.
constexpr f32 kMouth = 0.6F;
/// Metres in a metre that it falls at least to its own level where it leaves a lake.
constexpr f32 kOutfall = 0.25F;
/// Drawn so much higher than the water it lies on.
constexpr f32 kLifted = 0.015F;
/// The widths over which it becomes that water.
constexpr f32 kJoinWidths = 1.5F;

[[nodiscard]] f32 smoothly(f32 from, f32 to, f32 value) noexcept {
    const f32 share = math::saturate((value - from) / (to - from));
    return share * share * (3.0F - (2.0F * share));
}

[[nodiscard]] bool read_number(std::string_view& text, f32& out) {
    constexpr std::string_view kBetween = " ,\t\r\n";
    text.remove_prefix(std::min(text.find_first_not_of(kBetween), text.size()));
    const std::string word(text.substr(0, text.find_first_of(kBetween)));
    text.remove_prefix(word.size());
    char* end = nullptr;
    out = std::strtof(word.c_str(), &end);
    return !word.empty() && *end == '\0' && std::isfinite(out);
}

[[nodiscard]] bool read_point(std::string_view text, AuthoredRiverPoint& point) {
    f32* const numbers[] = {&point.at.x,         &point.at.y,         &point.at.z,
                            &point.width_metres, &point.depth_metres, &point.speed_mps};
    if (!std::ranges::all_of(numbers,
                             [&text](f32* number) { return read_number(text, *number); })) {
        return false;
    }
    point.at.x = math::clamp(point.at.x, -kFarthest, kFarthest);
    point.at.y = math::clamp(point.at.y, -kFarthest, kFarthest);
    point.at.z = math::clamp(point.at.z, -kFarthest, kFarthest);
    point.width_metres = math::clamp(point.width_metres, 0.2F, 2000.0F);
    point.depth_metres = math::clamp(point.depth_metres, 0.05F, 200.0F);
    point.speed_mps = math::clamp(point.speed_mps, 0.0F, 20.0F);
    return true;
}

/// The network of one river, resampled. Empty where the points make no line.
[[nodiscard]] std::vector<water::RiverVertex> network_of(const AuthoredRiver& river) {
    std::vector<water::RiverVertex> out;
    std::vector<water::RiverControlPoint> controls;
    f32 metres = 0.0F;
    for (const AuthoredRiverPoint& point : river.points) {
        if (!controls.empty()) {
            const Vec3 last = river.points[controls.size() - 1].at;
            metres += std::hypot(point.at.x - last.x, point.at.z - last.z);
        }
        water::RiverControlPoint control;
        control.position = {static_cast<f64>(point.at.x), static_cast<f64>(point.at.y),
                            static_cast<f64>(point.at.z)};
        control.width = point.width_metres;
        control.depth = point.depth_metres;
        // Never none: how fast the rest is follows from the head's.
        control.flow_speed = std::max(point.speed_mps, kSlowest);
        controls.push_back(control);
    }
    if (metres < kStationMetres) {
        return out;
    }
    water::RiverNetwork network(system_allocator(MemoryDomain::Gpu));
    water::RiverSectionDesc section;
    section.points = Span<const water::RiverControlPoint>(controls.data(), controls.size());
    water::RiverBuildReport report;
    if (!network.set_resample_metres(std::max(kStationMetres, metres / kMostStations)) ||
        !network.add_section(section) || !network.build(report)) {
        return out;
    }
    const auto made = network.vertices();
    out.assign(made.begin(), made.end());
    return out;
}

/// The speed that the points ask for at each of `stations`, over the head's: the network takes only
/// the head's, and the rest from the channel.
void ask_for_speed(const AuthoredRiver& river, const std::vector<water::RiverVertex>& vertices,
                   std::vector<RiverStation>& stations) {
    const auto asked = [&river](usize point) {
        return std::max(river.points[point].speed_mps, 0.0F);
    };
    const f32 head = std::max(asked(0), kSlowest);
    usize from = 0;
    for (usize point = 1; point < river.points.size() && from < stations.size(); ++point) {
        // The network has a station in every point's own place.
        const Vec3 at = river.points[point].at;
        const auto found =
            std::find_if(stations.begin() + static_cast<isize>(from) + 1, stations.end(),
                         [at](const RiverStation& station) {
                             return std::hypot(station.at.x - at.x, station.at.z - at.z) < 0.01F;
                         });
        const usize to =
            std::min(static_cast<usize>(found - stations.begin()), stations.size() - 1);
        for (usize index = from; index <= to; ++index) {
            const f32 share =
                static_cast<f32>(index - from) / static_cast<f32>(std::max<usize>(to - from, 1));
            stations[index].speed =
                vertices[index].speed * math::lerp(asked(point - 1), asked(point), share) / head;
        }
        from = to;
    }
}

/// The other water that a station is in.
struct Receiving {
    bool any = false;
    f32 level = 0.0F;
};

[[nodiscard]] bool reaches(const RiverStation& station, const AuthoredLake& lake) noexcept {
    const Vec3 right{-station.along.z, 0.0F, station.along.x};
    const auto spanned = [&](f32 metres) {
        const Vec3 at = station.at + (right * metres);
        return at.y > lake.centre.y - lake.depth_metres && lake_spans(lake, at);
    };
    return spanned(-station.left) || spanned(0.0F) || spanned(station.right);
}

[[nodiscard]] Receiving receiving(const RiverStation& station,
                                  const std::vector<AuthoredLake>& lakes,
                                  std::optional<f32> sea_level) {
    Receiving found;
    const auto stand = [&](f32 level, f32 above) {
        if (station.at.y <= level + above && (!found.any || level > found.level)) {
            found = {.any = true, .level = level};
        }
    };
    for (const AuthoredLake& lake : lakes) {
        if (reaches(station, lake)) {
            stand(lake.centre.y, kJoined);
        }
    }
    if (sea_level) {
        // The sea comes up into its mouth, as far as its bed is under the sea.
        stand(*sea_level, math::max(kJoined, kMouth * station.depth));
    }
    return found;
}

/// Level it: it never runs uphill, and where it is in other water it is as high as that at least.
/// Answers which stations are.
[[nodiscard]] std::vector<bool> settle(std::vector<RiverStation>& stations,
                                       const std::vector<AuthoredLake>& lakes,
                                       std::optional<f32> sea_level) {
    std::vector<bool> joined;
    f32 level = stations.front().at.y;
    // How much higher than its own level the water that it has just left holds it.
    f32 held = 0.0F;
    Vec3 last = stations.front().at;
    for (RiverStation& station : stations) {
        level = std::min(level, station.at.y);
        station.at.y = level;
        const Receiving in = receiving(station, lakes, sea_level);
        joined.push_back(in.any);
        held -= kOutfall * std::hypot(station.at.x - last.x, station.at.z - last.z);
        held = in.any ? std::max(in.level + kLifted - level, 0.0F) : std::max(held, 0.0F);
        last = station.at;
        // The same height to the last bit all over a lake.
        station.at.y = std::max(level + held, in.any ? in.level + kLifted : level);
    }
    return joined;
}

[[nodiscard]] f32 apart(const RiverStation& a, const RiverStation& b) noexcept {
    return length(b.at - a.at);
}

/// Stations `first` to `last` are in another water: down to nothing from where the river comes into
/// it, up again to where it leaves it, and at an end of the river nothing.
void fade_within(std::vector<RiverStation>& stations, usize first, usize last) {
    const bool comes = first > 0;
    const bool leaves = last + 1 < stations.size();
    f32 metres = 0.0F;
    for (usize index = first + 1; index <= last; ++index) {
        metres += apart(stations[index - 1], stations[index]);
    }
    f32 since = 0.0F;
    for (usize index = first; index <= last; ++index) {
        RiverStation& station = stations[index];
        since += index > first ? apart(stations[index - 1], station) : 0.0F;
        const f32 room = comes && leaves ? metres * 0.5F : metres;
        const f32 over =
            std::max(std::min(kJoinWidths * (station.left + station.right), room), 0.01F);
        const f32 coming = comes ? 1.0F - (since / over) : 0.0F;
        const f32 leaving = leaves ? 1.0F - ((metres - since) / over) : 0.0F;
        station.share = math::saturate(std::max(coming, leaving));
    }
}

/// The water of a river that starts or ends on dry land comes up out of the ground and goes down
/// into it, over a width.
void fade_ends(std::vector<RiverStation>& stations) {
    const auto walk = [&stations](auto place) {
        f32 metres = 0.0F;
        const f32 over = stations[place(0)].left + stations[place(0)].right;
        for (usize count = 0; count < stations.size() && metres < over; ++count) {
            RiverStation& station = stations[place(count)];
            metres += count > 0 ? apart(stations[place(count - 1)], station) : 0.0F;
            station.share *= math::saturate(metres / over);
        }
    };
    walk([](usize count) { return count; });
    walk([&stations](usize count) { return stations.size() - 1 - count; });
}

void join(std::vector<RiverStation>& stations, const std::vector<bool>& joined) {
    usize first = 0;
    while (first < stations.size()) {
        usize last = first;
        while (last + 1 < stations.size() && joined[last + 1] == joined[first]) {
            ++last;
        }
        if (joined[first]) {
            fade_within(stations, first, last);
        }
        first = last + 1;
    }
    fade_ends(stations);
}

/// How it falls, runs and breaks, from the levels it has now.
void run(std::vector<RiverStation>& stations) {
    f32 white = 0.0F;
    for (usize index = 0; index < stations.size(); ++index) {
        RiverStation& station = stations[index];
        const RiverStation& before = stations[index > 2 ? index - 3 : 0];
        const RiverStation& after = stations[std::min(index + 3, stations.size() - 1)];
        const f32 way = std::hypot(after.at.x - before.at.x, after.at.z - before.at.z);
        station.fall = std::max(before.at.y - after.at.y, 0.0F) / std::max(way, 0.1F);
        const f32 faster = std::sqrt(1.0F + (station.fall / kFallOfDoubleHead));
        station.speed = std::max(station.speed * std::min(faster, kMostFaster), kSlowest);

        // Water that runs faster than its own waves breaks, and so does water that falls.
        const f32 froude = station.speed / std::sqrt(9.81F * std::max(station.depth, 0.05F));
        const f32 breaks =
            std::max(smoothly(0.06F, 0.35F, station.fall), 0.8F * smoothly(0.75F, 1.7F, froude));
        f32 step = 0.0F;
        if (index > 0) {
            const RiverStation& last = stations[index - 1];
            step = length(station.at - last.at);
            station.travelled = last.travelled + (step * 2.0F / (last.speed + station.speed));
        }
        white = std::max(breaks, white * std::exp(-step / kFoamCarried));
        station.foam = white * station.share;
    }
}

/// How far the water reaches to each side. The inside of a bend is no farther than its middle.
void widen(const water::RiverVertex& vertex, RiverStation& station) {
    const f32 half = 0.5F * vertex.width;
    const f32 turn = std::fabs(vertex.curvature);
    const f32 inside = turn > 1.0e-4F ? std::min(half, 0.9F / turn) : half;
    station.left = vertex.curvature > 0.0F ? inside : half;
    station.right = vertex.curvature > 0.0F ? half : inside;
}

}  // namespace

std::vector<AuthoredRiverPoint> river_points(std::string_view text) {
    std::vector<AuthoredRiverPoint> points;
    while (!text.empty() && points.size() < kMostRiverPoints) {
        const usize end = std::min(text.find(';'), text.size());
        AuthoredRiverPoint point;
        if (!read_point(text.substr(0, end), point)) {
            break;
        }
        points.push_back(point);
        text.remove_prefix(std::min(end + 1, text.size()));
    }
    return points;
}

std::vector<AuthoredRiver> read_rivers(const ser::World& world) {
    std::vector<AuthoredRiver> rivers;
    if (!names_component(world, kRiverType)) {
        return rivers;
    }
    for (const ser::WorldNode& node : world.nodes()) {
        if (!node.shown()) {
            continue;
        }
        const ser::ComponentReader from(world, node, kRiverType);
        if (!from.present() || !from.flag("enabled", true)) {
            continue;
        }
        AuthoredRiver river;
        river.identity = node.identity;
        river.points = river_points(from.text("points"));
        read_inland_water(from, river);
        Transform stands;
        (void)ser::world_transform_of(world, node, stands);
        for (AuthoredRiverPoint& point : river.points) {
            point.at = point.at + stands.translation;
        }
        if (river.points.size() > 1) {
            rivers.push_back(std::move(river));
        }
    }
    return rivers;
}

std::vector<RiverStation> river_course(const AuthoredRiver& river,
                                       const std::vector<AuthoredLake>& lakes,
                                       std::optional<f32> sea_level) {
    const std::vector<water::RiverVertex> vertices = network_of(river);
    std::vector<RiverStation> stations(vertices.size());
    if (stations.empty()) {
        return stations;
    }
    for (usize index = 0; index < vertices.size(); ++index) {
        const water::RiverVertex& vertex = vertices[index];
        RiverStation& station = stations[index];
        station.at = {static_cast<f32>(vertex.position.x), static_cast<f32>(vertex.position.y),
                      static_cast<f32>(vertex.position.z)};
        station.along = vertex.tangent;
        station.depth = vertex.depth;
        widen(vertex, station);
    }
    ask_for_speed(river, vertices, stations);
    join(stations, settle(stations, lakes, sea_level));
    run(stations);
    return stations;
}

}  // namespace cy::sample::editor_window
