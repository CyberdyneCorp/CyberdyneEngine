// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_THIRD_PERSON_HERO_RIG_H
#define CY_SAMPLE_THIRD_PERSON_HERO_RIG_H
// hero_rig.h — the hero's package, mounted: the rig the game animates and the mesh the frame draws.
//
// `cy_hero_cook` made the package at build time from content/third-person/hero (hero/hero_set.h
// lists what is in it). Everything is read back BY ID through `AssetSystem`: the skeleton, clips
// and pose program by `AnimationLibrary`, which is how a game loads any rig, and the mesh and its
// pictures by `load_look`, which only a run that draws calls.

#include <cy/animation/evaluate.h>
#include <cy/animation/library.h>
#include <cy/core/assets/asset_system.h>
#include <cy/core/assets/vfs.h>
#include <cy/core/base/expected.h>
#include <cy/core/jobs/async.h>
#include <cy/core/jobs/job_system.h>
#include <cy/core/memory/allocator.h>

#include <memory>
#include <string>

#include "hero_set.h"

namespace sample::tps {

/// The name the host registers the rig under, which the game attaches by.
inline constexpr const char* kHeroRig = "hero";

class HeroRig {
public:
    explicit HeroRig(cy::Allocator& allocator) noexcept;
    ~HeroRig();

    HeroRig(const HeroRig&) = delete;
    HeroRig& operator=(const HeroRig&) = delete;
    HeroRig(HeroRig&&) = delete;
    HeroRig& operator=(HeroRig&&) = delete;

    /// Mount the package and load the rig out of it.
    [[nodiscard]] cy::Status load(const std::string& package) noexcept;

    /// The hero's mesh and pictures. After `load`.
    [[nodiscard]] cy::Status load_look(HeroLook& out) noexcept;

    /// The bound rig the loader produced. Valid after `load`, for the life of this object.
    [[nodiscard]] const cy::animation::AnimationRig& rig() const noexcept { return *rig_; }
    [[nodiscard]] const cy::animation::AnimationLibraryStats& stats() const noexcept;

    void shutdown() noexcept;

    /// The job system and async service the rig loads through, which the host's streamed
    /// ambience refills on and the GI's distance field solves on too: a process has one job
    /// system. Valid after `load`.
    [[nodiscard]] cy::jobs::JobSystem& jobs() noexcept { return workers_; }
    [[nodiscard]] cy::jobs::AsyncService& async() noexcept { return async_; }

private:
    [[nodiscard]] cy::Status start(const std::string& package) noexcept;

    cy::Allocator* allocator_;
    cy::jobs::JobSystem workers_;
    cy::jobs::AsyncService async_;
    cy::assets::VirtualFileSystem files_;
    cy::assets::AssetSystem assets_;
    std::unique_ptr<cy::animation::AnimationLibrary> library_;
    const cy::animation::AnimationRig* rig_ = nullptr;
    bool started_ = false;
};

}  // namespace sample::tps

#endif  // CY_SAMPLE_THIRD_PERSON_HERO_RIG_H
