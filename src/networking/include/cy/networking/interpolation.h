// SPDX-License-Identifier: MIT
#pragma once
// Interpolation of remote entities, and the client's estimate of the server's clock. Issue #82.
//
// ================================================================================================
// WHAT A CLIENT DRAWS OF SOMEONE ELSE IS THE PAST, ON PURPOSE
// ================================================================================================
//
// A remote player's state arrives a half round trip late, in bursts and with holes: snapshots are
// unreliable and the network jitters. Drawn as it arrives, the player stutters and snaps. Drawn a
// fixed DELAY behind the server — the newest server tick the client has heard of, less a few
// snapshot intervals — there are almost always two received snapshots either side of the moment
// drawn, and the player moves between them as smoothly as the server moved. The delay is the
// price, and it is configurable (`InterpolationConfig::delay_ticks`).
//
// `SnapshotInterpolator` keeps the frames it received — one per applied snapshot, every remote
// entity's channels in it — and `sample()` answers for a moment: the two frames bracketing it, the
// weight between them, and each entity's channels blended. That bracket (`InterpolationView`) is
// also what lag compensation needs: the shooter's screen showed the remote players blended between
// frames `from` and `to` with weight `alpha`, so the server can rewind to exactly that.
//
// ================================================================================================
// THE SERVER'S CLOCK, ESTIMATED
// ================================================================================================
//
// `ServerClock` turns "snapshot for tick T arrived at local time t" into "the server's tick, as
// heard here, is now this". It keeps the FRESHEST offset it has seen: a snapshot that arrives
// early pulls the estimate forward at once, and one that arrives late pulls it back only slowly,
// so jitter delays the picture by a little rather than shaking it.

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/memory/array.h>
#include <cy/networking/authority.h>

namespace cy::net {

/// The client's estimate of the server's tick.
class ServerClock {
public:
    /// `tick_us` is the server's fixed step in microseconds.
    explicit ServerClock(u64 tick_us = 16'667) noexcept;

    void set_tick_us(u64 tick_us) noexcept;
    /// A snapshot for `server_tick` arrived at `now_us`.
    void observe(u64 server_tick, u64 now_us) noexcept;
    /// The server's tick as heard here at `now_us`, fractional. Zero before the first snapshot.
    [[nodiscard]] f64 heard_tick(u64 now_us) const noexcept;
    [[nodiscard]] bool synchronised() const noexcept { return observed_ != 0; }
    [[nodiscard]] u64 tick_us() const noexcept { return tick_us_; }
    [[nodiscard]] u64 newest_tick() const noexcept { return newest_tick_; }

private:
    u64 tick_us_;
    /// Server time minus local time, microseconds, smoothed as the header says.
    f64 offset_us_ = 0.0;
    u64 newest_tick_ = 0;
    u64 observed_ = 0;
};

/// How far behind the server a client draws remote entities, and how far past the newest frame it
/// may guess.
struct InterpolationConfig {
    /// Ticks behind the server tick heard. Three snapshot intervals at 30 Hz is 100 ms.
    f64 delay_ticks = 6.0;
    /// Frames kept.
    u32 capacity = 64;
    /// Past the newest frame an entity is carried forward along its last motion for at most this
    /// many ticks, then held: a long hole is a pause, not a flight.
    f64 max_extrapolation_ticks = 4.0;
};

/// The channels one entity carries in a frame. Angles are blended the short way round.
inline constexpr u32 kMaxInterpolatedChannels = 8;

/// One entity's channels in one frame.
struct InterpolatedEntity {
    NetworkId id;
    f32 channels[kMaxInterpolatedChannels] = {};
};

/// Which two frames a moment fell between, and where.
struct InterpolationView {
    u64 from_tick = 0;
    u64 to_tick = 0;
    /// The weight of `to`, in 1/65536ths. 0 is exactly `from`.
    u32 alpha_q16 = 0;
    /// The moment was past the newest frame (carried forward) or before the oldest (held).
    bool extrapolated = false;
    bool valid = false;
};

/// The frames a client received, and the blend between them.
class SnapshotInterpolator {
public:
    /// `angle_mask` bit `c` marks channel `c` an angle in radians. `snap_mask` marks channels
    /// that count discontinuities — a teleport counter: when one differs between the two frames
    /// of a blend, the later frame is taken whole rather than blended through the jump.
    SnapshotInterpolator(Allocator& allocator, u32 channel_count, u32 angle_mask,
                         const InterpolationConfig& config = {}, u32 snap_mask = 0) noexcept;

    SnapshotInterpolator(const SnapshotInterpolator&) = delete;
    SnapshotInterpolator& operator=(const SnapshotInterpolator&) = delete;

    /// Begin the frame for `tick`. A tick at or before the newest frame is refused (a stale
    /// snapshot); frames beyond `capacity` drop the oldest.
    [[nodiscard]] Status begin_frame(u64 tick) noexcept;
    /// One entity's channels in the frame begun last.
    [[nodiscard]] Status add(NetworkId id, const f32* channels) noexcept;
    /// Forget every frame: a teleport of the world, a rejoin.
    void clear() noexcept;

    /// The bracket for `moment` (a fractional server tick).
    [[nodiscard]] InterpolationView view_at(f64 moment) const noexcept;
    /// `id`'s channels at `view`, written to `out`. False when no frame of the view holds it.
    [[nodiscard]] bool sample(const InterpolationView& view, NetworkId id, f32* out) const noexcept;
    /// `id`'s channels in the frame for `tick`, or null.
    [[nodiscard]] const f32* channels_at(u64 tick, NetworkId id) const noexcept;

    [[nodiscard]] u32 frames() const noexcept { return static_cast<u32>(frames_.size()); }
    [[nodiscard]] u64 newest_tick() const noexcept;
    [[nodiscard]] u64 oldest_tick() const noexcept;
    [[nodiscard]] const InterpolationConfig& config() const noexcept { return config_; }
    [[nodiscard]] u32 channel_count() const noexcept { return channel_count_; }

private:
    struct Frame {
        u64 tick = 0;
        u32 first = 0;
        u32 count = 0;
    };

    [[nodiscard]] const InterpolatedEntity* find(const Frame& frame, NetworkId id) const noexcept;
    void drop_oldest() noexcept;

    Array<Frame> frames_;
    Array<InterpolatedEntity> entities_;
    InterpolationConfig config_;
    u32 channel_count_;
    u32 angle_mask_;
    u32 snap_mask_;
};

/// `a` to `b` by `t`, the short way round for an angle.
[[nodiscard]] f32 blend_channel(f32 a, f32 b, f32 t, bool angle) noexcept;

}  // namespace cy::net
