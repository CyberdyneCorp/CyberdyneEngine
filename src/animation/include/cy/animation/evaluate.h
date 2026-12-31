#pragma once
// Pose evaluation: the compiled animation program run over poses, batched by program, with root
// motion on a deterministic CPU path beside it. M8.b task 5.2 and the root-motion half of 5.3.
//
// ================================================================================================
// WHY THE PROGRAM IS `cy::graph::pose`'s AND THE EVALUATOR IS THIS MODULE'S
// ================================================================================================
//
// The compiled form — the flat instruction array, the state machine, the joint masks pose
// dependency analysis produced — is M8.b task 2.4's, in `cy/graph/lower_pose.h`, and this module
// does not duplicate it: `compile_pose()` is the compiler and `graph::pose::advance()` is the state
// machine.
//
// Its `evaluate()` is not what a frame runs, for two reasons that are both properties of where it
// lives rather than defects in it:
//
//   * `cy::graph` depends on `cy::core-base`, `cy::core-memory` and `cy::core-values` and NOT on
//     `cy::core-math`. Its pose value is eight floats per joint blended componentwise, so it cannot
//     slerp. A rotation blended componentwise is not a rotation, and a skeleton evaluated that way
//     shortens every bone at the middle of a blend.
//   * it allocates a scratch array per call. At the crowd sizes this specification is written for —
//     "50,000 characters visible" — a heap allocation per instance per frame is the cost.
//
// So the runtime evaluator is here, over `Transform`, with `interpolate()` doing the rotation
// properly and one caller-owned `PoseScratch` reused across a whole batch. It walks the same
// program, honours the same `PoseInstruction::required` masks, and is lazy in the same way.
//
// ================================================================================================
// ROOT MOTION IS COMPUTED IN advance(), NOT IN evaluate(), AND THAT IS THE DETERMINISM CONTRACT
// ================================================================================================
//
// `animation-and-skinning` — "Animation determinism": root motion "SHALL be computed on a
// deterministic CPU path from clips' root tracks with blend weights composed on the CPU, regardless
// of where the rest of the pose is evaluated and regardless of the instance's animation LOD tier".
//
// `evaluate()` is the part that a tier may skip, a pose cache may satisfy and a GPU may one day
// perform. `advance()` is the part that may not. So root motion is accumulated in `advance()`, from
// the clips' root tracks over the whole interval, weighted by the same blend weights the pose tree
// uses — and an instance at `Baked` tier, whose pose is never evaluated at all, still travels
// exactly as far. `test_evaluate.cpp` asserts that in both directions.

#include <cy/core/base/expected.h>
#include <cy/core/math/transform.h>
#include <cy/core/memory/allocator.h>
#include <cy/core/memory/array.h>
#include <cy/graph/lower_pose.h>

#include <cy/animation/clip.h>
#include <cy/animation/foot_placement.h>
#include <cy/animation/ik.h>
#include <cy/animation/lod.h>
#include <cy/animation/skeleton.h>

namespace cy::animation {

using PoseProgram = graph::pose::PoseProgram;
using PoseInstruction = graph::pose::PoseInstruction;
using PoseOp = graph::pose::PoseOp;
using PoseValue = graph::pose::PoseValue;

/// A skeleton, a compiled program and the clips the program's clip table names. Shared by every
/// instance using them: "one compiled program SHALL exist and per-instance memory SHALL be the
/// state block and pose only".
class AnimationRig {
public:
    explicit AnimationRig(Allocator& allocator) noexcept;

    /// Bind a program to a skeleton and to the clips its clip table names. `clips` is parallel to
    /// `program.clips()`; a null entry is a clip that failed to load, and sampling it yields the
    /// pose it was handed rather than failing the frame.
    [[nodiscard]] Status bind(const Skeleton& skeleton, const PoseProgram& program,
                              Span<const Clip* const> clips) noexcept;

    [[nodiscard]] const Skeleton& skeleton() const noexcept { return *skeleton_; }
    [[nodiscard]] const PoseProgram& program() const noexcept { return *program_; }
    [[nodiscard]] Span<const Clip* const> clips() const noexcept { return clips_.span(); }
    [[nodiscard]] bool bound() const noexcept { return skeleton_ != nullptr; }

    /// The parameters the runtime advances rather than the game: one per clip instruction, paired
    /// with the clip whose duration wraps it. Collected once at bind, so `advance()` is a walk over
    /// a small table rather than over the program.
    struct TimeParameter {
        u16 parameter = 0;
        u16 clip = 0;
        f32 duration = 1.0F;
        /// False when the clock holds on the clip's last frame instead of wrapping: the program
        /// compiled the clip as non-looping (`ClipRef::looping`) or the clip's own loop mode is
        /// `LoopMode::None`. Either one is a decision that the clip stops, and a clock that wrapped
        /// regardless restarted a death.
        bool looping = true;
        /// What a looping clock wraps by: the duration, or twice it for `LoopMode::PingPong`,
        /// whose sampler folds the second half back.
        f32 period = 1.0F;
    };
    [[nodiscard]] Span<const TimeParameter> time_parameters() const noexcept {
        return times_.span();
    }

