// SPDX-License-Identifier: MIT
#pragma once
// The trunks of placed trees as static bodies: one body for each species in each cell of the
// ground, all of them made when play starts. Nothing is made while the game runs, so a fast body
// never outruns a collider and where the camera is changes nothing.
//
// A cell's trunks are one compound shape: the broad phase holds a body a cell rather than one a
// tree, and the narrow phase descends the compound's own tree.

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/math/vec.h>
#include <cy/servers/physics/server.h>

#include <string>
#include <vector>

namespace cy::game_backend {

/// The collision layer trunks are on. The play camera's queries leave it out: a trunk a few
/// centimetres thick passing between the camera and its target would jolt the view each time.
inline constexpr u8 kTrunkLayer = 31;

/// A capsule round the straight line between two points of a trunk.
struct TrunkSegment {
    Vec3 foot;
    Vec3 top;
    f32 radius = 0.0F;
};

/// The trunks of one species in one cell, as a run of the stand's segments.
struct TrunkCell {
    /// An index into the stand's species.
    u32 species = 0;
    u32 first = 0;
    u32 count = 0;
};

/// Every trunk of a terrain, in the terrain's own space.
struct TrunkStand {
    std::vector<std::string> species;
    std::vector<TrunkCell> cells;
    std::vector<TrunkSegment> segments;
    /// Trees with a trunk.
    u32 trees = 0;

    /// How many bodies `TrunkColliders` makes: what a physics world has to have room for.
    [[nodiscard]] u32 bodies() const noexcept { return static_cast<u32>(cells.size()); }
};

class TrunkColliders {
public:
    TrunkColliders() noexcept = default;
    ~TrunkColliders() { stop(); }

    TrunkColliders(const TrunkColliders&) = delete;
    TrunkColliders& operator=(const TrunkColliders&) = delete;
    TrunkColliders(TrunkColliders&&) = delete;
    TrunkColliders& operator=(TrunkColliders&&) = delete;

    /// Make every trunk solid, with the terrain at `origin`. `owners` has the entity bits a hit on
    /// each species reports. All or nothing; `stand` is not kept.
    [[nodiscard]] Status start(physics::PhysicsServer& server, physics::WorldHandle world,
                               const TrunkStand& stand, Vec3 origin,
                               Span<const u64> owners) noexcept;
    /// Destroy the bodies. The server and its world must still be there.
    void stop() noexcept;

    [[nodiscard]] u32 count() const noexcept { return static_cast<u32>(bodies_.size()); }

private:
    [[nodiscard]] Status add_cell(physics::WorldHandle world, Span<const TrunkSegment> trunks,
                                  Vec3 origin, u64 owner) noexcept;

    physics::PhysicsServer* server_ = nullptr;
    std::vector<physics::BodyHandle> bodies_;
};

}  // namespace cy::game_backend
