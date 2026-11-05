// SPDX-License-Identifier: MIT
// NetplaySession, the client's half — joining, predicting the local player and reconciling it,
// hearing snapshots and drawing everyone else between them — and the two calls both ends make
// every tick, `submit` and `tick`. See cy/game_backend/netplay.h.

#include <cy/abi/host.h>
#include <cy/ecs/query.h>
#include <cy/game_backend/netplay.h>

#include <algorithm>
#include <cmath>
#include <cstring>

#include "netplay_internal.h"

namespace cy::netplay {

namespace {

/// The channels a remote avatar is drawn from: position, the aim's angles, the capsule's height,
/// the flags and the teleport count — the last a snap, never a blend.
constexpr u32 kChannels = 8;
constexpr u32 kAngleChannels = (1U << 3) | (1U << 4);
constexpr u32 kSnapChannels = (1U << 6) | (1U << 7);

/// Inputs a client keeps unacknowledged: two seconds at 60 Hz.
constexpr u32 kPredictionWindow = 128;
/// Ten micrometres, squared: below it a prediction is the server's state.
constexpr u64 kPredictionTolerance = 100;
/// The round trip assumed until the transport has measured one.
constexpr u32 kAssumedRoundTripUs = 250'000;

void channels_of(const Avatar& avatar, f32 (&out)[kChannels]) noexcept {
    out[0] = avatar.position[0];
    out[1] = avatar.position[1];
    out[2] = avatar.position[2];
    out[3] = avatar.yaw;
    out[4] = avatar.pitch;
    out[5] = avatar.height;
    out[6] = static_cast<f32>(avatar.flags);
    out[7] = static_cast<f32>(avatar.teleports);
}

}  // namespace

Status NetplaySession::join(net::DatagramSocket& socket, const char* address,
                            const net::crypto::Key& server_public, ecs::Entity local,
                            net::crypto::EntropySource entropy, u64 now_us) noexcept {
    net::SecureConfig secure;
    secure.server_public = server_public;
    secure.entropy = entropy;
    if (Status prepared = prepare(socket, secure); !prepared) {
        return prepared;
    }
    replica_ = std::make_unique<net::ReplicaWorld>(*allocator_, *world_.world, schemas_);
    if (Status ready = replica_->initialize(); !ready) {
        return ready;
    }
    replica_->set_adopt(&NetplaySession::on_adopt, this);
    net::ClientHostConfig host;
    host.scope = scope();
    host.on_snapshot = &NetplaySession::on_snapshot;
    host.on_snapshot_user = this;
    client_ = std::make_unique<net::ClientHost>(*allocator_, *transport_, *replica_, host);

    net::PredictionModel model;
    model.user = this;
    model.step = &NetplaySession::model_step;
    model.capture = &NetplaySession::model_capture;
    model.restore = &NetplaySession::model_restore;
    model.error = &NetplaySession::model_error;
    net::ReconciliationPolicy policy;
    policy.window_ticks = kPredictionWindow;
    policy.tolerance = kPredictionTolerance;
    predictor_ = std::make_unique<net::ClientPredictor>(*allocator_, model, sizeof(NetInput),
                                                        sizeof(detail::AvatarState), policy);
    net::InterpolationConfig interpolation;
    interpolation.delay_ticks = config_.interpolation_delay_ticks;
    interpolator_ = std::make_unique<net::SnapshotInterpolator>(
        *allocator_, kChannels, kAngleChannels, interpolation, kSnapChannels);
    history_ = std::make_unique<net::ProxyHistory>(*allocator_, kClientHistory);
    commands_.reset();
    role_ = NetRole::Client;
    local_entity_ = local;
    now_us_ = now_us;
    if (Status connected = client_->connect(address); !connected) {
        leave();
        return connected;
    }
    return ok();
}

// --- Both ends' per-tick calls -------------------------------------------------------------------

Status NetplaySession::submit(const NetInput& input) noexcept {
    NetInput issued = input;
    issued.view_from = view_.from_tick;
    issued.view_to = view_.to_tick;
    issued.view_alpha_q16 = view_.alpha_q16;
    if (role_ == NetRole::Server) {
        // The host's own input, applied at the next tick like any other, through the same queue
        // and the same record.
        issued.tick = tick_ + 1;
        issued.sequence = ++local_sequence_;
        net::NetCommand command;
        command.tick = issued.tick;
        command.type = kInputCommand;
        command.payload_size = encode_input(issued, command.payload);
        last_submitted_ = issued;
        submitted_ = true;
        return server_->inject(host_peer_, command);
    }
    if (role_ != NetRole::Client || !local_ready_ || client_->phase() != net::ClientPhase::Joined) {
        return fail(ErrorCode::Unavailable, "netplay: not playing in a session yet");
    }
    const Avatar* own = avatar_of(local_entity_);
    if (own != nullptr && (own->flags & kAvatarActive) == 0U) {
        // Down: the server moves nothing for this input, and the prediction must not either.
        issued.velocity_x = 0.0F;
        issued.velocity_z = 0.0F;
        issued.jump_speed = 0.0F;
    }
    const net::ConnectionStats link = transport_->stats(client_->server());
    const f64 tick_us = static_cast<f64>(clock_.tick_us());
    // Before the transport has measured a round trip, a cautious one: an input labelled too late
    // waits a little on the server, one labelled too early stalls its player on every screen.
    const u32 round_trip_us = link.round_trip_us != 0 ? link.round_trip_us : kAssumedRoundTripUs;
    issued.tick = commands_.next(clock_.heard_tick(now_us_),
                                 static_cast<f64>(round_trip_us) / tick_us,
                                 static_cast<f64>(link.jitter_us) / tick_us);
    issued.sequence = static_cast<u32>(predictor_->newest_sequence() + 1);
    const Expected<u64, Error> predicted = predictor_->predict(&issued);
    if (!predicted) {
        return make_unexpected(predicted.error());
    }
    net::NetCommand command;
    command.tick = issued.tick;
    command.type = kInputCommand;
    command.payload_size = encode_input(issued, command.payload);
    last_submitted_ = issued;
    submitted_ = true;
    // ON THE UNRELIABLE INPUTS CHANNEL, sent again with every later one until the server says it
    // applied it: a lost datagram costs nothing, and no loss holds up the inputs behind it.
    return client_->submit_input(issued.sequence, command);
}

Status NetplaySession::tick(u64 now_us) noexcept {
    now_us_ = now_us;
    if (role_ == NetRole::Server) {
        server_->poll(now_us);
        server_->step();
        server_->flush(now_us);
        tick_ = server_->tick();
        return ok();
    }
    if (role_ == NetRole::Client) {
        ++local_ticks_;
        client_->update(now_us);
        take_events();
        return ok();
    }
    return fail(ErrorCode::Unavailable, "netplay: not in a session");
}

void NetplaySession::frame(u64 now_us) noexcept {
    now_us_ = now_us;
    if (role_ == NetRole::Server) {
        view_ = net::InterpolationView{};
        view_.from_tick = tick_;
        view_.to_tick = tick_;
        view_.valid = true;
        return;
    }
    if (role_ != NetRole::Client || interpolator_ == nullptr || !clock_.synchronised()) {
        return;
    }
    const f64 moment = clock_.heard_tick(now_us) - config_.interpolation_delay_ticks;
    net::InterpolationView view = interpolator_->view_at(moment);
    // AS THE WIRE CARRIES IT, so the view this client tests its own shot at is the view the
    // server will rewind to, to the last bit.
    view.alpha_q16 = quantise_view_alpha(view.alpha_q16);
    if (view.extrapolated) {
        ++stats_.extrapolated_frames;
    }
    view_ = view;
}

// --- Snapshots -----------------------------------------------------------------------------------

ecs::Entity NetplaySession::on_adopt(void* user, const net::SpawnEvent& spawn) noexcept {
    auto* self = static_cast<NetplaySession*>(user);
    if (self->client_ != nullptr && spawn.prefab == kAvatarPrefab &&
        spawn.owner == self->client_->self()) {
        return self->local_entity_;
    }
    return ecs::Entity{};
}

void NetplaySession::on_snapshot(void* user, u64 server_tick, u64 now_us) noexcept {
    static_cast<NetplaySession*>(user)->heard(server_tick, now_us);
}

void NetplaySession::refresh_players() noexcept {
    players_.clear();
    const ecs::ComponentTypeId identity = replica_->identity_component();
    ecs::QueryDesc desc(*allocator_);
    if (!desc.read(identity) || !desc.read(avatar_)) {
        return;
    }
    ecs::Query query(*world_.world, std::move(desc));
    (void)query.for_each_chunk([&](ecs::QueryChunk& chunk) noexcept {
        const Span<const net::NetworkIdentity> ids = chunk.read<net::NetworkIdentity>(identity);
        const Span<const Avatar> avatars = chunk.read<Avatar>(avatar_);
        const Span<const ecs::Entity> entities = chunk.entities();
        for (u32 row = 0; row < chunk.count(); ++row) {
            NetPlayer player;
            player.id = avatars[row].player;
            player.entity = entities[row];
            player.local = entities[row] == local_entity_;
            player.active = (avatars[row].flags & kAvatarActive) != 0U;
            player.net_id = ids[row].network_id();
            if (player.id != 0) {
                (void)players_.push_back(player);
            }
        }
    });
    std::sort(players_.begin(), players_.end(),
              [](const NetPlayer& a, const NetPlayer& b) noexcept { return a.id < b.id; });
}

void NetplaySession::heard(u64 server_tick, u64 now_us) noexcept {
    clock_.observe(server_tick, now_us);
    ++stats_.snapshots;
    tick_ = server_tick;
    refresh_players();
    if (!interpolator_->begin_frame(server_tick)) {
        return;
    }
    // ONE FRAME PER SNAPSHOT: every remote avatar's channels as the server had them at this tick,
    // and their capsules for this client's own shots — the same floats the server recorded.
    proxies_.clear();
    for (const NetPlayer& player : players_) {
        const Avatar* avatar = avatar_of(player.entity);
        if (avatar == nullptr) {
            continue;
        }
        if (player.local) {
            local_player_ = player.id;
            reconcile_local(*avatar);
            continue;
        }
        f32 channels[kChannels];
        channels_of(*avatar, channels);
        (void)interpolator_->add(player.net_id, channels);
        if (player.active) {
            (void)proxies_.push_back(detail::proxy_of(player.net_id, *avatar, config_.avatar));
        }
    }
    (void)history_->record(server_tick, proxies_.span());
    history_newest_ = server_tick;
}

Status NetplaySession::ensure_local_character(const Avatar& avatar) noexcept {
    if (local_ready_) {
        return ok();
    }
    // THE FIRST STATE OF ITS OWN the client hears: the local character is made where the server
    // put it, and prediction starts from there.
    if (detail::controller_of(world_, local_entity_) != nullptr) {
        (void)world_.characters->destroy(abi::to_abi(local_entity_));
    }
    if (Status made = make_character(
            local_entity_, Vec3{avatar.position[0], avatar.position[1], avatar.position[2]},
            avatar.height);
        !made) {
        return made;
    }
    seen_teleports_ = avatar.teleports;
    local_ready_ = true;
    return ok();
}

void NetplaySession::reconcile_local(const Avatar& avatar) noexcept {
    if (!ensure_local_character(avatar)) {
        return;
    }
    detail::AvatarState authoritative;
    std::memcpy(authoritative.position, avatar.position, sizeof(authoritative.position));
    std::memcpy(authoritative.velocity, avatar.velocity, sizeof(authoritative.velocity));
    authoritative.ground = avatar.ground;
    authoritative.height = avatar.height;
    const bool teleported = avatar.teleports != seen_teleports_;
    seen_teleports_ = avatar.teleports;
    if (avatar.sequence == 0 && !teleported) {
        return;  // the server has applied nothing of ours yet
    }
    client_->acknowledge_inputs(avatar.sequence);
    const physics::CharacterController* before = detail::controller_of(world_, local_entity_);
    const Vec3 drawn = (before == nullptr ? Vec3{} : before->state().transform.translation) +
                       local_correction();
    const net::ReconcileOutcome outcome =
        predictor_->reconcile(avatar.sequence, &authoritative, teleported);
    if (teleported) {
        // A teleport is meant to be seen as one: no blend across the arena.
        correction_ = Vec3{};
        smoother_.begin(local_ticks_, 0);
        return;
    }
    if (outcome.verdict != net::ReconciliationVerdict::Correct) {
        return;
    }
    // THE CHARACTER IS CORRECTED AT ONCE; what is drawn keeps where it was and blends to the
    // corrected place over the smoothing interval.
    const physics::CharacterController* after = detail::controller_of(world_, local_entity_);
    if (after != nullptr) {
        correction_ = drawn - after->state().transform.translation;
        smoother_.begin(local_ticks_, kSmoothingTicks);
    }
}

Vec3 NetplaySession::local_correction() const noexcept {
    if (role_ != NetRole::Client) {
        return Vec3{};
    }
    const auto remaining = static_cast<f32>(100U - smoother_.weight_at(local_ticks_)) / 100.0F;
    return correction_ * remaining;
}

void NetplaySession::take_events() noexcept {
    while (client_->poll_event(scratch_)) {
        NetEvent event;
        if (decode_event(scratch_.span(), event)) {
            push_event(event);
        }
    }
}

}  // namespace cy::netplay
