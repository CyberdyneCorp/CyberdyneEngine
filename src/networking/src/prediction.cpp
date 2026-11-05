#include <cy/networking/prediction.h>

#include <algorithm>
#include <cmath>

namespace cy::net {

// --- InputBuffer ---------------------------------------------------------------------------------

Status InputBuffer::retain(const replay::LogRecord& record) noexcept {
    if (record.kind != replay::RecordKind::Command) {
        return fail(
            ErrorCode::InvalidArgument,
            "networking: an input buffer holds commands; a hash or an external result in it "
            "would be re-simulated as intent");
    }
    if (record.tick <= acknowledged_ && acknowledged_ != 0) {
        return fail(ErrorCode::OutOfRange,
                    "networking: that tick has already been acknowledged; retaining it would "
                    "replay an input the authority has already applied");
    }
    return records_.push_back(record);
}

u32 InputBuffer::acknowledge(u64 tick) noexcept {
    acknowledged_ = std::max(tick, acknowledged_);
    u32 dropped = 0;
    usize index = 0;
    while (index < records_.size()) {
        if (records_[index].tick > tick) {
            ++index;
            continue;
        }
        // Order-preserving removal: the buffer is replayed in recorded order, and
        // `replay-and-rollback` requires re-simulation to be "identical in path to normal
        // simulation", which a reordered input list would not be.
        for (usize slot = index + 1; slot < records_.size(); ++slot) {
            records_[slot - 1] = records_[slot];
        }
        records_.pop_back();
        ++dropped;
    }
    return dropped;
}

Status InputBuffer::replay_range(u64 from_tick, u64 to_tick,
                                 Array<replay::LogRecord>& out) const noexcept {
    if (to_tick < from_tick) {
        return fail(ErrorCode::InvalidArgument, "networking: a replay range ends before it begins");
    }
    for (const auto& record : records_) {
        if (record.tick < from_tick || record.tick > to_tick) {
            continue;
        }
        if (Status pushed = out.push_back(record); !pushed) {
            return pushed;
        }
    }
    return ok();
}

u64 InputBuffer::oldest_tick() const noexcept {
    return records_.empty() ? 0 : records_[0].tick;
}

u64 InputBuffer::newest_tick() const noexcept {
    return records_.empty() ? 0 : records_[records_.size() - 1].tick;
}

void InputBuffer::clear() noexcept {
    records_.clear();
    acknowledged_ = 0;
}

// --- PredictionLedger ----------------------------------------------------------------------------

const char* reconciliation_verdict_name(ReconciliationVerdict verdict) noexcept {
    switch (verdict) {
        case ReconciliationVerdict::Matched:
            return "Matched";
        case ReconciliationVerdict::Correct:
            return "Correct";
        case ReconciliationVerdict::Resynchronise:
            return "Resynchronise";
        case ReconciliationVerdict::NotPredicted:
            return "NotPredicted";
    }
    return "unknown";
}

Status PredictionLedger::predict(u64 tick, u64 state_hash) noexcept {
    newest_ = std::max(tick, newest_);
    for (auto& entry : predicted_) {
        if (entry.tick == tick) {
            entry.state_hash = state_hash;
            return ok();
        }
    }
    if (Status pushed = predicted_.push_back(PredictedTick{tick, state_hash}); !pushed) {
        return pushed;
    }
    // Evict what has fallen outside the window. The eviction is here rather than in a separate call
    // because a window that is only trimmed when someone remembers is not a bound.
    const u64 oldest = newest_ > policy_.window_ticks ? newest_ - policy_.window_ticks : 0;
    usize index = 0;
    while (index < predicted_.size()) {
        if (predicted_[index].tick + 1 <= oldest) {
            predicted_.remove_unordered(index);
            continue;
        }
        ++index;
    }
    return ok();
}

ReconciliationVerdict PredictionLedger::compare(u64 tick, u64 authoritative_hash,
                                                u64 magnitude) noexcept {
    ++report_.compared;
    const u64 oldest = newest_ > policy_.window_ticks ? newest_ - policy_.window_ticks : 0;
    if (newest_ != 0 && tick < oldest) {
        ++report_.resynchronised;
        return ReconciliationVerdict::Resynchronise;
    }
    for (auto& entry : predicted_) {
        if (entry.tick != tick) {
            continue;
        }
        if (entry.state_hash == authoritative_hash || magnitude <= policy_.tolerance) {
            ++report_.matched;
            return ReconciliationVerdict::Matched;
        }
        ++report_.corrected;
        report_.last_corrected_tick = tick;
        report_.largest_error = std::max(magnitude, report_.largest_error);
        return ReconciliationVerdict::Correct;
    }
    ++report_.not_predicted;
    return ReconciliationVerdict::NotPredicted;
}

void PredictionLedger::clear() noexcept {
    predicted_.clear();
    report_ = ReconciliationReport{};
    newest_ = 0;
}

// --- CorrectionSmoother --------------------------------------------------------------------------

void CorrectionSmoother::begin(u64 tick, u32 smoothing_ticks) noexcept {
    began_ = tick;
    ticks_ = smoothing_ticks;
    running_ = smoothing_ticks != 0;
    ++corrections_;
}

bool CorrectionSmoother::active(u64 tick) const noexcept {
    return running_ && tick >= began_ && (tick - began_) < ticks_;
}

u32 CorrectionSmoother::weight_at(u64 tick) const noexcept {
    if (!running_ || ticks_ == 0 || tick <= began_) {
        return running_ && ticks_ != 0 ? 0U : 100U;
    }
    const u64 elapsed = tick - began_;
    if (elapsed >= ticks_) {
        return 100;
    }
    return static_cast<u32>((elapsed * 100ULL) / ticks_);
}

// --- ProxyHistory --------------------------------------------------------------------------------

const char* rewind_refusal_name(RewindRefusal refusal) noexcept {
    switch (refusal) {
        case RewindRefusal::None:
            return "None";
        case RewindRefusal::OutsideWindow:
            return "OutsideWindow";
        case RewindRefusal::ImplausibleForLatency:
            return "ImplausibleForLatency";
        case RewindRefusal::InTheFuture:
            return "InTheFuture";
    }
    return "unknown";
}

ProxyHistory::ProxyHistory(Allocator& allocator, u32 window_ticks) noexcept
    : slots_(allocator), proxies_(allocator), window_(window_ticks == 0 ? 1 : window_ticks) {}

Status ProxyHistory::grow(u32 capacity) noexcept {
    // EVERY SLOT KEEPS ITS OWN PROXIES when a tick brings more than any before it — a player
    // joined. The layout is `window_` blocks of `capacity_`, so a slot written with fewer proxies
    // than the capacity never reaches into its neighbour's block, and growing re-packs each block
    // whole.
    Array<CollisionProxy> grown(proxies_.allocator());
    if (Status sized = grown.resize(static_cast<usize>(window_) * capacity); !sized) {
        return sized;
    }
    for (u32 slot = 0; slot < slots_.size(); ++slot) {
        for (u32 index = 0; index < slots_[slot].count; ++index) {
            grown[(static_cast<usize>(slot) * capacity) + index] =
                proxies_[(static_cast<usize>(slot) * capacity_) + index];
        }
    }
    proxies_ = static_cast<Array<CollisionProxy>&&>(grown);
    capacity_ = capacity;
    return ok();
}

Status ProxyHistory::record(u64 tick, Span<const CollisionProxy> proxies) noexcept {
    if (slots_.empty()) {
        if (Status sized = slots_.resize(window_); !sized) {
            return sized;
        }
    }
    const auto count = static_cast<u32>(proxies.size());
    // The ring grows when a tick carries more proxies than any before it and never after that,
    // which is what keeps a per-tick allocation out of the server's frame.
    if (count > capacity_) {
        if (Status grown = grow(count); !grown) {
            return grown;
        }
    }
    const u32 slot = static_cast<u32>(tick % window_);
    const usize first = static_cast<usize>(slot) * capacity_;
    for (u32 index = 0; index < count; ++index) {
        proxies_[first + index] = proxies[index];
    }
    slots_[slot] = Slot{tick, count, true};
    ++recorded_;
    return ok();
}

RewindRefusal ProxyHistory::admit(u64 tick, u64 now_tick, u32 peer_latency_ticks) const noexcept {
    RewindRefusal refusal = RewindRefusal::None;
    if (tick > now_tick) {
        refusal = RewindRefusal::InTheFuture;
    } else if (now_tick - tick >= window_) {
        refusal = RewindRefusal::OutsideWindow;
    } else if (now_tick - tick > static_cast<u64>(peer_latency_ticks) + 1) {
        // The latency check, and the reason it is a separate refusal: a claim inside the window is
        // still a claim this particular peer could not honestly make. One tick of slack covers the
        // rounding between a measured round trip and a tick count.
        refusal = RewindRefusal::ImplausibleForLatency;
    } else if (slot_proxies(tick) == nullptr) {
        refusal = RewindRefusal::OutsideWindow;
    }
    if (refusal != RewindRefusal::None) {
        ++refusals_;
    }
    return refusal;
}

const CollisionProxy* ProxyHistory::slot_proxies(u64 tick) const noexcept {
    if (slots_.empty()) {
        return nullptr;
    }
    const u32 slot = static_cast<u32>(tick % window_);
    if (!slots_[slot].filled || slots_[slot].tick != tick) {
        return nullptr;
    }
    return proxies_.data() + (static_cast<usize>(slot) * capacity_);
}

RewindRefusal ProxyHistory::rewind(u64 tick, u64 now_tick, u32 peer_latency_ticks,
                                   Array<CollisionProxy>& out) const noexcept {
    if (const RewindRefusal refused = admit(tick, now_tick, peer_latency_ticks);
        refused != RewindRefusal::None) {
        return refused;
    }
    const CollisionProxy* held = slot_proxies(tick);
    const u32 count = slots_[static_cast<u32>(tick % window_)].count;
    for (u32 index = 0; index < count; ++index) {
        if (!out.push_back(held[index])) {
            return RewindRefusal::OutsideWindow;
        }
    }
    return RewindRefusal::None;
}

RewindRefusal ProxyHistory::rewind_between(u64 from, u64 to, u32 alpha_q16, u64 now_tick,
                                           u32 peer_latency_ticks,
                                           Array<CollisionProxy>& out) const noexcept {
    if (to < from) {
        ++refusals_;
        return RewindRefusal::InTheFuture;
    }
    if (const RewindRefusal refused = admit(from, now_tick, peer_latency_ticks);
        refused != RewindRefusal::None) {
        return refused;
    }
    if (to > now_tick || slot_proxies(to) == nullptr) {
        ++refusals_;
        return to > now_tick ? RewindRefusal::InTheFuture : RewindRefusal::OutsideWindow;
    }
    const CollisionProxy* a = slot_proxies(from);
    const CollisionProxy* b = slot_proxies(to);
    const u32 a_count = slots_[static_cast<u32>(from % window_)].count;
    const u32 b_count = slots_[static_cast<u32>(to % window_)].count;
    for (u32 index = 0; index < a_count; ++index) {
        const CollisionProxy* later = nullptr;
        for (u32 other = 0; other < b_count; ++other) {
            if (b[other].id == a[index].id) {
                later = &b[other];
                break;
            }
        }
        const CollisionProxy drawn =
            later == nullptr ? a[index] : blend_proxy(a[index], *later, alpha_q16);
        if (!out.push_back(drawn)) {
            return RewindRefusal::OutsideWindow;
        }
    }
    return RewindRefusal::None;
}

// --- Proxy queries -------------------------------------------------------------------------------

namespace {

[[nodiscard]] i64 blend_axis(i64 a, i64 b, u32 alpha_q16) noexcept {
    // (b - a) * alpha in 128 bits' worth of care: a proxy coordinate is micrometres across a few
    // kilometres, so the product fits 64 bits with room, and the shift rounds towards minus
    // infinity the same way on every platform.
    const i64 delta = b - a;
    return a + ((delta * static_cast<i64>(alpha_q16)) >> 16);
}

/// The nearest non-negative root of `a t^2 + 2 b t + c = 0`, or -1.
[[nodiscard]] f64 nearest_root(f64 a, f64 b, f64 c) noexcept {
    if (c <= 0.0) {
        return 0.0;  // starts inside
    }
    if (a <= 0.0) {
        return -1.0;
    }
    const f64 disc = (b * b) - (a * c);
    if (disc < 0.0) {
        return -1.0;
    }
    const f64 t = (-b - std::sqrt(disc)) / a;
    return t >= 0.0 ? t : -1.0;
}

[[nodiscard]] f64 ray_sphere(const ProxyRay& ray, f64 cx, f64 cy, f64 cz, f64 r) noexcept {
    const f64 ox = ray.origin[0] - cx;
    const f64 oy = ray.origin[1] - cy;
    const f64 oz = ray.origin[2] - cz;
    const f64 b = (ox * ray.direction[0]) + (oy * ray.direction[1]) + (oz * ray.direction[2]);
    const f64 c = (ox * ox) + (oy * oy) + (oz * oz) - (r * r);
    return nearest_root(1.0, b, c);
}

/// The ray against an upright capsule: its cylinder, then its two caps.
[[nodiscard]] f64 ray_capsule(const ProxyRay& ray, const CollisionProxy& proxy) noexcept {
    const auto cx = static_cast<f64>(proxy.x);
    const auto cy = static_cast<f64>(proxy.y);
    const auto cz = static_cast<f64>(proxy.z);
    const auto r = static_cast<f64>(proxy.radius);
    const auto h = static_cast<f64>(proxy.half_height);
    f64 best = -1.0;
    if (h > 0.0) {
        const f64 ox = ray.origin[0] - cx;
        const f64 oz = ray.origin[2] - cz;
        const f64 a = (ray.direction[0] * ray.direction[0]) + (ray.direction[2] * ray.direction[2]);
        const f64 b = (ox * ray.direction[0]) + (oz * ray.direction[2]);
        const f64 c = (ox * ox) + (oz * oz) - (r * r);
        const f64 t = nearest_root(a, b, c);
        if (t >= 0.0 && std::fabs(ray.origin[1] + (t * ray.direction[1]) - cy) <= h) {
            best = t;
        }
    }
    for (const f64 cap : {cy - h, cy + h}) {
        const f64 t = ray_sphere(ray, cx, cap, cz, r);
        if (t >= 0.0 && (best < 0.0 || t < best)) {
            best = t;
        }
    }
    return best;
}

}  // namespace

CollisionProxy blend_proxy(const CollisionProxy& a, const CollisionProxy& b,
                           u32 alpha_q16) noexcept {
    CollisionProxy out = a;
    out.x = blend_axis(a.x, b.x, alpha_q16);
    out.y = blend_axis(a.y, b.y, alpha_q16);
    out.z = blend_axis(a.z, b.z, alpha_q16);
    out.radius = blend_axis(a.radius, b.radius, alpha_q16);
    out.half_height = blend_axis(a.half_height, b.half_height, alpha_q16);
    return out;
}

ProxyHit raycast_proxies(Span<const CollisionProxy> proxies, const ProxyRay& ray,
                         NetworkId ignore) noexcept {
    ProxyHit nearest;
    for (u32 index = 0; index < proxies.size(); ++index) {
        const CollisionProxy& proxy = proxies[index];
        if (ignore.valid() && proxy.id == ignore) {
            continue;
        }
        const f64 t = ray_capsule(ray, proxy);
        if (t < 0.0 || t > ray.max_distance || (nearest.hit && t >= nearest.distance)) {
            continue;
        }
        nearest.hit = true;
        nearest.id = proxy.id;
        nearest.distance = t;
        nearest.index = index;
    }
    return nearest;
}

}  // namespace cy::net
