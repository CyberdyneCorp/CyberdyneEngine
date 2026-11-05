// SPDX-License-Identifier: MIT
// ClientPredictor — see predictor.h.

#include <cy/networking/predictor.h>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace cy::net {

ClientPredictor::ClientPredictor(Allocator& allocator, const PredictionModel& model,
                                 u32 input_size, u32 state_size,
                                 const ReconciliationPolicy& policy) noexcept
    : model_(model),
      policy_(policy),
      input_size_(std::min(input_size, kMaxPredictedInput)),
      state_size_(std::min(state_size, kMaxPredictedState)),
      stride_(input_size_ + state_size_),
      ring_(allocator),
      sequences_(allocator) {
    if (policy_.window_ticks == 0) {
        policy_.window_ticks = 1;
    }
}

u8* ClientPredictor::input_at(u32 slot) noexcept {
    return ring_.data() + (static_cast<usize>(slot) * stride_);
}

u8* ClientPredictor::state_at(u32 slot) noexcept {
    return input_at(slot) + input_size_;
}

const u8* ClientPredictor::state_at(u32 slot) const noexcept {
    return ring_.data() + (static_cast<usize>(slot) * stride_) + input_size_;
}

Expected<u64, Error> ClientPredictor::predict(const void* input) noexcept {
    if (model_.step == nullptr || model_.capture == nullptr || input == nullptr) {
        return fail(ErrorCode::InvalidArgument, "networking: a prediction needs a model and input");
    }
    if (ring_.empty()) {
        // One block, sized once: the ring never allocates after the first input.
        if (Status sized = ring_.resize(static_cast<usize>(policy_.window_ticks) * stride_);
            !sized) {
            return make_unexpected(sized.error());
        }
        if (Status sized = sequences_.resize(policy_.window_ticks); !sized) {
            return make_unexpected(sized.error());
        }
        std::fill(sequences_.begin(), sequences_.end(), u64{0});
    }
    if (count_ >= policy_.window_ticks) {
        return fail(ErrorCode::OutOfRange,
                    "networking: the prediction window is full of inputs the server has not "
                    "acknowledged");
    }
    const u64 sequence = next_++;
    const u32 slot = slot_of(sequence);
    std::memcpy(input_at(slot), input, input_size_);
    model_.step(model_.user, input_at(slot));
    model_.capture(model_.user, state_at(slot));
    sequences_[slot] = sequence;
    ++count_;
    ++report_.predicted;
    return sequence;
}

const void* ClientPredictor::input(u64 sequence) const noexcept {
    if (sequences_.empty() || sequence == 0) {
        return nullptr;
    }
    const u32 slot = slot_of(sequence);
    return sequences_[slot] == sequence ? ring_.data() + (static_cast<usize>(slot) * stride_)
                                        : nullptr;
}

const void* ClientPredictor::predicted_state(u64 sequence) const noexcept {
    if (sequences_.empty() || sequence == 0) {
        return nullptr;
    }
    const u32 slot = slot_of(sequence);
    return sequences_[slot] == sequence ? state_at(slot) : nullptr;
}

u32 ClientPredictor::replay_after(u64 sequence, const void* authoritative) noexcept {
    model_.restore(model_.user, authoritative);
    u32 replayed = 0;
    for (u64 next = sequence + 1; next < next_; ++next) {
        const u32 slot = slot_of(next);
        if (sequences_[slot] != next) {
            continue;
        }
        // THE SAME STEP the input took when it was issued: re-simulation identical in path to
        // simulation, so a replay that changes nothing reproduces the prediction bit for bit.
        model_.step(model_.user, input_at(slot));
        model_.capture(model_.user, state_at(slot));
        ++replayed;
    }
    report_.replayed += replayed;
    return replayed;
}

void ClientPredictor::retire_through(u64 sequence) noexcept {
    for (u64& kept : sequences_) {
        if (kept != 0 && kept <= sequence) {
            kept = 0;
            --count_;
        }
    }
    acknowledged_ = std::max(acknowledged_, sequence);
}

ReconcileOutcome ClientPredictor::reconcile(u64 sequence, const void* authoritative,
                                            bool force) noexcept {
    ReconcileOutcome outcome;
    outcome.sequence = sequence;
    if (authoritative == nullptr || model_.restore == nullptr) {
        return outcome;
    }
    if (force && sequence >= acknowledged_) {
        // A teleport: the server's state is taken whole, and every input it has not applied yet
        // is replayed from it — the server will apply them from there too.
        outcome.verdict = ReconciliationVerdict::Correct;
        outcome.replayed = replay_after(sequence, authoritative);
        retire_through(sequence);
        next_ = std::max(next_, sequence + 1);
        ++report_.reconciled;
        ++report_.corrected;
        return outcome;
    }
    if (sequence == 0) {
        return outcome;
    }
    if (sequence <= acknowledged_) {
        // An older snapshot than one already reconciled: applying it would move the client back.
        ++report_.stale;
        return outcome;
    }
    ++report_.reconciled;
    const u32 slot = sequences_.empty() ? 0 : slot_of(sequence);
    const bool kept = !sequences_.empty() && sequences_[slot] == sequence;
    if (!kept) {
        // Nothing kept for that input — the server is ahead of anything this client issued, or the
        // window was reset. The server's state is the state; whatever is still kept is replayed.
        outcome.verdict = ReconciliationVerdict::Resynchronise;
        outcome.replayed = replay_after(sequence, authoritative);
        retire_through(sequence);
        next_ = std::max(next_, sequence + 1);
        ++report_.resynchronised;
        return outcome;
    }
    outcome.error = model_.error == nullptr
                        ? (std::memcmp(state_at(slot), authoritative, state_size_) == 0 ? 0U : 1U)
                        : model_.error(model_.user, state_at(slot), authoritative);
    report_.largest_error = std::max(report_.largest_error, outcome.error);
    if (outcome.error <= policy_.tolerance) {
        outcome.verdict = ReconciliationVerdict::Matched;
        ++report_.matched;
        retire_through(sequence);
        return outcome;
    }
    outcome.verdict = ReconciliationVerdict::Correct;
    outcome.replayed = replay_after(sequence, authoritative);
    retire_through(sequence);
    ++report_.corrected;
    return outcome;
}

void ClientPredictor::reset() noexcept {
    std::fill(sequences_.begin(), sequences_.end(), u64{0});
    count_ = 0;
    acknowledged_ = next_ - 1;
}

// --- CommandClock --------------------------------------------------------------------------------

namespace {
constexpr f64 kSlewThreshold = 3.0;
}  // namespace

u64 CommandClock::next(f64 heard_tick, f64 round_trip_ticks, f64 jitter_ticks) noexcept {
    const f64 target =
        heard_tick + round_trip_ticks + (2.0 * jitter_ticks) + static_cast<f64>(margin_);
    if (!started_) {
        started_ = true;
        last_ = static_cast<u64>(std::ceil(std::max(target, 1.0)));
        drift_ = 0.0;
        return last_;
    }
    u64 label = last_ + 1;
    drift_ = target - static_cast<f64>(label);
    // Slack either way before slewing: the heard tick and the round trip it is built from jitter
    // by a tick or two, and every slew is a tick in which the server applies two inputs or none.
    if (drift_ > kSlewThreshold) {
        ++label;
    } else if (drift_ < -kSlewThreshold) {
        label = last_;  // held: two inputs for one tick, which the server applies in order
    }
    last_ = label;
    return label;
}

}  // namespace cy::net
