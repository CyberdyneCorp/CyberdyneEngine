// SPDX-License-Identifier: MIT
// integration.thread_placement — a real main thread placed on Linux, and every other thread not.
//
// Each case runs on a thread of its own, which stands for the main one: the test's own thread keeps
// what it had. The placing cases need a hybrid processor and a process nobody restricted, and SKIP
// elsewhere, saying what the machine answered.

#include <cy/core/jobs/job_system.h>
#include <cy/platform/thread_placement.h>
#include <cy/test/test.h>

#include <pthread.h>
#include <sched.h>
#include <unistd.h>

#include <atomic>
#include <cstdio>
#include <ctime>
#include <functional>
#include <thread>

using cy::MainThreadPlacement;
using cy::PlacementOutcome;

namespace {

[[nodiscard]] cpu_set_t affinity_of(pthread_t thread) {
    cpu_set_t set;
    CPU_ZERO(&set);
    CY_CHECK_EQ(::pthread_getaffinity_np(thread, sizeof(set), &set), 0);
    return set;
}

[[nodiscard]] cpu_set_t mine() {
    return affinity_of(::pthread_self());
}

[[nodiscard]] bool same(const cpu_set_t& a, const cpu_set_t& b) {
    return CPU_EQUAL(&a, &b) != 0;
}

/// Whether this machine would place a thread now; prints why a case is skipped when it would not.
[[nodiscard]] bool placeable() {
    MainThreadPlacement cores;
    if (cores.place().outcome == PlacementOutcome::Placed) {
        return true;
    }
    char line[256];
    cy::format_placement(cores.report(), line, sizeof(line));
    std::fprintf(stderr, "SKIPPED: no fast cores to place a thread on here: %s\n", line);
    return false;
}

void on_a_main_thread(const std::function<void()>& body) {
    std::thread(body).join();
}

/// A thread with attributes of its own, as SDL's and a driver's have: it inherits.
class ForeignThread {
public:
    ForeignThread() {
        pthread_attr_t attributes;
        ::pthread_attr_init(&attributes);
        ::pthread_attr_setstacksize(&attributes, std::size_t{1} << 20U);
        CY_REQUIRE_EQ(::pthread_create(&thread_, &attributes, &wait, this), 0);
        ::pthread_attr_destroy(&attributes);
    }
    ~ForeignThread() {
        stop_ = true;
        ::pthread_join(thread_, nullptr);
    }
    ForeignThread(const ForeignThread&) = delete;
    ForeignThread& operator=(const ForeignThread&) = delete;

    [[nodiscard]] cpu_set_t affinity() const { return affinity_of(thread_); }
    void choose(const cpu_set_t& set) const {
        CY_CHECK_EQ(::pthread_setaffinity_np(thread_, sizeof(set), &set), 0);
    }

private:
    static void* wait(void* self) {
        while (!static_cast<ForeignThread*>(self)->stop_) {
            ::usleep(1000);
        }
        return nullptr;
    }

    pthread_t thread_{};
    std::atomic<bool> stop_{false};
};

[[nodiscard]] cpu_set_t fast_set(const MainThreadPlacement& cores) {
    cpu_set_t set;
    CPU_ZERO(&set);
    for (cy::u32 cpu = 0; cpu < cy::kMostCpus; ++cpu) {
        if (cores.report().fast.contains(cpu)) {
            CPU_SET(cpu, &set);
        }
    }
    return set;
}

}  // namespace

CY_TEST_CASE("the main thread is placed on several fast cores, and given back what it had") {
    if (!placeable()) {
        return;
    }
    on_a_main_thread([] {
        const cpu_set_t before = mine();
        {
            MainThreadPlacement cores;
            CY_REQUIRE(cores.place().outcome == PlacementOutcome::Placed);
            const cpu_set_t placed = mine();
            CY_CHECK(same(placed, fast_set(cores)));
            CY_CHECK(CPU_COUNT(&placed) > 1);
            CY_CHECK(CPU_COUNT(&placed) < CPU_COUNT(&before));
        }
        CY_CHECK(same(mine(), before));
        // And a thread made now has it too: the defaults for new threads are what they were.
        std::thread([&before] { CY_CHECK(same(mine(), before)); }).join();
    });
}

