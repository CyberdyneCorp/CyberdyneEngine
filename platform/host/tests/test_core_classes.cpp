// SPDX-License-Identifier: MIT
// unit.core_classes — the kernel's processor lists, and which cores are the fast ones, over
// machines written out by hand.

#include <cy/core/platform/core_classes.h>
#include <cy/test/test.h>

#include <string>
#include <string_view>

using cy::choose_fast_cores;
using cy::CoreChoice;
using cy::CoreFacts;
using cy::CoreRanking;
using cy::CoreVerdict;
using cy::CpuSet;
using cy::u32;

namespace {

[[nodiscard]] CpuSet cpus(std::string_view list) {
    CpuSet set;
    CY_CHECK(cy::parse_cpu_list(list, set));
    return set;
}

[[nodiscard]] std::string text_of(const CpuSet& set) {
    char buffer[256];
    const cy::usize length = cy::format_cpu_list(set, buffer, sizeof(buffer));
    return {buffer, length};
}

/// A machine built a run of processors at a time.
struct Machine {
    CoreFacts facts;
    u32 next = 0;
    u32 cores = 0;

    explicit Machine(CoreRanking ranking) { facts.ranking = ranking; }

    /// `count` cores of `threads` hardware threads each.
    Machine& add(u32 count, u32 threads, u32 rank) {
        for (u32 core = 0; core < count; ++core, ++cores) {
            for (u32 thread = 0; thread < threads; ++thread, ++next) {
                facts.present.add(next);
                facts.allowed.add(next);
                facts.rank[next] = rank;
                facts.core[next] = cores;
            }
        }
        return *this;
    }

    [[nodiscard]] CoreChoice choose() const { return choose_fast_cores(facts); }
};

void check_fast(const Machine& machine, std::string_view list) {
    const CoreChoice choice = machine.choose();
    CY_CHECK(choice.verdict == CoreVerdict::Fast);
    CY_CHECK_EQ(text_of(choice.fast), std::string(list));
}

void check_nothing(const Machine& machine, CoreVerdict why) {
    const CoreChoice choice = machine.choose();
    CY_CHECK(choice.verdict == why);
    CY_CHECK(choice.fast.empty());
}

/// An i9-12900K: eight fast cores of two threads, eight slow ones of one.
[[nodiscard]] Machine hybrid() {
    return Machine(CoreRanking::Class).add(8, 2, 1).add(8, 1, 0);
}

}  // namespace

CY_TEST_CASE("the kernel's lists are read and written") {
    for (const char* list : {"0", "0-15", "0-3,8,10-11", "63-64", "1023"}) {
        CY_CHECK_EQ(text_of(cpus(list)), std::string(list));
    }
    CY_CHECK_EQ(text_of(cpus("0-15\n")), std::string("0-15"));
    CY_CHECK_EQ(text_of(cpus("2,0,1")), std::string("0-2"));
    CY_CHECK(cpus("").empty());
    CY_CHECK(cpus("\n").empty());
    CY_CHECK_EQ(cpus("0-191").count(), 192U);
}

CY_TEST_CASE("what is not a list is refused, and changes nothing") {
    for (const char* list :
         {"x", "1-", "-1", "3-1", "1,", ",1", "1,,2", "0-1024", "1024", "1 2", "0x1", "1-2-3"}) {
        CpuSet set;
        set.add(7);
        CY_CHECK_FALSE(cy::parse_cpu_list(list, set));
        CY_CHECK_EQ(text_of(set), std::string("7"));
    }
}

CY_TEST_CASE("a list that does not fit is cut after a whole range") {
    char small[6];
    CY_CHECK_EQ(cy::format_cpu_list(cpus("0-1,4-5,9"), small, sizeof(small)), cy::usize{3});
    CY_CHECK_EQ(std::string(small), std::string("0-1"));
    CY_CHECK_EQ(cy::format_cpu_list(cpus("0"), small, 0), cy::usize{0});
}

