// SPDX-License-Identifier: MIT
// NetplayAdapter: ABI 1.19's `net_*` over a NetplaySession. See
// cy/game_backend/netplay_backend.h.

#include <cy/abi/errors.h>
#include <cy/abi/host.h>
#include <cy/game_backend/netplay_backend.h>

#include <algorithm>
#include <cstring>

namespace cy::game_backend {
namespace {

using netplay::NetPhase;
using netplay::NetRole;

/// A registered field's kind and width as reflection states them, or false for a field that
/// cannot travel: an entity's number means nothing on another end, and text has no fixed width.
[[nodiscard]] bool field_kind(CyVarType type, reflect::FieldKind& kind) noexcept {
    switch (type) {
        case CY_VAR_BOOL:
            kind = reflect::FieldKind::Bool;
            return true;
        case CY_VAR_F32:
        case CY_VAR_VEC2:
        case CY_VAR_VEC3:
        case CY_VAR_VEC4:
        case CY_VAR_QUAT:
            kind = reflect::FieldKind::F32;
            return true;
        case CY_VAR_F64:
            kind = reflect::FieldKind::F64;
            return true;
        case CY_VAR_I8:
            kind = reflect::FieldKind::I8;
            return true;
        case CY_VAR_I16:
            kind = reflect::FieldKind::I16;
            return true;
        case CY_VAR_I32:
            kind = reflect::FieldKind::I32;
            return true;
        case CY_VAR_I64:
            kind = reflect::FieldKind::I64;
            return true;
        case CY_VAR_U8:
            kind = reflect::FieldKind::U8;
            return true;
        case CY_VAR_U16:
            kind = reflect::FieldKind::U16;
            return true;
        case CY_VAR_U32:
            kind = reflect::FieldKind::U32;
            return true;
        case CY_VAR_U64:
            kind = reflect::FieldKind::U64;
            return true;
        default:
            return false;
    }
}

[[nodiscard]] net::TargetFilter filter_of(u32 audience) noexcept {
    switch (audience) {
        case CY_NET_TO_OWNER:
            return net::TargetFilter::OwnerOnly;
        case CY_NET_TO_OTHERS:
            return net::TargetFilter::ExceptOwner;
        default:
            return net::TargetFilter::Everyone;
    }
}

[[nodiscard]] CyResult result_of(const Status& status) noexcept {
    return status ? CY_RESULT_OK : abi::report(status.error());
}

[[nodiscard]] u32 phase_of(NetPhase phase) noexcept {
    switch (phase) {
        case NetPhase::Offline:
            return CY_NET_PHASE_OFFLINE;
        case NetPhase::Connecting:
            return CY_NET_PHASE_CONNECTING;
        case NetPhase::Joining:
            return CY_NET_PHASE_JOINING;
        case NetPhase::Connected:
            return CY_NET_PHASE_CONNECTED;
        case NetPhase::Refused:
            return CY_NET_PHASE_REFUSED;
        case NetPhase::Disconnected:
            return CY_NET_PHASE_DISCONNECTED;
    }
    return CY_NET_PHASE_OFFLINE;
}

[[nodiscard]] u32 refusal_of(const net::AdmissionRejection& rejection) noexcept {
    if (rejection.refusal == net::AdmissionRefusal::None) {
        return CY_NET_REFUSED_NONE;
    }
    if (rejection.refusal == net::AdmissionRefusal::SessionFull) {
        return CY_NET_REFUSED_FULL;
    }
    switch (rejection.compatibility) {
        case net::JoinRefusal::BuildMismatch:
            return CY_NET_REFUSED_BUILD;
        case net::JoinRefusal::SchemaSetMismatch:
            return CY_NET_REFUSED_COMPONENTS;
        case net::JoinRefusal::PlatformMismatch:
        case net::JoinRefusal::ArchitectureMismatch:
            return CY_NET_REFUSED_PLATFORM;
        default:
            return CY_NET_REFUSED_OTHER;
    }
}

void put3(f32* out, Vec3 value) noexcept {
    out[0] = value.x;
    out[1] = value.y;
    out[2] = value.z;
}

[[nodiscard]] Vec3 vec3(const f32* in) noexcept {
    return Vec3{in[0], in[1], in[2]};
}

[[nodiscard]] CyNetInput abi_input(const netplay::NetInput& input) noexcept {
    CyNetInput out{};
    out.struct_size = sizeof(out);
    out.buttons = input.buttons;
    out.velocity[0] = input.velocity_x;
    out.velocity[1] = input.velocity_z;
    out.jump_speed = input.jump_speed;
    out.height = input.height;
    put3(out.aim_origin, input.aim_origin);
    put3(out.aim_direction, netplay::aim_direction(input.aim_yaw, input.aim_pitch));
    out.sequence = input.sequence;
    out.tick = input.tick;
    return out;
}

}  // namespace

NetplayAdapter::NetplayAdapter(Allocator& allocator, const netplay::NetplayWorld& world,
                               NetClockFn clock, void* clock_user) noexcept
    : allocator_(&allocator),
      world_(world),
      clock_(clock),
      clock_user_(clock_user),
      entropy_(net::crypto::system_entropy()),
      declared_(allocator) {
    launch_.struct_size = sizeof(launch_);
    // THE HOST'S KEY, made now: an embedder can show it — print it, write it where a joining player
    // reads it — before the game has decided to host.
    keys_ = net::crypto::generate_key_pair(entropy_);
}

NetplayAdapter::~NetplayAdapter() {
    session_.reset();
    for (Declared* declared : declared_) {
        declared->~Declared();
        allocator_->deallocate(declared, sizeof(Declared), alignof(Declared));
    }
}

void NetplayAdapter::use_secret(const net::crypto::Key& secret) noexcept {
    keys_.secret = secret;
    keys_.public_key = net::crypto::public_key_of(secret);
}

void NetplayAdapter::set_scope(const char* platform, const char* architecture,
                               u64 build_id) noexcept {
    platform_ = platform;
    architecture_ = architecture;
    build_id_ = build_id;
}

Status NetplayAdapter::tick() noexcept {
    if (session_ == nullptr || session_->role() == NetRole::Offline) {
        return ok();
    }
    return session_->tick(now());
}

void NetplayAdapter::frame() noexcept {
    if (session_ != nullptr) {
        session_->frame(now());
    }
}

// --- Configuration -------------------------------------------------------------------------------

CyResult NetplayAdapter::launch(CyNetLaunch& out) const noexcept {
    out = launch_;
    out.struct_size = sizeof(out);
    return CY_RESULT_OK;
}

CyResult NetplayAdapter::replicate(::CyWorld_T& world, CyComponentTypeId component,
                                   Span<const CyNetField> fields) noexcept {
    if (session_ != nullptr && session_->role() != NetRole::Offline) {
        return abi::report(CY_RESULT_PERMISSION_DENIED,
                           "replicated fields are declared before hosting or joining");
    }
    const abi::ComponentRecord* record = world.record(component);
    if (record == nullptr) {
        return abi::report(CY_RESULT_NOT_FOUND, "no such component in this world");
    }
    for (const Declared* declared : declared_) {
        if (declared->component == component) {
            return abi::report(CY_RESULT_ALREADY_EXISTS, "that component is already replicated");
        }
    }
    auto type = std::make_unique<net::DynamicComponent>(record->name, record->size, 4U);
    for (u32 index = 0; index < record->field_count; ++index) {
        const abi::FieldRecord* field = world.field(*record, index);
        reflect::FieldKind kind = reflect::FieldKind::Unsupported;
        if (field != nullptr && field_kind(field->type, kind)) {
            (void)type->add_field(field->name, kind, field->offset, field->size);
        }
    }
    for (const CyNetField& field : fields) {
        if (!type->replicate(field.name, filter_of(field.audience))) {
            return abi::report(CY_RESULT_NOT_FOUND,
                               "the component has no field of that name that can travel");
        }
    }
    void* storage = allocator_->allocate(sizeof(Declared), alignof(Declared));
    if (storage == nullptr) {
        return abi::report(CY_RESULT_OUT_OF_MEMORY, "the declaration could not be kept");
    }
    auto* declared = new (storage) Declared{};
    declared->component = component;
    declared->type = std::move(type);
    if (!declared_.push_back(declared)) {
        declared->~Declared();
        allocator_->deallocate(declared, sizeof(Declared), alignof(Declared));
        return abi::report(CY_RESULT_OUT_OF_MEMORY, "the declaration could not be kept");
    }
    return CY_RESULT_OK;
}

netplay::NetplayConfig NetplayAdapter::config_of(const CyNetSessionDesc& desc) const noexcept {
    netplay::NetplayConfig config;
    if (desc.max_players != 0U) {
        config.max_players = desc.max_players;
    }
    const auto take = [](f32 value, f32& field) noexcept {
        if (value > 0.0F) {
            field = value;
        }
    };
    take(desc.radius, config.avatar.radius);
    take(desc.height, config.avatar.height);
    take(desc.min_height, config.avatar.minimum_height);
    take(desc.eye_below_top, config.avatar.eye_below_top);
    config.avatar.layer = desc.layer;
    config.avatar.mask = desc.mask == 0U ? 0xFFFFFFFFU : desc.mask;
    const auto hz = static_cast<f64>(config.tick_rate_hz);
    if (desc.interpolation_delay > 0.0F) {
        config.interpolation_delay_ticks = static_cast<f64>(desc.interpolation_delay) * hz;
    }
    if (desc.rewind_window > 0.0F) {
        config.rewind_window_ticks = static_cast<u32>(static_cast<f64>(desc.rewind_window) * hz);
    }
    config.spawn_count = std::min<u32>(desc.spawn_count, netplay::kMaxPlayers);
    for (u32 index = 0; index < config.spawn_count; ++index) {
        config.spawns[index] = vec3(desc.spawns + (index * 3U));
    }
    config.platform = platform_;
    config.architecture = architecture_;
    config.build_id = build_id_;
    return config;
}

CyResult NetplayAdapter::open(const CyNetSessionDesc& desc, u16 port) noexcept {
    if (session_ != nullptr && session_->role() != NetRole::Offline) {
        return abi::report(CY_RESULT_ALREADY_EXISTS, "already hosting or joined");
    }
    session_ = std::make_unique<netplay::NetplaySession>(*allocator_, world_, config_of(desc));
    for (const Declared* declared : declared_) {
        if (Status kept = session_->declare_replicated(*declared->type); !kept) {
            return result_of(kept);
        }
    }
    if (injected_socket_ != nullptr) {
        return CY_RESULT_OK;
    }
    socket_ = std::make_unique<net::UdpSocket>(*allocator_);
    if (Status bound = socket_->open(port); !bound) {
        socket_.reset();
        return abi::report(CY_RESULT_UNAVAILABLE, "the UDP port could not be bound");
    }
    return CY_RESULT_OK;
}

CyResult NetplayAdapter::host(const CyNetSessionDesc& desc) noexcept {
    const u16 port = desc.port != 0U ? desc.port : default_port_;
    if (const CyResult opened = open(desc, port); opened != CY_RESULT_OK) {
        return opened;
    }
    net::DatagramSocket& socket = injected_socket_ != nullptr ? *injected_socket_ : *socket_;
    return result_of(session_->host(socket, keys_.secret, abi::from_abi(desc.avatar), entropy_,
                                    now()));
}

CyResult NetplayAdapter::join(const CyNetSessionDesc& desc) noexcept {
    if (const CyResult opened = open(desc, 0); opened != CY_RESULT_OK) {
        return opened;
    }
    net::crypto::Key server{};
    std::memcpy(server.bytes, desc.server_key, sizeof(server.bytes));
    net::DatagramSocket& socket = injected_socket_ != nullptr ? *injected_socket_ : *socket_;
    return result_of(session_->join(socket, desc.address, server, abi::from_abi(desc.avatar),
                                    entropy_, now()));
}

CyResult NetplayAdapter::leave() noexcept {
    if (session_ != nullptr) {
        session_->leave();
    }
    socket_.reset();
    return CY_RESULT_OK;
}

// --- Reading -------------------------------------------------------------------------------------

CyResult NetplayAdapter::status(CyNetStatus& out) const noexcept {
    if (session_ == nullptr) {
        out.role = CY_NET_ROLE_OFFLINE;
        out.phase = CY_NET_PHASE_OFFLINE;
        return CY_RESULT_OK;
    }
    const netplay::NetStats stats = session_->stats();
    out.role = session_->role() == NetRole::Server   ? CY_NET_ROLE_SERVER
               : session_->role() == NetRole::Client ? CY_NET_ROLE_CLIENT
                                                     : CY_NET_ROLE_OFFLINE;
    out.phase = phase_of(session_->phase());
    out.local_player = session_->local_player();
    out.players = stats.players;
    out.round_trip_ms = stats.round_trip_ms;
    out.loss_per_mille = stats.loss_per_mille;
    out.refusal = refusal_of(session_->refusal());
    out.tick = stats.tick;
    out.bytes_in = stats.bytes_in;
    out.bytes_out = stats.bytes_out;
    out.predicted = stats.prediction.predicted;
    out.corrected = stats.prediction.corrected;
    out.replayed = stats.prediction.replayed;
    out.shots_refused = stats.shots_refused;
    if (session_->role() == NetRole::Server) {
        std::memcpy(out.server_key, keys_.public_key.bytes, sizeof(out.server_key));
    }
    return CY_RESULT_OK;
}

CyResult NetplayAdapter::players(Span<CyNetPlayerInfo> out, u32& out_count) const noexcept {
    out_count = 0;
    if (session_ == nullptr) {
        return CY_RESULT_OK;
    }
    Array<netplay::DrawnAvatar> drawn(*allocator_);
    (void)session_->drawn(drawn);
    for (const netplay::NetPlayer& player : session_->players()) {
        CyNetPlayerInfo info{};
        info.struct_size = sizeof(info);
        info.player = player.id;
        info.flags = (player.local ? CY_NET_PLAYER_LOCAL : 0U) |
                     (player.active ? CY_NET_PLAYER_ACTIVE : 0U);
        info.entity = abi::to_abi(player.entity);
        for (const netplay::DrawnAvatar& avatar : drawn) {
            if (avatar.player == player.id) {
                put3(info.position, avatar.position);
                info.yaw = avatar.yaw;
                info.pitch = avatar.pitch;
                info.height = avatar.height;
            }
        }
        if (player.local) {
            const physics::CharacterController* own =
                world_.characters->controller(abi::to_abi(player.entity));
            if (own != nullptr) {
                // Where it is DRAWN: the character, plus a correction still being blended away.
                put3(info.position,
                     own->state().transform.translation + session_->local_correction());
                info.height = own->description().height;
            }
        }
        if (out_count < out.size()) {
            out[out_count] = info;
        }
        ++out_count;
    }
    out_count = out.size() == 0U ? out_count : std::min<u32>(out_count, out.size());
    return CY_RESULT_OK;
}

CyResult NetplayAdapter::events(u64 first, Span<CyNetEvent> out, u32& out_count) const noexcept {
    out_count = 0;
    if (session_ == nullptr) {
        return CY_RESULT_OK;
    }
    Array<netplay::NetEvent> found(*allocator_);
    if (Status listed = session_->events(first, found); !listed) {
        return result_of(listed);
    }
    if (out.size() == 0U) {
        out_count = static_cast<u32>(found.size());
        return CY_RESULT_OK;
    }
    for (const netplay::NetEvent& event : found) {
        if (out_count == out.size()) {
            break;
        }
        CyNetEvent& entry = out[out_count++];
        entry = CyNetEvent{};
        entry.struct_size = sizeof(entry);
        entry.type = event.type;
        entry.from = event.from;
        entry.to = event.to;
        std::memcpy(entry.values, event.values, sizeof(entry.values));
        entry.number = event.number;
        entry.tick = event.tick;
    }
    return CY_RESULT_OK;
}

CyResult NetplayAdapter::input(CyNetPlayer player, CyNetInput& out) const noexcept {
    netplay::NetInput applied;
    if (session_ == nullptr || !session_->applied_input(player, applied)) {
        return abi::report(CY_RESULT_NOT_FOUND, "no input was applied for that player last tick");
    }
    out = abi_input(applied);
    return CY_RESULT_OK;
}

// --- Writing -------------------------------------------------------------------------------------

CyResult NetplayAdapter::submit(const CyNetInput& input) noexcept {
    if (session_ == nullptr) {
        return abi::report(CY_RESULT_UNAVAILABLE, "not in a session");
    }
    netplay::NetInput step;
    step.velocity_x = input.velocity[0];
    step.velocity_z = input.velocity[1];
    step.jump_speed = input.jump_speed;
    step.height = input.height;
    step.aim_origin = vec3(input.aim_origin);
    netplay::aim_angles(vec3(input.aim_direction), step.aim_yaw, step.aim_pitch);
    step.buttons = input.buttons;
    return result_of(session_->submit(step));
}

CyResult NetplayAdapter::hitscan(const CyNetShot& shot, CyNetHit& out) noexcept {
    if (session_ == nullptr) {
        return abi::report(CY_RESULT_UNAVAILABLE, "not in a session");
    }
    physics::QueryFilter filter;
    filter.filter.layer = static_cast<u8>(shot.layer);
    filter.filter.mask = shot.mask == 0U ? 0xFFFFFFFFU : shot.mask;
    const u32 shooter = shot.player == 0U ? session_->local_player() : shot.player;
    const Expected<netplay::ShotResult, Error> result =
        session_->hitscan(shooter, shot.range, filter);
    if (!result) {
        return abi::report(result.error());
    }
    out.kind = result->kind == netplay::ShotResult::Kind::Player  ? CY_NET_HIT_PLAYER
               : result->kind == netplay::ShotResult::Kind::World ? CY_NET_HIT_WORLD
                                                                  : CY_NET_HIT_NOTHING;
    out.player = result->player;
    out.flags = result->refused ? CY_NET_HIT_REFUSED : 0U;
    out.entity = result->kind == netplay::ShotResult::Kind::Player
                     ? abi::to_abi(result->entity)
                     : static_cast<CyEntity>(result->body_entity);
    put3(out.point, result->point);
    put3(out.normal, result->normal);
    out.distance = result->distance;
    return CY_RESULT_OK;
}

CyResult NetplayAdapter::send(const CyNetEvent& event) noexcept {
    if (session_ == nullptr) {
        return abi::report(CY_RESULT_UNAVAILABLE, "not in a session");
    }
    f32 values[netplay::kEventValues];
    std::memcpy(values, event.values, sizeof(values));
    return result_of(session_->send_event(event.type, event.to, values));
}

CyResult NetplayAdapter::control(CyNetPlayer player, const CyNetControl& control) noexcept {
    if (session_ == nullptr) {
        return abi::report(CY_RESULT_UNAVAILABLE, "not in a session");
    }
    const Vec3 feet = vec3(control.feet);
    const bool teleport = (control.flags & CY_NET_CONTROL_TELEPORT) != 0U;
    const bool active = (control.flags & CY_NET_CONTROL_INACTIVE) == 0U;
    return result_of(session_->control_player(player, teleport ? &feet : nullptr, active));
}

void bind_network(cy::abi::Host& host, NetplayAdapter* adapter) noexcept {
    host.game.network = adapter;
}

}  // namespace cy::game_backend
