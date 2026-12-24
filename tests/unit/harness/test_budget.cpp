// The budget guard's own instrument, and the regression for task 1.1.
//
// The guard is the one thing the wrapper adds to doctest, and through M2 it measured the wrong
// quantity: wall clock, which is a property of the machine as much as of the test. `four-profiles`
// — an exit criterion of two milestones and a permanent gate — failed about one Debug run in thirty
// because of it. The first case below is that flake, reduced to something deterministic: it fails
// under a wall-clock budget and passes under a CPU one, so the fix cannot be undone silently.

#include <cy/test/quiet_host.h>
#include <cy/test/test.h>

#include <bit>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>

#if defined(__linux__)
#    include <unistd.h>
#endif

CY_TEST_CASE("harness: the budget is CPU time, so a descheduled case is not a failing case") {
    // Two milliseconds of sleep: twice the unit budget in wall clock, and no CPU at all. That is
    // exactly the shape of the flake — a case doing a fifth of a millisecond of work stretched to
    // 4.1 ms of wall clock by twenty-four spinning threads beside it — with the machine's load
    // replaced by something a test can rely on.
    //
    // THE ASSERTION IS THAT THIS CASE PASSES. The budget guard reports as an ordinary check failure
    // at this file and line, so a guard measuring wall clock fails the case and a guard measuring
    // CPU time does not; there is nothing further to write. The elapsed check below only guards the
    // premise, so that a platform whose sleep returns immediately reports that rather than passing
    // vacuously.
    //
    // It is also the one sanctioned sleep in the unit suite. `testing-and-quality` puts sleeping in
    // tests/integration/ or above, and the exemption is narrow: this is the harness measuring its
    // own instrument, and two milliseconds is fifty times below the stall ceiling that would
    // otherwise catch it.
    const unsigned long long cpu_before = cy::test::thread_cpu_ns();
    const auto started = std::chrono::steady_clock::now();
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    const auto elapsed = std::chrono::steady_clock::now() - started;
    const unsigned long long cpu_spent = cy::test::thread_cpu_ns() - cpu_before;

    CY_CHECK_GE(std::chrono::duration_cast<std::chrono::microseconds>(elapsed).count(), 1500);
    // The same clock, as the timing tests outside the harness read it.
    // `integration.world_traversal` carried its own copy that was a wall clock on Windows, and a
    // paused runner failed it.
    CY_CHECK_LT(cpu_spent, 1'000'000ULL);
}

CY_TEST_CASE("harness: the instrument says which clock it is") {
    // Not an assertion that the clock is a CPU clock — that is a platform's answer, not a test's.
    // What is asserted is that the harness states it, because the stall ceiling is applied only
    // where the budget is CPU time and a test that assumed otherwise would be asserting nothing.
    // Every platform this project builds on now has a per-thread CPU clock: Linux and macOS via
    // CLOCK_THREAD_CPUTIME_ID, Windows via QueryThreadCycleTime with a TSC calibration.
    CY_CHECK(cy::test::budget_measures_cpu_time());
}

CY_TEST_CASE("harness: the budget is calibrated against the machine it is running on") {
    // REGRESSION, M8.a's gate, and the general form of a failure that has been recurring since M4.
    //
    // `CY_TEST_BUDGET_NS` is written as a duration, and a duration is not a property of a test — it
    // is a property of the test AND the machine AND the optimiser AND whatever else is running. Two
    // gates measured that from opposite ends. M7's found the same suite taking 1.05 ms alone and
    // 0.20 ms beside four spinners, because this governor idles at 800 MHz and an IDLE machine is
    // therefore the harness's worst case. M8.a's found sixteen unit cases failing in the Debug
    // configuration in directories with no modifications at all, and five of the seven offending
    // suites passing standalone and failing only inside a 57-suite run.
    //
    // So the budget is scaled by a reference workload measured in this process. What this case
    // asserts is the property that makes that safe rather than merely convenient: THE SCALE NEVER
    // TIGHTENS THE BUDGET. A machine faster than the reference does not earn a stricter budget than
    // the suite was written against, because a check that gets stricter on good hardware is a check
    // that starts failing for reasons nobody introduced.
    if (std::getenv("CY_TEST_BUDGET_SCALE") != nullptr) {
        return;  // an explicit override owns the scale outright, including values below one
    }
    CY_CHECK_GE(cy::test::budget_scale(), 1.0);
}

