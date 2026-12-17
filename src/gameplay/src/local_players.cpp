// SPDX-License-Identifier: MIT
// Local players: the humans at this machine, each with their own viewport, input user and listener.

#include <cy/gameplay/local_players.h>

namespace cy::gameplay {

Status LocalPlayers::check_free(const LocalPlayer& candidate) const noexcept {
    for (u32 index = 0; index < count_; ++index) {
        const LocalPlayer& owned = players_[index];
        if (owned.participant == candidate.participant) {
            return fail(ErrorCode::AlreadyExists, "that participant already has local resources");
        }
        if (owned.index == candidate.index) {
            return fail(ErrorCode::AlreadyExists, "that local-player index is taken");
        }
        if (owned.input_user == candidate.input_user) {
            return fail(ErrorCode::AlreadyExists,
                        "that input user belongs to another local player; two players cannot share "
                        "one context stack or rebinding profile");
        }
        if (owned.listener == candidate.listener) {
            return fail(ErrorCode::AlreadyExists, "that listener belongs to another local player");
        }
        if (owned.viewport.overlaps(candidate.viewport)) {
            return fail(ErrorCode::AlreadyExists, "that viewport overlaps another local player's");
        }
    }
    return ok();
}

Status LocalPlayers::add(const GameSession& session, ParticipantId participant,
                         ViewportRect viewport, u32 input_user, u32 listener) noexcept {
    const Participant* record = session.participant(participant);
    if (record == nullptr) {
        return fail(ErrorCode::NotFound, "the session has no such participant");
    }
    if (record->kind != ParticipantKind::LocalHuman || record->local_player == kNoLocalPlayer) {
        return fail(ErrorCode::InvalidArgument,
                    "only a local human has local resources; a remote participant, a bot or a "
                    "spectator needs no viewport, input user or listener");
    }
    if (viewport.empty()) {
        return fail(ErrorCode::InvalidArgument, "a local player's viewport needs an area");
    }
    if (count_ >= kMaxLocalPlayers) {
        return fail(ErrorCode::OutOfRange, "more local players than the split-screen ceiling");
    }
    const LocalPlayer candidate{record->local_player, participant, viewport, input_user, listener};
    if (Status free = check_free(candidate); !free) {
        return free;
    }
    players_[count_++] = candidate;
    return ok();
}

void LocalPlayers::remove(ParticipantId participant) noexcept {
    for (u32 index = 0; index < count_; ++index) {
        if (players_[index].participant == participant) {
            players_[index] = players_[count_ - 1];
            players_[count_ - 1] = LocalPlayer{};
            --count_;
            return;
        }
    }
}

const LocalPlayer* LocalPlayers::find(ParticipantId participant) const noexcept {
    for (u32 index = 0; index < count_; ++index) {
        if (players_[index].participant == participant) {
            return &players_[index];
        }
    }
    return nullptr;
}

Status split_screen(u32 window_width, u32 window_height, u32 count, ViewportRect* out) noexcept {
    if (out == nullptr || count == 0 || count > 4) {
        return fail(ErrorCode::InvalidArgument, "split screen lays out one to four viewports");
    }
    const u32 columns = count == 1 ? 1U : 2U;
    const u32 rows = count <= 2 ? 1U : 2U;
    const u32 width = window_width / columns;
    const u32 height = window_height / rows;
    if (width == 0 || height == 0) {
        return fail(ErrorCode::InvalidArgument, "the window is too small to split");
    }
    for (u32 index = 0; index < count; ++index) {
        out[index] =
            ViewportRect{(index % columns) * width, (index / columns) * height, width, height};
    }
    return ok();
}

}  // namespace cy::gameplay