CY_TEST_CASE("a hybrid Intel processor's fast cores are the ones the kernel names") {
    check_fast(hybrid(), "0-15");
}

CY_TEST_CASE("without names a wide gap in frequency tells the kinds apart") {
    // The same processor by its frequencies: two favoured cores, six more, and the slow ones.
    check_fast(
        Machine(CoreRanking::Speed).add(6, 2, 5'100'000).add(2, 2, 5'200'000).add(8, 1, 3'900'000),
        "0-15");
}

CY_TEST_CASE("a phone's prime core is not left alone") {
    // Little, middle and prime, in the order such a phone numbers them.
    check_fast(Machine(CoreRanking::Speed).add(4, 1, 300).add(3, 1, 760).add(1, 1, 1024), "4-7");
    // The widest gap is above the prime core: the next kind comes in with it.
    check_fast(Machine(CoreRanking::Speed).add(4, 1, 500).add(3, 1, 640).add(1, 1, 1024), "4-7");
    check_fast(Machine(CoreRanking::Speed).add(4, 1, 446).add(4, 1, 1024), "4-7");
}

CY_TEST_CASE("Windows' three classes keep the highest") {
    check_fast(Machine(CoreRanking::Class).add(6, 2, 2).add(8, 1, 1).add(2, 1, 0), "0-11");
}

CY_TEST_CASE("one kind of core changes nothing") {
    check_nothing(Machine(CoreRanking::Class).add(8, 2, 0), CoreVerdict::OneKind);
    check_nothing(Machine(CoreRanking::Speed).add(16, 1, 1024), CoreVerdict::OneKind);
    // Two chiplets of one kind, 5.7 and 5.25 GHz, and one processor alone.
    check_nothing(Machine(CoreRanking::Speed).add(8, 2, 5'250'000).add(8, 2, 5'700'000),
                  CoreVerdict::OneKind);
    check_nothing(Machine(CoreRanking::Speed).add(1, 1, 1024), CoreVerdict::OneKind);
}

CY_TEST_CASE("one fast core is not enough, however many threads it has") {
    check_nothing(Machine(CoreRanking::Class).add(1, 2, 1).add(4, 1, 0), CoreVerdict::TooFew);
    check_nothing(Machine(CoreRanking::Speed).add(1, 1, 1024).add(3, 1, 400), CoreVerdict::TooFew);
    check_fast(Machine(CoreRanking::Class).add(2, 1, 1).add(4, 1, 0), "0-1");
}

CY_TEST_CASE("a machine that does not say is left alone") {
    check_nothing(Machine(CoreRanking::Unknown).add(8, 1, 0), CoreVerdict::Unknown);
    check_nothing(Machine(CoreRanking::Speed).add(4, 1, 1024).add(4, 1, 0), CoreVerdict::Unknown);
    check_nothing(Machine(CoreRanking::Class), CoreVerdict::Unknown);
    Machine blind = hybrid();
    blind.facts.present = {};
    check_nothing(blind, CoreVerdict::Unknown);
}

CY_TEST_CASE("a process that was given less than the machine is left alone") {
    // One slow core, the fast ones, half of them, and all but one.
    for (const char* list : {"16", "0-15", "0-7", "0-22"}) {
        Machine held = hybrid();
        held.facts.allowed = cpus(list);
        check_nothing(held, CoreVerdict::Restricted);
    }
    Machine quota = hybrid();
    quota.facts.limited = true;
    check_nothing(quota, CoreVerdict::Restricted);
}

CY_TEST_CASE("more than sixty-four processors, and as many as there can be") {
    check_fast(Machine(CoreRanking::Class).add(48, 2, 1).add(64, 1, 0), "0-95");
    check_fast(Machine(CoreRanking::Speed).add(64, 1, 400).add(64, 1, 1000), "64-127");
    check_fast(Machine(CoreRanking::Class).add(256, 2, 1).add(512, 1, 0), "0-511");
}
