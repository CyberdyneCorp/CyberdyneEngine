// SPDX-License-Identifier: MIT
#pragma once
// Peers of an online lockstep match over the seeded simulated network, with a clock, each running
// a simulation of the caller's. Issue #82, online lockstep.
//
// The loop is a game's: every frame of `kFrameUs` each peer updates its match, runs the ticks
// `ticks_to_run()` allows — the closed tick's commands applied in the match's order, the simulation
// stepped, the hash published when due — and lets its scripted player submit. A peer can be made
// SILENT (it stops updating, as a crashed process does) and replaced by a new one that rejoins.
//
// Header-only and free of any test framework: `tests/test_lockstep_match.cpp` runs a toy simulation
// through it, `src/game_backend/net_lockstep/tests/` the RTS's fixed-point battle, and
// `cy_net_lockstep_bench` the measurement — one loop, so what is measured is what is tested.

#include <cy/core/memory/system_allocator.h>
#include <cy/networking/datagram_socket.h>
#include <cy/networking/lockstep_match.h>
#include <cy/networking/secure_transport.h>

#include <algorithm>
#include <cstdio>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

namespace cy::net_harness {

[[nodiscard]] inline cy::Allocator& allocator() noexcept {
    return cy::system_allocator(cy::MemoryDomain::World);
}

/// One endpoint: a simulated socket and a secure transport over it.
struct SecureEndpoint {
    cy::net::SimulatedSocket socket;
    cy::net::SecureTransport transport;

    SecureEndpoint(cy::Allocator& allocator, cy::net::LocalNetwork& network, cy::net::PeerId host,
                   const cy::net::SecureConfig& config) noexcept
        : socket(network, host), transport(allocator, socket, config) {}
};

/// The host's static key pair, from a seed.
[[nodiscard]] inline cy::net::crypto::KeyPair server_keys(cy::u64 seed) noexcept {
    cy::net::crypto::SeededEntropy entropy(seed);
    return cy::net::crypto::generate_key_pair(entropy.source());
}

/// What one peer's simulation does for the harness.
class MatchSimulation {
public:
    virtual ~MatchSimulation() = default;
    /// One command of the tick about to run, in the match's order.
    virtual void apply(const cy::net::MatchCommand& command) = 0;
    /// One event of the tick about to run.
    virtual void event(const cy::net::MatchEvent& event) { (void)event; }
    /// Run `tick`.
    virtual void step(cy::u64 tick) = 0;
    /// The state after the last tick, into `tree`.
    virtual cy::Status build(cy::net::RecordedStateTree& tree) = 0;
    virtual cy::u64 digest() const = 0;
    /// The player at `slot`: submit what it decides, with `next` the next tick to run.
    virtual void play(cy::u64 next, cy::net::LockstepMatch& match) { (void)next, (void)match; }
    /// A simulation that runs a whole closed tick itself — feeds the tick's commands, steps, tells
    /// the match and publishes its hash — answers true; the harness then does none of that.
    virtual bool run_tick(cy::net::LockstepMatch& match, cy::u64 tick) {
        (void)match, (void)tick;
        return false;
    }
};

using SimulationFactory = std::function<std::unique_ptr<MatchSimulation>(cy::u32 peer)>;

inline constexpr cy::u64 kFrameUs = 16'667;

/// One peer: its socket and transport, its match, its simulation and its clock of ticks.
struct MatchPeer {
    std::unique_ptr<SecureEndpoint> endpoint;
    std::unique_ptr<cy::net::LockstepMatch> match;
    std::unique_ptr<MatchSimulation> simulation;
    cy::u64 next = 0;
    bool silent = false;
    /// The longest a running peer went without a tick, microseconds, from `watch_from_us`.
    cy::u64 longest_gap_us = 0;
    cy::u64 last_tick_us = 0;
    /// Every tick's state hash, for a test that compares runs.
    std::vector<cy::u64> ticks_seen;
};

class MatchNetwork {
public:
    MatchNetwork(cy::u64 seed, SimulationFactory factory) noexcept
        : network_(allocator(), seed), keys_(server_keys(seed)), factory_(std::move(factory)) {}

    ~MatchNetwork() {
        for (auto& peer : peers_) {
            peer.match.reset();
        }
        for (auto& peer : peers_) {
            peer.endpoint.reset();
        }
    }

