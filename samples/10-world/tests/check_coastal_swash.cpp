// SPDX-License-Identifier: MIT
#include "../coastal_swash.h"

#include <cassert>
#include <limits>

using cy::sample::world::coastal_swash;

int main() {
    const auto spray = cy::sample::world::coast_droplet(0.6F, 0.12F, 0);
    assert(spray.radius > 0.0F && spray.height > 0.1F && spray.height < 1.0F);
    assert(cy::sample::world::coast_droplet(0.0F, 0.12F, 0).radius == 0.0F);
    assert(cy::sample::world::coast_droplet(0.6F, 0.48F, 0).radius == 0.0F);
    const auto unresolved = coastal_swash(std::numeric_limits<float>::quiet_NaN(), 0.2F, 1.0F);
    assert(unresolved.height == 0.2F && unresolved.foam == 0.0F);
    const auto deep = coastal_swash(8.0F, 0.2F, 1.0F);
    assert(deep.height == 0.2F && deep.foam == 0.0F);

    const auto shelf = coastal_swash(1.3F, 0.2F, 0.4F);
    assert(shelf.height > deep.height && shelf.height < 0.25F && shelf.foam == 0.0F);
    const auto incoming = coastal_swash(0.02F, 0.2F, 0.4F);
    const auto receding = coastal_swash(0.02F, -0.2F, 0.4F);
    assert(incoming.height > 0.0F && incoming.foam > receding.foam);
    assert(coastal_swash(-0.6F, 0.2F, 1.0F).foam == 0.0F);

    // Traverse a synthetic slope; a wave can touch just above mean sea level but
    // cannot paint a line on dry terrain, or jump at the offshore handoff.
    assert(coastal_swash(-0.07F, 0.2F, 0.4F).foam > 0.0F);
    for (int i = -60; i < 450; ++i) {
        const auto a = coastal_swash(static_cast<float>(i) * 0.01F, 0.2F, 0.4F);
        const auto b = coastal_swash(static_cast<float>(i + 1) * 0.01F, 0.2F, 0.4F);
        assert(a.foam >= 0.0F && a.foam <= 1.0F);
        assert(std::abs(a.height - b.height) < 0.03F);
    }
}