CY_TEST_CASE("harness: the budget scale is whatever the environment asked for, zero included") {
    // `CY_TEST_BUDGET_SCALE=0` switches the check off. It is a documented value — `just
    // test-sanitize` used to export it — so the harness's own suite must not assert it away: a test
    // that requires a positive scale is a test that fails under the one setting that says "do not
    // measure me", which is how `just test-sanitize --tests .` became unusable at M2. That is task
    // 1.5's half of this file.
    const double scale = cy::test::budget_scale();
    CY_CHECK_GE(scale, 0.0);

    const char* requested = std::getenv("CY_TEST_BUDGET_SCALE");
    if (requested == nullptr || *requested == '\0') {
        // Nothing asked, so the default applies: relaxed under a sanitizer, one otherwise. Both are
        // positive, which is the property that matters — the check is live unless it was switched
        // off deliberately.
        CY_CHECK_GT(scale, 0.0);
        return;
    }
    const double parsed = std::strtod(requested, nullptr);
    if (parsed >= 0.0) {
        CY_CHECK_EQ(scale, doctest::Approx(parsed));
    }
}

CY_TEST_CASE("harness: an over-budget case is run again only when that cannot hide a failure") {
    // The rule `BudgetGuard::remeasure` applies before it runs a case a second time, as arithmetic.
    // `integration.harness` runs the real guard over the probes that need a slow case.
    constexpr unsigned long long kMillisecond = 1'000'000ULL;
    constexpr unsigned long long kPlenty = 20'000ULL * kMillisecond;
    CY_CHECK(cy::test::may_remeasure(3 * kMillisecond, 0, false, kPlenty));
    // A case that failed a check has failed, whatever it cost.
    CY_CHECK_FALSE(cy::test::may_remeasure(3 * kMillisecond, 1, false, kPlenty));
    // doctest re-enters a case to walk its subcases, and a run it did not start breaks that walk.
    CY_CHECK_FALSE(cy::test::may_remeasure(3 * kMillisecond, 0, true, kPlenty));
    // The process's allowance must pay for one more run of this one.
    CY_CHECK(cy::test::may_remeasure(3 * kMillisecond, 0, false, 3 * kMillisecond));
    CY_CHECK_FALSE(cy::test::may_remeasure(3 * kMillisecond, 0, false, (3 * kMillisecond) - 1));
    CY_CHECK_FALSE(cy::test::may_remeasure(1, 0, false, 0));
}

CY_TEST_CASE(
    "harness: an overrun is believed after four more runs, or what the environment asked") {
    const char* requested = std::getenv("CY_TEST_BUDGET_REPEATS");
    if (requested == nullptr || *requested == '\0') {
        CY_CHECK_EQ(cy::test::budget_repeats(), 4U);
        return;
    }
    CY_CHECK_LE(cy::test::budget_repeats(), 100U);
}

CY_TEST_CASE("harness: the suite's budget is the one the taxonomy gives its kind") {
    // A unit suite, so one millisecond. This restates tests/CMakeLists.txt on purpose: the budget
    // reaches the binary as a compiled-in definition, and a suite declared outside cy_add_test()
    // would silently get the header's default instead.
    CY_CHECK_EQ(CY_TEST_BUDGET_NS, 1000000ULL);
    CY_CHECK_GT(cy::test::kStallMultiplier, 1ULL);
}

// --- M9 TASK 7.5b: the stall ceiling, and the clock that tells waiting from preemption -----------

