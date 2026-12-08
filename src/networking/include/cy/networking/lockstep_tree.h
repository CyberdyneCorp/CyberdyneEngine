// SPDX-License-Identifier: MIT
#pragma once
// A hierarchical state hash that remembers its leaves, and the descent two peers walk over a wire.
// Issue #82, online lockstep.
//
// `determinism::StateHashTree` answers "where do these two trees first disagree" when both trees
// are in one process (`determinism::localise()`). Two lockstep peers never have both: each holds
// its own tree for the tick the hashes disagreed at, and sending a whole tree across to compare it
// would be paying for every node to find one. So the descent is split:
//
//   the comparing peer   holds its own tree, asks for one node's children at a time
//   the other peer       answers a path with that node's children: (level, id, hash) each
//
// and the comparing peer goes down into the first child whose hash differs, or stops at a child one
// side has and the other has not. A divergence is found in at most `kHashDepth` round trips and a
// few hundred bytes, whatever the size of the state.
//
// THE LEAVES CARRY THEIR VALUES. A report that says "unit 7's health differs" is a report a person
// can act on; one that says "the hashes 0x91.. and 0x3c.. differ" is not. `RecordedStateTree`
// keeps the value each field leaf was hashed from, so the answer for a leaf carries the number the
// remote peer computed, and the report holds both peers' values side by side.
//
// THE DESCENT IS THE SAME AS `localise()`'S. `tests/test_lockstep_match.cpp` holds the descent over
// the wire to `localise()` over the same two trees, path for path.

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/determinism/hash.h>
#include <cy/core/determinism/validator.h>
#include <cy/core/memory/array.h>

namespace cy::net {

/// A state hash tree and the value of every field leaf in it.
class RecordedStateTree {
public:
    explicit RecordedStateTree(Allocator& allocator) noexcept
        : tree_(allocator), values_(allocator), has_value_(allocator) {}

    RecordedStateTree(const RecordedStateTree&) = delete;
    RecordedStateTree& operator=(const RecordedStateTree&) = delete;

    /// Open and close an inner node, as `StateHashTree::begin` and `end`.
    [[nodiscard]] Status begin(determinism::HashLevel level, u64 id, const char* name) noexcept;
    [[nodiscard]] Status end() noexcept;
    /// One field leaf: opened, its value mixed in and kept, closed.
    [[nodiscard]] Status field(u64 id, const char* name, i64 value) noexcept;

    [[nodiscard]] const determinism::StateHashTree& tree() const noexcept { return tree_; }
    [[nodiscard]] u64 root_hash() const noexcept { return tree_.root_hash(); }
    /// The value field leaf `node` was hashed from; false for an inner node.
    [[nodiscard]] bool value(u32 node, i64& out) const noexcept;

    void clear() noexcept;

private:
    determinism::StateHashTree tree_;
    Array<i64> values_;
    Array<u8> has_value_;
};

/// The longest path a probe names: the tree's depth.
inline constexpr u32 kProbePathDepth = determinism::kHashDepth;

/// A node named from the root: the (level, id) of each node below the root, root first. Empty is
/// the root itself.
struct ProbePath {
    determinism::HashLevel levels[kProbePathDepth] = {};
    u64 ids[kProbePathDepth] = {};
    u32 depth = 0;
};

/// One child in a probe's answer.
struct ProbeChild {
    determinism::HashLevel level = determinism::HashLevel::World;
    u64 id = 0;
    u64 hash = 0;
    /// A field leaf: `value` is what it was hashed from.
    bool has_value = false;
    i64 value = 0;
};

/// The node `path` names in `tree`, or `HashNode::kNoNode`.
[[nodiscard]] u32 find_node(const determinism::StateHashTree& tree, const ProbePath& path) noexcept;

/// The children of the node `path` names, into `out`. NotFound when the path names nothing.
[[nodiscard]] Status probe_children(const RecordedStateTree& tree, const ProbePath& path,
                                    Array<ProbeChild>& out) noexcept;

/// What one step of the descent decided, in `StateHashTree::compare()`'s order.
enum class ProbeStep : u8 {
    /// Go down into `next`: its hash differs on the two sides.
    Descend = 0,
    /// The node at the path, or the field leaf `next`, is the answer.
    Leaf,
    /// The children do not correspond: a different count, a child one side lacks (`missing_*`),
    /// or every child agreeing while the parents do not — an ordering defect in the producer.
    ShapeMismatch,
};

/// Where one step of the descent goes, and what it found.
struct ProbeDecision {
    ProbeStep step = ProbeStep::Leaf;
    /// `Descend`: the child to probe next. `Leaf` at a field: the field's path.
    ProbePath next;
    /// The hashes of the child descended into or stopped at.
    u64 local_hash = 0;
    u64 remote_hash = 0;
    /// Both sides' values when `next` is a field leaf on both.
    bool has_values = false;
    i64 local_value = 0;
    i64 remote_value = 0;
    /// `ShapeMismatch` naming the child the remote side lacks (this side's), as
    /// `Divergence::missing_*` names it.
    bool missing_identified = false;
    determinism::HashLevel missing_level = determinism::HashLevel::World;
    u64 missing_id = 0;
    const char* missing_name = "";
};

/// Compare this side's node at `path` with the remote side's children of it, and say where to go.
[[nodiscard]] ProbeDecision probe_compare(const RecordedStateTree& local, const ProbePath& path,
                                          Span<const ProbeChild> remote) noexcept;

/// The path one deeper.
[[nodiscard]] ProbePath probe_child_path(const ProbePath& path, determinism::HashLevel level,
                                         u64 id) noexcept;

/// Fill `out`'s entity, component and field (and their names) from its path, as `localise()` does.
void name_divergence(determinism::FieldDivergence& out) noexcept;

}  // namespace cy::net
