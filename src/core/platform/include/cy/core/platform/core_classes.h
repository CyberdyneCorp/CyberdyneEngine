// SPDX-License-Identifier: MIT
// Which of a processor's cores are its fast ones: the decision alone, over facts a host read.
//
// A hybrid processor has fast cores and slow ones, and a game's main thread on a slow one runs its
// frame half as fast. Everything here is a function of its arguments. The facts are read by one
// file per operating system in platform/host/, which also acts on the answer (thread_placement.h).
//
// THE ANSWER IS OFTEN "CHANGE NOTHING", and each such answer says why: one kind of core, facts that
// are missing, or a process somebody already restricted.

#pragma once

#include <cy/core/base/types.h>

#include <array>
#include <string_view>

namespace cy {

/// The most logical processors the engine tells apart: what a Linux `cpu_set_t` holds.
inline constexpr u32 kMostCpus = 1024;

/// A set of logical processors by the operating system's number.
class CpuSet {
public:
    void add(u32 cpu) noexcept;
    [[nodiscard]] bool contains(u32 cpu) const noexcept;
    [[nodiscard]] u32 count() const noexcept;
    [[nodiscard]] bool empty() const noexcept { return count() == 0; }
    [[nodiscard]] bool operator==(const CpuSet& other) const noexcept = default;

private:
    std::array<u64, kMostCpus / 64U> words_{};
};

/// The kernel's list format, "0-15,18" with an optional newline. False, and `out` untouched, when
/// it is not one or names a processor past `kMostCpus`. An empty list is an empty set.
[[nodiscard]] bool parse_cpu_list(std::string_view text, CpuSet& out) noexcept;

/// The same format written into `buffer`, NUL-terminated, and its length. A list that does not fit
/// is cut after its last whole range.
usize format_cpu_list(const CpuSet& set, char* buffer, usize capacity) noexcept;

/// What `CoreFacts::rank` holds.
enum class CoreRanking : u8 {
    /// Nothing: this machine does not say.
    Unknown,
    /// The operating system's own classes, a higher number being faster. Any difference counts.
    Class,
    /// A capacity or a frequency. Cores of one kind differ in it by a few per cent, so only a wide
    /// gap separates two kinds.
    Speed,
};

struct CoreFacts {
    /// The processors the calling thread may run on, and those the machine has running.
    CpuSet allowed;
    CpuSet present;
    /// Held back by something an affinity does not show: a processor quota, a container, a
    /// launcher's own placement.
    bool limited = false;
    CoreRanking ranking = CoreRanking::Unknown;
    /// By processor. Zero is unknown with `CoreRanking::Speed`, and a class like any other with
    /// `CoreRanking::Class`.
    std::array<u32, kMostCpus> rank{};
    /// By processor, the core it belongs to: two hardware threads of one core have the same number.
    std::array<u32, kMostCpus> core{};
};

enum class CoreVerdict : u8 {
    /// `CoreChoice::fast` holds them.
    Fast,
    /// Every core is of one kind.
    OneKind,
    /// The machine does not say what its cores are.
    Unknown,
    /// The process has already been given less than the machine.
    Restricted,
    /// One fast core alone, which is no set to keep a thread on.
    TooFew,
};

struct CoreChoice {
    CoreVerdict verdict = CoreVerdict::Unknown;
    /// Empty unless `verdict` is `Fast`; then a proper subset of `CoreFacts::allowed`, of two cores
    /// or more.
    CpuSet fast;
};

/// How much faster one kind of core is than the next, at the least, in per cent of the slower: an
/// i9-12900K's are 31 (by frequency), and the favoured cores of one kind differ by under 10.
inline constexpr u32 kLeastSpeedGapPercent = 25;

/// The fast cores of a machine. With three kinds, a phone's one prime core, its middle ones and its
/// little ones, the fast ones are those above the widest gap, and never one core alone.
[[nodiscard]] CoreChoice choose_fast_cores(const CoreFacts& facts) noexcept;

}  // namespace cy