CY_TEST_CASE("harness: the instrument says whether it can tell contention from blocking") {
    // The same shape as the case above about the CPU clock, and for the same reason: the stall
    // ceiling subtracts contention only where contention is measurable, so a test asserting about
    // that subtraction has to assert that the instrument exists first.
#if defined(__linux__)
    CY_CHECK(cy::test::budget_measures_contention());
    // Cumulative and monotonic: the guard takes a difference across the case, and a clock that ran
    // backwards would excuse a stall that never happened.
    const unsigned long long first = cy::test::contended_ns();
    const unsigned long long second = cy::test::contended_ns();
    CY_CHECK_GE(second, first);
#else
    CY_CHECK_FALSE(cy::test::budget_measures_contention());
    CY_CHECK_EQ(cy::test::contended_ns(), 0ULL);
#endif
}

CY_TEST_CASE("harness: a case that BLOCKS accumulates no contention, so a sleep is still a stall") {
    // THE NEGATIVE CONTROL FOR THE EXCUSE, and the reason the subtraction is sound rather than
    // convenient. If sleeping accumulated runqueue wait, the guard would subtract a sleep's own
    // duration and the stall ceiling would stop catching the thing it exists to catch.
    //
    // Two milliseconds of sleep: the file's sanctioned exemption, for the same reason as the first
    // case. What is asserted is that the WAIT clock barely moves across it while the wall clock
    // moves by the whole sleep — so wall-minus-contention is still about the sleep's length, and a
    // case that sleeps past its ceiling still fails.
    const unsigned long long contended_before = cy::test::contended_ns();
    const auto started = std::chrono::steady_clock::now();
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    const auto elapsed = std::chrono::steady_clock::now() - started;
    const unsigned long long contended = cy::test::contended_ns() - contended_before;

    const auto slept_ns =
        static_cast<unsigned long long>(std::chrono::nanoseconds(elapsed).count());
    CY_CHECK_GE(slept_ns, 1'500'000ULL);
    if (cy::test::budget_measures_contention()) {
        // A tenth of the sleep is generous: what is being ruled out is contention accounting for
        // the sleep, which would be all of it. On an idle machine this difference is zero.
        CY_CHECK_LT(contended, slept_ns / 10);
    }
}

CY_TEST_CASE("harness: the stall verdict separates a busy machine from a waiting case") {
    using cy::test::stall_verdict;
    using cy::test::StallVerdict;

    constexpr unsigned long long kCeiling = 100'000'000ULL;  // 100 ms: a unit budget times 100

    // Inside the ceiling: nothing to decide, whatever the contention was.
    CY_CHECK(stall_verdict(kCeiling - 1, 0, kCeiling) == StallVerdict::Fine);
    CY_CHECK(stall_verdict(kCeiling, kCeiling, kCeiling) == StallVerdict::Fine);
    // No ceiling — a budget of zero switches the check off — is not a stall.
    CY_CHECK(stall_verdict(10 * kCeiling, 0, 0) == StallVerdict::Fine);

    // THE FLAKE: 150 ms of wall clock of which 130 ms was spent wanting a core. Twenty milliseconds
    // is the case's own, which is inside the ceiling, so the machine was slow and the case was not.
    CY_CHECK(stall_verdict(150'000'000ULL, 130'000'000ULL, kCeiling) == StallVerdict::Contended);

    // THE DEFECT THE CEILING EXISTS FOR: 150 ms of wall clock and no contention at all, which is
    // what a sleep, a blocking read or a join looks like. Still a stall.
    CY_CHECK(stall_verdict(150'000'000ULL, 0, kCeiling) == StallVerdict::Stalled);
    // And contention that does not account for the excess does not excuse it either.
    CY_CHECK(stall_verdict(300'000'000ULL, 100'000'000ULL, kCeiling) == StallVerdict::Stalled);

    // A clock that ran backwards, or a contention figure larger than the window, saturates at zero
    // rather than wrapping to something enormous.
    CY_CHECK(stall_verdict(150'000'000ULL, 400'000'000ULL, kCeiling) == StallVerdict::Contended);
}

// --- M11.c's fourth close: the fourth clock, time the case was blocked by the HOST ---------------

