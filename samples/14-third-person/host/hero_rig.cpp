// SPDX-License-Identifier: MIT
// The hero's package: mounted and loaded. See hero_rig.h.

#include "hero_rig.h"

#include <cy/core/assets/package.h>
#include <cy/core/memory/ownership.h>

#include <utility>

namespace sample::tps {
namespace {

using cy::Status;
using cy::u32;

/// The process's workers: the rig's loads, the ambience's refills and the GI distance field's
/// brick solves, which a scroll hands a slab of the window at once.
constexpr u32 kWorkers = 4;

}  // namespace

HeroRig::HeroRig(cy::Allocator& allocator) noexcept : allocator_(&allocator) {}

HeroRig::~HeroRig() {
    shutdown();
}

void HeroRig::shutdown() noexcept {
    rig_ = nullptr;
    library_.reset();
    if (started_) {
        assets_.shutdown();
        async_.stop();
        workers_.shutdown();
        started_ = false;
    }
}

const cy::animation::AnimationLibraryStats& HeroRig::stats() const noexcept {
    static const cy::animation::AnimationLibraryStats kNone{};
    return library_ ? library_->stats() : kNone;
}

Status HeroRig::start(const std::string& package) noexcept {
    cy::jobs::JobSystemConfig config;
    config.worker_count = kWorkers;
    if (Status started = workers_.start(config); !started) {
        return started;
    }
    if (Status started = async_.start(workers_); !started) {
        return started;
    }
    cy::Expected<cy::UniquePtr<cy::assets::PackageReader>, cy::Error> reader =
        cy::assets::PackageReader::open(package.c_str(), cy::assets::PackageOpenOptions{});
    if (!reader) {
        return Status{cy::make_unexpected(reader.error())};
    }
    cy::Expected<cy::UniquePtr<cy::assets::PackageMount>, cy::Error> mount =
        cy::make_unique<cy::assets::PackageMount>(*allocator_, std::move(*reader));
    if (!mount) {
        return Status{cy::make_unexpected(mount.error())};
    }
    if (cy::Expected<cy::assets::MountId, cy::Error> mounted =
            files_.mount_owned(std::move(*mount), cy::assets::mount_priority::kBasePackage);
        !mounted) {
        return Status{cy::make_unexpected(mounted.error())};
    }
    if (Status started = assets_.start(workers_, async_, files_, cy::assets::AssetSystemConfig{});
        !started) {
        return started;
    }
    started_ = true;
    return cy::ok();
}

Status HeroRig::load(const std::string& package) noexcept {
    if (Status mounted = start(package); !mounted) {
        return mounted;
    }
    library_ = std::make_unique<cy::animation::AnimationLibrary>(*allocator_, assets_);
    const cy::animation::RigAssets wanted{kHeroSkeletonAsset, kHeroProgramAsset,
                                          cy::Span<const cy::AssetId>(kHeroClipAssets, kHeroClips)};
    cy::Expected<const cy::animation::AnimationRig*, cy::Error> rig = library_->rig(wanted);
    if (!rig) {
        return Status{cy::make_unexpected(rig.error())};
    }
    rig_ = *rig;
    if (rig_->unresolved_joints() != 0) {
        return cy::fail(cy::ErrorCode::NotFound,
                        "the hero's program names a joint the skeleton does not have");
    }
    return cy::ok();
}

Status HeroRig::load_look(HeroLook& out) noexcept {
    cy::Expected<cy::Ref<cy::assets::AssetData>, cy::Error> mesh = assets_.load(kHeroMeshAsset);
    if (!mesh) {
        return Status{cy::make_unexpected(mesh.error())};
    }
    if (Status decoded = decode_hero_mesh((*mesh)->bytes(), out.mesh); !decoded) {
        return decoded;
    }
    for (u32 which = 0; which < kHeroPictures; ++which) {
        cy::Expected<cy::Ref<cy::assets::AssetData>, cy::Error> picture =
            assets_.load(kHeroPictureAssets[which]);
        if (!picture) {
            return Status{cy::make_unexpected(picture.error())};
        }
        if (Status decoded = rts::map::decode_texture((*picture)->bytes(), out.pictures[which]);
            !decoded) {
            return decoded;
        }
    }
    return cy::ok();
}

}  // namespace sample::tps
