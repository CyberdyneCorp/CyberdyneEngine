// SPDX-License-Identifier: MIT
#include "sound_cook.h"

#include <cy/game_backend/authored_play.h>
#include <cy/game_backend/project_sound.h>
#include <cy/game_backend/sound_assets.h>

#include <algorithm>
#include <filesystem>
#include <set>

namespace sample::authored {
namespace {

using cy::ErrorCode;
using cy::Status;
namespace sound = cy::game_backend;

/// The checked files, each once and in order.
class SoundFiles {
public:
    explicit SoundFiles(const std::string& project) noexcept : project_(&project) {}

    [[nodiscard]] Status take_mixer() {
        const std::string path(sound::kProjectMixer);
        std::error_code none;
        if (!std::filesystem::exists(std::filesystem::path(*project_) / path, none)) {
            return cy::ok();
        }
        const auto text = sound::read_sound_file(*project_, path);
        if (!text) {
            return cy::make_unexpected(text.error());
        }
        auto mixer = sound::parse_mixer(*text);
        if (!mixer) {
            return cy::make_unexpected(mixer.error());
        }
        mixer_ = std::move(*mixer);
        paths_.insert(path);
        return cy::ok();
    }

    /// The cue at `path` and its clip. On a refusal `refused` is the file at fault.
    [[nodiscard]] Status take_cue(const std::string& path, std::string& refused) {
        refused = path;
        if (paths_.contains(path)) {
            return cy::ok();
        }
        const auto text = sound::read_sound_file(*project_, path);
        if (!text) {
            return cy::make_unexpected(text.error());
        }
        const auto cue = sound::parse_cue(*text);
        if (!cue) {
            return cy::make_unexpected(cue.error());
        }
        if (!mixes(cue->bus)) {
            return cy::fail(ErrorCode::InvalidArgument, "audio cue: its bus is not in the mixer");
        }
        if (++cues_ > sound::ProjectSound::kMaxCues) {
            return cy::fail(ErrorCode::OutOfRange, "audio cue: a world has at most 256 cues");
        }
        if (!cue->synthesised) {
            refused = cue->clip;
            std::vector<cy::f32> samples;
            cy::u32 channels = 0;
            if (Status read = sound::render_clip(*project_, *cue, samples, channels); !read) {
                return read;
            }
            paths_.insert(cue->clip);
        }
        paths_.insert(path);
        return cy::ok();
    }

    [[nodiscard]] std::vector<std::string> paths() const { return {paths_.begin(), paths_.end()}; }

private:
    [[nodiscard]] bool mixes(const std::string& bus) const noexcept {
        return bus == "Master" ||
               std::ranges::find(mixer_.buses, bus, &sound::MixerBus::name) != mixer_.buses.end();
    }

    const std::string* project_;
    sound::Mixer mixer_;
    std::set<std::string> paths_;
    cy::usize cues_ = 0;
};

[[nodiscard]] std::string in_quotes(const std::string& name) {
    return "'" + name + "'";
}

/// What the world's own sources play. On a refusal `detail` is the source and the file.
[[nodiscard]] Status take_sources(SoundFiles& files,
                                  const std::vector<sound::EmitterMarker>& sources,
                                  std::string& detail) {
    std::string refused;
    for (const sound::EmitterMarker& source : sources) {
        if (!source.enabled) {
            continue;
        }
        if (Status taken = files.take_cue(source.cue, refused); !taken) {
            detail = in_quotes(source.name).append(", ").append(refused);
            return taken;
        }
    }
    return cy::ok();
}

/// What a behaviour can name. On a refusal `detail` is the cue, and its clip when that is at fault.
[[nodiscard]] Status take_named(SoundFiles& files, const std::vector<std::string>& cues,
                                std::string& detail) {
    std::string refused;
    for (const std::string& cue : cues) {
        if (Status taken = files.take_cue(cue, refused); !taken) {
            detail = cue;
            detail.append(refused == cue ? "" : ", " + refused);
            return taken;
        }
    }
    return cy::ok();
}

}  // namespace

Status sounds_of(const cy::scene::serialization::World& world, const std::string& project,
                 std::vector<std::string>& out, std::string& detail) {
    out.clear();
    std::string refused;
    const auto sources = sound::read_emitters(world, &refused);
    if (!sources) {
        detail = in_quotes(refused);
        return cy::make_unexpected(sources.error());
    }
    const std::vector<std::string> named =
        sound::has_behaviours(world) ? sound::project_cues(project) : std::vector<std::string>();
    if (named.empty() && std::ranges::none_of(*sources, &sound::EmitterMarker::enabled)) {
        return cy::ok();
    }
    SoundFiles files(project);
    detail = sound::kProjectMixer;
    if (Status mixed = files.take_mixer(); !mixed) {
        return mixed;
    }
    Status taken = take_sources(files, *sources, detail);
    taken = taken ? take_named(files, named, detail) : taken;
    if (!taken) {
        return taken;
    }
    out = files.paths();
    detail.clear();
    return cy::ok();
}

}  // namespace sample::authored
