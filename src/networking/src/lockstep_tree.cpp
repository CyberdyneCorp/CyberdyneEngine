// SPDX-License-Identifier: MIT
#include <cy/networking/lockstep_tree.h>

namespace cy::net {

using determinism::HashLevel;
using determinism::HashNode;
using determinism::StateHashTree;

// --- RecordedStateTree
// ----------------------------------------------------------------------------

Status RecordedStateTree::begin(HashLevel level, u64 id, const char* name) noexcept {
    return tree_.begin(level, id, name);
}

Status RecordedStateTree::end() noexcept {
    return tree_.end();
}

Status RecordedStateTree::field(u64 id, const char* name, i64 value) noexcept {
    const u32 node = tree_.node_count();
    if (Status opened = tree_.begin(HashLevel::Field, id, name); !opened) {
        return opened;
    }
    tree_.mix_i64(value);
    if (Status closed = tree_.end(); !closed) {
        return closed;
    }
    // Indexed by node: grown to cover this one, every inner node in between marked valueless.
    while (values_.size() <= node) {
        if (Status grown = values_.push_back(0); !grown) {
            return grown;
        }
        if (Status grown = has_value_.push_back(0); !grown) {
            return grown;
        }
    }
    values_[node] = value;
    has_value_[node] = 1;
    return ok();
}

bool RecordedStateTree::value(u32 node, i64& out) const noexcept {
    if (node >= has_value_.size() || has_value_[node] == 0) {
        return false;
    }
    out = values_[node];
    return true;
}

void RecordedStateTree::clear() noexcept {
    tree_.clear();
    values_.clear();
    has_value_.clear();
}

// --- The descent
// ----------------------------------------------------------------------------------

namespace {

[[nodiscard]] u32 find_child(const StateHashTree& tree, u32 parent, HashLevel level,
                             u64 id) noexcept {
    for (u32 index = tree.node(parent).first_child; index != HashNode::kNoNode;
         index = tree.node(index).next_sibling) {
        const HashNode& candidate = tree.node(index);
        if (candidate.level == level && candidate.id == id) {
            return index;
        }
    }
    return HashNode::kNoNode;
}

[[nodiscard]] const ProbeChild* find_remote(Span<const ProbeChild> remote, HashLevel level,
                                            u64 id) noexcept {
    for (const ProbeChild& child : remote) {
        if (child.level == level && child.id == id) {
            return &child;
        }
    }
    return nullptr;
}

}  // namespace

u32 find_node(const StateHashTree& tree, const ProbePath& path) noexcept {
    if (tree.node_count() == 0 || path.depth > kProbePathDepth) {
        return HashNode::kNoNode;
    }
    u32 node = 0;
    for (u32 step = 0; step < path.depth && node != HashNode::kNoNode; ++step) {
        node = find_child(tree, node, path.levels[step], path.ids[step]);
    }
    return node;
}

Status probe_children(const RecordedStateTree& tree, const ProbePath& path,
                      Array<ProbeChild>& out) noexcept {
    out.clear();
    const u32 node = find_node(tree.tree(), path);
    if (node == HashNode::kNoNode) {
        return fail(ErrorCode::NotFound, "net: the probe names no node of this tree");
    }
    for (u32 index = tree.tree().node(node).first_child; index != HashNode::kNoNode;
         index = tree.tree().node(index).next_sibling) {
        const HashNode& child = tree.tree().node(index);
        ProbeChild entry;
        entry.level = child.level;
        entry.id = child.id;
        entry.hash = child.hash;
        entry.has_value = tree.value(index, entry.value);
        if (Status pushed = out.push_back(entry); !pushed) {
            return pushed;
        }
    }
    return ok();
}

ProbePath probe_child_path(const ProbePath& path, HashLevel level, u64 id) noexcept {
    ProbePath next = path;
    if (next.depth < kProbePathDepth) {
        next.levels[next.depth] = level;
        next.ids[next.depth] = id;
        ++next.depth;
    }
    return next;
}

namespace {

/// The first local child whose remote counterpart is missing or differs.
[[nodiscard]] ProbeDecision first_difference(const RecordedStateTree& local, u32 node,
                                             const ProbePath& path,
                                             Span<const ProbeChild> remote) noexcept {
    const StateHashTree& tree = local.tree();
    ProbeDecision decision;
    for (u32 index = tree.node(node).first_child; index != HashNode::kNoNode;
         index = tree.node(index).next_sibling) {
        const HashNode& candidate = tree.node(index);
        const ProbeChild* peer = find_remote(remote, candidate.level, candidate.id);
        if (peer == nullptr) {
            decision.step = ProbeStep::ShapeMismatch;
            decision.missing_identified = true;
            decision.missing_level = candidate.level;
            decision.missing_id = candidate.id;
            decision.missing_name = candidate.name;
            return decision;
        }
        if (peer->hash == candidate.hash) {
            continue;
        }
        decision.next = probe_child_path(path, candidate.level, candidate.id);
        decision.local_hash = candidate.hash;
        decision.remote_hash = peer->hash;
        i64 value = 0;
        // A field leaf on both sides is the answer now: it has no children to ask about.
        if (local.value(index, value) && peer->has_value) {
            decision.step = ProbeStep::Leaf;
            decision.has_values = true;
            decision.local_value = value;
            decision.remote_value = peer->value;
            return decision;
        }
        decision.step = ProbeStep::Descend;
        return decision;
    }
    // Every child agrees and the parents do not: the producer folded them in another order.
    decision.step = ProbeStep::ShapeMismatch;
    return decision;
}

}  // namespace

ProbeDecision probe_compare(const RecordedStateTree& local, const ProbePath& path,
                            Span<const ProbeChild> remote) noexcept {
    ProbeDecision decision;
    decision.next = path;
    const u32 node = find_node(local.tree(), path);
    if (node == HashNode::kNoNode) {
        decision.step = ProbeStep::ShapeMismatch;
        return decision;
    }
    const HashNode& here = local.tree().node(node);
    decision.local_hash = here.hash;
    if (here.child_count != remote.size()) {
        decision.step = ProbeStep::ShapeMismatch;
        return decision;
    }
    // `compare()` counts the root in its depth: a path of `depth` nodes below it is `depth + 1`.
    if (here.child_count == 0 || path.depth + 1 >= determinism::kHashDepth) {
        decision.step = ProbeStep::Leaf;
        return decision;
    }
    return first_difference(local, node, path, remote);
}

void name_divergence(determinism::FieldDivergence& out) noexcept {
    const determinism::Divergence& path = out.path;
    if (path.missing_identified) {
        if (path.missing_level == HashLevel::Entity) {
            out.entity = path.missing_id;
        } else if (path.missing_level == HashLevel::Component) {
            out.component = path.missing_id;
            out.component_name = path.missing_name;
        } else if (path.missing_level == HashLevel::Field) {
            out.field = path.missing_id;
            out.field_name = path.missing_name;
        }
    }
    for (u32 index = 0; index < path.depth && index < determinism::kHashDepth; ++index) {
        if (path.levels[index] == HashLevel::Entity) {
            out.entity = path.ids[index];
        } else if (path.levels[index] == HashLevel::Component) {
            out.component = path.ids[index];
            out.component_name = path.names[index];
        } else if (path.levels[index] == HashLevel::Field) {
            out.field = path.ids[index];
            out.field_name = path.names[index];
        }
    }
}

}  // namespace cy::net
