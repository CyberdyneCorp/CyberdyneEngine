// SPDX-License-Identifier: MIT
// The parsing and the choice declared in core_classes.h. No operating system in it.

#include <cy/core/platform/core_classes.h>

#include <algorithm>
#include <bit>
#include <charconv>
#include <cstdio>
#include <functional>

namespace cy {
namespace {

/// The number at the front of `text`, taken off it.
[[nodiscard]] bool take_cpu(std::string_view& text, u32& out) noexcept {
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), out);
    if (error != std::errc{} || out >= kMostCpus) {
        return false;
    }
    text.remove_prefix(static_cast<usize>(end - text.data()));
    return true;
}

/// "4" or "0-15", which is all of `text`.
[[nodiscard]] bool add_range(std::string_view text, CpuSet& out) noexcept {
    u32 first = 0;
    if (!take_cpu(text, first)) {
        return false;
    }
    u32 last = first;
    if (!text.empty()) {
        if (text.front() != '-') {
            return false;
        }
        text.remove_prefix(1);
        if (!take_cpu(text, last) || !text.empty() || last < first) {
            return false;
        }
    }
    for (u32 cpu = first; cpu <= last; ++cpu) {
        out.add(cpu);
    }
    return true;
}

/// The allowed processors' ranks, fastest first.
struct Ranks {
    std::array<u32, kMostCpus> values{};
    usize count = 0;

    explicit Ranks(const CoreFacts& facts) noexcept {
        for (u32 cpu = 0; cpu < kMostCpus; ++cpu) {
            if (facts.allowed.contains(cpu)) {
                values[count++] = facts.rank[cpu];
            }
        }
        std::sort(values.begin(), values.begin() + static_cast<std::ptrdiff_t>(count),
                  std::greater<>());
    }
};

/// The least rank above the widest gap, or false when no gap separates two kinds.
[[nodiscard]] bool widest_gap(const Ranks& ranks, u32& least) noexcept {
    // Two gaps compared as fractions, in whole numbers: a/b is wider than c/d when a*d > c*b.
    u64 above = 100U + kLeastSpeedGapPercent;
    u64 below = 100U;
    bool found = false;
    for (usize index = 1; index < ranks.count; ++index) {
        const u64 upper = ranks.values[index - 1U];
        const u64 lower = ranks.values[index];
        if (upper * below >= above * lower && upper != lower) {
            above = upper;
            below = lower;
            least = ranks.values[index - 1U];
            found = true;
        }
    }
    return found;
}

/// The highest rank under `rank`; false when it is the lowest.
[[nodiscard]] bool next_rank(const Ranks& ranks, u32 rank, u32& out) noexcept {
    const auto* const end = ranks.values.data() + ranks.count;
    const auto* const found =
        std::find_if(ranks.values.data(), end, [rank](u32 each) { return each < rank; });
    if (found == end) {
        return false;
    }
    out = *found;
    return true;
}

[[nodiscard]] CpuSet at_least(const CoreFacts& facts, u32 rank) noexcept {
    CpuSet set;
    for (u32 cpu = 0; cpu < kMostCpus; ++cpu) {
        if (facts.allowed.contains(cpu) && facts.rank[cpu] >= rank) {
            set.add(cpu);
        }
    }
    return set;
}

[[nodiscard]] bool one_core(const CoreFacts& facts, const CpuSet& set) noexcept {
    u32 first = kMostCpus;
    for (u32 cpu = 0; cpu < kMostCpus; ++cpu) {
        if (!set.contains(cpu)) {
            continue;
        }
        if (first == kMostCpus) {
            first = cpu;
        } else if (facts.core[cpu] != facts.core[first]) {
            return false;
        }
    }
    return true;
}

}  // namespace

void CpuSet::add(u32 cpu) noexcept {
    if (cpu < kMostCpus) {
        words_[cpu / 64U] |= u64{1} << (cpu % 64U);
    }
}

bool CpuSet::contains(u32 cpu) const noexcept {
    return cpu < kMostCpus && (words_[cpu / 64U] >> (cpu % 64U) & 1U) != 0U;
}

u32 CpuSet::count() const noexcept {
    u32 total = 0;
    for (const u64 word : words_) {
        total += static_cast<u32>(std::popcount(word));
    }
    return total;
}

bool parse_cpu_list(std::string_view text, CpuSet& out) noexcept {
    while (!text.empty() && (text.back() == '\n' || text.back() == ' ')) {
        text.remove_suffix(1);
    }
    CpuSet read;
    while (!text.empty()) {
        const usize comma = text.find(',');
        if (!add_range(text.substr(0, comma), read)) {
            return false;
        }
        if (comma == std::string_view::npos) {
            break;
        }
        text.remove_prefix(comma + 1U);
        if (text.empty()) {
            return false;
        }
    }
    out = read;
    return true;
}

usize format_cpu_list(const CpuSet& set, char* buffer, usize capacity) noexcept {
    if (capacity == 0) {
        return 0;
    }
    usize length = 0;
    buffer[0] = '\0';
    for (u32 cpu = 0; cpu < kMostCpus; ++cpu) {
        if (!set.contains(cpu)) {
            continue;
        }
        const u32 first = cpu;
        while (set.contains(cpu + 1U)) {
            ++cpu;
        }
        char range[32];
        const char* const comma = length == 0 ? "" : ",";
        const int wrote = first == cpu
                              ? std::snprintf(range, sizeof(range), "%s%u", comma, first)
                              : std::snprintf(range, sizeof(range), "%s%u-%u", comma, first, cpu);
        const auto size = static_cast<usize>(wrote);
        if (wrote < 0 || length + size >= capacity) {
            break;
        }
        std::copy_n(range, size + 1U, buffer + length);
        length += size;
    }
    return length;
}

CoreChoice choose_fast_cores(const CoreFacts& facts) noexcept {
    if (facts.allowed.empty() || facts.present.empty()) {
        return {CoreVerdict::Unknown, {}};
    }
    if (facts.limited || !(facts.allowed == facts.present)) {
        return {CoreVerdict::Restricted, {}};
    }
    if (facts.ranking == CoreRanking::Unknown) {
        return {CoreVerdict::Unknown, {}};
    }
    const Ranks ranks(facts);
    const u32 fastest = ranks.values[0];
    const u32 slowest = ranks.values[ranks.count - 1U];
    if (facts.ranking == CoreRanking::Speed && slowest == 0) {
        return {CoreVerdict::Unknown, {}};
    }
    u32 least = fastest;
    const bool kinds =
        facts.ranking == CoreRanking::Class ? fastest != slowest : widest_gap(ranks, least);
    if (!kinds) {
        return {CoreVerdict::OneKind, {}};
    }
    CpuSet fast = at_least(facts, least);
    while (one_core(facts, fast)) {
        if (!next_rank(ranks, least, least) || least == slowest) {
            return {CoreVerdict::TooFew, {}};
        }
        fast = at_least(facts, least);
    }
    return {CoreVerdict::Fast, fast};
}

}  // namespace cy
