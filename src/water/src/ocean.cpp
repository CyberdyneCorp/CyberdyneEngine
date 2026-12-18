// The spectrum, the cascades it fills, and the patch generated around the camera. M10 task 2.3.

#include <cy/water/ocean.h>

#include <cy/core/determinism/random.h>
#include <cy/core/jobs/parallel.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numbers>

namespace cy::water {

namespace {

constexpr f32 kPi = std::numbers::pi_v<f32>;

/// Angular frequency of a deep-water wave of this wavelength. The dispersion relation
/// `displacement.h` synthesises with, spelled once here so the spectrum and the surface agree about
/// which frequency a wavelength is.
[[nodiscard]] f32 omega_of_wavelength(f32 wavelength) noexcept {
    const f32 k = (2.0F * kPi) / wavelength;
    return std::sqrt(kGravity * k);
}

/// The Pierson-Moskowitz peak, fetch-limited in the JONSWAP manner.
///
/// A fully developed sea peaks at omega_p = 0.855 g / U. A fetch-limited one peaks HIGHER — shorter
/// waves — and the JONSWAP fit gives f_p = 3.5 (g/U) (gX/U^2)^-0.33. The larger of the two is the
/// answer: a short fetch cannot produce swell longer than the fully developed sea, and a long fetch
/// cannot make it longer than fully developed either.
[[nodiscard]] f32 peak_omega(f32 wind_speed, f32 fetch_metres) noexcept {
    const f32 developed = 0.855F * kGravity / wind_speed;
    const f32 chi = (kGravity * fetch_metres) / (wind_speed * wind_speed);
    const f32 peak_hz = 3.5F * (kGravity / wind_speed) * std::pow(chi, -0.33F);
    const f32 limited = 2.0F * kPi * peak_hz;
    return (limited > developed) ? limited : developed;
}

/// The Pierson-Moskowitz variance density at one angular frequency, m^2 s.
[[nodiscard]] f32 spectrum_density(f32 omega, f32 omega_peak, f32 alpha) noexcept {
    if (omega <= 0.0F) {
        return 0.0F;
    }
    const f32 ratio = omega_peak / omega;
    const f32 ratio4 = ratio * ratio * ratio * ratio;
    const f32 omega5 = omega * omega * omega * omega * omega;
    return (alpha * kGravity * kGravity / omega5) * std::exp(-1.25F * ratio4);
}

/// Integrate the spectrum over [omega_low, omega_high] by the midpoint rule over `steps` slices.
///
/// Numerically and not in closed form because the closed form of PM's integral is an incomplete
/// gamma function, and a sixteen-slice midpoint rule over one cascade is within a fraction of a
/// percent of it — well inside the accuracy of the spectrum itself, which is a fit to a North
/// Atlantic data set and not a law.
[[nodiscard]] f32 band_variance(f32 omega_low, f32 omega_high, f32 omega_peak, f32 alpha) noexcept {
    constexpr u32 kSteps = 16;
    if (omega_high <= omega_low) {
        return 0.0F;
    }
    const f32 step = (omega_high - omega_low) / static_cast<f32>(kSteps);
    f32 total = 0.0F;
    for (u32 index = 0; index < kSteps; ++index) {
        const f32 omega = omega_low + (step * (static_cast<f32>(index) + 0.5F));
        total += spectrum_density(omega, omega_peak, alpha) * step;
    }
    return total;
}

/// The fetch-dependent Phillips constant, JONSWAP's alpha = 0.076 chi^-0.22. A short fetch is
/// steeper for its height, which is why a bay chops rather than swells.
[[nodiscard]] f32 phillips_alpha(const OceanParams& params) noexcept {
    const f32 fetch_metres = params.fetch_km * 1000.0F;
    const f32 chi = (kGravity * fetch_metres) / (params.wind_speed_mps * params.wind_speed_mps);
    return 0.076F * std::pow(chi, -0.22F);
}

/// The fractional part of `start + index * step`: a low-discrepancy sequence for an irrational
/// step.
[[nodiscard]] f32 sequence(f64 start, u32 index, f64 step) noexcept {
    const f64 value = start + (static_cast<f64>(index) * step);
    return static_cast<f32>(value - std::floor(value));
}

[[nodiscard]] bool has_swell(const OceanParams& params) noexcept {
    return params.swell_height_metres > 0.0F;
}

[[nodiscard]] bool swell_is_sane(const OceanParams& params) noexcept {
    return params.swell_height_metres >= 0.0F && params.swell_period_seconds > 0.0F &&
           params.swell_period_seconds <= 30.0F && std::isfinite(params.swell_direction_degrees);
}

[[nodiscard]] bool params_are_sane(const OceanParams& params) noexcept {
    const u32 bands = params.cascades + (has_swell(params) ? 1U : 0U);
    return params.wind_speed_mps > 0.0F && params.fetch_km > 0.0F && params.cascades >= 1 &&
           bands <= kMaxDisplacementBands && params.shortest_wavelength > 0.0F &&
           params.longest_wavelength > params.shortest_wavelength &&
           params.trains_per_cascade >= 1 && params.choppiness >= 0.0F &&
           params.choppiness <= 1.0F && swell_is_sane(params);
}

/// The peak amplitude of a band whose `trains` independent trains carry `variance` between them.
/// A sinusoid of amplitude a carries a^2 / 2, and each train carries 1/n of the band's peak
/// (`DisplacementBand::amplitude`), so the peak is sqrt(2 n sigma^2), not the single sinusoid's
/// sqrt(2) sigma, which left four trains a quarter of the energy the report states.
[[nodiscard]] f32 band_peak(f32 variance, u32 trains) noexcept {
    return std::sqrt(2.0F * variance * static_cast<f32>(trains));
}

/// The swell: one authoritative band a quarter either side of its deep-water wavelength, ten
/// degrees of spread and the sea's own choppiness. Its variance is (H_s / 4)^2.
[[nodiscard]] DisplacementBand swell_band(const OceanParams& params) noexcept {
    const f32 period = params.swell_period_seconds;
    const f32 wavelength = (kGravity * period * period) / (2.0F * kPi);
    DisplacementBand band;
    band.wavelength_min = wavelength / 1.25F;
    band.wavelength_max = wavelength * 1.25F;
    band.direction_degrees = params.swell_direction_degrees;
    band.spread_degrees = 10.0F;
    band.steepness = params.choppiness;
    band.wave_count = params.trains_per_cascade;
    const f32 sigma = params.swell_height_metres * 0.25F;
    band.amplitude = band_peak(sigma * sigma, band.wave_count);
    band.authority = BandAuthority::Authoritative;
    return band;
}

}  // namespace

Expected<DisplacementModel, Error> build_ocean_model(const OceanParams& params, u64 seed,
                                                     OceanReport& report) noexcept {
    if (!params_are_sane(params)) {
        return fail(
            ErrorCode::InvalidArgument,
            "water: an ocean needs a positive wind speed and fetch, between one and "
            "kMaxDisplacementBands bands with the swell, an increasing wavelength range, at "
            "least one train per cascade, a choppiness in [0, 1] and a non-negative swell "
            "with a period in (0, 30] s");
    }

    const f32 omega_peak = peak_omega(params.wind_speed_mps, params.fetch_km * 1000.0F);
    const f32 alpha = phillips_alpha(params);

    DisplacementModel model;
    model.seed = seed;
    model.mean_level = params.sea_level + static_cast<f64>(params.tide_metres);
    model.felt_threshold_metres = params.felt_threshold_metres;

    const f32 ratio = std::pow(params.longest_wavelength / params.shortest_wavelength,
                               1.0F / static_cast<f32>(params.cascades));
    f32 total_variance = 0.0F;
    report = OceanReport{};

    for (u32 index = 0; index < params.cascades; ++index) {
        DisplacementBand band;
        band.wavelength_min = params.shortest_wavelength * std::pow(ratio, static_cast<f32>(index));
        band.wavelength_max = band.wavelength_min * ratio;
        band.direction_degrees = params.wind_direction_degrees;
        band.spread_degrees = params.spread_degrees;
        band.steepness = params.choppiness;
        band.wave_count = params.trains_per_cascade;

        // A long wavelength is a LOW frequency, so the band's frequency range is the reverse of its
        // wavelength range. Getting this backwards integrates the spectrum over the wrong slice and
        // produces a sea whose energy is in the ripples.
        const f32 omega_high = omega_of_wavelength(band.wavelength_min);
        const f32 omega_low = omega_of_wavelength(band.wavelength_max);
        const f32 variance = band_variance(omega_low, omega_high, omega_peak, alpha);
        total_variance += variance;
        band.amplitude = band_peak(variance, band.wave_count);

        // A cascade is visual when the waves it CARRIES are mostly shorter than the threshold, and
        // the wavelength that stands for a geometrically-spaced band is its geometric centre — not
        // its upper edge, which would make a cascade spanning a decade visual only if its very
        // longest wave was capillary, and no cascade ever is.
        const f32 centre_wavelength = std::sqrt(band.wavelength_min * band.wavelength_max);
        band.authority = (centre_wavelength <= params.visual_wavelength_metres)
                             ? BandAuthority::Visual
                             : BandAuthority::Authoritative;
        if (band.authority == BandAuthority::Visual &&
            band.amplitude > params.felt_threshold_metres) {
            // See the header note: promoted rather than clamped, and reported.
            band.authority = BandAuthority::Authoritative;
            ++report.promoted_cascades;
        }
        if (!model.add(band)) {
            return fail(ErrorCode::OutOfRange,
                        "water: an ocean declared more cascades than a displacement model carries");
        }
    }

    if (has_swell(params)) {
        const DisplacementBand swell = swell_band(params);
        if (!model.add(swell)) {
            return fail(ErrorCode::OutOfRange,
                        "water: an ocean's cascades and swell exceed a displacement model");
        }
        const f32 sigma = params.swell_height_metres * 0.25F;
        total_variance += sigma * sigma;
        report.swell_wavelength_metres = std::sqrt(swell.wavelength_min * swell.wavelength_max);
    }

    report.cascades = params.cascades;
    report.significant_height_metres = 4.0F * std::sqrt(total_variance);
    report.peak_period_seconds = (2.0F * kPi) / omega_peak;
    // The deep-water wavelength of the peak period: lambda = g T^2 / 2pi.
    report.peak_wavelength_metres =
        (kGravity * report.peak_period_seconds * report.peak_period_seconds) / (2.0F * kPi);
    report.split = amplitude_split(model);
    return model;
}

Expected<DisplacementModel, Error> build_ocean_model(const OceanParams& params, u64 seed) noexcept {
    OceanReport discarded;
    return build_ocean_model(params, seed, discarded);
}

// --- The visual detail spectrum -------------------------------------------------------------

u32 build_detail_trains(const OceanParams& params, u64 seed, Span<WaveTrain> out) noexcept {
    if (!params_are_sane(params)) {
        return 0;
    }
    const f32 omega_peak = peak_omega(params.wind_speed_mps, params.fetch_km * 1000.0F);
    const f32 alpha = phillips_alpha(params);
    const f32 peak_wavelength = (2.0F * kPi * kGravity) / (omega_peak * omega_peak);
    const f32 longest = std::max(2.0F * peak_wavelength, 8.0F * kDetailShortestWavelength);
    const u32 count = std::min(kDetailTrains, static_cast<u32>(out.size()));
    const f32 step =
        std::log(longest / kDetailShortestWavelength) / static_cast<f32>(kDetailTrains);
    const f32 radians = std::numbers::pi_v<f32> / 180.0F;
    const determinism::RandomStream stream{seed, determinism::stream_id("water.surface.detail"),
                                           determinism::StreamPurpose::Presentation};
    for (u32 index = 0; index < count; ++index) {
        const f32 shortest = kDetailShortestWavelength * std::exp(step * static_cast<f32>(index));
        const f32 longest_in_slice = shortest * std::exp(step);
        // Inside its slice at a golden-ratio fraction, so wavelengths are never in a small ratio.
        const f32 position = 0.2F + (0.6F * sequence(0.5, index, 0.6180339887498949));
        WaveTrain& train = out[index];
        train.wavelength = shortest * std::exp(step * position);
        const f32 variance = band_variance(omega_of_wavelength(longest_in_slice),
                                           omega_of_wavelength(shortest), omega_peak, alpha);
        train.amplitude = std::sqrt(2.0F * variance);
        // A cosine spreading about the wind: asin(2u - 1) of a uniform u has density cos / 2.
        const f32 spread =
            std::asin((2.0F * stream.unit_float(determinism::SimulationPoint{}, index, 1)) - 1.0F);
        const f32 heading = (params.wind_direction_degrees * radians) + spread;
        train.dir_x = std::cos(heading);
        train.dir_z = std::sin(heading);
        train.phase = stream.unit_float(determinism::SimulationPoint{}, index, 0) * (2.0F * kPi);
        train.steepness = params.choppiness;
    }
    return count;
}

// --- The camera-relative surface ------------------------------------------------------------

OceanSurface::OceanSurface(Allocator& allocator) noexcept
    : positions_(allocator),
      normals_(allocator),
      breaking_(allocator),
      indices_(allocator),
      trains_(allocator) {}

Status OceanSurface::configure(const OceanSurfaceParams& params) noexcept {
    if (params.near_cell_metres <= 0.0F || params.rings == 0 || params.ring_quads < 2 ||
        (params.ring_quads % 2) != 0) {
        return fail(ErrorCode::InvalidArgument,
                    "water: an ocean patch needs a positive cell size, at least one ring and an "
                    "even, non-zero quad count per ring");
    }
    if (params.stitch_ring_edges && (params.ring_quads % 4) != 0) {
        return fail(ErrorCode::InvalidArgument,
                    "water: stitched ocean rings require a multiple of four quads per side");
    }
    if (!std::isfinite(params.visual_cross_swell) || params.visual_cross_swell < 0.0F ||
        params.visual_cross_swell > 1.0F ||
        !std::isfinite(params.visual_cross_swell_heading_degrees)) {
        return fail(ErrorCode::InvalidArgument, "water: invalid visual cross swell");
    }
    const u64 side = static_cast<u64>(params.ring_quads) + 1;
    const u64 rim = params.visual_horizon_metres > 0.0F ? 4ULL * params.ring_quads : 0;
    if (params.rings >= 32 || side > 65535 ||
        (side * side * params.rings) + rim > std::numeric_limits<u32>::max()) {
        return fail(ErrorCode::InvalidArgument, "water: ocean patch exceeds index range");
    }
    const f32 cell = params.near_cell_metres * static_cast<f32>(1U << (params.rings - 1U));
    const f32 grid_extent = cell * static_cast<f32>(params.ring_quads) * 0.5F;
    const f32 horizon = params.visual_horizon_metres;
    if (!std::isfinite(grid_extent) || !std::isfinite(horizon) ||
        (horizon != 0.0F && (!params.stitch_ring_edges || horizon <= grid_extent))) {
        return fail(ErrorCode::InvalidArgument, "water: horizon must extend beyond stitched grids");
    }
    params_ = params;
    extent_ = std::max(grid_extent, horizon);
    const Status built = build_indices();
    configured_ = built.has_value();
    return built;
}

namespace {

/// Clockwise grid offsets, starting at (0,0). Each corner belongs to exactly one side.
[[nodiscard]] u32 perimeter_offset(u32 quads, u32 i) noexcept {
    const u32 side = quads + 1;
    const u32 along = i % quads;
    switch (i / quads) {
        case 0:
            return along;
        case 1:
            return quads + (along * side);
        case 2:
            return (quads * side) + (quads - along);
        default:
            return (quads - along) * side;
    }
}

}  // namespace

Status OceanSurface::append_horizon_indices(u32 grid_vertices) noexcept {
    const u32 q = params_.ring_quads;
    const u32 base = grid_vertices - ((q + 1) * (q + 1));
    const u32 count = 4 * q;
    for (u32 i = 0; i < count; ++i) {
        const u32 next = (i + 1) % count;
        const u32 a = base + perimeter_offset(q, i);
        const u32 b = base + perimeter_offset(q, next);
        const u32 c = grid_vertices + i;
        const u32 d = grid_vertices + next;
        // Reuse both grid endpoints. No duplicate seam or T-junction, even at the wrap.
        for (const u32 index : {a, b, c, c, b, d}) {
            if (Status pushed = indices_.push_back(index); !pushed) {
                return pushed;
            }
        }
    }
    return ok();
}

Status OceanSurface::build_indices() noexcept {
    indices_.clear();
    const u32 side = params_.ring_quads + 1U;
    const u32 per_ring = side * side;
    const u32 quarter = params_.ring_quads / 4U;

    for (u32 ring = 0; ring < params_.rings; ++ring) {
        const u32 base = ring * per_ring;
        for (u32 z = 0; z < params_.ring_quads; ++z) {
            for (u32 x = 0; x < params_.ring_quads; ++x) {
                // A ring other than the innermost leaves its middle quarter to the ring inside it,
                // whose cells are half the size and cover exactly that square. Without the hole the
                // patch would draw the same water twice, at two resolutions, and z-fight.
                if (ring > 0 && x >= quarter && x < (params_.ring_quads - quarter) &&
                    z >= quarter && z < (params_.ring_quads - quarter)) {
                    continue;
                }
                const u32 a = base + (z * side) + x;
                const u32 b = a + 1U;
                const u32 c = a + side;
                const u32 d = c + 1U;
                const u32 triangle[6] = {a, c, b, b, c, d};
                for (const u32 vertex : triangle) {
                    if (Status pushed = indices_.push_back(vertex); !pushed) {
                        return pushed;
                    }
                }
            }
        }
    }
    if (params_.visual_horizon_metres > 0.0F) {
        return append_horizon_indices(per_ring * params_.rings);
    }
    return ok();
}

namespace {

struct CrossSwellTrain {
    f32 wave_x = 0.0F;
    f32 wave_z = 0.0F;
    f32 amplitude = 0.0F;
    f32 full_radius = 0.0F;
    f32 fade_radius = 0.0F;
    f64 phase = 0.0;
};

/// Everything one row of the patch needs, shared read-only by every partition of a parallel build.
/// The three outputs are written at disjoint indices, one row per call, so partitions never touch
/// the same element and the result does not depend on which worker ran which row.
struct PatchRows {
    const OceanSurfaceParams* params = nullptr;
    Span<const WaveTrain> trains;
    f64 mean_level = 0.0;
    world::WorldVec3d origin;
    Vec3 grid_offset{};
    f32 grid_extent = 0.0F;
    f64 time = 0.0;
    std::array<CrossSwellTrain, 3> cross_swell{};
    Vec3* positions = nullptr;
    Vec3* normals = nullptr;
    f32* breaking = nullptr;
};

[[nodiscard]] f32 ring_cell(const OceanSurfaceParams& params, u32 ring) noexcept {
    return params.near_cell_metres * static_cast<f32>(1U << ring);
}

/// Local coordinate of lattice line `index` of `ring`. The one expression every vertex uses.
[[nodiscard]] f32 ring_local(const OceanSurfaceParams& params, u32 ring, u32 index) noexcept {
    const f32 cell = ring_cell(params, ring);
    const f32 half = cell * static_cast<f32>(params.ring_quads) * 0.5F;
    return (static_cast<f32>(index) * cell) - half;
}

/// THE RINGS OVERLAP, AND WHERE THEY DO THE VERTICES ARE THE SAME POINT. Ring `r`'s cells are
/// twice ring `r - 1`'s and its half-extent is twice as far, so its line `i` lies on ring
/// `r - 1`'s line `2i - quads/2` whenever that line exists — the middle half of every ring beyond
/// the first, which is the hole `build_indices()` leaves for the ring inside it. Where the two f32
/// local coordinates are BIT-EQUAL the evaluation is the same call with the same arguments, so the
/// vertex is copied rather than evaluated a second time. Where rounding makes them differ (a cell
/// size that is not exact in binary) nothing is shared and the vertex is evaluated as before.
[[nodiscard]] bool line_is_inner(const OceanSurfaceParams& params, u32 ring, u32 index,
                                 u32& inner_index) noexcept {
    if (ring == 0) {
        return false;
    }
    const u32 twice = 2U * index;
    const u32 offset = params.ring_quads / 2U;
    if (twice < offset || twice - offset > params.ring_quads) {
        return false;
    }
    inner_index = twice - offset;
    return ring_local(params, ring, index) == ring_local(params, ring - 1U, inner_index);
}

/// Build a small wave group at an oblique angle to the main sea. The amplitude budget comes from
/// the authored sea's energy and is capped at 42 cm peak displacement even at full visual detail.
/// Phases use the grid centre in world coordinates, independent of the storage origin.
void prepare_cross_swell(const DisplacementModel& model, PatchRows& rows) noexcept {
    if (rows.params->visual_cross_swell <= 0.0F) {
        return;
    }
    f32 main_amplitude = 0.0F;
    for (u32 band = 0; band < model.band_count; ++band) {
        main_amplitude = std::max(main_amplitude, model.bands[band].amplitude);
    }
    const f32 budget = std::min(0.42F, 0.50F * main_amplitude) * rows.params->visual_cross_swell;
    constexpr std::array<f32, 3> kWavelengths{42.0F, 26.0F, 17.0F};
    constexpr std::array<f32, 3> kBearings{54.0F, 87.0F, -61.0F};
    constexpr std::array<f32, 3> kWeights{0.42F, 0.36F, 0.22F};
    constexpr std::array<f64, 3> kPhases{0.6, 2.2, 4.9};
    constexpr f64 kTurn = 2.0 * std::numbers::pi;
    const f64 heading = static_cast<f64>(rows.params->visual_cross_swell_heading_degrees);
    for (usize i = 0; i < rows.cross_swell.size(); ++i) {
        auto& train = rows.cross_swell[i];
        f32 radius = 0.0F;
        for (u32 ring = 0; ring < rows.params->rings; ++ring) {
            const f32 cell = ring_cell(*rows.params, ring);
            if (cell > kWavelengths[i] / 3.0F) {
                break;
            }
            radius = cell * static_cast<f32>(rows.params->ring_quads) * 0.5F;
        }
        if (radius == 0.0F) {
            continue;
        }
        const f64 angle = (std::remainder(heading, 360.0) + static_cast<f64>(kBearings[i])) *
                          (std::numbers::pi / 180.0);
        const f32 k = (2.0F * kPi) / kWavelengths[i];
        train.wave_x = k * static_cast<f32>(std::cos(angle));
        train.wave_z = k * static_cast<f32>(std::sin(angle));
        train.amplitude = budget * kWeights[i];
        train.full_radius = radius * 0.52F;
        train.fade_radius = radius;
        const f64 phase = (rows.origin.x * static_cast<f64>(train.wave_x)) +
                          (rows.origin.z * static_cast<f64>(train.wave_z)) -
                          (rows.time * static_cast<f64>(omega_of_wavelength(kWavelengths[i]))) +
                          kPhases[i];
        train.phase = std::remainder(phase, kTurn);
    }
}

/// Fade every train before the mesh can undersample it. The fade is shared on both sides of a
/// ring edge. Its derivative is included in the slope so the normals don't reveal the boundary.
void add_cross_swell(const PatchRows& rows, f32 x, f32 z, f32& height, Vec3& normal) noexcept {
    const f32 radius_squared = (x * x) + (z * z);
    // Convert the length only in the small inner footprint where a train can contribute.
    const f32 max_radius = rows.cross_swell[0].fade_radius;
    if (rows.cross_swell[0].amplitude <= 0.0F || radius_squared >= max_radius * max_radius) {
        return;
    }
    const f32 radius = std::sqrt(radius_squared);
    f32 slope_x = 0.0F;
    f32 slope_z = 0.0F;
    for (const auto& train : rows.cross_swell) {
        if (train.amplitude <= 0.0F || radius >= train.fade_radius) {
            continue;
        }
        const f32 inv_width = 1.0F / (train.fade_radius - train.full_radius);
        const f32 t = std::clamp((radius - train.full_radius) * inv_width, 0.0F, 1.0F);
        const f32 weight = 1.0F - (t * t * (3.0F - (2.0F * t)));
        const f64 phase = (static_cast<f64>(x) * static_cast<f64>(train.wave_x)) +
                          (static_cast<f64>(z) * static_cast<f64>(train.wave_z)) + train.phase;
        const f32 crest = train.amplitude * static_cast<f32>(std::cos(phase));
        const f32 slope = -weight * train.amplitude * static_cast<f32>(std::sin(phase));
        const f32 radial_slope =
            radius > 0.0F ? (-6.0F * t * (1.0F - t) * inv_width * crest) / radius : 0.0F;
        height += crest * weight;
        slope_x += (slope * train.wave_x) + (radial_slope * x);
        slope_z += (slope * train.wave_z) + (radial_slope * z);
    }
    normal = normalize(normal - Vec3{slope_x * normal.y, 0.0F, slope_z * normal.y});
}

[[nodiscard]] Displacement sample_grid(const PatchRows& rows, f32 x, f32 z) noexcept {
    const f64 world_x = rows.origin.x + static_cast<f64>(x);
    const f64 world_z = rows.origin.z + static_cast<f64>(z);
    if (rows.params->visual_horizon_metres == 0.0F) {
        return evaluate_trains(rows.trains, rows.mean_level, world_x, world_z, rows.time);
    }
    // Twice the radius divided by the half-grid count bounds the local cell size across
    // each doubling. Use one continuous footprint on both sides of every shared edge.
    const f32 radius = std::sqrt((x * x) + (z * z));
    const f32 footprint = std::max(rows.params->near_cell_metres,
                                   4.0F * radius / static_cast<f32>(rows.params->ring_quads));
    const f32 t = std::clamp((2.0F * radius / rows.grid_extent) - 1.0F, 0.0F, 1.0F);
    const f32 weight = 1.0F - (t * t * (3.0F - (2.0F * t)));
    return evaluate_filtered_trains(rows.trains, rows.mean_level, world_x, world_z, rows.time,
                                    footprint, weight);
}

void fill_horizon(const PatchRows& rows, u32 grid_vertices) noexcept {
    const u32 q = rows.params->ring_quads;
    const f32 extent = rows.params->visual_horizon_metres;
    const f32 step = 2.0F * extent / static_cast<f32>(q);
    for (u32 i = 0; i < 4 * q; ++i) {
        const u32 offset = perimeter_offset(q, i);
        const u32 column = offset % (q + 1);
        const u32 row = offset / (q + 1);
        const f32 x = (step * static_cast<f32>(column)) - extent;
        const f32 z = (step * static_cast<f32>(row)) - extent;
        const u32 index = grid_vertices + i;
        rows.positions[index] = rows.grid_offset + Vec3{x, 0.0F, z};
        rows.normals[index] = Vec3{0.0F, 1.0F, 0.0F};
        rows.breaking[index] = 0.0F;
    }
}

void evaluate_rows(const PatchRows& rows, u64 begin, u64 end) noexcept {
    const OceanSurfaceParams& params = *rows.params;
    const u32 side = params.ring_quads + 1U;
    for (u64 row = begin; row < end; ++row) {
        const auto ring = static_cast<u32>(row / side);
        const auto z = static_cast<u32>(row % side);
        u32 unused = 0;
        const bool inner_row = line_is_inner(params, ring, z, unused);
        const f32 local_z = ring_local(params, ring, z);
        for (u32 x = 0; x < side; ++x) {
            if (inner_row && line_is_inner(params, ring, x, unused)) {
                continue;  // Copied from the ring inside, after every ring is evaluated.
            }
            const f32 local_x = ring_local(params, ring, x);
            const Displacement displacement = sample_grid(rows, local_x, local_z);
            const usize index = (static_cast<usize>(row) * side) + x;
            f32 height = static_cast<f32>(displacement.height - rows.origin.y);
            Vec3 normal = displacement.normal;
            if (params.visual_cross_swell > 0.0F) {
                add_cross_swell(rows, local_x, local_z, height, normal);
            }
            rows.positions[index] = rows.grid_offset + Vec3{local_x + displacement.offset.x, height,
                                                            local_z + displacement.offset.z};
            rows.normals[index] = normal;
            rows.breaking[index] = displacement.breaking;
        }
    }
}

/// Fill every shared vertex from the ring inside it, innermost ring first so that a vertex shared
/// by three rings is copied from one that already holds its value.
void copy_inner_vertices(const PatchRows& rows) noexcept {
    const OceanSurfaceParams& params = *rows.params;
    const u32 side = params.ring_quads + 1U;
    const usize per_ring = static_cast<usize>(side) * side;
    for (u32 ring = 1; ring < params.rings; ++ring) {
        for (u32 z = 0; z < side; ++z) {
            u32 inner_z = 0;
            if (!line_is_inner(params, ring, z, inner_z)) {
                continue;
            }
            for (u32 x = 0; x < side; ++x) {
                u32 inner_x = 0;
                if (!line_is_inner(params, ring, x, inner_x)) {
                    continue;
                }
                const usize to = (ring * per_ring) + (static_cast<usize>(z) * side) + x;
                const usize from =
                    ((ring - 1U) * per_ring) + (static_cast<usize>(inner_z) * side) + inner_x;
                rows.positions[to] = rows.positions[from];
                rows.normals[to] = rows.normals[from];
                rows.breaking[to] = rows.breaking[from];
            }
        }
    }
}

/// A coarse segment has no vertex at its midpoint. Constrain the fine midpoint to the
/// coarse segment in three dimensions, including horizontal Gerstner displacement, so the
/// two rasterized boundaries meet instead of opening a hairline crack as the waves move.
void stitch_ring_edges(const PatchRows& rows) noexcept {
    const u32 quads = rows.params->ring_quads;
    const u32 side = quads + 1U;
    const usize per_ring = static_cast<usize>(side) * side;
    for (u32 ring = 0; ring + 1U < rows.params->rings; ++ring) {
        const usize base = static_cast<usize>(ring) * per_ring;
        const usize last = static_cast<usize>(quads) * side;
        const auto stitch = [&](usize index, usize stride) {
            rows.positions[index] =
                (rows.positions[index - stride] + rows.positions[index + stride]) * 0.5F;
            rows.normals[index] =
                (rows.normals[index - stride] + rows.normals[index + stride]) * 0.5F;
            rows.breaking[index] =
                (rows.breaking[index - stride] + rows.breaking[index + stride]) * 0.5F;
        };
        for (u32 odd = 1; odd < quads; odd += 2) {
            const usize row = static_cast<usize>(odd) * side;
            stitch(base + odd, 1);
            stitch(base + last + odd, 1);
            stitch(base + row, side);
            stitch(base + row + quads, side);
        }
    }
}

}  // namespace

Status OceanSurface::build(const DisplacementModel& model, const world::WorldVec3d& camera,
                           f64 time) noexcept {
    return build(model, camera, time, nullptr);
}

Status OceanSurface::build(const DisplacementModel& model, const world::WorldVec3d& camera,
                           f64 time, jobs::JobSystem* jobs) noexcept {
    if (!configured_) {
        return fail(ErrorCode::Unavailable,
                    "water: an ocean patch must be configured before it is built");
    }
    const u32 side = params_.ring_quads + 1U;
    const u32 grid_vertices = side * side * params_.rings;
    const bool horizon = params_.visual_horizon_metres > 0.0F;
    const u32 total = grid_vertices + (horizon ? 4 * params_.ring_quads : 0U);
    if (Status sized = positions_.resize(total); !sized) {
        return sized;
    }
    if (Status sized = normals_.resize(total); !sized) {
        return sized;
    }
    if (Status sized = breaking_.resize(total); !sized) {
        return sized;
    }
    // THE TRAINS ARE RESOLVED ONCE PER BUILD, not once per vertex. See `WaveTrain`: resolving one
    // is two hashed-stream draws, a `pow` and a `cos`/`sin` pair, and doing it for every train at
    // every one of the patch's vertices was most of the ocean's frame cost. The table is the same
    // trains in the same order. Only horizon mode attenuates them according to sample spacing.
    if (Status sized = trains_.resize(count_trains(model, BandSelection::All)); !sized) {
        return sized;
    }
    const Span<const WaveTrain> trains(trains_.data(),
                                       resolve_trains(model, BandSelection::All, trains_.span()));

    // Snap the origin to the COARSEST ring's cell. A lattice snapped per ring would shear where two
    // rings meet. The default grid advances in whole cells. Horizon mode adds the same residual
    // camera offset to every ring below.
    const f32 coarsest_cell = ring_cell(params_, params_.rings - 1U);
    const auto snap = [coarsest_cell](f64 value) noexcept {
        return std::floor(value / static_cast<f64>(coarsest_cell)) *
               static_cast<f64>(coarsest_cell);
    };
    origin_ = world::WorldVec3d{snap(camera.x), model.mean_level, snap(camera.z)};

    PatchRows rows;
    rows.params = &params_;
    rows.trains = trains;
    rows.mean_level = model.mean_level;
    rows.origin = origin_;
    if (horizon) {
        // At a storage snap only the local coordinates change. Evaluate every phase at the
        // continuous f64 grid centre, including cross swell, before converting to local floats.
        rows.origin = world::WorldVec3d{camera.x, model.mean_level, camera.z};
        rows.grid_offset = Vec3{static_cast<f32>(camera.x - origin_.x), 0.0F,
                                static_cast<f32>(camera.z - origin_.z)};
        rows.grid_extent = coarsest_cell * static_cast<f32>(params_.ring_quads) * 0.5F;
    }
    grid_offset_ = rows.grid_offset;
    rows.time = time;
    rows.positions = positions_.data();
    rows.normals = normals_.data();
    rows.breaking = breaking_.data();
    prepare_cross_swell(model, rows);
    const u64 row_count = static_cast<u64>(side) * params_.rings;
    if (jobs == nullptr) {
        evaluate_rows(rows, 0, row_count);
    } else {
        // Rows are independent — every vertex is a pure function of the model, its position and
        // the time — so a parallel build writes exactly what a serial one does, in any schedule.
        auto body = [&rows](const jobs::TaskContext& /*task*/, u64 begin, u64 end) noexcept {
            evaluate_rows(rows, begin, end);
        };
        if (Status ran =
                jobs::parallel_for(*jobs, row_count, kOceanRowsPerJob, body, "water.ocean_rows");
            !ran) {
            return ran;
        }
    }
    copy_inner_vertices(rows);
    if (params_.stitch_ring_edges) {
        stitch_ring_edges(rows);
    }
    if (horizon) {
        fill_horizon(rows, grid_vertices);
    }
    return ok();
}

f32 OceanSurface::grid_extent_metres() const noexcept {
    if (!configured_) {
        return 0.0F;
    }
    return ring_cell(params_, params_.rings - 1U) * static_cast<f32>(params_.ring_quads) * 0.5F;
}

f32 OceanSurface::cell_metres_at(f32 x, f32 z) const noexcept {
    if (!configured_) {
        return 0.0F;
    }
    const f32 reach = std::max(std::abs(x - grid_offset_.x), std::abs(z - grid_offset_.z));
    const f32 inner = params_.near_cell_metres * static_cast<f32>(params_.ring_quads) * 0.5F;
    u32 ring = 0;
    while (ring + 1U < params_.rings && reach > inner * static_cast<f32>(1U << ring)) {
        ++ring;
    }
    return ring_cell(params_, ring);
}

u64 OceanSurface::bytes() const noexcept {
    return static_cast<u64>((positions_.size() * sizeof(Vec3)) + (normals_.size() * sizeof(Vec3)) +
                            (breaking_.size() * sizeof(f32)) + (indices_.size() * sizeof(u32)));
}

}  // namespace cy::water
