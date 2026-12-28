// SPDX-License-Identifier: MIT
// What a game makes while it plays: `PlaySession::copy_node`, and what becomes of a node that is
// destroyed.
//
// A COPY IS A ROW OF THE AUTHORED WORLD. The renderer, the picks, the animation, the marks and the
// digests all read that world, so a copy made there is in every one of them; made only in the
// scene tree it would be simulated and never seen. What keeps "stop restores exactly" true is that
// such rows are added after the authored ones, with identities no document issues, and that
// `drop_copies` takes them away.
//
// ROWS ARE USED AGAIN. A game trains and loses soldiers for hours, and every reader walks the rows
// each frame and keys what it caches by identity. So the rows of a copy that is gone go, together
// and with the same identities, to the next copy of as many nodes.

#include <cy/gameplay/play/joints.h>
#include <cy/gameplay/play/session.h>
#include <cy/scene/node.h>

#include <algorithm>
#include <bit>

namespace cy::gameplay {
namespace {

namespace ser = scene::serialization;

/// The first ordinal of a copy. The document counts its own from one, so none of its nodes, nor one
/// the author adds during play, has the identity of a copy.
constexpr u64 kFirstCopy = u64{1} << 48U;

/// The placement a game asks a copy for, at the size its author made it.
[[nodiscard]] Transform at_size(const Transform& placement, const Transform& authored) noexcept {
    Transform out = placement;
    out.scale = Vec3{placement.scale.x * authored.scale.x, placement.scale.y * authored.scale.y,
                     placement.scale.z * authored.scale.z};
    return out;
}

/// Where in `rows` `row` is, or its size.
[[nodiscard]] usize place_of(Span<const u32> rows, u32 row) noexcept {
    return static_cast<usize>(std::ranges::find(rows, row) - rows.begin());
}

}  // namespace

ecs::Entity PlaySession::entity_at(u32 row) const noexcept {
    return row < entities_.size() ? entities_[row] : ecs::Entity{};
}

u32 PlaySession::row_of(ecs::Entity entity) const noexcept {
    const auto* const found = std::ranges::find(simulated_, entity, &Simulated::entity);
    return entity.valid() && found != simulated_.end() ? found->node : ser::WorldNode::kNoParent;
}

u32 PlaySession::origin_of(u32 row) const noexcept {
    const bool copied = row < origins_.size() && origins_[row] != ser::WorldNode::kNoParent;
    return copied ? origins_[row] : row;
}

Expected<CopiedNode, Error> PlaySession::copy_node(u32 row, const Transform& placement,
                                                   ecs::Entity parent) noexcept {
    if (state_ == PlayState::Editing || !world_) {
        return fail(ErrorCode::Unavailable, "play: a node is copied only inside a session");
    }
    if (parent.valid() && !tree_->node(parent).valid()) {
        return fail(ErrorCode::NotFound, "play: the parent of a copy is not a live node");
    }
    Array<u32> sources(*allocator_);
    if (Status listed = list_authored(origin_of(row), sources); !listed) {
        return make_unexpected(listed.error());
    }
    const auto count = static_cast<u32>(sources.size());
    const Expected<u32, Error> first = take_rows(count);
    if (!first) {
        return make_unexpected(first.error());
    }
    CopiedNode copy{{}, *first, count};
    Status made = write_copy(sources.span(), *first, placement);
    made = made ? simulate_copy(copy, parent) : made;
    if (!made) {
        abandon_copy(copy);
        return make_unexpected(made.error());
    }
    copy.root = entities_[*first];
    report_.copied += count;
    report_.copies += count;
    return copy;
}

Status PlaySession::list_authored(u32 row, Array<u32>& out) const noexcept {
    const Array<ser::WorldNode>& nodes = authored_->nodes();
    if (row >= nodes.size() || !nodes[row].live) {
        return fail(ErrorCode::NotFound, "play: there is no authored node to copy");
    }
    if (Status listed = out.push_back(row); !listed) {
        return listed;
    }
    for (usize index = 0; index < out.size(); ++index) {
        for (u32 below = 0; below < nodes.size(); ++below) {
            if (!nodes[below].live || nodes[below].parent != out[index]) {
                continue;
            }
            if (Status listed = out.push_back(below); !listed) {
                return listed;
            }
        }
    }
    return ok();
}

bool PlaySession::holds_copy(u32 row) const noexcept {
    const Array<ser::WorldNode>& nodes = authored_->nodes();
    return row < nodes.size() && nodes[row].ordinal == kFirstCopy + row;
}

Expected<u32, Error> PlaySession::take_rows(u32 count) noexcept {
    for (CopiedRows& rows : copied_rows_) {
        if (rows.alive == 0 && rows.count == count && holds_copy(rows.first)) {
            rows.alive = count;
            return rows.first;
        }
    }
    const u32 first = static_cast<u32>(authored_->nodes().size());
    const u64 next = authored_->next_ordinal();
    Status added = copied_rows_.push_back({first, count, count});
    for (u32 index = 0; added && index < count; ++index) {
        const auto row = authored_->create_node_with_ordinal(kFirstCopy + first + index,
                                                             ser::WorldNode::kNoParent);
        added = row ? ok() : Status(make_unexpected(row.error()));
        if (row) {
            // Not there until it is written.
            authored_->nodes()[*row].live = false;
        }
    }
    authored_->set_next_ordinal(next);
    added = added ? entities_.resize(authored_->nodes().size()) : added;
    const usize known = origins_.size();
    added = added ? origins_.resize(authored_->nodes().size()) : added;
    if (!added) {
        return make_unexpected(added.error());
    }
    // A row between the last ones and these is one the author added during play.
    std::fill(origins_.begin() + static_cast<isize>(known), origins_.end(),
              ser::WorldNode::kNoParent);
    return first;
}

Status PlaySession::write_copy(Span<const u32> sources, u32 first,
                               const Transform& placement) noexcept {
    Array<ser::WorldNode>& nodes = authored_->nodes();
    for (u32 index = 0; index < sources.size(); ++index) {
        const u32 source = sources[index];
        ser::WorldNode& node = nodes[first + index];
        if (Status copied = authored_->copy_authored(source, first + index); !copied) {
            return copied;
        }
        node.parent = index == 0
                          ? ser::WorldNode::kNoParent
                          : first + static_cast<u32>(place_of(sources, nodes[source].parent));
        node.live = true;
        node.absent = false;
        origins_[first + index] = source;
        entities_[first + index] = {};
        // Play has moved the source since it was authored.
        const auto* const authored = std::ranges::find(simulated_, source, &Simulated::node);
        Transform stood;
        if (authored != simulated_.end()) {
            stood = authored->before;
        } else {
            (void)ser::transform_of(*authored_, node, stood);
        }
        (void)ser::set_transform(*authored_, node, index == 0 ? at_size(placement, stood) : stood);
        // What names a node of the original names the same node of the copy.
        for (ser::WorldComponent& component : node.components()) {
            for (ser::WorldField& field : component.fields()) {
                if (field.value.kind != ser::WorldValueKind::Entity) {
                    continue;
                }
                const auto named = std::ranges::find_if(sources, [&](u32 row) {
                    return nodes[row].identity == std::bit_cast<u64>(field.value.integer);
                });
                if (named != sources.end()) {
                    field.value.integer = std::bit_cast<i64>(
                        nodes[first + static_cast<usize>(named - sources.begin())].identity);
                }
            }
        }
    }
    return ok();
}

Status PlaySession::simulate_copy(const CopiedNode& copy, ecs::Entity parent) noexcept {
    const Array<ser::WorldNode>& nodes = authored_->nodes();
    const usize before = simulated_.size();
    for (u32 row = copy.row; row < copy.row + copy.count; ++row) {
        const ecs::Entity under = row == copy.row ? parent : entities_[nodes[row].parent];
        if (Status made = spawn_authored(nodes[row], row, under); !made) {
            return made;
        }
        const Simulated entry = simulated_[simulated_.size() - 1];
        if (Status named = name_authored(entry); !named) {
            return named;
        }
        // The copied node itself is there to be used: its author may have turned the original off
        // so that it is only ever a pattern.
        if (Status flagged = row == copy.row ? ok() : flag_authored(entry); !flagged) {
            return flagged;
        }
        if (Status solid = attach_physics(nodes[row], entry.entity); !solid) {
            return solid;
        }
    }
    CY_ASSERT_MSG(simulated_.size() == before + copy.count, "a copied node was not simulated");
    place_copy(copy);
    return join_copy(copy);
}

void PlaySession::abandon_copy(const CopiedNode& copy) noexcept {
    if (const scene::Node root = tree_->node(entities_[copy.row]); root.valid()) {
        (void)tree_->destroy_node(root);
    }
    const auto [gone, end] = std::ranges::remove_if(simulated_, [&copy](const Simulated& entry) {
        return entry.node >= copy.row && entry.node < copy.row + copy.count;
    });
    (void)simulated_.resize(static_cast<usize>(gone - simulated_.begin()));
    for (u32 row = copy.row; row < copy.row + copy.count; ++row) {
        authored_->nodes()[row].live = false;
        entities_[row] = {};
    }
    for (CopiedRows& rows : copied_rows_) {
        rows.alive = rows.first == copy.row ? 0U : rows.alive;
    }
}

void PlaySession::place_copy(const CopiedNode& copy) noexcept {
    const scene::SceneComponents& ids = tree_->components();
    for (u32 row = copy.row; row < copy.row + copy.count; ++row) {
        const ecs::Entity entity = entities_[row];
        const auto* own = world_->get<scene::LocalTransform>(entity, ids.local_transform);
        const auto* above =
            world_->get<scene::WorldTransform>(world_->parent_of(entity), ids.world_transform);
        auto* stands = world_->get_mut<scene::WorldTransform>(entity, ids.world_transform);
        if (own != nullptr && stands != nullptr) {
            stands->value = above != nullptr ? above->value * own->value : own->value;
        }
    }
}

Status PlaySession::join_copy(const CopiedNode& copy) noexcept {
    const auto jointed = [this](const Simulated& entry) {
        const auto joint = authored_joint(*authored_, authored_->nodes()[entry.node]);
        return joint.has_value() || joint.error().code != ErrorCode::NotFound;
    };
    const Span<const Simulated> made(simulated_.data() + (simulated_.size() - copy.count),
                                     copy.count);
    if (std::ranges::none_of(made, jointed)) {
        return ok();
    }
    // A joint names two bodies, which are made by the bridge's next look.
    if (Status synced = bridge_->sync(); !synced) {
        return synced;
    }
    for (const Simulated& entry : made) {
        if (Status joined = attach_joint(entry); !joined) {
            return joined;
        }
    }
    return bridge_->sync();
}

Status PlaySession::settle_presence() noexcept {
    usize kept = 0;
    for (const Simulated& entry : simulated_) {
        const scene::Node node = tree_->node(entry.entity);
        const bool copied = origin_of(entry.node) != entry.node;
        if (copied && (!node.valid() || !holds_copy(entry.node))) {
            retire_copy(entry);
            continue;
        }
        authored_->nodes()[entry.node].absent = !node.effective_visible();
        simulated_[kept] = entry;
        ++kept;
    }
    return simulated_.resize(kept);
}

void PlaySession::retire_copy(const Simulated& entry) noexcept {
    if (holds_copy(entry.node)) {
        authored_->nodes()[entry.node].live = false;
    } else {
        // The author's whole document was sent again over the played one, which had no copy in it.
        origins_[entry.node] = ser::WorldNode::kNoParent;
        if (const scene::Node node = tree_->node(entry.entity); node.valid()) {
            (void)tree_->destroy_node(node);
        }
    }
    entities_[entry.node] = {};
    for (CopiedRows& rows : copied_rows_) {
        if (entry.node >= rows.first && entry.node < rows.first + rows.count) {
            --rows.alive;
        }
    }
    if (report_.copies > 0) {
        --report_.copies;
    }
}

void PlaySession::drop_copies() noexcept {
    const auto authored = [this](const Simulated& entry) {
        return origin_of(entry.node) == entry.node;
    };
    const auto dropped = std::ranges::stable_partition(simulated_, authored);
    (void)simulated_.resize(simulated_.size() - static_cast<usize>(std::ranges::size(dropped)));
    Array<ser::WorldNode>& nodes = authored_->nodes();
    for (u32 row = 0; row < std::min(origins_.size(), nodes.size()); ++row) {
        nodes[row].live = nodes[row].live && origin_of(row) == row;
    }
    // One the author added during play keeps its row, and so do the copies before it.
    while (!nodes.empty() && origin_of(static_cast<u32>(nodes.size() - 1)) != nodes.size() - 1) {
        nodes.pop_back();
    }
    origins_.clear();
    copied_rows_.clear();
    report_.copies = 0;
}

}  // namespace cy::gameplay
