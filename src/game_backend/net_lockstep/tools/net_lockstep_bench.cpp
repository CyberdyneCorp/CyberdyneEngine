// SPDX-License-Identifier: MIT
// cy_net_lockstep_bench — what an online lockstep battle costs on the wire and in latency.
// Issue #82, online lockstep.
//
// The battle of online_battle.h — the RTS's fixed-point session, every peer on the RTS host's path —
// played for a minute on the seeded simulated network, at several round trips, 5 % loss and 3 %
// reordering, as a 1v1 and a 2v2. One CSV line a run:
//
//   peers, round trip, loss, ticks, the seconds those ticks took (a minute is in step with real
//   time; more is the frontier stalling), the longest the host's frontier waited on a participant,
//   input delay (ticks), a command's mean and worst wait from its submission to its tick (ms), the
//   host's and a client's bytes per second on the wire (both directions), orders given, frames
//   closed, and whether every peer ended in one digest.
//
// The numbers are the transport's own counters (`ConnectionStats::bytes_in`/`bytes_out`): sealed
// packets, headers, tags, acknowledgements and pings included.

#include <cstdio>

#include "online_battle.h"

namespace {

using cy::u32;
using cy::u64;
using cy::game_backend::online_battle::Battle;
using cy::game_backend::online_battle::match_settings;

constexpr u64 kTicks = 3600;

struct Run {
    u32 peers = 2;
    u32 latency_ms = 75;
};

bool run(const Run& spec) {
    Battle battle(0xBE4C ^ spec.latency_ms ^ spec.peers);
    cy::net::NetworkConditions conditions;
    conditions.latency_ms = spec.latency_ms;
    conditions.jitter_ms = 10;
    conditions.loss_percent = 5;
    conditions.reorder_percent = 3;
    battle.net().network().set_conditions(conditions);
    if (!battle.open(spec.peers, match_settings(spec.peers))) {
        std::fprintf(stderr, "net_lockstep_bench: the match did not open\n");
        return false;
    }
    const u64 started_us = battle.net().now_us();
    battle.net().stop_at = kTicks;
    battle.net().run_until(kTicks, 600'000);
    const double seconds = static_cast<double>(battle.net().now_us() - started_us) / 1e6;
    const cy::net::LockstepMatch& host = *battle.net().peer(0).match;
    const cy::net::LockstepMatch& client = *battle.net().peer(1).match;
    bool same = battle.net().all_reached(kTicks);
    u64 orders = 0;
    for (u32 index = 0; index < spec.peers; ++index) {
        same = same && battle.peer(index).digest() == battle.peer(0).digest();
        orders += battle.peer(index).orders();
    }
    const double tick_ms = 1000.0 / static_cast<double>(host.settings().tick_rate);
    std::printf("%u,%u,%u,%llu,%.2f,%u,%u,%.1f,%.1f,%.0f,%.0f,%llu,%llu,%d\n", spec.peers,
                2U * spec.latency_ms, conditions.loss_percent,
                static_cast<unsigned long long>(kTicks), seconds,
                host.counters().longest_block_ms, host.input_delay(),
                client.mean_command_latency_ticks() * tick_ms,
                static_cast<double>(client.worst_command_latency_ticks()) * tick_ms,
                static_cast<double>(host.bytes_in() + host.bytes_out()) / seconds,
                static_cast<double>(client.bytes_in() + client.bytes_out()) / seconds,
                static_cast<unsigned long long>(orders),
                static_cast<unsigned long long>(host.frontier()), same ? 1 : 0);
    return same;
}

}  // namespace

int main() {
    std::printf(
        "peers,round_trip_ms,loss_percent,ticks,seconds,longest_block_ms,input_delay_ticks,"
        "latency_mean_ms,latency_worst_ms,host_bytes_per_s,client_bytes_per_s,orders,"
        "frames_closed,in_step\n");
    bool all = true;
    for (const u32 peers : {2U, 4U}) {
        for (const u32 latency : {25U, 75U, 125U}) {
            all = run(Run{peers, latency}) && all;
        }
    }
    return all ? 0 : 1;
}
