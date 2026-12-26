// SPDX-License-Identifier: MIT
// A project's sound files, read. See cy/game_backend/sound_assets.h.

#include <cy/core/math/transform.h>
#include <cy/game_backend/sound_assets.h>
#include <cy/scene/serialization/worldfile.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <numbers>
#include <sstream>
#include <utility>

namespace cy::game_backend {
namespace {

namespace ser = scene::serialization;

constexpr usize kMaxNameLength = 48;
constexpr f32 kMaxBusVolume = 4.0F;
constexpr u32 kToneChannels = 1;

/// The effects a mixer can name.
constexpr std::array kEffectKinds = {audio::EffectKind::Gain, audio::EffectKind::LowPass,
                                     audio::EffectKind::HighPass, audio::EffectKind::Limiter};
constexpr std::array kSourceModels = {
    audio::AttenuationModel::Inverse, audio::AttenuationModel::InverseSquare,
    audio::AttenuationModel::Linear, audio::AttenuationModel::Logarithmic};

// --- Text ----------------------------------------------------------------------------------------

/// Split one line on single spaces. Assets are written by the editor, so a doubled space is a
/// malformed file rather than something to tolerate.
std::vector<std::string_view> words(std::string_view line) {
    std::vector<std::string_view> out;
    usize start = 0;
    while (start <= line.size()) {
        const usize end = std::min(line.find(' ', start), line.size());
        out.push_back(line.substr(start, end - start));
        start = end + 1;
    }
    return out;
}

std::vector<std::string_view> lines_of(std::string_view text) {
    std::vector<std::string_view> out;
    usize start = 0;
    while (start < text.size()) {
        const usize end = std::min(text.find('\n', start), text.size());
        std::string_view line = text.substr(start, end - start);
        if (!line.empty() && line.back() == '\r') {
            line.remove_suffix(1);
        }
        if (!line.empty()) {
            out.push_back(line);
        }
        start = end + 1;
    }
    return out;
}

/// A plain decimal: optional minus, digits, point and exponent. Apple's libc++ has no
/// floating-point `std::from_chars`, so the digits go through `strtof`, which would otherwise also
/// take leading blanks, a plus sign, hex, `inf` and `nan` that the asset format never writes. A
/// value too large or too small for an `f32` is refused, as `from_chars` would.
bool parse_float(std::string_view word, f32& out) noexcept {
    constexpr usize kCapacity = 32;
    if (word.empty() || word.size() >= kCapacity || word.front() == '+' ||
        word.find_first_not_of("0123456789+-.eE") != std::string_view::npos) {
        return false;
    }
    std::array<char, kCapacity> terminated{};
    std::memcpy(terminated.data(), word.data(), word.size());
    char* end = nullptr;
    errno = 0;
    const f32 value = std::strtof(terminated.data(), &end);
    if (end != terminated.data() + word.size() || errno == ERANGE || !std::isfinite(value)) {
        return false;
    }
    out = value;
    return true;
}

bool parse_flag(std::string_view word, bool& out) noexcept {
    if (word == "0" || word == "1") {
        out = word == "1";
        return true;
    }
    return false;
}

bool valid_name(std::string_view name) noexcept {
    if (name.empty() || name.size() > kMaxNameLength) {
        return false;
    }
    return std::ranges::all_of(name, [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
               c == '_' || c == '-' || c == '.';
    });
}

Error refuse(const char* message) noexcept {
    return Error{ErrorCode::InvalidArgument, message};
}

// --- The mixer asset -----------------------------------------------------------------------------

MixerBus* bus_named(Mixer& mixer, std::string_view name) noexcept {
    for (MixerBus& bus : mixer.buses) {
        if (bus.name == name) {
            return &bus;
        }
    }
    return nullptr;
}

const MixerBus* bus_named(const Mixer& mixer, std::string_view name) noexcept {
    for (const MixerBus& bus : mixer.buses) {
        if (bus.name == name) {
            return &bus;
        }
    }
    return nullptr;
}

Status parse_bus_line(const std::vector<std::string_view>& word, Mixer& mixer) noexcept {
    if (word.size() != 7) {
        return fail(ErrorCode::InvalidArgument,
                    "audio mixer: a bus line is `bus <name> <output> <volume> <mute> <solo> "
                    "<bypass>`");
    }
    MixerBus bus;
    bus.name = std::string(word[1]);
    if (!valid_name(word[1]) || bus_named(mixer, word[1]) != nullptr) {
        return fail(ErrorCode::InvalidArgument, "audio mixer: a bus name is invalid or repeated");
    }
    bus.output = word[2] == "-" ? std::string() : std::string(word[2]);
    if (!parse_float(word[3], bus.volume) || bus.volume < 0.0F || bus.volume > kMaxBusVolume ||
        !parse_flag(word[4], bus.mute) || !parse_flag(word[5], bus.solo) ||
        !parse_flag(word[6], bus.bypass)) {
        return fail(ErrorCode::InvalidArgument,
                    "audio mixer: a bus volume must be 0 to 4 and its flags 0 or 1");
    }
    mixer.buses.push_back(std::move(bus));
    return ok();
}

Status parse_send_line(const std::vector<std::string_view>& word, Mixer& mixer) noexcept {
    if (word.size() != 4) {
        return fail(ErrorCode::InvalidArgument,
                    "audio mixer: a send line is `send <from> <to> <level>`");
    }
    MixerBus* from = bus_named(mixer, word[1]);
    MixerSend send{std::string(word[2]), 0.0F};
    if (from == nullptr || !parse_float(word[3], send.level) || send.level < 0.0F ||
        send.level > 1.0F) {
        return fail(ErrorCode::InvalidArgument,
                    "audio mixer: a send names a declared bus and a level from 0 to 1");
    }
    if (from->sends.size() >= audio::BusGraph::kMaxSends) {
        return fail(ErrorCode::InvalidArgument, "audio mixer: a bus has at most four sends");
    }
    from->sends.push_back(std::move(send));
    return ok();
}

Status parse_effect_line(const std::vector<std::string_view>& word, Mixer& mixer) noexcept {
    if (word.size() != 6) {
        return fail(ErrorCode::InvalidArgument,
                    "audio mixer: an effect line is `effect <bus> <kind> <a> <b> <bypass>`");
    }
    MixerBus* bus = bus_named(mixer, word[1]);
    MixerEffect effect;
    effect.kind = effect_kind_named(word[2]);
    if (bus == nullptr || effect.kind == audio::EffectKind::Count ||
        !parse_float(word[3], effect.parameter_a) || !parse_float(word[4], effect.parameter_b) ||
        !parse_flag(word[5], effect.bypass)) {
        return fail(ErrorCode::InvalidArgument,
                    "audio mixer: an effect names a declared bus, a known kind and two numbers");
    }
    if (bus->effects.size() >= audio::BusGraph::kMaxEffects) {
        return fail(ErrorCode::InvalidArgument, "audio mixer: a bus has at most eight effects");
    }
    bus->effects.push_back(effect);
    return ok();
}

Status parse_mixer_line(std::string_view line, Mixer& mixer) noexcept {
    const std::vector<std::string_view> word = words(line);
    if (word[0] == "bus") {
        return parse_bus_line(word, mixer);
    }
    if (word[0] == "send") {
        return parse_send_line(word, mixer);
    }
    if (word[0] == "effect") {
        return parse_effect_line(word, mixer);
    }
    return fail(ErrorCode::InvalidArgument, "audio mixer: a line is a bus, a send or an effect");
}

/// Everything a route refers to exists, and nothing routes into itself.
Status check_routes(const Mixer& mixer) noexcept {
    if (mixer.buses.empty() || mixer.buses.front().name != "Master" ||
        !mixer.buses.front().output.empty()) {
        return fail(ErrorCode::InvalidArgument,
                    "audio mixer: the first bus is Master, and Master has no output");
    }
    for (usize index = 1; index < mixer.buses.size(); ++index) {
        const MixerBus& bus = mixer.buses[index];
        if (bus.output.empty() || bus.output == bus.name ||
            bus_named(mixer, bus.output) == nullptr) {
            return fail(ErrorCode::InvalidArgument,
                        "audio mixer: every bus but Master outputs into another declared bus");
        }
        for (const MixerSend& send : bus.sends) {
            if (send.target == bus.name || bus_named(mixer, send.target) == nullptr) {
                return fail(ErrorCode::InvalidArgument,
                            "audio mixer: a send targets another declared bus");
            }
        }
    }
    if (!mixer.buses.front().sends.empty()) {
        return fail(ErrorCode::InvalidArgument, "audio mixer: Master sends nowhere");
    }
    return ok();
}

/// Depth-first over outputs and sends together. 0 unvisited, 1 on the stack, 2 done.
bool reaches_cycle(const Mixer& mixer, usize index, std::vector<u8>& state) noexcept {
    if (state[index] == 1) {
        return true;
    }
    if (state[index] == 2) {
        return false;
    }
    state[index] = 1;
    const MixerBus& bus = mixer.buses[index];
    std::vector<std::string_view> next;
    if (!bus.output.empty()) {
        next.push_back(bus.output);
    }
    for (const MixerSend& send : bus.sends) {
        next.push_back(send.target);
    }
    for (std::string_view target : next) {
        const MixerBus* found = bus_named(mixer, target);
        const auto position = static_cast<usize>(found - mixer.buses.data());
        if (reaches_cycle(mixer, position, state)) {
            return true;
        }
    }
    state[index] = 2;
    return false;
}

Status check_acyclic(const Mixer& mixer) noexcept {
    std::vector<u8> state(mixer.buses.size(), 0);
    for (usize index = 0; index < mixer.buses.size(); ++index) {
        if (reaches_cycle(mixer, index, state)) {
            return fail(ErrorCode::InvalidArgument,
                        "audio mixer: the routing has a cycle, which would never finish mixing");
        }
    }
    return ok();
}

// --- The cue asset -------------------------------------------------------------------------------

Status parse_cue_number(std::string_view key, std::string_view value, Cue& cue) noexcept {
    f32 number = 0.0F;
    if (!parse_float(value, number)) {
        return fail(ErrorCode::InvalidArgument, "audio cue: a number is malformed");
    }
    if (key == "volume" && number >= 0.0F && number <= 4.0F) {
        cue.volume = number;
    } else if (key == "pitch" && number >= 0.125F && number <= 8.0F) {
        cue.pitch = number;
    } else if (key == "volume_variation" && number >= 0.0F && number <= 1.0F) {
        cue.volume_variation = number;
    } else if (key == "pitch_variation" && number >= 0.0F && number <= 1.0F) {
        cue.pitch_variation = number;
    } else {
        return fail(ErrorCode::InvalidArgument, "audio cue: a value is outside its range");
    }
    return ok();
}

Status parse_cue_line(std::string_view line, Cue& cue) noexcept {
    const usize space = line.find(' ');
    if (space == std::string_view::npos || space + 1 >= line.size()) {
        return fail(ErrorCode::InvalidArgument, "audio cue: a line is `<key> <value>`");
    }
    const std::string_view key = line.substr(0, space);
    const std::string_view value = line.substr(space + 1);
    if (key == "clip") {
        cue.clip = std::string(value);
        return ok();
    }
    if (key == "bus") {
        if (!valid_name(value)) {
            return fail(ErrorCode::InvalidArgument, "audio cue: the bus name is invalid");
        }
        cue.bus = std::string(value);
        return ok();
    }
    if (key == "looping") {
        return parse_flag(value, cue.looping)
                   ? ok()
                   : fail(ErrorCode::InvalidArgument, "audio cue: looping is 0 or 1");
    }
    return parse_cue_number(key, value, cue);
}

/// A tone clip: `tone:<hertz>:<seconds>`.
bool parse_tone(std::string_view clip, f32& hertz, f32& seconds) noexcept {
    if (!clip.starts_with("tone:")) {
        return false;
    }
    const std::string_view rest = clip.substr(5);
    const usize colon = rest.find(':');
    return colon != std::string_view::npos && parse_float(rest.substr(0, colon), hertz) &&
           parse_float(rest.substr(colon + 1), seconds) && hertz >= 20.0F && hertz <= 20000.0F &&
           seconds >= 0.01F && seconds <= 10.0F;
}

// --- WAV -----------------------------------------------------------------------------------------

u32 le32(std::string_view bytes, usize at) noexcept {
    u32 value = 0;
    for (usize byte = 0; byte < 4; ++byte) {
        value |= static_cast<u32>(static_cast<u8>(bytes[at + byte])) << (byte * 8);
    }
    return value;
}

u16 le16(std::string_view bytes, usize at) noexcept {
    return static_cast<u16>(static_cast<u8>(bytes[at]) |
                            (static_cast<u16>(static_cast<u8>(bytes[at + 1])) << 8U));
}

struct WavFormat {
    u16 encoding = 0;
    u16 channels = 0;
    u32 rate = 0;
    u16 bits = 0;
};

/// PCM 16-bit or IEEE float 32-bit, mono or stereo, at the server's rate, and no more: decoding is
/// the asset system's job (src/servers/audio/README.md).
Status decode_wav(std::string_view bytes, std::vector<f32>& samples, u32& channels) noexcept {
    if (bytes.size() < 12 || !bytes.starts_with("RIFF") || bytes.substr(8, 4) != "WAVE") {
        return fail(ErrorCode::InvalidArgument, "audio cue: the clip is not a RIFF WAVE file");
    }
    WavFormat format;
    std::string_view data;
    for (usize at = 12; at + 8 <= bytes.size();) {
        const std::string_view id = bytes.substr(at, 4);
        const usize size = le32(bytes, at + 4);
        if (at + 8 + size > bytes.size()) {
            break;
        }
        if (id == "fmt " && size >= 16) {
            format = {le16(bytes, at + 8), le16(bytes, at + 10), le32(bytes, at + 12),
                      le16(bytes, at + 22)};
        } else if (id == "data") {
            data = bytes.substr(at + 8, size);
        }
        at += 8 + size + (size & 1U);
    }
    const bool pcm16 = format.encoding == 1 && format.bits == 16;
    const bool float32 = format.encoding == 3 && format.bits == 32;
    if ((!pcm16 && !float32) || format.channels < 1 || format.channels > 2 ||
        format.rate != kSoundRate || data.empty()) {
        return fail(ErrorCode::InvalidArgument,
                    "audio cue: a WAV clip is 16-bit PCM or 32-bit float, mono or stereo, 48 kHz");
    }
    const usize width = pcm16 ? 2 : 4;
    samples.resize(data.size() / width);
    for (usize index = 0; index < samples.size(); ++index) {
        if (pcm16) {
            samples[index] = static_cast<f32>(static_cast<i16>(le16(data, index * 2))) / 32768.0F;
        } else {
            const u32 bits = le32(data, index * 4);
            std::memcpy(&samples[index], &bits, sizeof(f32));
        }
    }
    channels = format.channels;
    return ok();
}

// --- Scene sources -------------------------------------------------------------------------------

const ser::WorldTypeDecl* source_type(const ser::World& world) noexcept {
    for (const ser::WorldTypeDecl& type : world.types()) {
        if (world.text(type.name) == kAudioSourceComponent) {
            return &type;
        }
    }
    return nullptr;
}

std::string_view text_value(const ser::World& world, const ser::WorldValue& value) noexcept {
    const Span<const u8> bytes = world.blob(value);
    return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

Status read_source_field(const ser::World& world, std::string_view name,
                         const ser::WorldValue& value, EmitterMarker& marker) noexcept {
    using Kind = ser::WorldValueKind;
    if (name == "cue" && value.kind == Kind::Text) {
        marker.cue = std::string(text_value(world, value));
    } else if (name == "min_distance" && value.kind == Kind::Float) {
        marker.min_distance = value.lanes[0];
    } else if (name == "max_distance" && value.kind == Kind::Float) {
        marker.max_distance = value.lanes[0];
    } else if (name == "attenuation" && value.kind == Kind::Text) {
        marker.model = attenuation_model_named(text_value(world, value));
    } else if (name == "autoplay" && value.kind == Kind::Bool) {
        marker.autoplay = value.integer != 0;
    } else if (name == "enabled" && value.kind == Kind::Bool) {
        marker.enabled = value.integer != 0;
    } else if (name == "cue" || name == "min_distance" || name == "max_distance" ||
               name == "attenuation" || name == "autoplay" || name == "enabled") {
        return fail(ErrorCode::InvalidArgument, "audio source: a field has the wrong value kind");
    }
    return ok();
}

Status validate_marker(const EmitterMarker& marker) noexcept {
    if (marker.cue.empty() || !marker.cue.ends_with(".cycue")) {
        return fail(ErrorCode::InvalidArgument, "audio source: the cue is a project .cycue asset");
    }
    if (!(marker.min_distance > 0.0F) || !(marker.max_distance > marker.min_distance) ||
        !std::isfinite(marker.max_distance)) {
        return fail(ErrorCode::InvalidArgument,
                    "audio source: distances need 0 < min_distance < max_distance");
    }
    if (marker.model == audio::AttenuationModel::Count ||
        marker.model == audio::AttenuationModel::Custom) {
        return fail(ErrorCode::InvalidArgument,
                    "audio source: attenuation is inverse, inverse-square, linear or logarithmic");
    }
    return ok();
}

bool skipped_directory(const std::filesystem::path& path) noexcept {
    const std::string name = path.filename().string();
    return name.empty() || name.front() == '.' || name == "build";
}

}  // namespace

// --- Files ---------------------------------------------------------------------------------------

bool inside_project(std::string_view reference) noexcept {
    const std::filesystem::path relative(reference);
    return !reference.empty() && !relative.is_absolute() &&
           reference.find_first_of("\\:") == std::string_view::npos &&
           std::ranges::all_of(relative, [](const std::filesystem::path& part) {
               return part != "." && part != "..";
           });
}

Expected<std::string, Error> read_sound_file(const std::string& project,
                                             std::string_view reference) noexcept {
    if (!inside_project(reference)) {
        return fail(ErrorCode::InvalidArgument, "audio asset path must stay inside the project");
    }
    std::ifstream input(std::filesystem::path(project) / std::filesystem::path(reference),
                        std::ios::binary);
    if (!input.is_open()) {
        return fail(ErrorCode::NotFound, "audio asset could not be opened");
    }
    std::ostringstream buffer;
    buffer << input.rdbuf();
    if (input.bad()) {
        return fail(ErrorCode::Io, "audio asset could not be read");
    }
    return buffer.str();
}

std::string_view sound_stem(std::string_view reference) noexcept {
    const usize slash = reference.rfind('/');
    std::string_view file =
        slash == std::string_view::npos ? reference : reference.substr(slash + 1);
    const usize dot = file.rfind('.');
    return dot == std::string_view::npos ? file : file.substr(0, dot);
}

// --- Vocabulary ----------------------------------------------------------------------------------

audio::EffectKind effect_kind_named(std::string_view name) noexcept {
    for (const audio::EffectKind kind : kEffectKinds) {
        if (name == audio::effect_kind_name(kind)) {
            return kind;
        }
    }
    return audio::EffectKind::Count;
}

audio::AttenuationModel attenuation_model_named(std::string_view name) noexcept {
    for (const audio::AttenuationModel model : kSourceModels) {
        if (name == audio::attenuation_model_name(model)) {
            return model;
        }
    }
    return audio::AttenuationModel::Count;
}

Expected<Mixer, Error> parse_mixer(std::string_view text) noexcept {
    const std::vector<std::string_view> lines = lines_of(text);
    if (lines.empty() || lines.front() != "cymixer 1") {
        return make_unexpected(refuse("audio mixer: expected `cymixer 1`"));
    }
    Mixer mixer;
    for (usize index = 1; index < lines.size(); ++index) {
        if (Status parsed = parse_mixer_line(lines[index], mixer); !parsed) {
            return make_unexpected(parsed.error());
        }
    }
    if (mixer.buses.size() > kMaxBuses) {
        return make_unexpected(refuse("audio mixer: at most 32 buses"));
    }
    if (Status routed = check_routes(mixer); !routed) {
        return make_unexpected(routed.error());
    }
    if (Status acyclic = check_acyclic(mixer); !acyclic) {
        return make_unexpected(acyclic.error());
    }
    return mixer;
}

Expected<Cue, Error> parse_cue(std::string_view text) noexcept {
    const std::vector<std::string_view> lines = lines_of(text);
    if (lines.empty() || lines.front() != "cycue 1") {
        return make_unexpected(refuse("audio cue: expected `cycue 1`"));
    }
    Cue cue;
    for (usize index = 1; index < lines.size(); ++index) {
        if (Status parsed = parse_cue_line(lines[index], cue); !parsed) {
            return make_unexpected(parsed.error());
        }
    }
    f32 hertz = 0.0F;
    f32 seconds = 0.0F;
    const bool tone = parse_tone(cue.clip, hertz, seconds);
    if (!tone && !(cue.clip.ends_with(".wav") && inside_project(cue.clip))) {
        return make_unexpected(
            refuse("audio cue: the clip is `tone:<hertz>:<seconds>` or a project .wav file"));
    }
    cue.synthesised = tone;
    return cue;
}

namespace {

Expected<EmitterMarker, Error> read_emitter(const ser::World& world, const ser::WorldTypeDecl& type,
                                            const ser::WorldNode& node,
                                            const ser::WorldComponent& component) noexcept {
    EmitterMarker marker;
    marker.identity = node.identity;
    for (const ser::WorldField& field : component.fields()) {
        const ser::WorldFieldDecl* declared = type.find(field.file_field);
        if (declared == nullptr) {
            return make_unexpected(refuse("audio source: an undeclared field"));
        }
        if (Status read = read_source_field(world, world.text(declared->name), field.value, marker);
            !read) {
            return make_unexpected(read.error());
        }
    }
    if (Status valid = validate_marker(marker); !valid) {
        return make_unexpected(valid.error());
    }
    Transform placement;
    if (!ser::world_transform_of(world, node, placement)) {
        return make_unexpected(refuse("audio source: the entity has no Transform"));
    }
    marker.position = placement.translation;
    marker.name = std::string(world.text(node.name));
    return marker;
}

}  // namespace

Expected<std::vector<EmitterMarker>, Error> read_emitters(const ser::World& world,
                                                          std::string* refused) noexcept {
    std::vector<EmitterMarker> markers;
    const ser::WorldTypeDecl* type = source_type(world);
    if (type == nullptr) {
        return markers;
    }
    for (const ser::WorldNode& node : world.nodes()) {
        const ser::WorldComponent* component = node.live ? node.find(type->file_type) : nullptr;
        if (component == nullptr) {
            continue;
        }
        Expected<EmitterMarker, Error> marker = read_emitter(world, *type, node, *component);
        if (!marker) {
            if (refused != nullptr) {
                *refused = std::string(world.text(node.name));
            }
            return make_unexpected(marker.error());
        }
        markers.push_back(std::move(*marker));
    }
    return markers;
}

std::vector<std::string> project_cues(const std::string& project) noexcept {
    std::vector<std::string> found;
    std::error_code error;
    const std::filesystem::path root(project);
    for (auto entry = std::filesystem::recursive_directory_iterator(root, error);
         !error && entry != std::filesystem::recursive_directory_iterator();
         entry.increment(error)) {
        if (entry->is_directory() && skipped_directory(entry->path())) {
            entry.disable_recursion_pending();
        } else if (entry->path().extension() == ".cycue") {
            found.push_back(entry->path().lexically_relative(root).generic_string());
        }
    }
    std::ranges::sort(found);
    return found;
}

// --- Clips ---------------------------------------------------------------------------------------

Status render_clip(const std::string& project, const Cue& cue, std::vector<f32>& samples,
                   u32& channels) noexcept {
    f32 hertz = 0.0F;
    f32 seconds = 0.0F;
    if (parse_tone(cue.clip, hertz, seconds)) {
        const auto frames = static_cast<usize>(seconds * static_cast<f32>(kSoundRate));
        const usize ramp = std::min<usize>(frames / 2, kSoundRate / 200);
        samples.resize(frames);
        for (usize frame = 0; frame < frames; ++frame) {
            const f32 edge = static_cast<f32>(std::min({frame, frames - 1 - frame, ramp})) /
                             static_cast<f32>(std::max<usize>(ramp, 1));
            const f32 phase = 2.0F * std::numbers::pi_v<f32> * hertz * static_cast<f32>(frame) /
                              static_cast<f32>(kSoundRate);
            samples[frame] = 0.5F * std::sin(phase) * std::min(edge, 1.0F);
        }
        channels = kToneChannels;
        return ok();
    }
    const Expected<std::string, Error> bytes = read_sound_file(project, cue.clip);
    if (!bytes) {
        return make_unexpected(bytes.error());
    }
    return decode_wav(*bytes, samples, channels);
}

}  // namespace cy::game_backend
