// SPDX-License-Identifier: MIT
// NetplaySession, the server's half: hosting, the players joining and leaving, the fixed tick
// that applies everyone's inputs, and the record a rewound shot reads. See
// cy/game_backend/netplay.h.

#include <cy/abi/host.h>
#include <cy/game_backend/netplay.h>

#include <algorithm>
#include <cmath>
#include <cstring>

#include "netplay_internal.h"

namespace cy::netplay {

Status NetplaySession::host(net::DatagramSocket& socket, const net::crypto::Key& secret,
                            ecs::Entity local, net::crypto::EntropySource entropy,
                            u64 now_us) noexcept {
    net::SecureConfig secure;
    secure.accept_connections = true;
    secure.server_secret = secret;
    secure.max_connections = config_.max_players;
    secure.entropy = entropy;
    if (Status prepared = prepare(socket, secure); !prepared) {
        return prepared;
    }
    // EVERY AVATAR IN EVERY SNAPSHOT. The default band table updates a nearby moving entity
    // every third tick, which suits a crowd and not a duel: a client whose frame for tick T held
    // an avatar's state from T - 2 would draw it, and shoot at it, where the server no longer has
    // it. A handful of players fits any budget at full rate.
    net::ReplicatorConfig replication;
    for (net::BandPolicy& band : replication.bands.policies) {
        if (band.interval_ticks != 0) {
            band = net::BandPolicy{1, 100, 1};
        }
    }
    replicator_ = std::make_unique<net::WorldReplicator>(*allocator_, *world_.world, schemas_,
                                                         replication);
    if (Status ready = replicator_->initialize(); !ready) {
        return ready;
    }
    net::ServerHostConfig host;
    host.scope = scope();
    host.maximum_peers = config_.max_players - 1U;
    host.tick_rate_hz = config_.tick_rate_hz;
    host.snapshot_interval_ticks = config_.snapshot_interval_ticks;
    host.budget.bytes_per_tick = config_.budget_bytes_per_snapshot;
    // Two seconds either way: a client's labels lead the server by a round trip, and a stalled
    // one catches up through the late path rather than being refused.
    host.command_window_ticks = config_.tick_rate_hz * 2U;
    host.simulate = &NetplaySession::on_simulate;
    host.simulate_user = this;
    host.on_peer = &NetplaySession::on_peer;
    host.on_peer_user = this;
    server_ = std::make_unique<net::ServerHost>(*allocator_, *transport_, *world_.world,
                                                *replicator_, host);
    history_ = std::make_unique<net::ProxyHistory>(*allocator_, config_.rewind_window_ticks + 8U);
    role_ = NetRole::Server;
    now_us_ = now_us;
    host_peer_ = net::PeerId::make(kHostSlot, 1);

    // THE HOST IS PLAYER 1, on the game's own entity, through the same door as everyone else.
    NetPlayer self;
    self.id = 1;
    self.entity = local;
    self.local = true;
    local_entity_ = local;
    local_player_ = 1;
    if (Status spawned = spawn_avatar(self, host_peer_); !spawned) {
        leave();
        return spawned;
    }
    if (Status pushed = players_.push_back(self); !pushed) {
        leave();
        return pushed;
    }
    view_ = net::InterpolationView{};
    view_.valid = true;
    return ok();
}

Status NetplaySession::spawn_avatar(NetPlayer& player, net::PeerId owner) noexcept {
    ecs::World& world = *world_.world;
    if (!world.has(player.entity, avatar_)) {
        Avatar initial;
        if (Status added = world.add(player.entity, avatar_, &initial); !added) {
            return added;
        }
    }
    const Vec3 feet = spawn_for(player.id);
    const f32 height = config_.avatar.height;
    if (detail::controller_of(world_, player.entity) != nullptr) {
        (void)world_.characters->destroy(abi::to_abi(player.entity));
    }
    if (Status made = make_character(player.entity, feet + Vec3{0.0F, (height * 0.5F) + 0.02F, 0.0F},
                                     height);
        !made) {
        return made;
    }
    const Expected<net::NetworkId, Error> id =
        replicator_->replicate(player.entity, kAvatarPrefab, owner);
    if (!id) {
        return make_unexpected(id.error());
    }
    player.net_id = *id;
    player.active = true;
    applied_[player.id] = Applied{};
    applied_[player.id].peer = owner;
    Avatar* avatar = avatar_of(player.entity);
    avatar->player = player.id;
    avatar->flags = kAvatarActive;
    return ok();
}

// --- Membership ----------------------------------------------------------------------------------

void NetplaySession::on_peer(void* user, net::PeerId peer, bool joined) noexcept {
    auto* self = static_cast<NetplaySession*>(user);
    if (joined) {
        self->admit(peer);
    } else {
        self->release(peer);
    }
}

NetPlayer* NetplaySession::find_peer(net::PeerId peer) noexcept {
    for (NetPlayer& player : players_) {
        if (applied_[player.id].peer == peer) {
            return &player;
        }
    }
    return nullptr;
}

void NetplaySession::admit(net::PeerId peer) noexcept {
    // The lowest free player number: a player who leaves and another who joins reuse it, and the
    // list a scoreboard shows stays short.
    u32 id = 0;
    for (u32 candidate = 2; candidate <= config_.max_players && id == 0; ++candidate) {
        id = find_player(candidate) == nullptr ? candidate : 0;
    }
    const Expected<ecs::Entity, Error> entity = world_.world->create();
    if (id == 0 || !entity) {
        return;
    }
    NetPlayer player;
    player.id = id;
    player.entity = *entity;
    if (!spawn_avatar(player, peer) || !players_.push_back(player)) {
        (void)world_.characters->destroy(abi::to_abi(*entity));
        (void)world_.world->destroy(*entity);
        return;
    }
    std::sort(players_.begin(), players_.end(),
              [](const NetPlayer& a, const NetPlayer& b) noexcept { return a.id < b.id; });
}

void NetplaySession::release(net::PeerId peer) noexcept {
    for (usize index = 0; index < players_.size(); ++index) {
        const NetPlayer player = players_[index];
        if (player.local || applied_[player.id].peer != peer) {
            continue;
        }
        (void)world_.characters->destroy(abi::to_abi(player.entity));
        // A destroyed entity is despawned on every client by the replicator's next gather.
        (void)world_.world->destroy(player.entity);
        applied_[player.id] = Applied{};
        for (usize later = index + 1; later < players_.size(); ++later) {
            players_[later - 1] = players_[later];
        }
        players_.pop_back();
        return;
    }
}

// --- The tick ------------------------------------------------------------------------------------

void NetplaySession::on_simulate(void* user, ecs::World& /*world*/, u64 tick,
                                 Span<const net::AppliedCommand> commands) noexcept {
    static_cast<NetplaySession*>(user)->simulate(tick, commands);
}

void NetplaySession::simulate(u64 tick, Span<const net::AppliedCommand> commands) noexcept {
    for (Applied& applied : applied_) {
        applied.this_tick = false;
    }
    // In (tick issued, peer, arrival) order — `ServerHost::collect_due`'s — so two runs that heard
    // the same inputs apply them in the same order.
    for (const net::AppliedCommand& command : commands) {
        if (command.kind == net::AppliedCommand::Kind::Command) {
            apply_command(command, tick);
        }
    }
    for (NetPlayer& player : players_) {
        apply_queued(player);
    }
    publish_avatars();
    record_proxies(tick);
}

void NetplaySession::apply_command(const net::AppliedCommand& command, u64 tick) noexcept {
    NetPlayer* player = find_peer(command.peer);
    if (player == nullptr) {
        return;
    }
    if (command.command.type == kEventCommand && command.command.payload_size >= 4) {
        NetEvent event;
        std::memcpy(&event.type, command.command.payload, 4);
        const u32 floats = std::min<u32>((command.command.payload_size - 4U) / 4U, kEventValues);
        std::memcpy(event.values, command.command.payload + 4, static_cast<usize>(floats) * 4U);
        event.from = player->id;
        event.tick = tick;
        push_event(event);
        return;
    }
    NetInput input;
    if (!decode_input(command.command, input)) {
        return;
    }
    if (command.tick > command.command.tick) {
        ++stats_.inputs_late;
    }
    Applied& applied = applied_[player->id];
    if (applied.queued == kInputQueue) {
        // Far behind: the oldest goes now rather than the newest being dropped.
        step_player(*player, applied.queue[0]);
        for (u32 index = 1; index < applied.queued; ++index) {
            applied.queue[index - 1] = applied.queue[index];
        }
        --applied.queued;
    }
    applied.queue[applied.queued++] = input;
}

void NetplaySession::apply_queued(NetPlayer& player) noexcept {
    Applied& applied = applied_[player.id];
    // One a tick; two while the queue is longer than the backlog it may hold, so a player whose
    // client sent two for one tick catches up rather than falling further behind.
    const u32 count = applied.queued > kBacklog ? 2U : std::min(applied.queued, 1U);
    for (u32 taken = 0; taken < count; ++taken) {
        step_player(player, applied.queue[0]);
        for (u32 index = 1; index < applied.queued; ++index) {
            applied.queue[index - 1] = applied.queue[index];
        }
        --applied.queued;
    }
}

void NetplaySession::step_player(NetPlayer& player, NetInput input) noexcept {
    if (!player.active) {
        // Down: the input still counts — its sequence is acknowledged, its aim recorded — and moves
        // nothing. The owner's prediction does the same with the same flag.
        input.velocity_x = 0.0F;
        input.velocity_z = 0.0F;
        input.jump_speed = 0.0F;
    }
    (void)apply_input(player.entity, input);
    Applied& applied = applied_[player.id];
    const u32 held = applied.this_tick ? applied.input.buttons : 0U;
    applied.input = input;
    applied.input.buttons |= held;
    applied.sequence = input.sequence;
    applied.this_tick = true;
    ++stats_.inputs_applied;
}

void NetplaySession::publish_avatars() noexcept {
    for (const NetPlayer& player : players_) {
        Avatar* avatar = avatar_of(player.entity);
        const physics::CharacterController* controller =
            detail::controller_of(world_, player.entity);
        if (avatar == nullptr || controller == nullptr) {
            continue;
        }
        const physics::CharacterState& state = controller->state();
        const Applied& applied = applied_[player.id];
        Avatar next = *avatar;
        next.player = player.id;
        next.flags = player.active ? kAvatarActive : 0U;
        next.position[0] = state.transform.translation.x;
        next.position[1] = state.transform.translation.y;
        next.position[2] = state.transform.translation.z;
        next.velocity[0] = state.velocity.x;
        next.velocity[1] = state.velocity.y;
        next.velocity[2] = state.velocity.z;
        next.ground = static_cast<u32>(state.ground);
        next.height = controller->description().height;
        next.yaw = applied.input.aim_yaw;
        next.pitch = applied.input.aim_pitch;
        next.sequence = applied.sequence;
        next.teleports = applied.teleports;
        // Written only when something changed: the world's change version is what tells the
        // replicator an avatar standing still needs no bytes at all.
        if (std::memcmp(&next, avatar, sizeof(Avatar)) != 0) {
            *avatar = next;
        }
    }
}

void NetplaySession::record_proxies(u64 tick) noexcept {
    proxies_.clear();
    for (const NetPlayer& player : players_) {
        const Avatar* avatar = avatar_of(player.entity);
        if (avatar != nullptr && player.active) {
            (void)proxies_.push_back(detail::proxy_of(player.net_id, *avatar, config_.avatar));
        }
    }
    (void)history_->record(tick, proxies_.span());
}

u32 NetplaySession::rewind_allowance(u32 player) const noexcept {
    if (player == local_player_) {
        return 2;
    }
    // The oldest view this player can honestly have: an input is labelled a round trip, two
    // jitters and a margin ahead of the server tick its client heard (`CommandClock`), and that
    // client draws `interpolation_delay_ticks` behind what it heard, a snapshot interval either
    // side of the blend — plus a few ticks of measurement slack.
    const net::ConnectionStats link = transport_->stats(applied_[player].peer);
    const f64 tick_us = 1'000'000.0 / static_cast<f64>(config_.tick_rate_hz);
    const f64 lead = (static_cast<f64>(link.round_trip_us) + (2.0 * link.jitter_us)) / tick_us;
    // And the server's side of the wait: an input may sit `kBacklog` ticks in its player's queue,
    // and the game reads what was applied one tick after it was.
    const f64 allowance = lead + kInputMarginTicks + config_.interpolation_delay_ticks +
                          (2.0 * config_.snapshot_interval_ticks) + static_cast<f64>(kBacklog) +
                          1.0 + kRewindSlackTicks;
    return std::min(static_cast<u32>(std::ceil(allowance)), config_.rewind_window_ticks);
}

Status NetplaySession::control_player(u32 id, const Vec3* feet, bool active) noexcept {
    if (role_ != NetRole::Server) {
        return fail(ErrorCode::PermissionDenied, "netplay: only the server moves a player");
    }
    NetPlayer* player = find_player(id);
    if (player == nullptr) {
        return fail(ErrorCode::NotFound, "netplay: no such player");
    }
    player->active = active;
    if (feet == nullptr) {
        return ok();
    }
    physics::CharacterController* controller = detail::controller_of(world_, player->entity);
    if (controller == nullptr) {
        return fail(ErrorCode::NotFound, "netplay: the player has no character");
    }
    const f32 height = controller->description().height;
    if (Status moved = controller->teleport(
            Transform::from_translation(*feet + Vec3{0.0F, (height * 0.5F) + 0.02F, 0.0F}));
        !moved) {
        return moved;
    }
    // Published by the next tick, with everything else it moves.
    ++applied_[id].teleports;
    return ok();
}

}  // namespace cy::netplay