CY_TEST_CASE("a worker started by a placed main thread has the whole machine") {
    if (!placeable()) {
        return;
    }
    on_a_main_thread([] {
        const cpu_set_t before = mine();
        MainThreadPlacement cores;
        CY_REQUIRE(cores.place().outcome == PlacementOutcome::Placed);
        cy::jobs::JobSystem jobs;
        cy::jobs::JobSystemConfig config;
        config.worker_count = 2;
        CY_REQUIRE(static_cast<bool>(jobs.start(config)));
        struct Seen {
            cpu_set_t affinity{};
            std::atomic<bool> done{false};
        } seen;
        CY_REQUIRE(static_cast<bool>(jobs.submit(
            [](const cy::jobs::TaskContext&, void* user) noexcept {
                static_cast<Seen*>(user)->affinity = mine();
                static_cast<Seen*>(user)->done = true;
            },
            &seen, "where am I")));
        // Not `wait`, which would run the job here.
        while (!seen.done) {
            ::usleep(100);
        }
        CY_CHECK(same(seen.affinity, before));
        // Nothing had to be found and freed: the worker began that way.
        cores.tick(1);
        CY_CHECK_EQ(cores.report().freed, 0U);
        jobs.shutdown();
    });
}

CY_TEST_CASE("a thread that inherited the fast cores is freed, and one that chose them is not") {
    if (!placeable()) {
        return;
    }
    on_a_main_thread([] {
        const cpu_set_t before = mine();
        const ForeignThread chose;
        MainThreadPlacement look;
        (void)look.place();
        const cpu_set_t fast = fast_set(look);
        look.release();
        chose.choose(fast);

        MainThreadPlacement cores;
        CY_REQUIRE(cores.place().outcome == PlacementOutcome::Placed);
        cores.tick(1);
        const ForeignThread inherited;
        CY_CHECK(same(inherited.affinity(), fast));
        // Within the second nothing is looked for; after it the thread is found.
        cores.tick(2);
        CY_CHECK(same(inherited.affinity(), fast));
        cores.tick(2'000'000'000);
        CY_CHECK(same(inherited.affinity(), before));
        CY_CHECK_EQ(cores.report().freed, 1U);
        CY_CHECK(same(mine(), fast));

        // One made just before the end is not left behind.
        const ForeignThread late;
        cores.release();
        CY_CHECK(same(late.affinity(), before));
        CY_CHECK(same(chose.affinity(), fast));
    });
}

CY_TEST_CASE("a main thread that has to wait for a fast core gets the whole machine for a while") {
    if (!placeable()) {
        return;
    }
    on_a_main_thread([] {
        constexpr cy::Nanoseconds kSecond = 1'000'000'000;
        const cpu_set_t before = mine();
        MainThreadPlacement cores;
        CY_REQUIRE(cores.place().outcome == PlacementOutcome::Placed);
        const cpu_set_t fast = mine();
        cores.tick(kSecond);

        // A crowd, made of one other thread: both on one core until this one has run for
        // eighty milliseconds, and so waited for about as many. The clock says a quarter second.
        cpu_set_t one;
        CPU_ZERO(&one);
        CPU_SET(::sched_getcpu(), &one);
        CY_REQUIRE_EQ(::sched_setaffinity(0, sizeof(one), &one), 0);
        std::atomic<bool> stop{false};
        std::thread other([&] {
            (void)::sched_setaffinity(0, sizeof(one), &one);
            while (!stop) {
            }
        });
        timespec used{};
        const auto spent = [&used] {
            ::clock_gettime(CLOCK_THREAD_CPUTIME_ID, &used);
            return (used.tv_sec * kSecond) + used.tv_nsec;
        };
        const cy::Nanoseconds until = spent() + 80'000'000;
        while (spent() < until) {
        }
        stop = true;
        other.join();

        cores.tick(kSecond + (kSecond / 4));
        CY_CHECK_EQ(cores.report().aside, 1U);
        CY_CHECK(same(mine(), before));
        cores.tick(5 * kSecond);
        CY_CHECK(same(mine(), before));
        cores.tick(12 * kSecond);
        CY_CHECK(same(mine(), fast));
        cores.release();
        CY_CHECK(same(mine(), before));
    });
}

CY_TEST_CASE("a restricted process stays exactly as restricted as it was") {
    on_a_main_thread([] {
        // All but one of the processors, and then one alone: `taskset` in both directions.
        cpu_set_t less = mine();
        if (CPU_COUNT(&less) < 3) {
            std::fprintf(stderr, "SKIPPED: fewer than three processors to restrict\n");
            return;
        }
        int last = 0;
        for (int cpu = 0; cpu < CPU_SETSIZE; ++cpu) {
            last = CPU_ISSET(cpu, &less) ? cpu : last;
        }
        CPU_CLR(last, &less);
        cpu_set_t one;
        CPU_ZERO(&one);
        CPU_SET(last, &one);
        for (const cpu_set_t& given : {less, one}) {
            CY_REQUIRE_EQ(::sched_setaffinity(0, sizeof(given), &given), 0);
            MainThreadPlacement cores;
            CY_CHECK(cores.place().outcome == PlacementOutcome::Restricted);
            CY_CHECK(same(mine(), given));
            cores.tick(1);
            std::thread([&given] { CY_CHECK(same(mine(), given)); }).join();
            cores.release();
            CY_CHECK(same(mine(), given));
        }
    });
}
