// SPDX-License-Identifier: MIT
// integration.thread_placement — what Linux says of a machine, read from files written here.

#include <cy/test/test.h>
#include <linux_facts.h>

#include <filesystem>
#include <fstream>
#include <string>

namespace fs = std::filesystem;

using cy::choose_fast_cores;
using cy::CoreFacts;
using cy::CoreRanking;
using cy::CoreVerdict;
using cy::u32;

namespace {

/// A directory of small files, gone when the case ends.
class Files {
public:
    explicit Files(const char* name) : root_(fs::path(CY_TEST_SCRATCH) / "facts" / name) {
        fs::remove_all(root_);
        fs::create_directories(root_);
    }
    ~Files() {
        std::error_code code;
        fs::remove_all(root_, code);
    }
    Files(const Files&) = delete;
    Files& operator=(const Files&) = delete;

    void write(const std::string& path, const std::string& text) const {
        fs::create_directories((root_ / path).parent_path());
        std::ofstream(root_ / path) << text;
    }
    void cpu(u32 number, const std::string& file, const std::string& text) const {
        write("devices/system/cpu/cpu" + std::to_string(number) + "/" + file, text);
    }
    [[nodiscard]] std::string path(const char* file = "") const { return (root_ / file).string(); }

    /// Read with the process allowed everywhere.
    [[nodiscard]] CoreFacts read() const {
        CoreFacts facts;
        cy::cores::read_machine(path().c_str(), facts);
        facts.allowed = facts.present;
        return facts;
    }

private:
    fs::path root_;
};

[[nodiscard]] std::string fast_of(const CoreFacts& facts) {
    char buffer[128];
    (void)cy::format_cpu_list(choose_fast_cores(facts).fast, buffer, sizeof(buffer));
    return buffer;
}

}  // namespace

CY_TEST_CASE("the kernel's performance cores are taken first") {
    const Files sys("hybrid");
    sys.write("devices/system/cpu/online", "0-5\n");
    sys.write("devices/cpu_core/cpus", "0-3\n");
    sys.write("devices/cpu_atom/cpus", "4-5\n");
    for (u32 cpu = 0; cpu < 6; ++cpu) {
        // Frequencies that would say otherwise.
        sys.cpu(cpu, "cpufreq/cpuinfo_max_freq", cpu < 2 ? "5200000\n" : "3900000\n");
        const char* const siblings[] = {"0-1\n", "0-1\n", "2-3\n", "2-3\n", "4\n", "5\n"};
        sys.cpu(cpu, "topology/thread_siblings_list", siblings[cpu]);
    }
    const CoreFacts facts = sys.read();
    CY_CHECK(facts.ranking == CoreRanking::Class);
    CY_CHECK_EQ(facts.core[1], 0U);
    CY_CHECK_EQ(facts.core[3], 2U);
    CY_CHECK_EQ(fast_of(facts), std::string("0-3"));
}

CY_TEST_CASE("capacities, and then frequencies, where it names none") {
    const Files sys("arm");
    sys.write("devices/system/cpu/online", "0-3\n");
    for (u32 cpu = 0; cpu < 4; ++cpu) {
        sys.cpu(cpu, "cpufreq/cpuinfo_max_freq", cpu < 2 ? "1800000\n" : "2600000\n");
    }
    CY_CHECK_EQ(fast_of(sys.read()), std::string("2-3"));
    for (u32 cpu = 0; cpu < 4; ++cpu) {
        sys.cpu(cpu, "cpu_capacity", cpu < 2 ? "1024\n" : "446\n");
    }
    CY_CHECK_EQ(fast_of(sys.read()), std::string("0-1"));
    // One capacity is missing: the frequencies answer for all of them.
    fs::remove(sys.path("devices/system/cpu/cpu3/cpu_capacity"));
    CY_CHECK_EQ(fast_of(sys.read()), std::string("2-3"));
}

CY_TEST_CASE("missing files are a machine that does not say") {
    const Files sys("bare");
    CY_CHECK(choose_fast_cores(sys.read()).verdict == CoreVerdict::Unknown);
    sys.write("devices/system/cpu/online", "0-3\n");
    CY_CHECK(choose_fast_cores(sys.read()).verdict == CoreVerdict::Unknown);
    sys.cpu(0, "cpu_capacity", "1024\n");
    CY_CHECK(choose_fast_cores(sys.read()).verdict == CoreVerdict::Unknown);
    sys.write("devices/system/cpu/online", "nonsense\n");
    CY_CHECK(choose_fast_cores(sys.read()).verdict == CoreVerdict::Unknown);
}

CY_TEST_CASE("a processor quota is found, in the group or above it") {
    const Files groups("groups");
    const auto quota = [&groups](const char* membership) {
        groups.write("membership", membership);
        return cy::cores::has_quota(groups.path("membership").c_str(), groups.path().c_str());
    };
    const char* const mine = "0::/user.slice/game.scope\n";
    CY_CHECK_FALSE(cy::cores::has_quota(groups.path("none").c_str(), groups.path().c_str()));
    CY_CHECK_FALSE(quota(mine));
    groups.write("user.slice/game.scope/cpu.max", "max 100000\n");
    groups.write("user.slice/cpu.max", "max 100000\n");
    CY_CHECK_FALSE(quota(mine));
    groups.write("user.slice/cpu.max", "200000 100000\n");
    CY_CHECK(quota(mine));
    // A container sees its own group as the root of the hierarchy.
    CY_CHECK_FALSE(quota("0::/\n"));
    groups.write("cpu.max", "400000 100000\n");
    CY_CHECK(quota("0::/\n"));
}

CY_TEST_CASE("a version 1 quota is found under the processor's controller") {
    const Files groups("groups1");
    groups.write("membership", "7:memory:/box\n4:cpu,cpuacct:/box\n");
    groups.write("cpu/box/cpu.cfs_quota_us", "-1\n");
    const auto quota = [&groups] {
        return cy::cores::has_quota(groups.path("membership").c_str(), groups.path().c_str());
    };
    CY_CHECK_FALSE(quota());
    groups.write("cpu/box/cpu.cfs_quota_us", "150000\n");
    CY_CHECK(quota());
    groups.write("membership", "7:memory:/box\n3:cpuset:/box\n");
    CY_CHECK_FALSE(quota());
}
