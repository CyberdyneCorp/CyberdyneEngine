// SPDX-License-Identifier: MIT
#include "play_state.h"

#include <cy/abi/errors.h>
#include <cy/core/base/diagnostic_sink.h>
#include <cy/core/memory/hash.h>
#include <cy/scene/components.h>
#include <cy/scene/node.h>

#include <algorithm>
#include <cstring>

namespace cy::game_backend {
namespace {

/// "CYPLAY" and the way it is written, which is another whenever any `keep` is.
constexpr u64 kMagic = 0x0001'5941'4C50'5943ULL;
constexpr u64 kSeed = 0x6D65'6E75'2D61'6E64ULL;

struct Header {
    u64 magic = kMagic;
    u64 world = 0;
    u64 size = 0;
    u64 digest = 0;
};
static_assert(sizeof(Header) == 32);

/// How many steps a state is put back in, that it is asked for in included.
constexpr u32 kSteps = 2;

[[nodiscard]] bool has_moving_body(const scene::serialization::World& world) noexcept {
    return std::ranges::any_of(world.nodes(), [&world](const auto& node) {
        return node.live && std::ranges::any_of(node.components(), [&world](const auto& component) {
                   const auto* const type = world.type(component.file_type);
                   return type != nullptr && world.text(type->name) == "RigidBody";
               });
    });
}

}  // namespace

// --- Taking it down ------------------------------------------------------------------------------

CyResult PlayState::save(Span<u8> out, u64& size) noexcept {
    if (out.empty() || taken_.empty()) {
        if (const char* why = unsaveable(); why != nullptr) {
            return abi::report(CY_RESULT_UNAVAILABLE, why);
        }
        if (Status taken = take_down(); !taken) {
            taken_.clear();
            return abi::report(taken.error());
        }
    }
    size = taken_.size();
    if (out.empty()) {
        return CY_RESULT_OK;
    }
    if (out.size() < taken_.size()) {
        return abi::report(CY_RESULT_BUFFER_TOO_SMALL,
                           "play_state_save: the state is larger than the buffer");
    }
    std::memcpy(out.data(), taken_.data(), taken_.size());
    taken_.clear();
    return CY_RESULT_OK;
}

const char* PlayState::unsaveable() const noexcept {
    if (steps_left_ != 0U) {
        return "play_state_save: the world is still being put back into another state";
    }
    if (parts_.session->clock().tick() == 0U) {
        return "play_state_save: the world has not made a step yet";
    }
    if (const char* why = parts_.spawn->log().lost(); why != nullptr) {
        return why;
    }
    if (parts_.binding->reshaped) {
        return "play_state_save: the module made, destroyed or hung elsewhere an entity by itself, "
               "and not through spawn";
    }
    if (parts_.characters->count() > 0U || has_moving_body(*parts_.authored)) {
        return "play_state_save: the world has characters or bodies that the solver moves, whose "
               "motion is not in a state";
    }
    return nullptr;
}

u64 PlayState::fingerprint() const noexcept {
    const std::string_view text = parts_.session->restore_target();
    return hash_bytes(text.data(), text.size(), kSeed);
}

Status PlayState::take_down() noexcept {
    taken_.clear();
    if (Status headed = taken_.resize(sizeof(Header)); !headed) {
        return headed;
    }
    StateArchive archive(taken_);
    std::vector<PlayLog::Entry> entries = parts_.spawn->log().entries();
    auto ready = static_cast<u32>(parts_.spawn->log().ready());
    keep_log(archive, entries, ready);
    u64 tick = parts_.session->clock().tick();
    archive(tick);
    keep_services(archive);
    if (!archive.ok()) {
        return fail(ErrorCode::OutOfMemory, "play_state_save: there is no room for the state");
    }
    Header header;
    header.world = fingerprint();
    header.size = taken_.size() - sizeof(Header);
    header.digest = hash_bytes(taken_.data() + sizeof(Header), header.size, kSeed);
    std::memcpy(taken_.data(), &header, sizeof(header));
    return ok();
}

// --- What there is of it -------------------------------------------------------------------------

void PlayState::keep_log(StateArchive& archive, std::vector<PlayLog::Entry>& entries,
                         u32& ready) noexcept {
    auto count = static_cast<u32>(entries.size());
    archive(count, ready);
    if (archive.reading()) {
        entries.clear();
    }
    for (u32 index = 0; index < count && archive.ok(); ++index) {
        if (archive.reading()) {
            entries.emplace_back();
        }
        PlayLog::Entry& entry = entries[index];
        archive(entry.kind, entry.row, entry.entity);
        if (entry.kind == PlayLog::Kind::Copy) {
            archive(entry.parent, entry.placement);
        }
    }
    if (ready > count) {
        archive.refuse();
    }
}

void PlayState::keep_services(StateArchive& archive) noexcept {
    keep_nodes(archive);
    parts_.keep_scripts(parts_.user, archive);
    parts_.navigation->keep(archive);
    parts_.fog->keep(archive);
}

void PlayState::keep_nodes(StateArchive& archive) noexcept {
    const auto rows = static_cast<u32>(parts_.authored->nodes().size());
    const auto there = [this](u32 row) {
        return parts_.session->tree()->node(parts_.session->entity_at(row)).valid();
    };
    u32 count = 0;
    for (u32 row = 0; row < rows; ++row) {
        count += there(row) ? 1U : 0U;
    }
    const u32 living = count;
    archive(count);
    if (count != living) {
        archive.refuse();  // the log would have made the same ones
    }
    for (u32 row = 0; row < rows && archive.ok(); ++row) {
        if (there(row)) {
            keep_node(archive, row);
        }
    }
}

void PlayState::keep_node(StateArchive& archive, u32 row) const noexcept {
    ecs::World& world = *parts_.session->world();
    const scene::SceneComponents& ids = parts_.session->tree()->components();
    const ecs::Entity entity = parts_.session->entity_at(row);
    auto* const place = world.get_mut<scene::LocalTransform>(entity, ids.local_transform);
    auto* const flags = world.get_mut<scene::NodeFlags>(entity, ids.flags);
    if (place == nullptr || flags == nullptr) {
        archive.refuse();
        return;
    }
    archive(place->value, flags->visible, flags->enabled);
}

// --- Going on from it ----------------------------------------------------------------------------

CyResult PlayState::check(Span<const u8> bytes, u64 world) noexcept {
    Header header;
    if (bytes.size() < sizeof(header)) {
        return abi::report(CY_RESULT_INVALID_ARGUMENT, "play_state_restore: the state is cut off");
    }
    std::memcpy(&header, bytes.data(), sizeof(header));
    if ((header.magic & 0xFFFF'FFFF'FFFFULL) != (kMagic & 0xFFFF'FFFF'FFFFULL)) {
        return abi::report(CY_RESULT_INVALID_ARGUMENT, "play_state_restore: this is no state");
    }
    if (header.magic != kMagic) {
        return abi::report(CY_RESULT_VERSION_MISMATCH,
                           "play_state_restore: another version of the engine wrote the state");
    }
    if (header.size != bytes.size() - sizeof(header) ||
        header.digest !=
            hash_bytes(bytes.data() + sizeof(header), static_cast<usize>(header.size), kSeed)) {
        return abi::report(CY_RESULT_INVALID_ARGUMENT, "play_state_restore: the state is damaged");
    }
    if (header.world != world) {
        return abi::report(CY_RESULT_NOT_FOUND,
                           "play_state_restore: the state is of another world, or of this one "
                           "before it was changed");
    }
    return CY_RESULT_OK;
}

CyResult PlayState::restore(Span<const u8> bytes) noexcept {
    if (steps_left_ != 0U) {
        return abi::report(CY_RESULT_ALREADY_EXISTS,
                           "play_state_restore: the world is already being put back");
    }
    if (const CyResult good = check(bytes, fingerprint()); good != CY_RESULT_OK) {
        return good;
    }
    pending_.clear();
    if (Status copied = pending_.append(bytes.subspan(sizeof(Header))); !copied) {
        return abi::report(copied.error());
    }
    StateArchive archive(pending_.span());
    u32 ready = 0;
    keep_log(archive, entries_, ready);
    // What this world has made so far, the other has to have begun with.
    const std::vector<PlayLog::Entry>& own = parts_.spawn->log().entries();
    if (!archive.ok() || parts_.spawn->log().lost() != nullptr || own.size() > ready ||
        !std::equal(own.begin(), own.end(), entries_.begin())) {
        return abi::report(CY_RESULT_UNAVAILABLE,
                           "play_state_restore: this world has already gone its own way; ask in "
                           "its first step");
    }
    ready_ = ready;
    steps_left_ = kSteps;
    if (!repeat(own.size(), ready_)) {
        steps_left_ = 0;
        (void)parts_.requests->request(CY_PLAY_REQUEST_RESTART);
        return abi::report(CY_RESULT_INTERNAL,
                           "play_state_restore: what was made in the saved world does not come out "
                           "the same in this one, which has to be started over");
    }
    return CY_RESULT_OK;
}

bool PlayState::repeat(usize from, usize to) noexcept {
    return std::all_of(entries_.begin() + static_cast<std::ptrdiff_t>(from),
                       entries_.begin() + static_cast<std::ptrdiff_t>(to),
                       [this](const PlayLog::Entry& entry) {
                           return entry.kind == PlayLog::Kind::Wake
                                      ? parts_.wake(parts_.user, entry.row).has_value()
                                      : parts_.spawn->repeat(entry);
                       });
}

Status PlayState::step_over() noexcept {
    if (steps_left_ == 0U) {
        return ok();
    }
    --steps_left_;
    if (steps_left_ != 0U) {
        return ok();
    }
    const bool back = put_back();
    pending_.clear();
    entries_.clear();
    if (!back) {
        emit_diagnostic(DiagnosticSeverity::Error, "play",
                        "a saved state could not be put back; the world starts over");
        (void)parts_.requests->request(CY_PLAY_REQUEST_RESTART);
    }
    return ok();
}

bool PlayState::put_back() noexcept {
    StateArchive archive(pending_.span());
    u32 ready = 0;
    std::vector<PlayLog::Entry> entries;
    keep_log(archive, entries, ready);
    u64 tick = 0;
    archive(tick);
    if (!repeat(ready_, entries_.size())) {
        return false;
    }
    // A node's place and flags are written as a behaviour writes them, and found as those are.
    parts_.presence->note(*parts_.session, *parts_.authored);
    keep_services(archive);
    if (!archive.ok() || !archive.spent()) {
        return false;
    }
    if (!parts_.presence->update(*parts_.session, *parts_.characters)) {
        return false;
    }
    parts_.session->go_on_from(tick);
    return true;
}

}  // namespace cy::game_backend
