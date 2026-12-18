// SPDX-License-Identifier: MIT
// Versioned snapshots of the overlay: what a save captures on the calling thread.
//
// `save-and-persistence` — "Consistent snapshots and background writing" — asks for the bounded
// main-thread cost of a capture to come from "versioning or copy-on-write of the chunks that hold
// persistent state — rather than by copying the world". The chunk is the region: the unit a save
// encodes, hashes and writes. Every change to a region stamps it with a version from the overlay's
// clock, and a refresh walks the overlay and the snapshot side by side in key order — both are
// sorted by `RegionKey` — copying a region only when its version moved. A region nobody touched
// since the last save costs one integer comparison, and the copy is bounded by what changed.

#include <cy/save/overlay.h>

#include <utility>

namespace cy::save {
namespace {

Status copy_entry(const Entry& source, Entry& out, Allocator& allocator) noexcept {
    out.id = source.id;
    out.kind = source.kind;
    out.template_asset = source.template_asset;
    out.owner = source.owner;
    out.dirty = source.dirty;
    for (const ComponentDelta& component : source.components) {
        ComponentDelta copy(allocator);
        copy.type = component.type;
        copy.schema_version = component.schema_version;
        if (Status cloned = component.record.clone_into(copy.record); !cloned) {
            return cloned;
        }
        if (Status pushed = out.components.push_back(std::move(copy)); !pushed) {
            return pushed;
        }
    }
    return ok();
}

/// Put `value` at `index`, either over what is there or in front of it.
template <class T>
Status place(Array<T>& items, usize index, T value, bool replace) noexcept {
    if (replace) {
        items[index] = std::move(value);
        return ok();
    }
    if (Status pushed = items.push_back(std::move(value)); !pushed) {
        return pushed;
    }
    for (usize position = items.size() - 1; position > index; --position) {
        std::swap(items[position - 1], items[position]);
    }
    return ok();
}

/// True when a reused region's flags no longer match the overlay's: a save committed and cleared
/// them in the overlay since this snapshot copied it. Flags are not part of what a save contains,
/// so they do not stamp a version; they are re-read here instead, which costs the entry count of a
/// region whose content did not move.
void sync_flags(const Region& source, Region& out) noexcept {
    out.residency = source.residency;
    if (out.dirty == source.dirty) {
        return;
    }
    out.dirty = source.dirty;
    for (usize index = 0; index < out.entries.size() && index < source.entries.size(); ++index) {
        out.entries[index].dirty = source.entries[index].dirty;
    }
}

int compare_fragments(const Fragment& left, const Fragment& right) noexcept {
    if (left.scope != right.scope) {
        return static_cast<u8>(left.scope) < static_cast<u8>(right.scope) ? -1 : 1;
    }
    if (left.type == right.type) {
        return 0;
    }
    return left.type < right.type ? -1 : 1;
}

}  // namespace

Status Overlay::copy_region_from(const Region& source, usize index, bool replace) noexcept {
    Region copy(*allocator_);
    copy.key = source.key;
    copy.residency = source.residency;
    copy.dirty = source.dirty;
    copy.version = source.version;
    for (const Entry& entry : source.entries) {
        Entry duplicate(*allocator_);
        if (Status copied = copy_entry(entry, duplicate, *allocator_); !copied) {
            return copied;
        }
        if (Status pushed = copy.entries.push_back(std::move(duplicate)); !pushed) {
            return pushed;
        }
    }
    return place(regions_, index, std::move(copy), replace);
}

Status Overlay::copy_fragment_from(const Fragment& source, usize index, bool replace) noexcept {
    Fragment copy(*allocator_);
    copy.scope = source.scope;
    copy.type = source.type;
    copy.schema_version = source.schema_version;
    copy.dirty = source.dirty;
    copy.version = source.version;
    if (Status cloned = source.record.clone_into(copy.record); !cloned) {
        return cloned;
    }
    return place(fragments_, index, std::move(copy), replace);
}

Status Overlay::refresh_regions(Overlay& snapshot, SnapshotReport& report) const noexcept {
    usize at = 0;
    for (const Region& region : regions_) {
        // Whatever the snapshot holds below this key, the overlay no longer does.
        while (at < snapshot.regions_.size() && snapshot.regions_[at].key < region.key) {
            snapshot.regions_.erase(at);
            ++report.regions_dropped;
        }
        const bool present =
            at < snapshot.regions_.size() && snapshot.regions_[at].key == region.key;
        if (present && snapshot.regions_[at].version == region.version) {
            sync_flags(region, snapshot.regions_[at]);
            ++report.regions_reused;
        } else {
            if (Status copied = snapshot.copy_region_from(region, at, present); !copied) {
                return copied;
            }
            ++report.regions_copied;
            report.entries_copied += static_cast<u32>(region.entries.size());
        }
        ++at;
    }
    while (at < snapshot.regions_.size()) {
        snapshot.regions_.erase(at);
        ++report.regions_dropped;
    }
    return ok();
}

Status Overlay::refresh_fragments(Overlay& snapshot, SnapshotReport& report) const noexcept {
    usize at = 0;
    for (const Fragment& fragment : fragments_) {
        while (at < snapshot.fragments_.size() &&
               compare_fragments(snapshot.fragments_[at], fragment) < 0) {
            snapshot.fragments_.erase(at);
        }
        const bool present = at < snapshot.fragments_.size() &&
                             compare_fragments(snapshot.fragments_[at], fragment) == 0;
        if (present && snapshot.fragments_[at].version == fragment.version) {
            snapshot.fragments_[at].dirty = fragment.dirty;
        } else {
            if (Status copied = snapshot.copy_fragment_from(fragment, at, present); !copied) {
                return copied;
            }
            ++report.fragments_copied;
        }
        ++at;
    }
    while (at < snapshot.fragments_.size()) {
        snapshot.fragments_.erase(at);
    }
    return ok();
}

Status Overlay::refresh_snapshot(Overlay& snapshot, SnapshotReport& report) const noexcept {
    report = SnapshotReport{};
    if (&snapshot == this) {
        return fail(ErrorCode::InvalidArgument, "an overlay cannot be its own snapshot");
    }
    if (snapshot.snapshot_of_ != lineage_) {
        // Versions are only comparable within one lineage, so anything else starts from nothing.
        snapshot.clear();
        snapshot.snapshot_of_ = lineage_;
        report.rebuilt = true;
    }
    snapshot.content_version_ = content_version_;
    snapshot.simulation_point_ = simulation_point_;
    snapshot.owners_.clear();
    for (const TypeOwner& owner : owners_) {
        if (Status pushed = snapshot.owners_.push_back(owner); !pushed) {
            return pushed;
        }
    }
    Status regions = refresh_regions(snapshot, report);
    Status fragments = regions ? refresh_fragments(snapshot, report) : regions;
    if (!fragments) {
        // A half-refreshed snapshot is not a snapshot of anything: the next refresh rebuilds it.
        snapshot.snapshot_of_ = 0;
    }
    return fragments;
}

}  // namespace cy::save