    /// The per-joint weight of one of the program's masks.
    ///
    /// The compiled program's masks are a BIT PER JOINT — a joint is in a layer or it is not — and
    /// `animation-and-skinning` requires more than that: "WHEN a mask assigns partial weight to the
    /// spine THEN that joint SHALL blend proportionally rather than being fully overridden or
    /// excluded." The bit stays the membership test the compiler's pose dependency analysis needs;
    /// this table is the proportion, and it defaults to one so a program with no weights authored
    /// behaves exactly as its masks say.
    [[nodiscard]] Status set_mask_weight(u16 mask, u16 joint, f32 weight) noexcept;
    [[nodiscard]] f32 mask_weight(u16 mask, u16 joint) const noexcept;

    /// The chain an `IK` instruction solves. A chain that was never set is skipped and counted.
    [[nodiscard]] Status set_ik_chain(u16 index, const IkChain& chain) noexcept;
    [[nodiscard]] const IkChain* ik_chain(u16 index) const noexcept;

    /// The setup a `FootPlacement` instruction solves, resolved by `bind` from the joint names the
    /// program carries (`PoseProgram::foot_placements`). A host may replace it — a test, or a rig
    /// whose joints the graph could not name. Null when the names did not resolve.
    [[nodiscard]] Status set_foot_placement(u16 index, const FootPlacementSetup& setup) noexcept;
    [[nodiscard]] const FootPlacementSetup* foot_placement(u16 index) const noexcept;
    /// The chain an `Aim` instruction turns, resolved by `bind` from `PoseProgram::aims`.
    [[nodiscard]] Status set_aim(u16 index, const AimChain& chain) noexcept;
    [[nodiscard]] const AimChain* aim(u16 index) const noexcept;
    /// Joint names the program's foot placements and aims carry that this skeleton does not have.
    /// Their instructions pass the pose through, and this is how a host finds out why.
    [[nodiscard]] u32 unresolved_joints() const noexcept { return unresolved_; }

    /// A synchronised blend space's shared clock, as `bind` resolved it against the clips. Each
    /// clip sample has `segments` segment start times, rotated so segment `j` of every sample
    /// begins at the same sync marker, in ascending order from the first.
    struct SyncSpace {
        u16 space = 0;
        /// Stride segments: the sync markers every clip carries in corresponding order, or one —
        /// normalised time — when the clips' markers do not correspond.
        u16 segments = 1;
        u32 first_sample = 0;
        u32 sample_count = 0;
    };
    struct SyncSample {
        /// The sample's index within its space.
        u16 sample = 0;
        u16 time_param = 0;
        /// Its entry in `time_parameters()`, which `previous_times()` is parallel to.
        u16 time_slot = 0;
        f32 duration = 1.0F;
        u32 first_time = 0;
    };
    [[nodiscard]] Span<const SyncSpace> sync_spaces() const noexcept { return sync_spaces_.span(); }
    [[nodiscard]] Span<const SyncSample> sync_samples() const noexcept {
        return sync_samples_.span();
    }
    [[nodiscard]] Span<const f32> sync_times() const noexcept { return sync_times_.span(); }

private:
    [[nodiscard]] Status bind_modifiers() noexcept;
    [[nodiscard]] Status bind_sync() noexcept;

    const Skeleton* skeleton_ = nullptr;
    const PoseProgram* program_ = nullptr;
    Array<const Clip*> clips_;
    Array<TimeParameter> times_;
    Array<f32> mask_weights_;
    Array<IkChain> chains_;
    Array<FootPlacementSetup> feet_;
    Array<AimChain> aims_;
    Array<SyncSpace> sync_spaces_;
    Array<SyncSample> sync_samples_;
    Array<f32> sync_times_;
    u32 joints_ = 0;
    u32 unresolved_ = 0;
};

/// The per-instance state block: where the state machine is, what the parameters are, and where
/// each clip's cursor left off. Small and flat.
class AnimationInstance {
public:
    explicit AnimationInstance(Allocator& allocator) noexcept;

    [[nodiscard]] Status prepare(const AnimationRig& rig) noexcept;
    /// Be where `other` is: its states, its parameters and its clocks. Both were prepared for one
    /// rig. The clip cursors are this one's own, and find their place again; what the feet stand on
    /// is not taken along.
    [[nodiscard]] Status take_state(const AnimationInstance& other) noexcept;

