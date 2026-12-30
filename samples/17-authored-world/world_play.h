// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_AUTHORED_WORLD_PLAY_H
#define CY_SAMPLE_AUTHORED_WORLD_PLAY_H
// A packaged world, simulated: the editor's play session and the game on it
// (`cy::game_backend::AuthoredPlay`), started from what the package holds.

#include <cy/game_backend/authored_play.h>
#include <cy/game_backend/menu_backends.h>
#include <cy/gameplay/play/session.h>
#include <cy/servers/input/server.h>
#include <cy/servers/physics/server.h>

#include <map>
#include <string>
#include <utility>
#include <vector>

#include "world_package.h"
#include "world_presence.h"
#include "world_sound.h"

namespace sample::authored {

class WorldPlay {
public:
    /// `world` is simulated in place: its placements are the simulation's until this is gone.
    /// `device` is where it is heard, or null.
    WorldPlay(cy::Allocator& allocator, AuthoredWorld& world, cy::input::InputServer& input,
              cy::audio::AudioBackend* device = nullptr) noexcept
        : allocator_(&allocator),
          world_(&world),
          sound_(allocator, world, device),
          session_(allocator, world.world),
          game_(allocator, input),
          presence_(allocator) {}
    ~WorldPlay();

    WorldPlay(const WorldPlay&) = delete;
    WorldPlay& operator=(const WorldPlay&) = delete;
    WorldPlay(WorldPlay&&) = delete;
    WorldPlay& operator=(WorldPlay&&) = delete;

    /// Where the game keeps its player's files, or null for nowhere. Borrowed; before `start`.
    void keep_files(cy::game_backend::UserDataDirectory* files) noexcept { files_ = files; }
    /// `directory` holds the package, `library` is the Swift module or empty. On a refusal `detail`
    /// names what was refused, and nothing is running.
    [[nodiscard]] cy::Status start(const std::string& directory, const std::string& library,
                                   std::string& detail);

    /// One fixed step, with the input that arrived up to `now`. The world starts over first if the
    /// game asked for that.
    [[nodiscard]] cy::Status tick(cy::Nanoseconds now) noexcept;
    /// One rendered frame, after any number of steps.
    [[nodiscard]] cy::Status frame(const cy::game_backend::PlayFrame& frame) noexcept;
    [[nodiscard]] cy::game_backend::AuthoredPlay& game() noexcept { return game_; }
    [[nodiscard]] WorldSound& sound() noexcept { return sound_; }
    [[nodiscard]] cy::gameplay::PlaySession& session() noexcept { return session_; }
    /// The characters and effects to draw.
    [[nodiscard]] WorldPresence& presence() noexcept { return presence_; }
    [[nodiscard]] const cy::gameplay::PlaySession& session() const noexcept { return session_; }

    /// The game asked to end.
    [[nodiscard]] bool finished() noexcept { return game_.requests().asked(CY_PLAY_REQUEST_QUIT); }
    /// It asked for the world to start over, which the next step does.
    [[nodiscard]] bool starts_over() noexcept {
        return game_.requests().asked(CY_PLAY_REQUEST_RESTART);
    }

    /// Folds the state after every tick from here on, for `state`; again from nothing when the
    /// world starts over.
    void record() noexcept { recording_ = true; }
    /// Keep the state too as it is after the frame of each of the ticks `at`, which `kept` then
    /// has. They count on when the world starts over.
    void record_at(std::vector<cy::u64> at) noexcept {
        record();
        moments_ = std::move(at);
    }
    [[nodiscard]] const std::map<cy::u64, std::string>& kept() const noexcept { return kept_; }
    /// The digest of every tick since `record`, and the state now, as text.
    [[nodiscard]] std::string state() const;

private:
    [[nodiscard]] cy::Status start_game(const std::string& directory,
                                        const cy::game_backend::AuthoredPlayStart& what,
                                        std::string& detail);
    [[nodiscard]] cy::Status gameplay_tick(cy::f32 dt) noexcept;
    [[nodiscard]] cy::Status start_over() noexcept;
    void stop() noexcept;
    [[nodiscard]] cy::Status read_manifest(const std::string& directory, std::string& detail);

    cy::Allocator* allocator_;
    AuthoredWorld* world_;
    cy::physics::PhysicsServer* physics_ = nullptr;
    WorldSound sound_;
    cy::gameplay::PlaySession session_;
    cy::game_backend::AuthoredPlay game_;
    WorldPresence presence_;
    cy::game_backend::UserDataDirectory* files_ = nullptr;
    /// What the manifest's strings point into.
    std::vector<char> manifest_text_;
    cy::abi::ModuleManifest manifest_;
    /// What it was started from, to start it over.
    std::string directory_;
    std::string library_;
    /// Of all the worlds since the first start.
    cy::u64 ticks_ = 0;
    bool recording_ = false;
    cy::u64 digest_ = 0;
    std::vector<cy::u64> moments_;
    std::map<cy::u64, std::string> kept_;
};

}  // namespace sample::authored

#endif  // CY_SAMPLE_AUTHORED_WORLD_PLAY_H