    MatchNetwork(const MatchNetwork&) = delete;
    MatchNetwork& operator=(const MatchNetwork&) = delete;

    [[nodiscard]] cy::net::LocalNetwork& network() noexcept { return network_; }
    [[nodiscard]] MatchPeer& peer(cy::u32 index) noexcept { return peers_[index]; }
    [[nodiscard]] cy::u32 peers() const noexcept { return static_cast<cy::u32>(peers_.size()); }
    [[nodiscard]] cy::u64 now_us() const noexcept { return now_us_; }

    /// The configuration every peer of one build shares.
    [[nodiscard]] static cy::net::MatchConfig config(const char* name) noexcept {
        cy::net::MatchConfig config;
        config.scope.platform = "test";
        config.scope.architecture = "x86-64";
        config.scope.build_id = 0xB111D;
        config.scope.profile = cy::determinism::DeterminismProfile::SamePlatform;
        std::snprintf(config.name, sizeof(config.name), "%s", name);
        return config;
    }

    /// The host, peer 0.
    cy::u32 add_host(const cy::net::MatchSettings& settings,
                     cy::net::MatchConfig config = MatchNetwork::config("host")) noexcept {
        cy::net::SecureConfig secure;
        secure.accept_connections = true;
        secure.server_secret = keys_.secret;
        secure.entropy = entropy_[0].source();
        config.entropy = entropy_[0].source();
        config.content_hash = settings.content_hash;
        content_hash_ = settings.content_hash;
        const cy::u32 index = add_peer(secure, config, names_[0]);
        opened_ = opened_ && peers_[index].match->host(settings).has_value();
        return index;
    }

    /// A client, connecting to the host; `token` rejoins a dropped slot.
    cy::u32 add_client(cy::u64 token = 0,
                       cy::net::MatchConfig config = MatchNetwork::config("client")) noexcept {
        cy::net::SecureConfig secure;
        secure.server_public = keys_.public_key;
        const auto slot = static_cast<cy::u32>(peers_.size());
        secure.entropy = entropy_[slot % kEntropies].source();
        // The same content as the host's, unless the caller says this one differs.
        config.content_hash = config.content_hash == 0 ? content_hash_ : config.content_hash;
        const cy::u32 index = add_peer(secure, config, names_[slot % kNames]);
        opened_ = opened_ && peers_[index].match->join(names_[0], token).has_value();
        return index;
    }

    /// Every client ready, and the host started. False if it did not within `budget_ms`.
    [[nodiscard]] bool start(cy::u32 budget_ms = 4000) noexcept {
        bool readied = false;
        for (cy::u32 elapsed = 0; elapsed < budget_ms; elapsed += 17) {
            frame();
            if (!readied && all_in_lobby()) {
                for (cy::u32 index = 1; index < peers(); ++index) {
                    (void)peers_[index].match->set_ready(true);
                }
                readied = true;
            }
            if (peers_[0].match->can_start()) {
                return peers_[0].match->start().has_value();
            }
        }
        return false;
    }

    [[nodiscard]] bool all_in_lobby() const noexcept {
        for (cy::u32 index = 1; index < peers_.size(); ++index) {
            if (peers_[index].match->phase() != cy::net::MatchPhase::Lobby) {
                return false;
            }
        }
        return true;
    }

    /// One frame of every peer that is not silent.
    void frame() noexcept {
        now_us_ += kFrameUs;
        for (MatchPeer& peer : peers_) {
            if (!peer.silent) {
                frame_of(peer);
            }
        }
    }

    /// Frames until every running peer has run `ticks` ticks, or `budget_ms` passes.
    void run_until(cy::u64 ticks, cy::u32 budget_ms) noexcept {
        const cy::u64 until = now_us_ + (static_cast<cy::u64>(budget_ms) * 1000U);
        while (now_us_ < until && !all_reached(ticks)) {
            frame();
        }
    }

    [[nodiscard]] bool all_reached(cy::u64 ticks) const noexcept {
        for (const MatchPeer& peer : peers_) {
            if (!peer.silent && peer.match->phase() != cy::net::MatchPhase::Ended &&
                peer.next < ticks) {
                return false;
            }
        }
        return true;
    }

    /// Stop measuring gaps before now: a gap counts from here on.
    void watch_gaps() noexcept {
        for (MatchPeer& peer : peers_) {
            peer.longest_gap_us = 0;
            peer.last_tick_us = now_us_;
        }
    }

