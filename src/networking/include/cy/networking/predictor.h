// SPDX-License-Identifier: MIT
#pragma once
// Client prediction joined to server reconciliation. Issue #82, online play.
//
// ================================================================================================
// WHAT THIS IS, AND WHAT prediction.h ALREADY WAS
// ================================================================================================
//
// prediction.h holds M9's policy pieces — the input buffer, the ledger's verdict, the smoother, the
// proxy history — each tested alone and never joined. `ClientPredictor` is the join: the client
// applies every input to its own state the moment it is issued, keeps the input and the state it
// produced, and when the server says "after your input `k` you were here" it compares, and on a
// difference RESTORES the server's state for `k` and REPLAYS every input after `k` through the same
// step. What the client then shows is the server's past plus its own unacknowledged future, which
// is the only state it can honestly claim.
//
// The model — a character controller in the engine, a toy kinematic body in the unit suite — is
// four callbacks over opaque bytes (`PredictionModel`), so this file names no physics and the
// dedicated server's link graph stays what src/networking/CMakeLists.txt says it is.
//
// ================================================================================================
// KEYED BY THE INPUT'S SEQUENCE, NOT BY A TICK
// ================================================================================================
//
// One input is one fixed step of the model, on the client and on the server alike. The server
// applies a peer's inputs in the order they were issued, at the tick each names or at once when it
// arrived late, so two inputs may land in one server tick and none in the next. The state after
// input `k` is the same either way — the step is the step — so the acknowledgement names the
// sequence, and the server's tick is nobody's business here.

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/memory/array.h>
#include <cy/networking/prediction.h>

namespace cy::net {

/// The largest input and state a predictor keeps, in bytes. A character's input and state fit in
/// a quarter of this; the bound is what keeps the ring a fixed block.
inline constexpr u32 kMaxPredictedInput = 64;
/// The largest state, in bytes.
inline constexpr u32 kMaxPredictedState = 128;

/// The model the client predicts with: one fixed step of it, and its state as bytes.
struct PredictionModel {
    void* user = nullptr;
    /// Apply one input — one fixed step — to the live state.
    void (*step)(void* user, const void* input) noexcept = nullptr;
    /// Copy the live state out, and back in.
    void (*capture)(void* user, void* state) noexcept = nullptr;
    void (*restore)(void* user, const void* state) noexcept = nullptr;
    /// How far apart two states are, in the model's own squared units. What the policy's
    /// tolerance is compared with.
    u64 (*error)(void* user, const void* a, const void* b) noexcept = nullptr;
};

/// What one reconciliation did.
struct ReconcileOutcome {
    ReconciliationVerdict verdict = ReconciliationVerdict::NotPredicted;
    /// The acknowledged sequence.
    u64 sequence = 0;
    /// The model's error between the prediction for `sequence` and the server's state for it.
    u64 error = 0;
    /// Inputs stepped again after the restore.
    u32 replayed = 0;
};

/// Totals over a session, for a test and for the HUD's diagnostics.
struct PredictorReport {
    u64 predicted = 0;
    u64 reconciled = 0;
    u64 matched = 0;
    u64 corrected = 0;
    u64 resynchronised = 0;
    /// Acknowledgements for a sequence already acknowledged, or older: a stale snapshot.
    u64 stale = 0;
    u64 replayed = 0;
    u64 largest_error = 0;
};

/// The client's prediction of its own state, reconciled against the server's.
class ClientPredictor {
public:
    /// `input_size` and `state_size` are the model's, at most `kMaxPredictedInput` and
    /// `kMaxPredictedState`; the policy's `window_ticks` is how many unacknowledged inputs are
    /// kept.
    ClientPredictor(Allocator& allocator, const PredictionModel& model, u32 input_size,
                    u32 state_size, const ReconciliationPolicy& policy = {}) noexcept;

    ClientPredictor(const ClientPredictor&) = delete;
    ClientPredictor& operator=(const ClientPredictor&) = delete;