namespace {
// A global with nothing after it that belongs to it. Under AddressSanitizer the byte past its end
// is the redzone ASan places after every global; elsewhere it is some other byte of the image.
unsigned char global_before_a_redzone[8] = {1, 2, 3, 4, 5, 6, 7, 8};
}  // namespace

CY_TEST_CASE("harness: the image warm-up may read a global's redzone without tripping ASan") {
    // The warm-up reads the first byte of each page, and which byte that is depends on where the
    // linker happened to put things. In `unit.jobs` under ASan it was the byte after a string
    // literal that ended on a page boundary, and every case in the binary aborted before doctest
    // started (CI run 37076205289). Here that byte is chosen rather than happened upon, so an
    // instrumented walk fails this case under ASan on every layout.
    const auto end = std::bit_cast<std::uintptr_t>(&global_before_a_redzone[0]) +
                     sizeof(global_before_a_redzone);
    CY_CHECK_EQ(cy::test::touch_pages(end, 1, 4096), std::size_t{1});
    CY_CHECK_EQ(global_before_a_redzone[0], 1);
}

CY_TEST_CASE("harness: a thread's state is read after the LAST parenthesis of its stat line") {
    using cy::test::thread_state_from_stat;
    const auto state = [](const char* text) {
        return thread_state_from_stat(text, text == nullptr ? 0 : std::strlen(text));
    };

    CY_CHECK_EQ(state("4182225 (cat) R 4182220 4182225"), 'R');
    CY_CHECK_EQ(state("17 (cy_test_unit_) D 1 17 17 0 -1"), 'D');
    // A thread may call itself anything in sixteen bytes. A parser that stopped at the FIRST ')'
    // would read this sleeping thread as blocked on the disk and excuse its sleep.
    CY_CHECK_EQ(state("17 (x) D (y) S 1 17"), 'S');
    CY_CHECK_EQ(state("17 (a b)) R 1"), 'R');
    // Not a stat line, or cut short: no state rather than a guess.
    CY_CHECK_EQ(state(""), '\0');
    CY_CHECK_EQ(state("no parenthesis here"), '\0');
    CY_CHECK_EQ(state("17 (cut)"), '\0');
    CY_CHECK_EQ(state("17 (cut) "), '\0');
    CY_CHECK_EQ(state(nullptr), '\0');
}

CY_TEST_CASE("harness: the instrument says whether it can see the case blocked by the host") {
#if defined(__linux__)
    CY_CHECK(cy::test::budget_measures_host_blocking());
    // Cumulative and monotonic across the case, for the same reason as the runqueue clock.
    const unsigned long long first = cy::test::blocked_on_host_ns();
    const unsigned long long second = cy::test::blocked_on_host_ns();
    CY_CHECK_GE(second, first);
#else
    CY_CHECK_FALSE(cy::test::budget_measures_host_blocking());
    CY_CHECK_EQ(cy::test::blocked_on_host_ns(), 0ULL);
#endif
}

CY_TEST_CASE(
    "harness: a case that SLEEPS is not blocked by the host, so a sleep is still a stall") {
    // THE NEGATIVE CONTROL FOR THE FOURTH CLOCK. A sleep, a futex, a join and a pipe read are
    // interruptible sleeps; only a wait for the disk, a page fault or a kernel lock is not. The
    // clock is a diagnostic in the stall message and never an excuse, and a diagnostic that
    // reported a sleep as an uninterruptible wait would send a reader looking at the disk for a
    // stall that is a sleep. Two milliseconds, the file's sanctioned exemption, which is two
    // samples at the unit tier's interval — enough for a clock that counted sleeping to count it.
    const unsigned long long blocked_before = cy::test::blocked_on_host_ns();
    const auto started = std::chrono::steady_clock::now();
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    const auto elapsed = std::chrono::steady_clock::now() - started;
    const unsigned long long blocked = cy::test::blocked_on_host_ns() - blocked_before;

    const auto slept_ns =
        static_cast<unsigned long long>(std::chrono::nanoseconds(elapsed).count());
    CY_CHECK_GE(slept_ns, 1'500'000ULL);
    CY_CHECK_LT(blocked, slept_ns / 10);
}

