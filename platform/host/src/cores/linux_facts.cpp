// SPDX-License-Identifier: MIT
// See linux_facts.h. Files of a few bytes, read once when a game starts to play.

#include "linux_facts.h"

#include <charconv>
#include <cstdio>
#include <string>
#include <string_view>

namespace cy::cores {
namespace {

/// The file's first 4 KiB, more than any of these holds. False when it cannot be read.
[[nodiscard]] bool read_file(const std::string& path, std::string& out) noexcept {
    std::FILE* const file = std::fopen(path.c_str(), "re");
    if (file == nullptr) {
        return false;
    }
    char bytes[4096];
    const usize count = std::fread(bytes, 1, sizeof(bytes), file);
    std::fclose(file);
    out.assign(bytes, count);
    return true;
}

[[nodiscard]] bool read_number(const std::string& path, u32& out) noexcept {
    std::string text;
    return read_file(path, text) &&
           std::from_chars(text.data(), text.data() + text.size(), out).ec == std::errc{};
}

[[nodiscard]] bool read_list(const std::string& path, CpuSet& out) noexcept {
    std::string text;
    return read_file(path, text) && parse_cpu_list(text, out);
}

[[nodiscard]] std::string cpu_file(const char* sys, u32 cpu, const char* name) {
    return std::string(sys) + "/devices/system/cpu/cpu" + std::to_string(cpu) + "/" + name;
}

/// Every present processor's `name` into `rank`; false when one has none.
[[nodiscard]] bool rank_by(const char* sys, const char* name, CoreFacts& out) noexcept {
    for (u32 cpu = 0; cpu < kMostCpus; ++cpu) {
        if (out.present.contains(cpu) &&
            (!read_number(cpu_file(sys, cpu, name), out.rank[cpu]) || out.rank[cpu] == 0)) {
            return false;
        }
    }
    return true;
}

/// A core is named by the first of its hardware threads, and one that does not say is a core.
void read_cores(const char* sys, CoreFacts& out) noexcept {
    for (u32 cpu = 0; cpu < kMostCpus; ++cpu) {
        if (out.present.contains(cpu) &&
            !read_number(cpu_file(sys, cpu, "topology/thread_siblings_list"), out.core[cpu])) {
            out.core[cpu] = cpu;
        }
    }
}

/// "max 100000" is no quota, "200000 100000" is two processors' worth.
[[nodiscard]] bool quota_in(const std::string& path) noexcept {
    std::string text;
    return read_file(path, text) && !text.starts_with("max") && !text.starts_with("-1");
}

/// `file` in `group` or in any group above it.
[[nodiscard]] bool quota_above(const std::string& mount, std::string_view group,
                               const char* file) noexcept {
    for (;;) {
        while (!group.empty() && group.back() == '/') {
            group.remove_suffix(1);
        }
        if (quota_in(mount + std::string(group) + "/" + file)) {
            return true;
        }
        if (group.empty()) {
            return false;
        }
        group = group.substr(0, group.rfind('/') == std::string_view::npos ? 0 : group.rfind('/'));
    }
}

/// Whether a version 1 hierarchy's controllers, "cpu,cpuacct", have the processor's among them.
[[nodiscard]] bool names_cpu(std::string_view controllers) noexcept {
    while (!controllers.empty()) {
        const usize comma = controllers.find(',');
        if (controllers.substr(0, comma) == "cpu") {
            return true;
        }
        controllers.remove_prefix(comma == std::string_view::npos ? controllers.size() : comma + 1);
    }
    return false;
}

/// One "<id>:<controllers>:<group>" line; no controllers is version 2.
[[nodiscard]] bool line_has_quota(std::string_view line, const std::string& mount) noexcept {
    const usize first = line.find(':');
    const usize second = first == std::string_view::npos ? first : line.find(':', first + 1U);
    if (second == std::string_view::npos) {
        return false;
    }
    const std::string_view controllers = line.substr(first + 1U, second - first - 1U);
    const std::string_view group = line.substr(second + 1U);
    if (controllers.empty()) {
        return quota_above(mount, group, "cpu.max");
    }
    return names_cpu(controllers) && quota_above(mount + "/cpu", group, "cpu.cfs_quota_us");
}

}  // namespace

void read_machine(const char* sys, CoreFacts& out) noexcept {
    const std::string root(sys);
    out.ranking = CoreRanking::Unknown;
    if (!read_list(root + "/devices/system/cpu/online", out.present)) {
        return;
    }
    read_cores(sys, out);
    CpuSet performance;
    if (read_list(root + "/devices/cpu_core/cpus", performance) && !performance.empty()) {
        for (u32 cpu = 0; cpu < kMostCpus; ++cpu) {
            out.rank[cpu] = performance.contains(cpu) ? 1U : 0U;
        }
        out.ranking = CoreRanking::Class;
        return;
    }
    if (rank_by(sys, "cpu_capacity", out) || rank_by(sys, "cpufreq/cpuinfo_max_freq", out)) {
        out.ranking = CoreRanking::Speed;
    }
}

bool has_quota(const char* membership, const char* mount) noexcept {
    std::string text;
    if (!read_file(membership, text)) {
        return false;
    }
    std::string_view rest(text);
    while (!rest.empty()) {
        const usize end = rest.find('\n');
        if (line_has_quota(rest.substr(0, end), mount)) {
            return true;
        }
        rest.remove_prefix(end == std::string_view::npos ? rest.size() : end + 1U);
    }
    return false;
}

}  // namespace cy::cores
