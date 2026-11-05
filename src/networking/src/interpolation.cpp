// SPDX-License-Identifier: MIT
// ServerClock and SnapshotInterpolator — see interpolation.h.

#include <cy/networking/interpolation.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <numbers>

namespace cy::net {

namespace {

constexpr f64 kPi = std::numbers::pi;
/// How much of an earlier-than-expected arrival is taken at once, and how much of a later one.
constexpr f64 kForwardGain = 0.25;
constexpr f64 kBackwardGain = 0.01;
/// The most one snapshot moves the estimate, in ticks.
constexpr f64 kMaxSlewTicks = 0.1;
constexpr f64 kQ16 = 65536.0;

[[nodiscard]] f32 wrap(f32 angle) noexcept {
    auto wrapped = static_cast<f64>(angle);
    while (wrapped > kPi) {
        wrapped -= 2.0 * kPi;
    }
    while (wrapped < -kPi) {
        wrapped += 2.0 * kPi;
    }
    return static_cast<f32>(wrapped);
}

}  // namespace

f32 blend_channel(f32 a, f32 b, f32 t, bool angle) noexcept {
    if (!angle) {
        return a + ((b - a) * t);
    }
    return a + (wrap(b - a) * t);
}

// --- ServerClock ---------------------------------------------------------------------------------

ServerClock::ServerClock(u64 tick_us) noexcept : tick_us_(tick_us == 0 ? 1 : tick_us) {}

void ServerClock::set_tick_us(u64 tick_us) noexcept {
    tick_us_ = tick_us == 0 ? 1 : tick_us;
}

void ServerClock::observe(u64 server_tick, u64 now_us) noexcept {
    const f64 measured =
        (static_cast<f64>(server_tick) * static_cast<f64>(tick_us_)) - static_cast<f64>(now_us);
    newest_tick_ = std::max(newest_tick_, server_tick);
    if (observed_++ == 0) {
        offset_us_ = measured;
        return;
    }
    // THE FRESHEST OFFSET WINS, slowly losing to the rest: a snapshot that jitter delayed says
    // little about where the server is, one that came early says a lot. And the estimate SLEWS — a
    // tenth of a tick at most per snapshot — so the moment a client draws never jumps: a remote
    // player drawn from a clock that leapt would leap with it.
    const f64 gain = measured > offset_us_ ? kForwardGain : kBackwardGain;
    const f64 limit = static_cast<f64>(tick_us_) * kMaxSlewTicks;
    offset_us_ += std::clamp((measured - offset_us_) * gain, -limit, limit);
}

f64 ServerClock::heard_tick(u64 now_us) const noexcept {
    if (observed_ == 0) {
        return 0.0;
    }
    const f64 server_us = static_cast<f64>(now_us) + offset_us_;
    return server_us <= 0.0 ? 0.0 : server_us / static_cast<f64>(tick_us_);
}

// --- SnapshotInterpolator ------------------------------------------------------------------------

SnapshotInterpolator::SnapshotInterpolator(Allocator& allocator, u32 channel_count, u32 angle_mask,
                                           const InterpolationConfig& config,
                                           u32 snap_mask) noexcept
    : frames_(allocator),
      entities_(allocator),
      config_(config),
      channel_count_(std::min(channel_count, kMaxInterpolatedChannels)),
      angle_mask_(angle_mask),
      snap_mask_(snap_mask) {
    config_.capacity = std::max<u32>(config_.capacity, 2U);
}

u64 SnapshotInterpolator::newest_tick() const noexcept {
    return frames_.empty() ? 0 : frames_[frames_.size() - 1].tick;
}

u64 SnapshotInterpolator::oldest_tick() const noexcept {
    return frames_.empty() ? 0 : frames_[0].tick;
}

void SnapshotInterpolator::drop_oldest() noexcept {
    const u32 count = frames_[0].count;
    for (usize index = count; index < entities_.size(); ++index) {
        entities_[index - count] = entities_[index];
    }
    (void)entities_.resize(entities_.size() - count);
    for (usize index = 1; index < frames_.size(); ++index) {
        frames_[index].first -= count;
        frames_[index - 1] = frames_[index];
    }
    frames_.pop_back();
}

Status SnapshotInterpolator::begin_frame(u64 tick) noexcept {
    if (!frames_.empty() && tick <= newest_tick()) {
        return fail(ErrorCode::OutOfRange,
                    "networking: a frame at or before the newest would rewrite the past");
    }
    while (frames_.size() >= config_.capacity) {
        drop_oldest();
    }
    Frame frame;
    frame.tick = tick;
    frame.first = static_cast<u32>(entities_.size());
    return frames_.push_back(frame);
}

Status SnapshotInterpolator::add(NetworkId id, const f32* channels) noexcept {
    if (frames_.empty() || channels == nullptr) {
        return fail(ErrorCode::InvalidArgument, "networking: an entity needs a frame and channels");
    }
    InterpolatedEntity entity;
    entity.id = id;
    std::memcpy(entity.channels, channels, sizeof(f32) * channel_count_);
    if (Status pushed = entities_.push_back(entity); !pushed) {
        return pushed;
    }
    ++frames_[frames_.size() - 1].count;
    return ok();
}

void SnapshotInterpolator::clear() noexcept {
    frames_.clear();
    entities_.clear();
}

InterpolationView SnapshotInterpolator::view_at(f64 moment) const noexcept {
    InterpolationView view;
    if (frames_.empty()) {
        return view;
    }
    view.valid = true;
    const usize last = frames_.size() - 1;
    if (moment <= static_cast<f64>(frames_[0].tick) || last == 0) {
        // Before anything received, or only one frame: held.
        const Frame& held =
            moment <= static_cast<f64>(frames_[0].tick) ? frames_[0] : frames_[last];
        view.from_tick = held.tick;
        view.to_tick = held.tick;
        view.extrapolated = moment != static_cast<f64>(held.tick);
        return view;
    }
    usize from = last - 1;
    if (moment < static_cast<f64>(frames_[last].tick)) {
        for (usize index = 0; index < last; ++index) {
            if (moment < static_cast<f64>(frames_[index + 1].tick)) {
                from = index;
                break;
            }
        }
    }
    const f64 a = static_cast<f64>(frames_[from].tick);
    const f64 b = static_cast<f64>(frames_[from + 1].tick);
    // Past the newest frame: carried forward along the last interval, for a bounded time.
    const f64 limit = static_cast<f64>(frames_[last].tick) + config_.max_extrapolation_ticks;
    const f64 at = std::min(moment, limit);
    view.extrapolated = moment > static_cast<f64>(frames_[last].tick);
    view.from_tick = frames_[from].tick;
    view.to_tick = frames_[from + 1].tick;
    view.alpha_q16 = static_cast<u32>(std::llround(((at - a) / (b - a)) * kQ16));
    return view;
}

const InterpolatedEntity* SnapshotInterpolator::find(const Frame& frame,
                                                     NetworkId id) const noexcept {
    for (u32 index = 0; index < frame.count; ++index) {
        if (entities_[frame.first + index].id == id) {
            return &entities_[frame.first + index];
        }
    }
    return nullptr;
}

const f32* SnapshotInterpolator::channels_at(u64 tick, NetworkId id) const noexcept {
    for (const Frame& frame : frames_) {
        if (frame.tick == tick) {
            const InterpolatedEntity* entity = find(frame, id);
            return entity == nullptr ? nullptr : entity->channels;
        }
    }
    return nullptr;
}

bool SnapshotInterpolator::sample(const InterpolationView& view, NetworkId id,
                                  f32* out) const noexcept {
    if (!view.valid || out == nullptr) {
        return false;
    }
    const f32* a = channels_at(view.from_tick, id);
    const f32* b = channels_at(view.to_tick, id);
    if (a == nullptr && b == nullptr) {
        return false;
    }
    bool jumped = false;
    for (u32 channel = 0; a != nullptr && b != nullptr && channel < channel_count_; ++channel) {
        jumped = jumped || (((snap_mask_ >> channel) & 1U) != 0U && a[channel] != b[channel]);
    }
    if (a == nullptr || b == nullptr || jumped) {
        std::memcpy(out, b == nullptr ? a : b, sizeof(f32) * channel_count_);
        return true;
    }
    const auto t = static_cast<f32>(static_cast<f64>(view.alpha_q16) / kQ16);
    for (u32 channel = 0; channel < channel_count_; ++channel) {
        out[channel] =
            blend_channel(a[channel], b[channel], t, ((angle_mask_ >> channel) & 1U) != 0U);
    }
    return true;
}

}  // namespace cy::net
