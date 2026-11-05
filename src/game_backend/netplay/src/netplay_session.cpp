// SPDX-License-Identifier: MIT
// NetplaySession: what both ends share — the lifecycle, the players, the shot, the events. The
// server's tick is netplay_server.cpp's and the client's netplay_client.cpp's. See
// cy/game_backend/netplay.h.

#include <cy/abi/host.h>
#include <cy/ecs/query.h>
#include <cy/game_backend/netplay.h>

#include <algorithm>
#include <cmath>
#include <cstring>

#include "netplay_internal.h"

namespace cy::netplay {

const char* net_phase_name(NetPhase phase) noexcept {
    switch (phase) {
        case NetPhase::Offline:
            return "offline";
        case NetPhase::Connecting:
            return "connecting";
        case NetPhase::Joining:
            return "joining";
        case NetPhase::Connected:
            return "connected";
        case NetPhase::Refused:
            return "refused";
        case NetPhase::Disconnected:
            return "disconnected";
    }
    return "unknown";
}

namespace detail {

bool blocked(const NetplayWorld& world, const AvatarShape& shape,
             const physics::CharacterController& controller, Vec3 centre, f32 height) noexcept {
    physics::ShapeDescription description;
    description.type = physics::ShapeType::Capsule;
    description.radius = shape.radius - 0.03F;
    description.half_height = std::max((height * 0.5F) - shape.radius, 0.01F);
    const Expected<physics::ShapeHandle, Error> capsule = world.physics->create_shape(description);
    if (!capsule) {
        return true;
    }
    physics::OverlapInput input;
    input.shape = *capsule;
    input.transform = Transform::from_translation(centre);
    physics::QueryFilter filter;
    filter.filter.layer = static_cast<u8>(shape.layer);
    filter.filter.mask = shape.mask;
    const physics::BodyHandle own = controller.body();
    filter.ignore = own.is_null() ? nullptr : &own;
    filter.ignore_count = own.is_null() ? 0U : 1U;
    physics::OverlapHit hits[4];
    const Expected<u32, Error> found =
        world.physics->overlap(world.physics_world, input, filter, Span<physics::OverlapHit>(hits));
    (void)world.physics->destroy_shape(*capsule);
    return !found || *found > 0;
}

}  // namespace detail

NetplaySession::NetplaySession(Allocator& allocator, const NetplayWorld& world,
                               const NetplayConfig& config) noexcept
    : allocator_(&allocator),
      world_(world),
      config_(config),
      schemas_(allocator),
      avatar_type_(kAvatarComponent, sizeof(Avatar), alignof(Avatar)),
      players_(allocator),
      events_(allocator),
      scratch_(allocator),
      proxies_(allocator),
      declared_(allocator) {
    config_.max_players = std::clamp<u32>(config_.max_players, 1U, kMaxPlayers);
    config_.tick_rate_hz = std::max<u32>(config_.tick_rate_hz, 1U);
    config_.snapshot_interval_ticks = std::max<u32>(config_.snapshot_interval_ticks, 1U);
    clock_.set_tick_us(1'000'000ULL / config_.tick_rate_hz);
    using reflect::FieldKind;
    const struct {
        const char* name;
        FieldKind kind;
        u32 offset;
        u32 size;
        net::TargetFilter filter;
    } kFields[] = {
        {"player", FieldKind::U32, offsetof(Avatar, player), 4, net::TargetFilter::Everyone},
        {"flags", FieldKind::U32, offsetof(Avatar, flags), 4, net::TargetFilter::Everyone},
        {"position", FieldKind::F32, offsetof(Avatar, position), 12, net::TargetFilter::Everyone},
        {"yaw", FieldKind::F32, offsetof(Avatar, yaw), 4, net::TargetFilter::Everyone},
        {"pitch", FieldKind::F32, offsetof(Avatar, pitch), 4, net::TargetFilter::Everyone},
        {"height", FieldKind::F32, offsetof(Avatar, height), 4, net::TargetFilter::Everyone},
        {"teleports", FieldKind::U32, offsetof(Avatar, teleports), 4, net::TargetFilter::Everyone},
        {"velocity", FieldKind::F32, offsetof(Avatar, velocity), 12, net::TargetFilter::OwnerOnly},
        {"ground", FieldKind::U32, offsetof(Avatar, ground), 4, net::TargetFilter::OwnerOnly},
        {"sequence", FieldKind::U32, offsetof(Avatar, sequence), 4, net::TargetFilter::OwnerOnly},
    };
    for (const auto& field : kFields) {
        (void)avatar_type_.add_field(field.name, field.kind, field.offset, field.size);
        (void)avatar_type_.replicate(field.name, field.filter);
    }
}

NetplaySession::~NetplaySession() {
    leave();
}

Status NetplaySession::declare_replicated(const net::DynamicComponent& component) noexcept {
    if (schemas_built_) {
        return fail(ErrorCode::PermissionDenied,
                    "netplay: replicated components are declared before hosting or joining");
    }
    return declared_.push_back(&component);
}

Status NetplaySession::register_avatar() noexcept {
    ecs::World& world = *world_.world;
    if (const ecs::ComponentInfo* found = world.components().find(kAvatarComponent);
        found != nullptr) {
        avatar_ = found->id;
        return ok();
    }
    const Expected<ecs::ComponentTypeId, Error> registered =
        world.components().register_builtin(kAvatarComponent, sizeof(Avatar), alignof(Avatar));
    if (!registered) {
        return make_unexpected(registered.error());
    }
    avatar_ = *registered;
    return ok();
}

Status NetplaySession::build_schemas() noexcept {
    if (schemas_built_) {
        return ok();
    }
    if (!schemas_.add(avatar_type_.type(), avatar_type_.schema())) {
        return fail(ErrorCode::InvalidArgument, "netplay: the avatar's schema did not compile");
    }
    for (const net::DynamicComponent* component : declared_) {
        if (!schemas_.add(component->type(), component->schema())) {
            return fail(ErrorCode::InvalidArgument,
                        "netplay: a replicated component's schema did not compile");
        }
    }
    schemas_built_ = true;
    return ok();
}

Status NetplaySession::prepare(net::DatagramSocket& socket,
                               const net::SecureConfig& secure) noexcept {
    if (role_ != NetRole::Offline) {
        return fail(ErrorCode::AlreadyExists, "netplay: already hosting or joined");
    }
    if (world_.world == nullptr || world_.physics == nullptr || world_.characters == nullptr) {
        return fail(ErrorCode::Unavailable, "netplay: no world, physics or characters to play in");
    }
    if (Status registered = register_avatar(); !registered) {
        return registered;
    }
    if (Status built = build_schemas(); !built) {
        return built;
    }
    transport_ = std::make_unique<net::SecureTransport>(*allocator_, socket, secure);
    tick_ = 0;
    stats_ = NetStats{};
    return ok();
}

net::CompatibilityScope NetplaySession::scope() const noexcept {
    net::CompatibilityScope out;
    out.platform = config_.platform;
    out.architecture = config_.architecture;
    out.build_id = config_.build_id;
    // WHAT BOTH ENDS MUST AGREE ON, beyond the components: the tick, the snapshot rate and every
    // player's capsule. A client stepping another capsule predicts what the server never does, so
    // a difference refuses the join exactly as another schema set does.
    u64 hash = schemas_.identity();
    const auto fold = [&hash](u64 value) noexcept {
        for (u32 byte = 0; byte < 8; ++byte) {
            hash = (hash ^ ((value >> (byte * 8U)) & 0xFFU)) * 0x0000'0100'0000'01B3ULL;
        }
    };
    const auto bits = [](f32 value) noexcept {
        u32 raw = 0;
        std::memcpy(&raw, &value, sizeof(raw));
        return static_cast<u64>(raw);
    };
    fold(config_.tick_rate_hz);
    fold(config_.snapshot_interval_ticks);
    fold(bits(config_.avatar.radius));
    fold(bits(config_.avatar.height));
    fold(bits(config_.avatar.minimum_height));
    fold(config_.avatar.layer);
    fold(config_.avatar.mask);
    out.schema_set_hash = hash;
    return out;
}

void NetplaySession::leave() noexcept {
    if (role_ == NetRole::Offline) {
        return;
    }
    if (client_ != nullptr) {
        client_->disconnect();
        client_->update(now_us_);
    }
    // Every avatar but the local player's is the session's to remove; the local one is the game's
    // entity, and keeps its character — offline play continues from where the player stood.
    for (const NetPlayer& player : players_) {
        if (player.local) {
            continue;
        }
        (void)world_.characters->destroy(abi::to_abi(player.entity));
        if (world_.world->is_alive(player.entity)) {
            (void)world_.world->destroy(player.entity);
        }
    }
    players_.clear();
    server_.reset();
    client_.reset();
    replicator_.reset();
    replica_.reset();
    transport_.reset();
    predictor_.reset();
    interpolator_.reset();
    history_.reset();
    role_ = NetRole::Offline;
    local_player_ = 0;
    local_ready_ = false;
    submitted_ = false;
}

NetPhase NetplaySession::phase() const noexcept {
    if (role_ == NetRole::Server) {
        return NetPhase::Connected;
    }
    if (role_ == NetRole::Offline || client_ == nullptr) {
        return NetPhase::Offline;
    }
    switch (client_->phase()) {
        case net::ClientPhase::Idle:
        case net::ClientPhase::Connecting:
            return NetPhase::Connecting;
        case net::ClientPhase::Joining:
            return NetPhase::Joining;
        case net::ClientPhase::Joined:
            return local_ready_ ? NetPhase::Connected : NetPhase::Joining;
        case net::ClientPhase::Refused:
            return NetPhase::Refused;
        case net::ClientPhase::Disconnected:
            return NetPhase::Disconnected;
    }
    return NetPhase::Offline;
}

// --- Players -------------------------------------------------------------------------------------

NetPlayer* NetplaySession::find_player(u32 id) noexcept {
    for (NetPlayer& player : players_) {
        if (player.id == id) {
            return &player;
        }
    }
    return nullptr;
}

const NetPlayer* NetplaySession::player(u32 id) const noexcept {
    for (const NetPlayer& entry : players_) {
        if (entry.id == id) {
            return &entry;
        }
    }
    return nullptr;
}

Avatar* NetplaySession::avatar_of(ecs::Entity entity) noexcept {
    return static_cast<Avatar*>(world_.world->get_mut(entity, avatar_));
}

const Avatar* NetplaySession::avatar_of(ecs::Entity entity) const noexcept {
    return static_cast<const Avatar*>(world_.world->get(entity, avatar_));
}

Vec3 NetplaySession::spawn_for(u32 player) const noexcept {
    if (config_.spawn_count == 0) {
        return Vec3{0.0F, 0.0F, 0.0F};
    }
    return config_.spawns[(player == 0 ? 0 : player - 1) % config_.spawn_count];
}

bool NetplaySession::applied_input(u32 player, NetInput& out) const noexcept {
    if (role_ != NetRole::Server || player == 0 || player > kMaxPlayers ||
        !applied_[player].this_tick) {
        return false;
    }
    out = applied_[player].input;
    return true;
}

Status NetplaySession::drawn(Array<DrawnAvatar>& out) const noexcept {
    for (const NetPlayer& player : players_) {
        if (player.local) {
            continue;
        }
        const Avatar* avatar = avatar_of(player.entity);
        if (avatar == nullptr) {
            continue;
        }
        f32 channels[8] = {avatar->position[0],
                           avatar->position[1],
                           avatar->position[2],
                           avatar->yaw,
                           avatar->pitch,
                           avatar->height,
                           static_cast<f32>(avatar->flags),
                           static_cast<f32>(avatar->teleports)};
        if (role_ == NetRole::Client && interpolator_ != nullptr &&
            !interpolator_->sample(view_, player.net_id, channels)) {
            continue;
        }
        DrawnAvatar drawn;
        drawn.player = player.id;
        drawn.position = Vec3{channels[0], channels[1], channels[2]};
        drawn.yaw = channels[3];
        drawn.pitch = channels[4];
        drawn.height = channels[5];
        drawn.active = (static_cast<u32>(channels[6]) & kAvatarActive) != 0U;
        if (Status pushed = out.push_back(drawn); !pushed) {
            return pushed;
        }
    }
    return ok();
}

// --- The shot ------------------------------------------------------------------------------------

namespace {

[[nodiscard]] net::ProxyRay proxy_ray(Vec3 origin, Vec3 direction, f32 range) noexcept {
    net::ProxyRay ray;
    ray.origin[0] = static_cast<f64>(detail::proxy_units(origin.x));
    ray.origin[1] = static_cast<f64>(detail::proxy_units(origin.y));
    ray.origin[2] = static_cast<f64>(detail::proxy_units(origin.z));
    ray.direction[0] = direction.x;
    ray.direction[1] = direction.y;
    ray.direction[2] = direction.z;
    ray.max_distance = static_cast<f64>(range) * detail::kProxyUnits;
    return ray;
}

/// The capsule's surface normal where `point` lies on it.
[[nodiscard]] Vec3 capsule_normal(const net::CollisionProxy& proxy, Vec3 point) noexcept {
    const auto units = static_cast<f32>(detail::kProxyUnits);
    const Vec3 centre{static_cast<f32>(proxy.x) / units, static_cast<f32>(proxy.y) / units,
                      static_cast<f32>(proxy.z) / units};
    const f32 half = static_cast<f32>(proxy.half_height) / units;
    const f32 along = std::clamp(point.y - centre.y, -half, half);
    const Vec3 axis{centre.x, centre.y + along, centre.z};
    const Vec3 out = point - axis;
    const f32 length = cy::length(out);
    return length > 1e-6F ? out / length : Vec3{0.0F, 1.0F, 0.0F};
}

}  // namespace

Expected<ShotResult, Error> NetplaySession::hitscan(u32 player, f32 range,
                                                    const physics::QueryFilter& filter) noexcept {
    const NetPlayer* shooter = find_player(player);
    if (role_ == NetRole::Offline || shooter == nullptr || history_ == nullptr) {
        return fail(ErrorCode::Unavailable, "netplay: no such player in a session");
    }
    if (role_ == NetRole::Client && !shooter->local) {
        return fail(ErrorCode::PermissionDenied, "netplay: a client tests its own shots only");
    }
    NetInput aim = role_ == NetRole::Client ? last_submitted_ : applied_[player].input;
    if (role_ == NetRole::Client && !submitted_) {
        return fail(ErrorCode::Unavailable, "netplay: no input submitted to aim with");
    }
    if (role_ == NetRole::Server) {
        aim.aim_origin = plausible_origin(*shooter, aim.aim_origin);
    }
    const Vec3 direction = aim_direction(aim.aim_yaw, aim.aim_pitch);
    ShotResult result;
    result.view_from = aim.view_from;
    result.view_to = aim.view_to;
    result.view_alpha_q16 = aim.view_alpha_q16;
    ++stats_.shots_tested;

    // THE PLAYERS AS THE SHOOTER SAW THEM. The server rewinds its own record to the two ticks the
    // shooter's screen blended and blends them by the same weight; a client asks its record of the
    // snapshots it drew the same question. One function, one set of integers.
    proxies_.clear();
    const u64 now_tick = role_ == NetRole::Server ? tick_ : history_newest_;
    const u32 allowance = role_ == NetRole::Server ? rewind_allowance(player) : kClientHistory;
    const net::RewindRefusal refused = history_->rewind_between(
        aim.view_from, aim.view_to, aim.view_alpha_q16, now_tick, allowance, proxies_);
    result.refused = refused != net::RewindRefusal::None;
    if (result.refused) {
        ++stats_.shots_refused;
        proxies_.clear();
    }
    const net::ProxyHit proxy = net::raycast_proxies(
        proxies_.span(), proxy_ray(aim.aim_origin, direction, range), shooter->net_id);

    // THE WORLD, which does not move, as it is now.
    physics::RayCastInput ray;
    ray.origin = aim.aim_origin;
    ray.direction = direction;
    ray.max_distance = range;
    physics::QueryFilter world_filter = filter;
    const physics::BodyHandle own = world_.characters->body_of(abi::to_abi(shooter->entity));
    world_filter.ignore = own.is_null() ? nullptr : &own;
    world_filter.ignore_count = own.is_null() ? 0U : 1U;
    const Expected<physics::RayCastHit, Error> hit =
        world_.physics->raycast(world_.physics_world, ray, world_filter);
    const bool world_hit = hit && !hit->body.is_null();
    const f64 proxy_metres = proxy.distance / detail::kProxyUnits;
    if (proxy.hit && (!world_hit || proxy_metres <= static_cast<f64>(hit->distance))) {
        result.kind = ShotResult::Kind::Player;
        result.distance = static_cast<f32>(proxy_metres);
        result.point = aim.aim_origin + (direction * result.distance);
        result.normal = capsule_normal(proxies_[proxy.index], result.point);
        for (const NetPlayer& entry : players_) {
            if (entry.net_id == proxy.id) {
                result.player = entry.id;
                result.entity = entry.entity;
            }
        }
        return result;
    }
    if (world_hit) {
        result.kind = ShotResult::Kind::World;
        result.distance = hit->distance;
        result.point = hit->position;
        result.normal = hit->normal;
        result.body_entity = static_cast<u64>(hit->user_data);
    }
    return result;
}

Vec3 NetplaySession::plausible_origin(const NetPlayer& shooter, Vec3 claimed) const noexcept {
    const Avatar* avatar = avatar_of(shooter.entity);
    if (avatar == nullptr) {
        return claimed;
    }
    const Vec3 eye{avatar->position[0],
                   avatar->position[1] + (avatar->height * 0.5F) - config_.avatar.eye_below_top,
                   avatar->position[2]};
    // A shot starts at the shooter's eyes, give or take what a frame's carry and a crouch's ease
    // move them; a claim further off than that is answered from where the server has the eyes.
    return cy::length(claimed - eye) <= kOriginTolerance ? claimed : eye;
}

// --- Events --------------------------------------------------------------------------------------

void NetplaySession::push_event(const NetEvent& event) noexcept {
    NetEvent numbered = event;
    numbered.number = ++event_count_;
    if (events_.size() >= kEventsKept) {
        for (usize index = 1; index < events_.size(); ++index) {
            events_[index - 1] = events_[index];
        }
        events_.pop_back();
    }
    (void)events_.push_back(numbered);
}

Status NetplaySession::events(u64 first, Array<NetEvent>& out) const noexcept {
    for (const NetEvent& event : events_) {
        if (event.number < first) {
            continue;
        }
        if (Status pushed = out.push_back(event); !pushed) {
            return pushed;
        }
    }
    return ok();
}

namespace {

/// `[type u32][from u32][to u32][tick u64][values f32 x8]`: an event as the server sends it.
constexpr u32 kEventBytes = 4 + 4 + 4 + 8 + (4 * kEventValues);

void put_event(const NetEvent& event, Array<u8>& out) noexcept {
    out.clear();
    (void)out.resize(kEventBytes);
    u8* at = out.data();
    std::memcpy(at, &event.type, 4);
    std::memcpy(at + 4, &event.from, 4);
    std::memcpy(at + 8, &event.to, 4);
    std::memcpy(at + 12, &event.tick, 8);
    std::memcpy(at + 20, event.values, 4 * kEventValues);
}

}  // namespace

bool decode_event(Span<const u8> bytes, NetEvent& out) noexcept {
    if (bytes.size() != kEventBytes) {
        return false;
    }
    const u8* at = bytes.data();
    std::memcpy(&out.type, at, 4);
    std::memcpy(&out.from, at + 4, 4);
    std::memcpy(&out.to, at + 8, 4);
    std::memcpy(&out.tick, at + 12, 8);
    std::memcpy(out.values, at + 20, 4 * kEventValues);
    return std::all_of(std::begin(out.values), std::end(out.values),
                       [](f32 value) noexcept { return std::isfinite(value); });
}

Status NetplaySession::send_event(u32 type, u32 to, const f32 (&values)[kEventValues]) noexcept {
    if (!std::all_of(std::begin(values), std::end(values),
                     [](f32 value) noexcept { return std::isfinite(value); })) {
        return fail(ErrorCode::InvalidArgument, "netplay: an event's values must be finite");
    }
    NetEvent event;
    event.type = type;
    event.from = local_player_;
    event.to = to;
    event.tick = tick_;
    std::memcpy(event.values, values, sizeof(values));
    if (role_ == NetRole::Server) {
        return broadcast(event);
    }
    if (role_ == NetRole::Client && client_ != nullptr &&
        client_->phase() == net::ClientPhase::Joined) {
        net::NetCommand command;
        command.tick = std::max<u64>(commands_.last(), client_->server_tick());
        command.type = kEventCommand;
        std::memcpy(command.payload, &type, 4);
        std::memcpy(command.payload + 4, values, 4 * kEventValues);
        command.payload_size = static_cast<u16>(4 + (4 * kEventValues));
        return client_->submit(command);
    }
    return fail(ErrorCode::Unavailable, "netplay: not in a session");
}

Status NetplaySession::broadcast(const NetEvent& event) noexcept {
    put_event(event, scratch_);
    net::PeerId peer;
    if (event.to != 0) {
        const NetPlayer* target = find_player(event.to);
        if (target == nullptr) {
            return fail(ErrorCode::NotFound, "netplay: no such player to send an event to");
        }
        peer = applied_[target->id].peer;
    }
    // The host is a player too: an event for everyone, or for it, reaches its own queue.
    if (event.to == 0 || event.to == local_player_) {
        push_event(event);
    }
    if (event.to == local_player_) {
        return ok();
    }
    return server_->send_event(peer, scratch_.span());
}

// --- Counters ------------------------------------------------------------------------------------

NetStats NetplaySession::stats() const noexcept {
    NetStats out = stats_;
    out.tick = tick_;
    out.players = static_cast<u32>(players_.size());
    out.newest_input = last_submitted_.sequence;
    if (predictor_ != nullptr) {
        out.prediction = predictor_->report();
    }
    if (interpolator_ != nullptr) {
        out.interpolation_frames = interpolator_->frames();
    }
    if (transport_ != nullptr && client_ != nullptr) {
        const net::ConnectionStats link = transport_->stats(client_->server());
        out.round_trip_ms = link.round_trip_us / 1000U;
        out.loss_per_mille = link.loss_per_mille;
        out.bytes_in = link.bytes_in;
        out.bytes_out = link.bytes_out;
    }
    if (transport_ != nullptr && server_ != nullptr) {
        for (const NetPlayer& entry : players_) {
            if (entry.local) {
                continue;
            }
            const net::ConnectionStats link = transport_->stats(applied_[entry.id].peer);
            out.bytes_in += link.bytes_in;
            out.bytes_out += link.bytes_out;
            if (const net::ServerPeerStats* peer = server_->peer_stats(applied_[entry.id].peer);
                peer != nullptr) {
                out.inputs_missed += peer->inputs_missed;
            }
        }
    }
    return out;
}

u64 NetplaySession::digest() const noexcept {
    return world_.world == nullptr ? 0 : net::replicated_digest(*world_.world, schemas_);
}

const net::ServerInputLog* NetplaySession::input_log() const noexcept {
    return server_ == nullptr ? nullptr : &server_->input_log();
}

net::AdmissionRejection NetplaySession::refusal() const noexcept {
    return client_ == nullptr ? net::AdmissionRejection{} : client_->refusal();
}

}  // namespace cy::netplay
