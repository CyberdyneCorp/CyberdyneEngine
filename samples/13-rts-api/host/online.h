// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_RTS_API_ONLINE_H
#define CY_SAMPLE_RTS_API_ONLINE_H
// online.h — `--play --host` and `--play --join`: the skirmish played by two (or four) people on
// two (or four) machines. Issue #82, online lockstep.
//
//   cy_sample_rts-api --play --host [--port 27182] [--slots 2|4] [--key-file <file>]
//   cy_sample_rts-api --play --join <address[:port]> (--key <hex> | --key-file <file>)
//       --port 0             the host takes any free port, and the key file names it: a joiner
//                            given the file and an address without a port connects to that one
//       --name <name>        what the lobby calls this player
//       --ready              a joiner says ready at once; --start: the host starts once all are
//       --drop-ai            a dropped player's army is played by the host's opponent, not idle
//       --inject-desync <tick>:<unit>   take a point of health from one unit on THIS machine only,
//                            at that tick: the divergence the hashes find and the report names
//
// WHAT THE HOST'S LOOP BECOMES. Nothing in the frame changes but its pacing: every frame the match
// takes its turn on the network (`cy::net::LockstepMatch::update`) and says how many fixed ticks to
// run — none while the next tick is not closed, more than one to catch up — and around the
// session's own tick the closed tick's orders are recorded into it and, every exchange, its state
// hash published (`cy::game_backend::OnlineLockstep`). The game's `Lockstep.order` reaches the
// match instead of the session, and ABI 1.19's `NetMatch` tells it who it is.
//
// THE TRANSPORT IS #82's. `SecureTransport` over a UDP socket: the host's static key is made from
// the operating system's entropy and printed, and written to `--key-file` so a joiner on the same
// machine can read it; a joiner that has the wrong key never connects. Every peer of a match is
// the same build (`MatchConfig::scope`) and the same content (the map's package digest).

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>

#include <memory>
#include <string>

#include "rts_host.h"

namespace sample::rts {

struct OnlineOptions {
    enum class Role : cy::u8 { None = 0, Host, Join };
    Role role = Role::None;
    /// Join: the host's address, `a.b.c.d:port`.
    std::string address;
    /// Host: the UDP port listened on.
    cy::u16 port = 27182;
    /// Host: 2 (a 1v1) or 4 (a 2v2).
    cy::u32 slots = 2;
    /// Join: the host's public key, 64 hexadecimal digits; or read from `key_file`.
    std::string key;
    /// Host: where the public key is written; join: where it is read.
    std::string key_file;
    std::string name;
    bool ready = false;
    bool start = false;
    bool drop_ai = false;
    /// The content both sides play: a joiner whose content differs is refused.
    cy::u64 content = 0;
    /// `--inject-desync`: zero ticks means none.
    cy::u64 desync_tick = 0;
    cy::u32 desync_unit = 0;
};

/// Parse `argv[index]` (and its value) when it is one of the online flags.
[[nodiscard]] bool parse_online(OnlineOptions& options, int argc, char** argv, int& index) noexcept;

/// What the match did, for the report.
struct OnlineReport {
    bool on = false;
    const char* role = "";
    const char* phase = "";
    const char* end = "";
    cy::u32 slot = 0;
    cy::u32 team = 0;
    cy::u64 ticks = 0;
    cy::u64 frontier = 0;
    cy::u32 delay = 0;
    cy::u32 round_trip_ms = 0;
    cy::u64 bytes_in = 0;
    cy::u64 bytes_out = 0;
    cy::f64 seconds = 0.0;
    cy::f64 latency_mean_ms = 0.0;
    cy::f64 latency_worst_ms = 0.0;
    cy::u64 submitted = 0;
    cy::u64 played_for = 0;
    cy::u64 refused = 0;
    cy::u64 recorded = 0;
    cy::u64 drops = 0;
    cy::u64 rejoins = 0;
    cy::u64 hashes = 0;
    cy::u64 delay_changes = 0;
    cy::u32 longest_block_ms = 0;
    bool desync = false;
    std::string desync_line;
};

class OnlinePlay final : public TickSource {
public:
    OnlinePlay() noexcept;
    ~OnlinePlay() override;

    OnlinePlay(const OnlinePlay&) = delete;
    OnlinePlay& operator=(const OnlinePlay&) = delete;

    /// Open the socket, the transport and the match; host or join; bind the host's session.
    [[nodiscard]] cy::Status open(RtsHost& host, const OnlineOptions& options) noexcept;
    /// Unbind from the host and say goodbye.
    void close() noexcept;

    [[nodiscard]] cy::u32 begin_frame() noexcept override;
    [[nodiscard]] cy::Status before_tick() noexcept override;
    [[nodiscard]] cy::Status after_tick() noexcept override;

    /// The match ended — the host went away, this side was refused — and every tick it closed has
    /// run: nothing more will.
    [[nodiscard]] bool ended() const noexcept;
    /// The match is running or paused: the session's ticks are the match's.
    [[nodiscard]] bool running() const noexcept;

    [[nodiscard]] OnlineReport report() const noexcept;

private:
    struct Parts;

    [[nodiscard]] cy::Status open_host(const OnlineOptions& options) noexcept;
    [[nodiscard]] cy::Status open_join(const OnlineOptions& options) noexcept;
    void lobby_hands() noexcept;

    std::unique_ptr<Parts> parts_;
    RtsHost* host_ = nullptr;
    OnlineOptions options_;
};

void print_online_report(const OnlineReport& report) noexcept;

}  // namespace sample::rts

#endif  // CY_SAMPLE_RTS_API_ONLINE_H
