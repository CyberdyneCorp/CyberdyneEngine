// SPDX-License-Identifier: MIT
// integration.rts_api_online — the skirmish played online by two processes over the loopback.
// Issue #82, online lockstep.
//
// Two hosts run side by side as separate processes, `--play --headless`: one `--host`s a match on
// a free UDP port and writes its key and port to a file, the other `--join`s with that file. Each
// has its own written hand (play/online-*.input), pushed through SDL's queue, so every order is the
// Swift game's decision about a person's input on THAT machine — blue's on the host, red's on the
// joiner — and every order reaches the other machine only over `SecureTransport`. What the cases
// hold the two to:
//
//   in step      both end the minute in one digest, every order of both hands in both logs
//   the replay   the joiner's `--record`, replayed offline with no network and no hand, ends in
//                the match's digest
//   divergence   one point of health taken from one unit on the joiner alone is found at the next
//                hash exchange and named on both machines: that unit, `combat`, `health`, 129
//                against 130
//   a drop       a joiner that quits is dropped at once and the host plays on to its tick; under
//                `--drop-ai` the host's red opponent takes the army over and orders it

#include <cy/test/test.h>

#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>

#include "process.h"

namespace {

[[nodiscard]] std::string line_with(const std::string& output, const char* marker) {
    const std::string::size_type found = output.find(marker);
    if (found == std::string::npos) {
        return {};
    }
    const std::string::size_type end = output.find('\n', found);
    return output.substr(found, end == std::string::npos ? end : end - found);
}

[[nodiscard]] double number_after(const std::string& line, const char* key) {
    const std::string::size_type found = line.find(key);
    if (found == std::string::npos) {
        return -1e30;
    }
    return std::strtod(line.c_str() + found + std::char_traits<char>::length(key), nullptr);
}

[[nodiscard]] std::string word_after(const std::string& line, const char* key) {
    const std::string::size_type found = line.find(key);
    if (found == std::string::npos) {
        return {};
    }
    const std::string::size_type start = found + std::char_traits<char>::length(key);
    return line.substr(start, line.find_first_of(" \n", start) - start);
}

[[nodiscard]] std::string quoted(const std::string& path) {
    return "\"" + path + "\"";
}

[[nodiscard]] std::string script(const char* name) {
    return quoted(std::string(CY_RTS_API_PLAY_DIR) + "/" + name);
}

[[nodiscard]] std::string scratch(const std::string& name) {
    return std::string(CY_TEST_BINARY_DIR) + "/rts-api-online-" + name;
}

struct Match {
    cy::test::smoke::ProcessResult host;
    cy::test::smoke::ProcessResult join;
};

/// A host and a joiner, side by side, each with its own arguments after the common ones.
[[nodiscard]] Match play(const std::string& name, const std::string& host_arguments,
                         const std::string& join_arguments) {
    const std::string key = scratch(name + ".key");
    std::remove(key.c_str());
    const std::string program = quoted(CY_SAMPLE_RTS_API) + " --play --headless ";
    Match match;
    std::thread host([&] {
        match.host = cy::test::smoke::run(program + "--host --port 0 --start --key-file " +
                                          quoted(key) + " " + host_arguments);
    });
    match.join = cy::test::smoke::run(program + "--join 127.0.0.1 --ready --key-file " +
                                      quoted(key) + " " + join_arguments);
    host.join();
    return match;
}

}  // namespace