// --- M11.c's fifth to seventh closes: that clock is a diagnostic, never an excuse ---------------

CY_TEST_CASE("harness: the stall verdict reads runqueue wait and nothing else") {
    using cy::test::stall_verdict;
    using cy::test::StallVerdict;

    // THE REGRESSION FOR THE OWNER'S DECISION. Three allowances in a row excused an uninterruptible
    // wait as the host's I/O, and three gates refuted them with a case that made the wait itself:
    // its own vfork (300 ms excused), its own threads reading the disk (212 ms), its helpers
    // double-forked past the census (208 ms). The verdict is a function of wall clock, runqueue
    // wait and the ceiling, and the fourth clock is not among its inputs: the fourth close's case
    // — 655 ms of wall clock, no runqueue wait, 600 ms uninterruptible behind a build — is a stall,
    // and the ledger criterion that runs it says on what host that verdict is trusted.
    constexpr unsigned long long kMs = 1'000'000ULL;
    constexpr unsigned long long kCeiling = 234'900'000ULL;
    CY_CHECK(stall_verdict(655 * kMs, 0, kCeiling) == StallVerdict::Stalled);
    // The same wall clock spent WAITING FOR A CORE is the busy machine's, and is reported instead.
    CY_CHECK(stall_verdict(655 * kMs, 500 * kMs, kCeiling) == StallVerdict::Contended);
    // And the three probes, at the gate's own ceilings: no input the verdict takes excuses them.
    CY_CHECK(stall_verdict(300 * kMs, 0, 25 * kMs) == StallVerdict::Stalled);
    CY_CHECK(stall_verdict(300 * kMs, 0, 100 * kMs) == StallVerdict::Stalled);
}

// --- M11.c's ninth close, option B: the stall ceiling fails a case only inside cy_quiet_host ---

CY_TEST_CASE("harness: a quiet-host marker that is absent or malformed is not trusted") {
    using cy::test::judge_quiet_host_marker;
    using cy::test::QuietHostMarker;
    CY_CHECK(judge_quiet_host_marker(nullptr).verdict == QuietHostMarker::Absent);
    CY_CHECK(judge_quiet_host_marker("").verdict == QuietHostMarker::Absent);
#if defined(__linux__)
    for (const char* text : {"yes", "1", "12:", ":12", "0:5", "-4:5", "12:x", "12:5 ", "12:-5"}) {
        const bool malformed = judge_quiet_host_marker(text).verdict == QuietHostMarker::Malformed;
        if (!malformed) {
            CY_TEST_FAIL_CHECK("a malformed marker was not refused as malformed: " << text);
        }
    }
#endif
}

CY_TEST_CASE("harness: a quiet-host marker exported by hand is not trusted") {
    using cy::test::judge_quiet_host_marker;
    using cy::test::process_start_ticks;
    using cy::test::QuietHostMarker;
#if defined(__linux__)
    // A stray export: every way a marker can name a process that is not the wrapper this run
    // descends from. Each is refused, and the reason says which rule refused it.
    const long self = static_cast<long>(::getpid());
    const long parent = static_cast<long>(::getppid());
    const std::string own = std::to_string(self) + ":" + std::to_string(process_start_ticks(self));
    // This process is live and not its own ancestor.
    CY_CHECK(judge_quiet_host_marker(own.c_str()).verdict == QuietHostMarker::NotAnAncestor);
    // A pid above any kernel's pid_max (2^22) is dead: a wrapper that has exited.
    CY_CHECK(judge_quiet_host_marker("2147483647:1").verdict == QuietHostMarker::NotAnAncestor);
    // The parent IS an ancestor, but a start time one tick off is a reused pid.
    const std::string reused =
        std::to_string(parent) + ":" + std::to_string(process_start_ticks(parent) + 1);
    CY_CHECK(judge_quiet_host_marker(reused.c_str()).verdict == QuietHostMarker::Restarted);
    // The parent with its real start time is the right ancestor in every respect but one — ctest
    // or a shell, not the wrapper — unless this binary was started by the wrapper directly.
    const std::string real =
        std::to_string(parent) + ":" + std::to_string(process_start_ticks(parent));
    const cy::test::QuietHostJudgement judged = judge_quiet_host_marker(real.c_str());
    CY_TEST_MESSAGE(judged.reason);
    CY_CHECK((judged.verdict == QuietHostMarker::NotTheWrapper ||
              judged.verdict == QuietHostMarker::Trusted));
    CY_CHECK_NE(process_start_ticks(self), 0ULL);
#else
    CY_CHECK(judge_quiet_host_marker("1:1").verdict == QuietHostMarker::Unsupported);
#endif
}

