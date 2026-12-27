// SPDX-License-Identifier: MIT
// Windows: the CPU sets a thread selects.
//
// A selected set is a preference: the scheduler keeps the thread there and may still run it
// elsewhere, where a hard affinity would make it wait. A new thread starts with the process's
// default sets and not its maker's, so nothing the main thread makes has to be freed.

#include "host_cores.h"

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstddef>
#include <new>
#include <vector>

namespace cy::cores {
namespace {

/// One processor of the system's list.
struct Processor {
    ULONG id = 0;
    u32 number = 0;
    u32 core = 0;
    u32 efficiency_class = 0;
    /// Given to another process alone.
    bool taken = false;
};

[[nodiscard]] Processor read_processor(const SYSTEM_CPU_SET_INFORMATION& entry) noexcept {
    const auto& set = entry.CpuSet;
    Processor processor;
    processor.id = set.Id;
    processor.number = (static_cast<u32>(set.Group) * 64U) + set.LogicalProcessorIndex;
    processor.core = (static_cast<u32>(set.Group) * 64U) + set.CoreIndex;
    processor.efficiency_class = set.EfficiencyClass;
    processor.taken = set.Allocated != 0 && set.AllocatedToTargetProcess == 0;
    return processor;
}

[[nodiscard]] std::vector<Processor> read_processors() noexcept {
    std::vector<Processor> found;
    ULONG bytes = 0;
    (void)::GetSystemCpuSetInformation(nullptr, 0, &bytes, ::GetCurrentProcess(), 0);
    if (bytes == 0) {
        return found;
    }
    std::vector<std::byte> buffer(bytes);
    if (!::GetSystemCpuSetInformation(reinterpret_cast<PSYSTEM_CPU_SET_INFORMATION>(buffer.data()),
                                      bytes, &bytes, ::GetCurrentProcess(), 0)) {
        return found;
    }
    ULONG at = 0;
    while (at < bytes) {
        const auto* const entry =
            reinterpret_cast<const SYSTEM_CPU_SET_INFORMATION*>(buffer.data() + at);
        if (entry->Size == 0) {
            break;
        }
        if (entry->Type == CpuSetInformation) {
            found.push_back(read_processor(*entry));
        }
        at += entry->Size;
    }
    return found;
}

/// Sets somebody chose for the process or for this thread, as Process Lasso does. Asked with no
/// room for them, both calls fail and say how many there are.
[[nodiscard]] bool has_chosen_sets() noexcept {
    ULONG process = 0;
    ULONG thread = 0;
    (void)::GetProcessDefaultCpuSets(::GetCurrentProcess(), nullptr, 0, &process);
    (void)::GetThreadSelectedCpuSets(::GetCurrentThread(), nullptr, 0, &thread);
    return process != 0 || thread != 0;
}

/// A hard affinity narrower than the machine, on the process or on this thread. A process on
/// several processor groups reads as zero, and has none.
[[nodiscard]] bool has_affinity() noexcept {
    DWORD_PTR process = 0;
    DWORD_PTR system = 0;
    if (!::GetProcessAffinityMask(::GetCurrentProcess(), &process, &system) || system == 0) {
        return false;
    }
    GROUP_AFFINITY thread{};
    const bool narrowed =
        ::GetThreadGroupAffinity(::GetCurrentThread(), &thread) != 0 && thread.Mask != process;
    return process != system || narrowed;
}

/// A job that gives the process a share of the processors, as a container's does.
[[nodiscard]] bool has_quota() noexcept {
    JOBOBJECT_CPU_RATE_CONTROL_INFORMATION rate{};
    return ::QueryInformationJobObject(nullptr, JobObjectCpuRateControlInformation, &rate,
                                       sizeof(rate), nullptr) != 0 &&
           (rate.ControlFlags & JOB_OBJECT_CPU_RATE_CONTROL_ENABLE) != 0;
}

class WindowsThread final : public HostThread {
public:
    [[nodiscard]] bool confine(const CpuSet& fast) noexcept override {
        std::vector<ULONG> ids;
        for (const Processor& processor : read_processors()) {
            if (fast.contains(processor.number)) {
                ids.push_back(processor.id);
            }
        }
        return !ids.empty() && ::SetThreadSelectedCpuSets(::GetCurrentThread(), ids.data(),
                                                          static_cast<ULONG>(ids.size())) != 0;
    }
    /// None, which is what it had: a thread with sets of its own is restricted, and not placed.
    void restore() noexcept override {
        (void)::SetThreadSelectedCpuSets(::GetCurrentThread(), nullptr, 0);
    }
    [[nodiscard]] u32 free_inherited() noexcept override { return 0; }
};

}  // namespace

void read_facts(CoreFacts& out) noexcept {
    for (const Processor& processor : read_processors()) {
        if (processor.number >= kMostCpus) {
            continue;
        }
        out.present.add(processor.number);
        if (!processor.taken) {
            out.allowed.add(processor.number);
        }
        out.core[processor.number] = processor.core;
        out.rank[processor.number] = processor.efficiency_class;
        // The higher class is the faster one.
        out.ranking = CoreRanking::Class;
    }
    out.limited = has_chosen_sets() || has_affinity() || has_quota();
}

const char* means() noexcept {
    return "cpu-sets";
}

bool numbered() noexcept {
    return true;
}

std::unique_ptr<HostThread> make_host_thread() noexcept {
    return std::unique_ptr<HostThread>(new (std::nothrow) WindowsThread);
}

}  // namespace cy::cores