CY_TEST_CASE("rts online: a 1v1 over the loopback ends in one digest, and its record replays it") {
    const std::string record = scratch("join.cyrts");
    std::remove(record.c_str());
    const Match match =
        play("1v1", "--ticks 900 --input " + script("online-host.input"),
             "--ticks 900 --input " + script("online-join.input") + " --record " + quoted(record));
    CY_REQUIRE(match.host.ran);
    CY_REQUIRE(match.join.ran);
    CY_REQUIRE_EQ(match.host.exit_code, 0);
    CY_REQUIRE_EQ(match.join.exit_code, 0);

    const std::string host = line_with(match.host.output, "rts online   ");
    const std::string join = line_with(match.join.output, "rts online   ");
    CY_TEST_INFO(host);
    CY_TEST_INFO(join);
    CY_CHECK_EQ(word_after(host, "role="), "host");
    CY_CHECK_EQ(word_after(join, "role="), "client");
    CY_CHECK_EQ(number_after(host, "team="), 1.0);
    CY_CHECK_EQ(number_after(join, "team="), 2.0);
    CY_CHECK_EQ(number_after(host, "ticks="), 900.0);
    CY_CHECK_EQ(number_after(join, "ticks="), 900.0);
    // Each hand's orders, given on its machine, ran on both; none refused.
    CY_CHECK_GT(number_after(host, "submitted="), 0.0);
    CY_CHECK_GT(number_after(join, "submitted="), 0.0);
    CY_CHECK_EQ(number_after(host, "refused="), 0.0);
    CY_CHECK_EQ(number_after(join, "refused="), 0.0);
    CY_CHECK_EQ(number_after(host, "recorded="), number_after(join, "recorded="));
    CY_CHECK_EQ(number_after(host, "recorded="),
                number_after(host, "submitted=") + number_after(join, "submitted="));
    CY_CHECK_EQ(number_after(host, "desync="), 0.0);
    CY_CHECK_GT(number_after(host, "hashes="), 20.0);
    // A command waited the turn delay, a few ticks on the loopback.
    CY_CHECK_GT(number_after(join, "latency_mean_ms="), 40.0);
    CY_CHECK_LT(number_after(join, "latency_mean_ms="), 400.0);

    const std::string host_battle = line_with(match.host.output, "rts battle   ");
    const std::string join_battle = line_with(match.join.output, "rts battle   ");
    const std::string digest = word_after(host_battle, "digest=");
    CY_CHECK_EQ(digest.size(), 16U);
    CY_CHECK_EQ(word_after(join_battle, "digest="), digest);
    CY_CHECK_EQ(number_after(host_battle, "disagreements="), 0.0);

    // The joiner's record, replayed offline: no network, no hand, the match's digest.
    const cy::test::smoke::ProcessResult replayed = cy::test::smoke::run(
        quoted(CY_SAMPLE_RTS_API) + " --play --headless --replay " + quoted(record));
    CY_REQUIRE(replayed.ran);
    CY_REQUIRE_EQ(replayed.exit_code, 0);
    const std::string replay = line_with(replayed.output, "rts replay   ");
    CY_TEST_INFO(replay);
    CY_CHECK_EQ(number_after(replay, "match="), 1.0);
    CY_CHECK_EQ(word_after(replay, "digest="), digest);
}

CY_TEST_CASE("rts online: a point of health taken on the joiner alone is found and named") {
    const Match match = play("desync", "--ticks 400 --input " + script("online-host.input"),
                             "--ticks 400 --inject-desync 100:30");
    CY_REQUIRE_EQ(match.host.exit_code, 0);
    CY_REQUIRE_EQ(match.join.exit_code, 0);
    for (const std::string* output : {&match.host.output, &match.join.output}) {
        const std::string desync = line_with(*output, "rts desync   ");
        CY_TEST_INFO(desync);
        CY_CHECK(desync.find("slot 1 diverged from slot 0 at tick 120") != std::string::npos);
        CY_CHECK(desync.find("entity 30, combat (3).health (5): 129 against 130") !=
                 std::string::npos);
        CY_CHECK_EQ(number_after(line_with(*output, "rts online   "), "desync="), 1.0);
    }
}

CY_TEST_CASE("rts online: a joiner that quits is dropped, and under --drop-ai red plays on") {
    // Past the opponent's patience (tick 1500), so the army it took over has orders to be given.
    // The host gives no order of its own: the drop lands at whatever tick the host notices the
    // quit, so the battle after it is not the same twice, and blue's attack in online-host.input
    // could win before tick 1500 and leave the opponent nothing to order. Blue idle, red stands.
    const Match match =
        play("drop", "--ticks 1700 --drop-ai --input " + script("online-idle.input"),
             "--input " + script("online-quit.input"));
    CY_REQUIRE_EQ(match.host.exit_code, 0);
    CY_REQUIRE_EQ(match.join.exit_code, 0);
    const std::string host = line_with(match.host.output, "rts online   ");
    CY_TEST_INFO(host);
    CY_CHECK_EQ(number_after(host, "ticks="), 1700.0);
    CY_CHECK_EQ(number_after(host, "drops="), 1.0);
    CY_CHECK_EQ(word_after(line_with(match.join.output, "rts play     "), "ended="), "'script");
    // The host's opponent took red's army over and ordered it, every order for red's slot.
    const std::string skirmish = line_with(match.host.output, "rts skirmish ");
    CY_CHECK_GT(number_after(skirmish, "opponent="), 0.0);
    CY_CHECK_EQ(number_after(host, "played_for="), number_after(skirmish, "opponent="));
    CY_CHECK_EQ(number_after(host, "refused="), 0.0);
}