    [[nodiscard]] graph::pose::PoseInstance& machine() noexcept { return machine_; }
    [[nodiscard]] const graph::pose::PoseInstance& machine() const noexcept { return machine_; }
    [[nodiscard]] Span<f32> parameters() noexcept { return parameters_.span(); }
    [[nodiscard]] Span<const f32> parameters() const noexcept { return parameters_.span(); }

    [[nodiscard]] Status set_parameter(const AnimationRig& rig, Name parameter, f32 value) noexcept;
    [[nodiscard]] f32 parameter(const AnimationRig& rig, Name parameter) const noexcept;

    /// The playback rate. One is authored speed; zero freezes the instance without changing its
    /// state machine.
    void set_play_rate(f32 rate) noexcept { play_rate_ = rate; }
    [[nodiscard]] f32 play_rate() const noexcept { return play_rate_; }

    void set_tier(LodTier tier) noexcept { tier_ = tier; }
    [[nodiscard]] LodTier tier() const noexcept { return tier_; }

    void set_event_policy(EventPolicy policy) noexcept { events_ = policy; }
    [[nodiscard]] EventPolicy event_policy() const noexcept { return events_; }

    /// A cursor per clip of the program, so forward playback never searches.
    [[nodiscard]] ClipCursor& cursor(u16 clip) noexcept;

    /// The clip times as they were before the last `advance()`. Root motion and events are both
    /// integrals over the interval between these and the current ones, which is what makes a tick
    /// at 10 Hz travel exactly as far as six at 60 Hz.
    [[nodiscard]] Span<const f32> previous_times() const noexcept { return previous_.span(); }
    [[nodiscard]] Span<f32> previous_times() noexcept { return previous_.span(); }

    /// What the instance has travelled this tick, and the total since it was prepared. The total is
    /// what a re-simulated tick is compared against.
    [[nodiscard]] const RootDelta& root_motion() const noexcept { return root_; }
    [[nodiscard]] Vec3 travelled() const noexcept { return travelled_; }
    void clear_root_motion() noexcept;
    /// Record what `advance()` integrated. Public because `advance()` is a free function and a
    /// friend declaration for one caller is a wider hole than a named method.
    void accept_root_motion(const RootDelta& delta) noexcept;

    [[nodiscard]] u32 identifier() const noexcept { return identifier_; }
    void set_identifier(u32 value) noexcept { identifier_ = value; }

    /// The ground this instance's foot placements stand on, and where the character is, for the
    /// next `evaluate`. Set by the host before each evaluation: the system does it from the
    /// entity's world placement and the simulation time since the last one. With no probe a
    /// `FootPlacement` instruction passes the pose through.
    void set_ground(const GroundProbe* probe, const FootPlacementContext& context) noexcept {
        ground_ = probe;
        ground_context_ = context;
    }
    [[nodiscard]] const GroundProbe* ground() const noexcept { return ground_; }
    [[nodiscard]] const FootPlacementContext& ground_context() const noexcept {
        return ground_context_;
    }
    /// What each of the program's foot placements followed, and what its last solve did.
    [[nodiscard]] FootPlacementState* foot_state(u16 index) noexcept;
    [[nodiscard]] const FootPlacementReport* foot_report(u16 index) const noexcept;
    [[nodiscard]] FootPlacementReport* foot_report(u16 index) noexcept;

private:
    graph::pose::PoseInstance machine_;
    Array<f32> parameters_;
    Array<ClipCursor> cursors_;
    Array<f32> previous_;
    Array<FootPlacementState> feet_;
    Array<FootPlacementReport> foot_reports_;
    const GroundProbe* ground_ = nullptr;
    FootPlacementContext ground_context_;
    RootDelta root_;
    Vec3 travelled_{0.0F, 0.0F, 0.0F};
    f32 play_rate_ = 1.0F;
    u32 identifier_ = 0;
    LodTier tier_ = LodTier::Full;
    EventPolicy events_ = EventPolicy::Emit;
};

/// The pose buffers one evaluation needs, owned by the caller and reused across a batch.
///
/// "per-instance pose buffers allocated from the frame arena" — this is the shape that allows it:
/// the caller decides where the memory comes from and how long it lives, and evaluation allocates
/// nothing.
class PoseScratch {
public:
    explicit PoseScratch(Allocator& allocator) noexcept;

    [[nodiscard]] Status prepare(const AnimationRig& rig) noexcept;

    /// Use `storage` instead of memory of its own: the caller's frame or job scratch, which is
    /// where a worker evaluating a slice of a batch takes its buffers from. `storage` must hold
    /// `transforms_needed(rig)` transforms and outlive every evaluation that uses this scratch.
    [[nodiscard]] Status adopt(const AnimationRig& rig, Span<Transform> storage) noexcept;
    [[nodiscard]] static usize transforms_needed(const AnimationRig& rig) noexcept;

