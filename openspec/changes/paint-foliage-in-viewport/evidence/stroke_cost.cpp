// SPDX-License-Identifier: MIT
// What one live stroke costs over a terrain already painted densely. Not built by the project:
// compile with the include directories of src/foliage's tests against cy::foliage and cy::terrain.
//
// 128 m, relief of 10 m. Every plant and grass is painted over the whole terrain by strokes of a
// 6 m brush sampled every 2 m, as a person sweeping back and forth leaves them. Then one more
// stroke is dragged across the middle and the whole stack is evaluated after each sample, as the
// editor does.
#include <cy/core/memory/system_allocator.h>
#include <cy/foliage/painting.h>
#include <cy/terrain/stack.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <vector>

using namespace cy::foliage;
using Clock = std::chrono::steady_clock;

int main() {
    cy::Allocator& allocator = cy::system_allocator(cy::MemoryDomain::World);
    cy::terrain::RegionDescription region;
    region.tiles = 2;
    region.extent = 128.0F;
    cy::terrain::ModifierStack stack(allocator, cy::terrain::region_layout(region), 5);
    cy::terrain::TerrainGenerator generator;
    generator.amplitude = 10.0F;
    generator.period = 64.0F;
    generator.octaves = 3;
    stack.set_generator(generator);
    auto snapshot = cy::terrain::evaluate_region(allocator, stack, region);
    if (!snapshot) {
        return 1;
    }
    const RegionGround ground(region, *snapshot);

    const std::vector<PaintSpecies> species{
        {species_id("fir"), false, 4.0F, 0.8F, 1.3F, 3.0F},
        {species_id("broadleaf"), false, 5.0F, 0.8F, 1.4F, 4.0F},
        {species_id("shrub"), false, 2.5F, 0.6F, 1.1F, 6.0F},
        {species_id("fern"), false, 1.0F, 0.8F, 1.6F, 8.0F},
        {species_id("grass"), true},
    };
    std::vector<PaintStroke> strokes;
    std::vector<PaintDab> dabs;
    for (cy::u32 which = 0; which < species.size(); ++which) {
        for (float z = 4.0F; z < 128.0F; z += 8.0F) {
            PaintStroke stroke;
            stroke.species = which;
            stroke.radius = 6.0F;
            stroke.first_dab = static_cast<cy::u32>(dabs.size());
            for (float x = 0.0F; x <= 128.0F; x += 2.0F) {
                dabs.push_back({x, z, 1.0F});
            }
            stroke.dab_count = static_cast<cy::u32>(dabs.size()) - stroke.first_dab;
            strokes.push_back(stroke);
        }
    }
    PaintedFoliage painted(allocator);
    const auto evaluate = [&] {
        const auto from = Clock::now();
        const PaintRequest request{9,
                                   {species.data(), species.size()},
                                   {strokes.data(), strokes.size()},
                                   {dabs.data(), dabs.size()}};
        if (!painted.update(request, ground)) {
            std::exit(1);
        }
        return std::chrono::duration<double, std::milli>(Clock::now() - from).count();
    };
    const double whole = evaluate();
    std::printf("%zu strokes, %zu samples: %u plants, %zu grass patches, %u clusters in %.1f ms\n",
                strokes.size(), dabs.size(), painted.plant_count(), painted.grass().size(),
                painted.rebuilt(), whole);

    for (const cy::u32 which : {3U, 4U}) {
        PaintStroke live;
        live.species = which;
        live.op = PaintOp::Erase;
        live.radius = 6.0F;
        live.first_dab = static_cast<cy::u32>(dabs.size());
        strokes.push_back(live);
        std::vector<double> took;
        cy::u32 most = 0;
        for (float x = 10.0F; x < 118.0F; x += 1.0F) {
            dabs.push_back({x, 60.0F + (x * 0.1F), 1.0F});
            ++strokes.back().dab_count;
            took.push_back(evaluate());
            most = std::max(most, painted.rebuilt());
        }
        std::sort(took.begin(), took.end());
        std::printf(
            "a live erase of %s, %zu samples: median %.2f ms, slowest %.2f ms, at most %u "
            "clusters\n",
            which == 4U ? "grass" : "ferns", took.size(), took[took.size() / 2], took.back(), most);
    }
    return 0;
}