    /// Every host and join call succeeded, and every hash was built and published.
    [[nodiscard]] bool healthy() const noexcept { return opened_ && failures_ == 0; }

    /// The most ticks one frame of one peer ran: a catch-up's size.
    cy::u32 most_ticks_in_a_frame = 0;
    /// Stop each peer at this tick (for a test that compares digests at one tick).
    cy::u64 stop_at = ~0ULL;

private:
    static constexpr cy::u32 kNames = 6;
    static constexpr cy::u32 kEntropies = 6;

    cy::u32 add_peer(const cy::net::SecureConfig& secure, const cy::net::MatchConfig& config,
                     const char* name) noexcept {
        const auto index = static_cast<cy::u32>(peers_.size());
        const cy::net::PeerId host = network_.add_host(name).value();
        peers_.emplace_back();
        MatchPeer& peer = peers_.back();
        peer.endpoint = std::make_unique<SecureEndpoint>(allocator(), network_, host, secure);
        peer.match = std::make_unique<cy::net::LockstepMatch>(allocator(),
                                                              peer.endpoint->transport, config);
        peer.simulation = factory_(index);
        peer.last_tick_us = now_us_;
        return index;
    }

    void frame_of(MatchPeer& peer) noexcept {
        cy::net::LockstepMatch& match = *peer.match;
        match.update(now_us_);
        const cy::u32 ticks = match.ticks_to_run(peer.next);
        most_ticks_in_a_frame = std::max(most_ticks_in_a_frame, ticks);
        for (cy::u32 run = 0; run < ticks && peer.next < stop_at; ++run) {
            tick(peer);
        }
        if (match.phase() == cy::net::MatchPhase::Running) {
            peer.simulation->play(peer.next, match);
        }
    }

    void tick(MatchPeer& peer) noexcept {
        cy::net::LockstepMatch& match = *peer.match;
        const cy::u64 tick = peer.next;
        if (peer.simulation->run_tick(match, tick)) {
            finish_tick(peer);
            return;
        }
        for (const cy::net::MatchEvent& event : match.events_at(tick)) {
            peer.simulation->event(event);
        }
        for (const cy::net::MatchCommand& command : match.commands_at(tick)) {
            peer.simulation->apply(command);
        }
        peer.simulation->step(tick);
        match.simulated(tick);
        if (match.hash_due(tick)) {
            cy::net::RecordedStateTree& tree = match.begin_hash(tick);
            const bool built = peer.simulation->build(tree).has_value();
            failures_ += built && match.publish_hash(tick).has_value() ? 0U : 1U;
        }
        finish_tick(peer);
    }

    void finish_tick(MatchPeer& peer) noexcept {
        peer.longest_gap_us = std::max(peer.longest_gap_us, now_us_ - peer.last_tick_us);
        peer.last_tick_us = now_us_;
        peer.ticks_seen.push_back(peer.simulation->digest());
        ++peer.next;
    }

    cy::net::LocalNetwork network_;
    cy::net::crypto::KeyPair keys_;
    SimulationFactory factory_;
    cy::net::crypto::SeededEntropy entropy_[kEntropies] = {
        cy::net::crypto::SeededEntropy(301), cy::net::crypto::SeededEntropy(302),
        cy::net::crypto::SeededEntropy(303), cy::net::crypto::SeededEntropy(304),
        cy::net::crypto::SeededEntropy(305), cy::net::crypto::SeededEntropy(306)};
    const char* names_[kNames] = {"match-host", "match-1", "match-2", "match-3", "match-4",
                                  "match-5"};
    std::vector<MatchPeer> peers_;
    cy::u64 now_us_ = 1'000'000;
    bool opened_ = true;
    cy::u64 content_hash_ = 0;
    cy::u32 failures_ = 0;
};

/// Bad, as the brief has it: a 150 ms round trip, jitter, loss and reordering.
[[nodiscard]] inline cy::net::NetworkConditions round_trip_150() noexcept {
    cy::net::NetworkConditions conditions;
    conditions.latency_ms = 75;
    conditions.jitter_ms = 10;
    conditions.loss_percent = 5;
    conditions.reorder_percent = 3;
    return conditions;
}

}  // namespace cy::net_harness