CY_TEST_CASE("harness: a quiet-host marker is trusted by the wrapper's identity, not its name") {
    // M11.d task 9.7. The marker names the parent with its real start time, and the check is given
    // the executable to compare that ancestor with. The file the parent runs is trusted; a file of
    // the SAME NAME elsewhere is not, because the check compares device and inode. Until 9.7 the
    // rule was the basename, and a copy of `sh` renamed `cy_quiet_host` was trusted by it
    // (`smoke.quiet_host_marker` runs that impostor end to end).
    using cy::test::judge_quiet_host_marker;
    using cy::test::process_start_ticks;
    using cy::test::QuietHostMarker;
#if defined(__linux__)
    // The identity the one-argument judgement compares with is this build's wrapper. Without it
    // no marker is trusted anywhere and the stall ceiling is never enforced, a failure the forgery
    // cases cannot see because every one of them is refused either way.
    const char* built = cy::test::built_quiet_host_wrapper();
    CY_REQUIRE(built != nullptr);
    CY_TEST_MESSAGE(built);
    const std::string wrapper(built);
    CY_CHECK(wrapper.size() > std::strlen("/cy_quiet_host"));
    CY_CHECK(wrapper.substr(wrapper.find_last_of('/') + 1) == "cy_quiet_host");

    const long parent = static_cast<long>(::getppid());
    const std::string marker =
        std::to_string(parent) + ":" + std::to_string(process_start_ticks(parent));
    const std::string link = "/proc/" + std::to_string(parent) + "/exe";
    char target[4096];
    const ::ssize_t got = ::readlink(link.c_str(), target, sizeof(target) - 1);
    CY_REQUIRE(got > 0);
    target[got > 0 ? got : 0] = '\0';
    const std::string running(target);
    const cy::test::QuietHostJudgement own =
        judge_quiet_host_marker(marker.c_str(), running.c_str());
    CY_TEST_MESSAGE(own.reason);
    CY_CHECK(own.verdict == QuietHostMarker::Trusted);

    // An empty file carrying the parent's executable's basename, in a directory of its own.
    char directory[] = "/tmp/cy-quiet-host-XXXXXX";
    CY_REQUIRE(::mkdtemp(directory) != nullptr);
    const std::string namesake =
        std::string(directory) + "/" + running.substr(running.find_last_of('/') + 1);
    std::FILE* file = std::fopen(namesake.c_str(), "w");
    CY_REQUIRE(file != nullptr);
    std::fclose(file);
    const cy::test::QuietHostJudgement forged =
        judge_quiet_host_marker(marker.c_str(), namesake.c_str());
    CY_TEST_MESSAGE(forged.reason);
    CY_CHECK(forged.verdict == QuietHostMarker::NotTheWrapper);
    CY_CHECK(judge_quiet_host_marker(marker.c_str(), nullptr).verdict ==
             QuietHostMarker::NotTheWrapper);
    (void)std::remove(namesake.c_str());
    (void)::rmdir(directory);
#else
    CY_CHECK(judge_quiet_host_marker("1:1", "cy_quiet_host").verdict ==
             QuietHostMarker::Unsupported);
#endif
}
