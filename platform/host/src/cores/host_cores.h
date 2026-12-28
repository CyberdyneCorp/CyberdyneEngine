// SPDX-License-Identifier: MIT
// What each operating system's file in this directory provides to thread_placement.cpp.

#pragma once

#include <cy/core/platform/core_classes.h>

#include <memory>

namespace cy::cores {

/// The machine and the calling thread as they are. What cannot be read is left unknown.
void read_facts(CoreFacts& out) noexcept;

/// `PlacementReport::means`, and whether cores have numbers here.
[[nodiscard]] const char* means() noexcept;
[[nodiscard]] bool numbered() noexcept;

/// The calling thread, and what it had before it was placed. Every call is made on that thread.
class HostThread {
public:
    HostThread() = default;
    virtual ~HostThread() = default;
    HostThread(const HostThread&) = delete;
    HostThread& operator=(const HostThread&) = delete;

    /// Onto `fast`. False leaves the thread as it was.
    [[nodiscard]] virtual bool confine(const CpuSet& fast) noexcept = 0;
    /// Back to what it had, and the threads it makes with it.
    virtual void restore() noexcept = 0;
    /// Threads that inherited the fast cores given what this one had; how many there were.
    [[nodiscard]] virtual u32 free_inherited() noexcept = 0;

    /// How long the thread has waited for a processor in all, or -1 where that is not known or does
    /// not matter: a system that takes a preference moves the thread off a crowded core itself.
    [[nodiscard]] virtual Nanoseconds waited() const noexcept { return -1; }
    /// Off the fast cores for a while, and onto them again.
    virtual void step_aside() noexcept {}
    virtual void step_back() noexcept {}
};

/// Null when there is no memory for one.
[[nodiscard]] std::unique_ptr<HostThread> make_host_thread() noexcept;

}  // namespace cy::cores