    [[nodiscard]] Span<Transform> slot(PoseValue value) noexcept;
    [[nodiscard]] u32 joints() const noexcept { return joints_; }
    [[nodiscard]] bool ready() const noexcept { return joints_ != 0; }

private:
    Array<Transform> storage_;
    Span<Transform> view_;
    u32 joints_ = 0;
    u32 slots_ = 0;
};

/// What one evaluation did. Every counter is a measurement a test asserts on.
struct EvaluationStats {
    u32 instructions = 0;
    u32 instructions_skipped = 0;
    u32 clips_sampled = 0;
    /// The joints the sampler was ASKED for, summed over every clip sampled. This is what pose
    /// dependency analysis reduces: a masked layer asks for its mask, and a reduced bone level of
    /// detail asks for fewer still.
    u32 joints_sampled = 0;
    /// The joints a track actually wrote. Smaller than `joints_sampled` for any clip that does not
    /// key every joint, which is every clip.
    u32 joints_written = 0;
    u32 tracks_skipped = 0;
    u32 ik_solved = 0;
    /// Blend-space samples at zero weight, which were not evaluated.
    u32 blend_samples_skipped = 0;
    /// Foot placements and aims solved.
    u32 feet_placed = 0;
    u32 aims_solved = 0;
};

/// Advance the state machine, the clip times, root motion and events by `dt`.
///
/// THE DETERMINISTIC HALF. It samples no pose and touches no joint; it reads the clips' root tracks
/// and their event tracks. It runs at every level of detail tier, including `Baked`.
[[nodiscard]] Status advance(const AnimationRig& rig, AnimationInstance& instance, f32 dt,
                             EventBuffer* events) noexcept;

/// A host's request to play `state` — crossfading from the current state over `seconds`, or
/// cutting to it when `seconds` is zero — whatever the program's own transitions say. See
/// `graph::pose::request_state` for what a request does during a blend.
///
/// The clips of the state it enters start from zero, exactly as they do when the program's own
/// transition enters a state: a request is made between two `advance` calls, where `advance`
/// cannot see the state change, so the clocks are restarted here. Refused with `NotFound` when the
/// program has no such state.
[[nodiscard]] Status request_state(const AnimationRig& rig, AnimationInstance& instance, u16 state,
                                   f32 seconds) noexcept;

/// Evaluate the instance's pose into `out_local`, in the skeleton's local space.
///
/// `bone_lod` is the bone level of detail: only joints retained at that level are sampled, blended
/// or written, which is `Skeleton::retained()` intersected with each instruction's own required
/// mask. `out_local` must be seeded — `Skeleton::reference_pose()` is the usual seed — because a
/// joint no track drives keeps what it was handed.
[[nodiscard]] Status evaluate(const AnimationRig& rig, AnimationInstance& instance, u8 bone_lod,
                              PoseScratch& scratch, Span<Transform> out_local,
                              EvaluationStats& stats) noexcept;

/// One batch: the instances sharing a rig. "instances using the same compiled graph and skeleton
/// SHALL be evaluated together, so that iteration is over packed per-instance state rather than
/// scattered objects."
class AnimationBatch {
public:
    AnimationBatch(Allocator& allocator, const AnimationRig& rig) noexcept;

    [[nodiscard]] Expected<u32, Error> add() noexcept;

    /// Remove the instance in `slot` by moving the LAST instance into it, so the batch stays
    /// packed. The moved instance keeps its state and its `identifier()`; a caller that maps
    /// something onto slots updates the one entry that names the old last slot. Removing the last
    /// slot moves nothing.
    [[nodiscard]] Status remove(u32 slot) noexcept;

    [[nodiscard]] u32 size() const noexcept { return static_cast<u32>(instances_.size()); }
    [[nodiscard]] AnimationInstance& instance(u32 slot) noexcept { return instances_[slot]; }
    [[nodiscard]] const AnimationInstance& instance(u32 slot) const noexcept {
        return instances_[slot];
    }
    [[nodiscard]] const AnimationRig& rig() const noexcept { return *rig_; }

    /// Advance every instance. One pass over packed state.
    [[nodiscard]] Status advance_all(f32 dt, EventBuffer* events) noexcept;

    /// Evaluate the half-open range `[first, first + count)` into `poses`, which is
    /// `count * joint_count()` transforms. THE RANGE IS THE UNIT OF WORK a job takes: the batch is
    /// the unit of parallelism and a worker takes a slice of it.
    [[nodiscard]] Status evaluate_range(u32 first, u32 count, u8 bone_lod, PoseScratch& scratch,
                                        Span<Transform> poses, EvaluationStats& stats) noexcept;

private:
    const AnimationRig* rig_ = nullptr;
    Allocator* allocator_ = nullptr;
    Array<AnimationInstance> instances_;
};

}  // namespace cy::animation
