// SPDX-License-Identifier: MIT
// integration.first_person_online — samples/15-first-person played online by two processes.
//
// A host (`--host`) and a client (`--join`) run headless on the loopback, each with
// online_script.h's hands: the host hunts, turning onto the client as its screen draws it and
// firing when its sights are on; the client strafes across its view. Every decision is the Swift
// game's (game/Online.swift) and every move the engine's session. What is held:
//
//   the client joined and was placed   the client reports two players, itself the second
//   the host's shots landed            on the host's screen, lag compensated on the host: the
//                                      client went down at least once, a kill for the host
//   the standing replicated            the client's own report of the scores is the host's
//   prediction held                    the client predicted every step, and the host corrected
//                                      almost none of them: only those the host's rules moved
//
// The detailed bounds — the predicted player against the server at 100 and 200 ms, interpolation
// with no snap, a shot on the shooter's screen against the server's verdict, the digest across
// runs — are integration.game_backend_netplay's, under a simulated network. This suite is the
// game, its window-less self, over a real socket.

#include <cy/test/test.h>

#include <cstdio>
#include <cstdlib>
#include <string>

#if !defined(_WIN32)
#    include <unistd.h>
#endif

#include "process.h"

namespace {

[[nodiscard]] std::string line_with(const std::string& output, const std::string& marker) {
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

}  // namespace

CY_TEST_CASE("first-person online: a host and a client play a deathmatch over the loopback") {
#if defined(_WIN32)
    CY_TEST_MESSAGE("two background processes through the shell: POSIX only");
#else
    const int port = 27100 + static_cast<int>(::getpid() % 700);
    const std::string dir = CY_TEST_BINARY_DIR;
    const std::string key = dir + "/online-" + std::to_string(port) + ".key";
    const std::string host_log = dir + "/online-" + std::to_string(port) + "-host.txt";
    std::remove(key.c_str());
    const std::string binary = cy::test::smoke::quoted(CY_SAMPLE_FIRST_PERSON);
    const std::string ports = " --port " + std::to_string(port);
    // The host first, in the background, its key to a file; the client waits for the file.
    const std::string command =
        binary + " --host" + ports + " --key-file " + cy::test::smoke::quoted(key) +
        " --online-frames 1020 > " + cy::test::smoke::quoted(host_log) + " 2>&1 & " + binary +
        " --join 127.0.0.1:" + std::to_string(port) + " --key-file " +
        cy::test::smoke::quoted(key) + " --online-frames 840 2>&1; wait; cat " +
        cy::test::smoke::quoted(host_log);
    const cy::test::smoke::ProcessResult result = cy::test::smoke::run(command);
    std::fprintf(stderr, "%s\n", result.output.c_str());
    CY_REQUIRE(result.ran);

    const std::string client = line_with(result.output, "fps online   role=2");
    const std::string host = line_with(result.output, "fps online   role=1");
    CY_REQUIRE(!client.empty());
    CY_REQUIRE(!host.empty());
    // The host outlives the client, which has left by the host's report: the client's says two.
    CY_CHECK_EQ(number_after(client, "players="), 2.0);
    CY_CHECK_EQ(number_after(client, "phase="), 3.0);
    CY_CHECK_EQ(number_after(client, "local="), 2.0);
    CY_CHECK_EQ(number_after(client, "refusal="), 0.0);
    // THE CLIENT PREDICTED every step it played; the host's rules moved it only when it went
    // down, so all but a handful of predictions stood.
    const double predicted = number_after(client, "predicted=");
    CY_CHECK_GE(predicted, 300.0);
    CY_CHECK_LE(number_after(client, "corrected="), 0.05 * predicted);

    // THE HOST'S SHOTS LANDED: a kill on its own standing, and a death on the client's, as the
    // client itself reports them — replicated from the host.
    const std::string host_self =
        line_with(result.output.substr(result.output.find("fps online   role=1")),
                  "fps standing player=1 local=1");
    const std::string client_seen = line_with(result.output, "fps standing player=2 local=1");
    CY_CHECK_GE(number_after(host_self, "kills="), 1.0);
    CY_CHECK_GE(number_after(client_seen, "deaths="), 1.0);
    CY_CHECK_GE(number_after(host, "player_hits="), 4.0);
    CY_CHECK_EQ(number_after(host, "shots_refused="), 0.0);
    std::remove(key.c_str());
    std::remove(host_log.c_str());
#endif
}