    /// Issue the next input: step the model with it now and keep it, with the state it produced.
    /// Returns its sequence, which starts at 1. OutOfRange when the window is full of inputs the
    /// server never acknowledged — a client that far ahead is not predicting, it is guessing.
    [[nodiscard]] Expected<u64, Error> predict(const void* input) noexcept;

    /// The server's state after input `sequence`. Matched within the tolerance: nothing happens.
    /// Otherwise the state is restored and every later input replayed, or — when `sequence` is
    /// older than anything kept — restored and replayed from what is kept (`Resynchronise`).
    /// `force` corrects whatever the error — the server TELEPORTED the body, so every kept input
    /// is replayed from where it put it — and accepts the newest acknowledgement again.
    [[nodiscard]] ReconcileOutcome reconcile(u64 sequence, const void* authoritative,
                                             bool force = false) noexcept;

    /// Forget everything: a teleport, a respawn, a rejoin. The next input is sequence `last + 1`.
    void reset() noexcept;

    [[nodiscard]] u64 newest_sequence() const noexcept { return next_ - 1; }
    [[nodiscard]] u64 acknowledged() const noexcept { return acknowledged_; }
    [[nodiscard]] u32 pending() const noexcept { return count_; }
    [[nodiscard]] const PredictorReport& report() const noexcept { return report_; }
    [[nodiscard]] const ReconciliationPolicy& policy() const noexcept { return policy_; }
    /// The kept input for `sequence`, or null.
    [[nodiscard]] const void* input(u64 sequence) const noexcept;
    /// The state the prediction produced for `sequence`, or null.
    [[nodiscard]] const void* predicted_state(u64 sequence) const noexcept;

private:
    [[nodiscard]] u32 slot_of(u64 sequence) const noexcept {
        return static_cast<u32>(sequence % policy_.window_ticks);
    }
    [[nodiscard]] u8* input_at(u32 slot) noexcept;
    [[nodiscard]] u8* state_at(u32 slot) noexcept;
    [[nodiscard]] const u8* state_at(u32 slot) const noexcept;
    /// Restore `authoritative` and step every kept input after `sequence` again.
    [[nodiscard]] u32 replay_after(u64 sequence, const void* authoritative) noexcept;
    /// Drop everything at or before `sequence`.
    void retire_through(u64 sequence) noexcept;

    PredictionModel model_;
    ReconciliationPolicy policy_;
    u32 input_size_;
    u32 state_size_;
    u32 stride_;
    Array<u8> ring_;
    Array<u64> sequences_;
    u64 next_ = 1;
    u64 acknowledged_ = 0;
    u32 count_ = 0;
    PredictorReport report_{};
};

/// Which server tick a client's next input is for.
///
/// A predicted input must reach the server BEFORE the server simulates the tick it names, or it is
/// applied late and the player stands still for a tick on everyone else's screen. The server's
/// tick as heard here (interpolation.h's `ServerClock`) lags the server by half a round trip, and
/// the input takes another half to arrive, so the label leads what is heard by a round trip plus a
/// margin for jitter. The label moves by one per input, as the inputs do, and is slewed by at most
/// one extra tick — never backwards — so the server sees a steady stream rather than a jump.
class CommandClock {
public:
    explicit CommandClock(u32 margin_ticks = 2) noexcept : margin_(margin_ticks) {}

    /// The tick to label the next input with, given the server tick heard now, the measured
    /// round trip and its jitter, in ticks. Two jitters of slack on top of the margin: an input
    /// the jitter delays still arrives before its tick.
    [[nodiscard]] u64 next(f64 heard_tick, f64 round_trip_ticks, f64 jitter_ticks = 0.0) noexcept;
    [[nodiscard]] u64 last() const noexcept { return last_; }
    /// How far the label sat from its target at the last input, in ticks: what a test bounds.
    [[nodiscard]] f64 drift() const noexcept { return drift_; }
    void reset() noexcept {
        last_ = 0;
        started_ = false;
    }

private:
    u32 margin_;
    u64 last_ = 0;
    f64 drift_ = 0.0;
    bool started_ = false;
};

}  // namespace cy::net
