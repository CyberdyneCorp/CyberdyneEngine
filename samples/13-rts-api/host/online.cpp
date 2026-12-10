// SPDX-License-Identifier: MIT
#include "online.h"

#include <cy/core/memory/system_allocator.h>
#if defined(CY_RTS_API_ONLINE)
#    include <cy/game_backend/online_lockstep.h>
#    include <cy/networking/crypto.h>
#    include <cy/networking/datagram_socket.h>
#    include <cy/networking/lockstep_match.h>
#    include <cy/networking/secure_transport.h>
#endif

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>

#include "battle.h"

namespace sample::rts {
namespace {

using cy::u32;
using cy::u64;
using cy::u8;

#if defined(CY_RTS_API_ONLINE)

[[nodiscard]] cy::Allocator& allocator() noexcept {
    return cy::system_allocator(cy::MemoryDomain::World);
}

[[nodiscard]] u64 now_us() noexcept {
    return static_cast<u64>(std::chrono::duration_cast<std::chrono::microseconds>(
                                std::chrono::steady_clock::now().time_since_epoch())
                                .count());
}

void to_hex(const cy::net::crypto::Key& key, char (&out)[65]) noexcept {
    constexpr char kDigits[] = "0123456789abcdef";
    for (cy::usize index = 0; index < 32; ++index) {
        out[index * 2U] = kDigits[key.bytes[index] >> 4U];
        out[(index * 2U) + 1U] = kDigits[key.bytes[index] & 0x0FU];
    }
    out[64] = '\0';
}

[[nodiscard]] int nibble(char c) noexcept {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

[[nodiscard]] bool from_hex(const std::string& text, cy::net::crypto::Key& out) noexcept {
    if (text.size() < 64) {
        return false;
    }
    for (cy::usize index = 0; index < 32; ++index) {
        const int high = nibble(text[index * 2U]);
        const int low = nibble(text[(index * 2U) + 1U]);
        if (high < 0 || low < 0) {
            return false;
        }
        out.bytes[index] = static_cast<u8>((high << 4) | low);
    }
    return true;
}

/// The key file a host wrote — its key, and the port it listens on — waited for a little: a joiner
/// started beside its host reads it once the host has opened.
[[nodiscard]] bool read_key_file(const std::string& path, std::string& key, u32& port) noexcept {
    for (u32 attempt = 0; attempt < 200; ++attempt) {
        if (std::FILE* file = std::fopen(path.c_str(), "rb"); file != nullptr) {
            char text[96] = {};
            const std::size_t read = std::fread(text, 1, sizeof(text) - 1U, file);
            std::fclose(file);
            if (read >= 64 && text[read - 1] == '\n') {
                key.assign(text, 64);
                port = static_cast<u32>(std::strtoul(text + 64, nullptr, 10));
                return true;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    return false;
}

/// The same build on the same platform and architecture: what lockstep peers must be.
[[nodiscard]] cy::net::CompatibilityScope scope() noexcept {
    cy::net::CompatibilityScope scope;
#    if defined(_WIN32)
    scope.platform = "windows";
#    elif defined(__APPLE__)
    scope.platform = "macos";
#    else
    scope.platform = "linux";
#    endif
#    if defined(__aarch64__) || defined(_M_ARM64)
    scope.architecture = "arm64";
#    else
    scope.architecture = "x86-64";
#    endif
    // The battle this build fights, and the ABI it speaks: two builds that disagree about either
    // play different games.
    scope.build_id = battle::kBattleDigest ^ (static_cast<u64>(CY_ABI_MINOR) << 56U);
    scope.profile = cy::determinism::DeterminismProfile::SamePlatform;
    return scope;
}

[[nodiscard]] cy::net::MatchSettings settings_for(const OnlineOptions& options) noexcept {
    cy::net::MatchSettings settings;
    settings.seed = battle::kBattleDigest;
    settings.content_hash = options.content;
    std::snprintf(settings.map, sizeof(settings.map), "%s", "The Frontier");
    settings.slot_count = options.slots == 4 ? 4U : 2U;
    // Slots alternate the battle's two armies: blue first, the host's.
    for (u32 index = 0; index < settings.slot_count; ++index) {
        settings.slots[index] = {index == 0 ? cy::net::SlotKind::Human : cy::net::SlotKind::Open,
                                 static_cast<u8>(index % 2U == 0 ? battle::kBlue : battle::kRed)};
    }
    settings.drop_policy = options.drop_ai ? cy::net::DropPolicy::Ai : cy::net::DropPolicy::Idle;
    return settings;
}

#endif

}  // namespace

namespace {

/// `--name value` flags whose value is text.
[[nodiscard]] bool parse_text(OnlineOptions& options, const char* flag,
                              const char* value) noexcept {
    const struct {
        const char* name;
        std::string* out;
    } texts[] = {{"--join", &options.address},
                 {"--key", &options.key},
                 {"--key-file", &options.key_file},
                 {"--name", &options.name}};
    for (const auto& text : texts) {
        if (std::strcmp(flag, text.name) == 0) {
            *text.out = value;
            options.role = text.out == &options.address ? OnlineOptions::Role::Join : options.role;
            return true;
        }
    }
    return false;
}

/// `--name value` flags whose value is a number.
[[nodiscard]] bool parse_number(OnlineOptions& options, const char* flag,
                                const char* value) noexcept {
    if (std::strcmp(flag, "--port") == 0) {
        options.port = static_cast<cy::u16>(std::strtoul(value, nullptr, 10));
        return true;
    }
    if (std::strcmp(flag, "--slots") == 0) {
        options.slots = static_cast<u32>(std::strtoul(value, nullptr, 10));
        return true;
    }
    if (std::strcmp(flag, "--inject-desync") == 0) {
        char* rest = nullptr;
        options.desync_tick = std::strtoull(value, &rest, 10);
        options.desync_unit = rest != nullptr && *rest == ':'
                                  ? static_cast<u32>(std::strtoul(rest + 1, nullptr, 10))
                                  : 0U;
        return true;
    }
    return false;
}

/// The switches, which take no value.
[[nodiscard]] bool parse_switch(OnlineOptions& options, const char* flag) noexcept {
    if (std::strcmp(flag, "--host") == 0) {
        options.role = OnlineOptions::Role::Host;
        return true;
    }
    bool* const switches[] = {&options.ready, &options.start, &options.drop_ai};
    const char* const names[] = {"--ready", "--start", "--drop-ai"};
    for (std::size_t which = 0; which < 3U; ++which) {
        if (std::strcmp(flag, names[which]) == 0) {
            *switches[which] = true;
            return true;
        }
    }
    return false;
}

}  // namespace

bool parse_online(OnlineOptions& options, int argc, char** argv, int& index) noexcept {
    const char* flag = argv[index];
    if (parse_switch(options, flag)) {
        return true;
    }
    if (index + 1 >= argc) {
        return false;
    }
    if (parse_text(options, flag, argv[index + 1]) ||
        parse_number(options, flag, argv[index + 1])) {
        ++index;
        return true;
    }
    return false;
}

#if defined(CY_RTS_API_ONLINE)

// --- The parts -----------------------------------------------------------------------------------

/// The socket, the transport, the match and the session's driver, in the order they are built and
/// the reverse they are torn down in.
struct OnlinePlay::Parts {
    cy::net::UdpSocket socket{allocator()};
    std::unique_ptr<cy::net::SecureTransport> transport;
    std::unique_ptr<cy::net::LockstepMatch> match;
    std::unique_ptr<cy::game_backend::OnlineLockstep> online;
    u64 opened_us = 0;
    bool readied = false;
    bool started = false;
    bool injected = false;

    ~Parts() {
        online.reset();
        match.reset();
        transport.reset();
        socket.close();
    }
};

OnlinePlay::OnlinePlay() noexcept = default;

OnlinePlay::~OnlinePlay() {
    close();
}

cy::Status OnlinePlay::open(RtsHost& host, const OnlineOptions& options) noexcept {
    if (host.lockstep_session() == nullptr) {
        return cy::fail(cy::ErrorCode::Unavailable, "online play needs the battle's session");
    }
    host_ = &host;
    options_ = options;
    parts_ = std::make_unique<Parts>();
    cy::Status opened =
        options.role == OnlineOptions::Role::Host ? open_host(options) : open_join(options);
    if (!opened) {
        return opened;
    }
    parts_->online = std::make_unique<cy::game_backend::OnlineLockstep>(
        allocator(), *host.lockstep_session(), *parts_->match);
    parts_->match->set_filter(&cy::game_backend::OnlineLockstep::host_filter, parts_->online.get());
    parts_->opened_us = now_us();
    host.go_online(this, parts_->online.get(), parts_->online.get());
    return cy::ok();
}

cy::Status OnlinePlay::open_host(const OnlineOptions& options) noexcept {
    if (cy::Status bound = parts_->socket.open(options.port); !bound) {
        return bound;
    }
    const cy::net::crypto::KeyPair keys =
        cy::net::crypto::generate_key_pair(cy::net::crypto::system_entropy());
    cy::net::SecureConfig secure;
    secure.accept_connections = true;
    secure.server_secret = keys.secret;
    secure.max_connections = 8;
    parts_->transport =
        std::make_unique<cy::net::SecureTransport>(allocator(), parts_->socket, secure);
    char published[65];
    to_hex(keys.public_key, published);
    std::printf("rts online host port=%u key=%s\n",
                static_cast<unsigned>(parts_->socket.bound_port()), published);
    std::fflush(stdout);
    if (!options.key_file.empty()) {
        // Written whole under another name and renamed, so a joiner never reads half of it.
        const std::string partial = options.key_file + ".part";
        if (std::FILE* file = std::fopen(partial.c_str(), "wb"); file != nullptr) {
            std::fprintf(file, "%s %u\n", published,
                         static_cast<unsigned>(parts_->socket.bound_port()));
            std::fclose(file);
            std::remove(options.key_file.c_str());
            (void)std::rename(partial.c_str(), options.key_file.c_str());
        }
    }
    cy::net::MatchConfig config;
    config.scope = scope();
    config.content_hash = options.content;
    std::snprintf(config.name, sizeof(config.name), "%s",
                  options.name.empty() ? "Host" : options.name.c_str());
    parts_->match =
        std::make_unique<cy::net::LockstepMatch>(allocator(), *parts_->transport, config);
    return parts_->match->host(settings_for(options));
}

cy::Status OnlinePlay::open_join(const OnlineOptions& options) noexcept {
    std::string text = options.key;
    u32 port = 0;
    if (text.empty() && !options.key_file.empty() && !read_key_file(options.key_file, text, port)) {
        text.clear();
    }
    cy::net::crypto::Key server{};
    if (!from_hex(text, server)) {
        return cy::fail(cy::ErrorCode::InvalidArgument,
                        "--join wants the host's key: --key <64 hex digits> or --key-file <file>");
    }
    // An address without a port takes the one the host's key file names.
    std::string address = options.address;
    if (address.find(':') == std::string::npos && port != 0) {
        address += ":" + std::to_string(port);
    }
    if (cy::Status bound = parts_->socket.open(0); !bound) {
        return bound;
    }
    cy::net::SecureConfig secure;
    secure.server_public = server;
    parts_->transport =
        std::make_unique<cy::net::SecureTransport>(allocator(), parts_->socket, secure);
    cy::net::MatchConfig config;
    config.scope = scope();
    config.content_hash = options.content;
    std::snprintf(config.name, sizeof(config.name), "%s",
                  options.name.empty() ? "Guest" : options.name.c_str());
    parts_->match =
        std::make_unique<cy::net::LockstepMatch>(allocator(), *parts_->transport, config);
    return parts_->match->join(address.c_str());
}

void OnlinePlay::close() noexcept {
    if (parts_ == nullptr) {
        return;
    }
    if (host_ != nullptr) {
        host_->go_online(nullptr, nullptr, nullptr);
    }
    // The last ticks closed and the goodbye are datagrams like any other: a host that quits gives
    // them a fifth of a second to leave, so its clients can finish what it closed.
    for (u32 linger = 0; linger < 20; ++linger) {
        parts_->match->update(now_us());
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    parts_->match->leave();
    parts_->match->update(now_us());
    parts_.reset();
}

// --- A frame -------------------------------------------------------------------------------------

void OnlinePlay::lobby_hands() noexcept {
    cy::net::LockstepMatch& match = *parts_->match;
    if (options_.ready && !parts_->readied && match.phase() == cy::net::MatchPhase::Lobby &&
        match.role() == cy::net::MatchRole::Client) {
        parts_->readied = match.set_ready(true).has_value();
    }
    if (options_.start && !parts_->started && match.can_start()) {
        parts_->started = match.start().has_value();
    }
}

u32 OnlinePlay::begin_frame() noexcept {
    cy::net::LockstepMatch& match = *parts_->match;
    match.update(now_us());
    lobby_hands();
    const bool ended = match.phase() == cy::net::MatchPhase::Ended && parts_->online->dealt();
    if (!running() && !ended) {
        return 0;
    }
    // The units are dealt once, when the match runs: the slots' teams are known on every peer.
    if (!parts_->online->dealt()) {
        if (cy::Status dealt = parts_->online->deal(); !dealt) {
            std::fprintf(stderr, "rts-api: online: %s\n", dealt.error().message);
            return 0;
        }
    }
    return parts_->online->ticks_due();
}

cy::Status OnlinePlay::before_tick() noexcept {
    cy::game_backend::LockstepSession& session = *host_->lockstep_session();
    if (options_.desync_tick != 0 && !parts_->injected && session.tick() == options_.desync_tick) {
        parts_->injected = true;
        if (cy::Status faulted = session.inject_fault({options_.desync_unit, -1}); !faulted) {
            return faulted;
        }
        std::printf("rts online injected a desync: unit %u, one point of health, tick %llu\n",
                    options_.desync_unit, static_cast<unsigned long long>(session.tick()));
    }
    return parts_->online->feed();
}

cy::Status OnlinePlay::after_tick() noexcept {
    return parts_->online->after_tick();
}

bool OnlinePlay::ended() const noexcept {
    return parts_ != nullptr && parts_->match->phase() == cy::net::MatchPhase::Ended &&
           (host_ == nullptr || host_->ticks() >= parts_->match->frontier());
}

bool OnlinePlay::running() const noexcept {
    if (parts_ == nullptr) {
        return false;
    }
    const cy::net::MatchPhase phase = parts_->match->phase();
    return phase == cy::net::MatchPhase::Running || phase == cy::net::MatchPhase::Paused;
}

// --- The report ----------------------------------------------------------------------------------

OnlineReport OnlinePlay::report() const noexcept {
    OnlineReport out;
    if (parts_ == nullptr) {
        return out;
    }
    const cy::net::LockstepMatch& match = *parts_->match;
    const cy::game_backend::OnlineLockstep& online = *parts_->online;
    const double tick_ms = 1000.0 / static_cast<double>(match.settings().tick_rate);
    out.on = true;
    out.role = cy::net::match_role_name(match.role());
    out.phase = cy::net::match_phase_name(match.phase());
    out.end = cy::net::match_end_name(match.end_reason());
    out.slot = match.local_slot();
    out.team = match.local_slot() == cy::net::kNoSlot ? 0U : online.team_of(match.local_slot());
    out.ticks = host_ != nullptr ? host_->ticks() : 0U;
    out.frontier = match.frontier();
    out.delay = match.input_delay();
    out.round_trip_ms = match.round_trip_ms();
    out.bytes_in = match.bytes_in();
    out.bytes_out = match.bytes_out();
    out.seconds = static_cast<double>(now_us() - parts_->opened_us) / 1e6;
    out.latency_mean_ms = match.mean_command_latency_ticks() * tick_ms;
    out.latency_worst_ms = static_cast<double>(match.worst_command_latency_ticks()) * tick_ms;
    out.submitted = online.submitted();
    out.played_for = online.played_for();
    out.refused = online.refused();
    out.recorded = online.recorded();
    out.drops = match.counters().drops;
    out.rejoins = match.counters().rejoins;
    out.hashes = match.counters().hashes_compared;
    out.delay_changes = match.counters().delay_changes;
    out.longest_block_ms = match.counters().longest_block_ms;
    out.desync = match.desync().detected;
    if (out.desync) {
        char line[256];
        const cy::usize written = cy::net::format_desync(line, sizeof(line), match.desync());
        out.desync_line.assign(line, written);
    }
    return out;
}

#else

// A build without cy::networking (`-D CY_NETWORKING=OFF`): the flags parse, and refuse by name.
struct OnlinePlay::Parts {};

OnlinePlay::OnlinePlay() noexcept = default;
OnlinePlay::~OnlinePlay() = default;

cy::Status OnlinePlay::open(RtsHost& host, const OnlineOptions& options) noexcept {
    (void)host;
    (void)options;
    return cy::fail(cy::ErrorCode::Unavailable,
                    "this build has no networking (CY_NETWORKING is off): --host and --join");
}

void OnlinePlay::close() noexcept {}
cy::u32 OnlinePlay::begin_frame() noexcept {
    return 0;
}
cy::Status OnlinePlay::before_tick() noexcept {
    return cy::ok();
}
cy::Status OnlinePlay::after_tick() noexcept {
    return cy::ok();
}
bool OnlinePlay::ended() const noexcept {
    return true;
}
bool OnlinePlay::running() const noexcept {
    return false;
}
OnlineReport OnlinePlay::report() const noexcept {
    return OnlineReport{};
}
cy::Status OnlinePlay::open_host(const OnlineOptions& /*options*/) noexcept {
    return cy::ok();
}
cy::Status OnlinePlay::open_join(const OnlineOptions& /*options*/) noexcept {
    return cy::ok();
}
void OnlinePlay::lobby_hands() noexcept {}

#endif

void print_online_report(const OnlineReport& report) noexcept {
    if (!report.on) {
        return;
    }
    std::printf(
        "rts online   role=%s phase=%s end='%s' slot=%u team=%u ticks=%llu frontier=%llu "
        "delay=%u round_trip_ms=%u bytes_in=%llu bytes_out=%llu seconds=%.2f "
        "latency_mean_ms=%.1f latency_worst_ms=%.1f submitted=%llu played_for=%llu refused=%llu "
        "recorded=%llu drops=%llu rejoins=%llu hashes=%llu delay_changes=%llu longest_block_ms=%u "
        "desync=%d\n",
        report.role, report.phase, report.end, report.slot, report.team,
        static_cast<unsigned long long>(report.ticks),
        static_cast<unsigned long long>(report.frontier), report.delay, report.round_trip_ms,
        static_cast<unsigned long long>(report.bytes_in),
        static_cast<unsigned long long>(report.bytes_out), report.seconds, report.latency_mean_ms,
        report.latency_worst_ms, static_cast<unsigned long long>(report.submitted),
        static_cast<unsigned long long>(report.played_for),
        static_cast<unsigned long long>(report.refused),
        static_cast<unsigned long long>(report.recorded),
        static_cast<unsigned long long>(report.drops),
        static_cast<unsigned long long>(report.rejoins),
        static_cast<unsigned long long>(report.hashes),
        static_cast<unsigned long long>(report.delay_changes), report.longest_block_ms,
        report.desync ? 1 : 0);
    if (report.desync) {
        std::printf("rts desync   %s\n", report.desync_line.c_str());
    }
}

}  // namespace sample::rts
