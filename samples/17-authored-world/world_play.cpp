// SPDX-License-Identifier: MIT
#include "world_play.h"

#include <cy/core/assets/file.h>
#include <cy/core/memory/hash.h>

#include <algorithm>
#include <cstdio>

#include "plant_trunks.h"

#if defined(CY_PHYSICS)
#    include <cy/backends/physics/jolt/server.h>
#else
#    include <cy/servers/physics/reference/server.h>
#endif

namespace sample::authored {
namespace {

using cy::Allocator;
using cy::f32;
using cy::Status;

[[nodiscard]] cy::Expected<cy::physics::PhysicsServer*, cy::Error> make_solver(
    Allocator& allocator) noexcept {
#if defined(CY_PHYSICS)
    // No job system: one thread, so a tick is the same on every machine.
    return cy::physics::jolt::create_server(allocator, nullptr);
#else
    return cy::physics::reference::create_server(allocator);
#endif
}

void destroy_solver(cy::physics::PhysicsServer* server, Allocator& allocator) noexcept {
#if defined(CY_PHYSICS)
    cy::physics::jolt::destroy_server(server, allocator);
#else
    cy::physics::reference::destroy_server(server, allocator);
#endif
}

}  // namespace

void WorldPlay::stop() noexcept {
    sound_.stop();
    game_.stop();
    presence_.stop();
    (void)session_.stop();
}

Status WorldPlay::gameplay_tick(f32 dt) noexcept {
    const Status ticked = game_.tick(dt);
    return ticked ? presence_.animate(dt) : ticked;
}

WorldPlay::~WorldPlay() {
    stop();
    if (physics_ != nullptr) {
        physics_->shutdown();
        destroy_solver(physics_, *allocator_);
    }
}

Status WorldPlay::read_manifest(const std::string& directory, std::string& detail) {
    detail = kModuleName;
    cy::Array<cy::u8> bytes(*allocator_);
    if (!cy::assets::fs::read_whole((directory + "/" + kModuleName).c_str(), bytes)) {
        return cy::fail(cy::ErrorCode::NotFound,
                        "the world has behaviours, and nothing says what their module is");
    }
    manifest_text_.assign(bytes.begin(), bytes.end());
    manifest_text_.push_back('\0');
    const auto parsed = cy::abi::parse_module_manifest(manifest_text_.data());
    if (!parsed) {
        return cy::make_unexpected(parsed.error());
    }
    manifest_ = *parsed;
    return cy::ok();
}

Status WorldPlay::start(const std::string& directory, const std::string& library,
                        std::string& detail) {
    directory_ = directory;
    library_ = library;
    game_.requests().allow(true, true);
    detail = "the physics solver";
    if (physics_ == nullptr) {
        const auto made = make_solver(*allocator_);
        if (!made) {
            return cy::make_unexpected(made.error());
        }
        physics_ = *made;
        if (Status ready = physics_->initialize(); !ready) {
            return ready;
        }
    }
    cy::game_backend::AuthoredPlayStart what;
    what.library = library;
    what.ground = &world_->ground.snapshot;
    const cy::game_backend::TrunkStand trunks =
        sample::plants::trunks_of(world_->foliage.painted, world_->foliage.keys.span());
    what.trunks = &trunks;
    what.navigation = directory + "/" + kProjectName;
    if (cy::game_backend::has_behaviours(world_->world)) {
        if (Status read = read_manifest(directory, detail); !read) {
            return read;
        }
        what.manifest = manifest_;
    }
    cy::gameplay::PlayConfiguration configuration;
    configuration.physics = physics_;
    configuration.body_capacity = cy::game_backend::play_body_capacity(world_->world, trunks);
    configuration.gameplay_tick = [](void* user, cy::gameplay::PlaySession&, f32 dt) noexcept {
        return static_cast<WorldPlay*>(user)->gameplay_tick(dt);
    };
    configuration.gameplay_user = this;
    detail = "the world";
    if (Status entered = session_.enter(configuration); !entered) {
        return entered;
    }
    if (Status started = start_game(directory, what, detail); !started) {
        stop();
        return started;
    }
    detail.clear();
    return cy::ok();
}

/// The sounds, the rigs and the effects first, so that a behaviour's `onCreate` can use them, and
/// the world's own sounds once every behaviour is there.
Status WorldPlay::start_game(const std::string& directory,
                             const cy::game_backend::AuthoredPlayStart& what, std::string& detail) {
    if (Status loaded = sound_.load(directory, session_.tree(), detail); !loaded) {
        return loaded;
    }
    cy::game_backend::bind(game_.host(), &sound_.playing()->adapter());
    cy::game_backend::bind(game_.host(), nullptr, files_);
    if (Status shown = presence_.start(directory + "/" + kProjectName, session_, world_->world,
                                       game_.host(), detail);
        !shown) {
        return shown;
    }
    if (Status started = game_.start(session_, world_->world, what); !started) {
        detail = game_.problem();
        return started;
    }
    return sound_.start(detail);
}

Status WorldPlay::start_over() noexcept {
    stop();
    digest_ = 0;
    // Copies: `start` keeps what it is given.
    const std::string directory = directory_;
    const std::string library = library_;
    std::string detail;
    const Status started = start(directory, library, detail);
    if (!started) {
        std::fprintf(stderr, "the world could not start over: %s\n", detail.c_str());
    }
    return started;
}

Status WorldPlay::tick(cy::Nanoseconds now) noexcept {
    if (starts_over()) {
        if (Status started = start_over(); !started) {
            return started;
        }
    }
    ++ticks_;
    game_.resolve_input(now, session_.clock().delta_seconds());
    Status ticked = session_.tick();
    if (ticked && recording_) {
        const std::string text = game_.describe();
        digest_ = cy::hash_bytes(text.data(), text.size(), digest_);
    }
    return ticked ? presence_.step_effects(static_cast<f32>(session_.clock().delta_seconds()))
                  : ticked;
}

Status WorldPlay::frame(const cy::game_backend::PlayFrame& frame) noexcept {
    Status framed = presence_.begin_frame();
    framed = framed ? game_.frame(frame) : framed;
    if (framed && std::ranges::find(moments_, ticks_) != moments_.end()) {
        kept_.insert_or_assign(ticks_, state());
    }
    return framed;
}

std::string WorldPlay::state() const {
    char line[96] = {};
    (void)std::snprintf(line, sizeof(line), "ticks %llu digest %016llx\n",
                        static_cast<unsigned long long>(session_.report().ticks),
                        static_cast<unsigned long long>(digest_));
    return line + game_.describe();
}

}  // namespace sample::authored
