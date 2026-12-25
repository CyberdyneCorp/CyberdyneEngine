// SPDX-License-Identifier: MIT
// The engine half of the editor's audio tools. See cy/editor/audio_authoring.h.

#include <cy/editor/audio_authoring.h>

#include <cy/core/math/quat.h>

#include <array>
#include <cstring>
#include <utility>

namespace cy::editor {
namespace {

// --- Encoding ------------------------------------------------------------------------------------

Status put_u8(Array<u8>& out, u8 value) noexcept {
    return out.push_back(value);
}

Status put_u32(Array<u8>& out, u32 value) noexcept {
    for (usize byte = 0; byte < 4; ++byte) {
        if (Status pushed = out.push_back(static_cast<u8>((value >> (byte * 8)) & 0xFFU));
            !pushed) {
            return pushed;
        }
    }
    return ok();
}

Status put_f32(Array<u8>& out, f32 value) noexcept {
    u32 bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    return put_u32(out, bits);
}

Status put_text(Array<u8>& out, std::string_view value) noexcept {
    if (Status length = put_u32(out, static_cast<u32>(value.size())); !length) {
        return length;
    }
    return out.append({reinterpret_cast<const u8*>(value.data()), value.size()});
}

/// Collect several writes and report the first failure, so an encoder reads as a list of fields.
class Encoder {
public:
    explicit Encoder(Array<u8>& out) noexcept : out_(out) {}
    Encoder& u8v(u8 value) noexcept { return keep(put_u8(out_, value)); }
    Encoder& flag(bool value) noexcept { return keep(put_u8(out_, value ? 1U : 0U)); }
    Encoder& u32v(u32 value) noexcept { return keep(put_u32(out_, value)); }
    Encoder& count(usize value) noexcept { return keep(put_u32(out_, static_cast<u32>(value))); }
    Encoder& f32v(f32 value) noexcept { return keep(put_f32(out_, value)); }
    Encoder& text(std::string_view value) noexcept { return keep(put_text(out_, value)); }
    [[nodiscard]] Status status() const noexcept { return status_; }

private:
    Encoder& keep(Status status) noexcept {
        if (status_ && !status) {
            status_ = std::move(status);
        }
        return *this;
    }
    Array<u8>& out_;
    Status status_ = ok();
};

struct EffectVocabulary {
    audio::EffectKind kind;
    const char* label_a;
    const char* label_b;
    f32 default_a;
    f32 default_b;
};

constexpr std::array<EffectVocabulary, 4> kEffects = {{
    {audio::EffectKind::Gain, "gain", "", 1.0F, 0.0F},
    {audio::EffectKind::LowPass, "", "coefficient", 0.0F, 0.5F},
    {audio::EffectKind::HighPass, "", "coefficient", 0.0F, 0.5F},
    {audio::EffectKind::Limiter, "ceiling", "", 1.0F, 0.0F},
}};

constexpr std::array<audio::AttenuationModel, 4> kModels = {
    audio::AttenuationModel::Inverse, audio::AttenuationModel::InverseSquare,
    audio::AttenuationModel::Linear, audio::AttenuationModel::Logarithmic};

}  // namespace

AudioAuthoring::~AudioAuthoring() = default;

void AudioAuthoring::settle_others() noexcept {
    settle(preview_voices_);
    if (preview_voices_.empty()) {
        preview_report_.playing = false;
    }
}

Status AudioAuthoring::preview(std::string_view name, const PreviewPlacement& placement) noexcept {
    if (!initialized()) {
        return fail(ErrorCode::Unavailable, "the editor audio server is not initialized");
    }
    const LoadedCue* cue = find_cue(name);
    if (cue == nullptr) {
        return fail(ErrorCode::NotFound, "audio preview: that cue is not loaded");
    }
    stop_preview();
    if (placement.spatial) {
        set_listener(placement.listener, placement.listener_forward);
    }
    const Expected<ActiveVoice, Error> voice = start_voice(*cue,
                                                           {.spatial = placement.spatial,
                                                            .position = placement.position,
                                                            .min_distance = placement.min_distance,
                                                            .max_distance = placement.max_distance,
                                                            .model = placement.model},
                                                           false);
    if (!voice) {
        return make_unexpected(voice.error());
    }
    preview_voices_.push_back(*voice);

    PreviewReport report;
    report.present = true;
    report.cue = cue->name;
    report.playing = server().playing(voice->voice);
    if (placement.spatial) {
        audio::Attenuation attenuation;
        attenuation.model = placement.model;
        attenuation.reference_distance = placement.min_distance;
        attenuation.max_distance = placement.max_distance;
        const Vec3 to_source = placement.position - placement.listener;
        report.distance = length(to_source);
        report.gain = audio::attenuation_gain(attenuation, report.distance);
        const audio::Listener* listener = server().primary_listener();
        const Quat rotation = listener != nullptr ? listener->transform.rotation : Quat::identity();
        const audio::PanGains pan = audio::pan_stereo(inverse(rotation) * to_source);
        report.left = pan.left;
        report.right = pan.right;
    }
    preview_report_ = std::move(report);
    return ok();
}

void AudioAuthoring::stop_preview() noexcept {
    for (const ActiveVoice& active : preview_voices_) {
        (void)server().stop(active.voice);
    }
    preview_voices_.clear();
    preview_report_.playing = false;
}

Status AudioAuthoring::encode_state(Array<u8>& out) const noexcept {
    const std::vector<std::string>& names = bus_names();
    const std::vector<audio::BusHandle>& handles = bus_handles();
    const audio::BusGraph& graph = server().buses();
    const audio::AudioStatistics& statistics = server().statistics();
    Encoder encode(out);
    encode.u32v(1)
        .text(server().backend_name())
        .u32v(kSampleRate)
        .u32v(statistics.active_voices)
        .u32v(statistics.virtual_voices)
        .u32v(statistics.blocks_mixed)
        .flag(playing())
        .count(play_voices())
        .count(names.size());
    for (usize index = 0; index < names.size(); ++index) {
        const audio::BusHandle handle = handles[index];
        const audio::BusDescription* description = graph.description(handle);
        if (description == nullptr) {
            return fail(ErrorCode::Internal, "audio state: a mixer bus is not in the graph");
        }
        std::string_view output;
        for (usize other = 0; other < handles.size(); ++other) {
            if (handles[other] == description->output) {
                output = names[other];
            }
        }
        const u32 level_index = graph.index_of(handle);
        const audio::BusLevel level = level_index < server().bus_levels().size()
                                          ? server().bus_levels()[level_index]
                                          : audio::BusLevel{};
        encode.text(names[index])
            .text(output)
            .f32v(description->volume)
            .flag(description->mute)
            .flag(description->solo)
            .flag(description->bypass)
            .flag(graph.audible(handle))
            .count(graph.sends(handle).size());
        for (const audio::BusSend& send : graph.sends(handle)) {
            std::string_view target;
            for (usize other = 0; other < handles.size(); ++other) {
                if (handles[other] == send.target) {
                    target = names[other];
                }
            }
            encode.text(target).f32v(send.level);
        }
        encode.count(graph.effects(handle).size());
        for (const audio::BusEffect& effect : graph.effects(handle)) {
            encode.text(audio::effect_kind_name(effect.kind))
                .f32v(effect.parameter_a)
                .f32v(effect.parameter_b)
                .flag(effect.bypass);
        }
        encode.f32v(level.peak).f32v(level.rms);
    }
    encode.count(loaded_cues().size());
    for (const std::unique_ptr<LoadedCue>& cue : loaded_cues()) {
        encode.text(cue->name);
    }
    encode.flag(preview_report_.present);
    if (preview_report_.present) {
        encode.text(preview_report_.cue)
            .flag(preview_report_.playing)
            .f32v(preview_report_.distance)
            .f32v(preview_report_.gain)
            .f32v(preview_report_.left)
            .f32v(preview_report_.right);
    }
    return encode.status();
}

Status AudioAuthoring::encode_capabilities(Array<u8>& out) const noexcept {
    Encoder encode(out);
    encode.u32v(1)
        .text(server().backend_name())
        .u32v(kSampleRate)
        .u32v(static_cast<u32>(game_backend::kMaxBuses))
        .u32v(audio::BusGraph::kMaxSends)
        .u32v(audio::BusGraph::kMaxEffects)
        .count(kEffects.size());
    for (const EffectVocabulary& effect : kEffects) {
        encode.text(audio::effect_kind_name(effect.kind))
            .text(effect.label_a)
            .text(effect.label_b)
            .f32v(effect.default_a)
            .f32v(effect.default_b);
    }
    encode.count(kModels.size());
    for (const audio::AttenuationModel model : kModels) {
        encode.text(audio::attenuation_model_name(model));
    }
    return encode.status();
}

}  // namespace cy::editor
