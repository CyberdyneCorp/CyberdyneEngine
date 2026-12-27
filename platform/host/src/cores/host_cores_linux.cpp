// SPDX-License-Identifier: MIT
// Linux: a thread's affinity.
//
// The affinity is a promise the scheduler keeps, not a hint; there is no weaker one. A utilisation
// clamp is a hint, but the scheduler reads it only on machines whose cores have capacities, which
// today's hybrid desktops do not.

#include "host_cores.h"
#include "linux_facts.h"

#include <dirent.h>
#include <fcntl.h>
#include <pthread.h>
#include <sched.h>
#include <sys/syscall.h>
#include <unistd.h>

#include <algorithm>
#include <charconv>
#include <cstdlib>
#include <new>
#include <string_view>
#include <vector>

namespace cy::cores {
namespace {

static_assert(CPU_SETSIZE == static_cast<int>(kMostCpus));

[[nodiscard]] cpu_set_t to_native(const CpuSet& set) noexcept {
    cpu_set_t native;
    CPU_ZERO(&native);
    for (u32 cpu = 0; cpu < kMostCpus; ++cpu) {
        if (set.contains(cpu)) {
            CPU_SET(cpu, &native);
        }
    }
    return native;
}

[[nodiscard]] CpuSet from_native(const cpu_set_t& native) noexcept {
    CpuSet set;
    for (u32 cpu = 0; cpu < kMostCpus; ++cpu) {
        if (CPU_ISSET(cpu, &native)) {
            set.add(cpu);
        }
    }
    return set;
}

/// Docker and Podman leave a file, and systemd's, Flatpak's and LXC's runtimes a variable.
[[nodiscard]] bool in_container() noexcept {
    const char* const named = std::getenv("container");
    return (named != nullptr && *named != '\0') || ::access("/.dockerenv", F_OK) == 0 ||
           ::access("/run/.containerenv", F_OK) == 0;
}

/// Every other thread of the process whose affinity is exactly `fast`.
[[nodiscard]] std::vector<pid_t> others_on(const cpu_set_t& fast, pid_t self) noexcept {
    std::vector<pid_t> found;
    DIR* const tasks = ::opendir("/proc/self/task");
    if (tasks == nullptr) {
        return found;
    }
    while (const dirent* const entry = ::readdir(tasks)) {
        const std::string_view name(entry->d_name);
        pid_t thread = 0;
        const bool number =
            std::from_chars(name.data(), name.data() + name.size(), thread).ec == std::errc{};
        cpu_set_t has;
        if (number && thread != self && ::sched_getaffinity(thread, sizeof(has), &has) == 0 &&
            CPU_EQUAL(&has, &fast)) {
            found.push_back(thread);
        }
    }
    ::closedir(tasks);
    return found;
}

/// The C library's attributes for a thread made without any, set so that it starts with `affinity`
/// and not with its maker's.
class DefaultAffinity {
public:
    DefaultAffinity() = default;
    ~DefaultAffinity() { restore(); }
    DefaultAffinity(const DefaultAffinity&) = delete;
    DefaultAffinity& operator=(const DefaultAffinity&) = delete;

#if defined(__GLIBC__)
    void set(const cpu_set_t& affinity) noexcept {
        pthread_attr_t whole;
        if (kept_ || ::pthread_getattr_default_np(&before_) != 0) {
            return;
        }
        kept_ = true;
        if (::pthread_getattr_default_np(&whole) != 0) {
            return;
        }
        if (::pthread_attr_setaffinity_np(&whole, sizeof(affinity), &affinity) == 0) {
            (void)::pthread_setattr_default_np(&whole);
        }
        (void)::pthread_attr_destroy(&whole);
    }

    void restore() noexcept {
        if (kept_) {
            (void)::pthread_setattr_default_np(&before_);
            (void)::pthread_attr_destroy(&before_);
            kept_ = false;
        }
    }

private:
    pthread_attr_t before_{};
    bool kept_ = false;
#else
    // Another C library has none to set: `free_inherited` finds every thread.
    void set(const cpu_set_t& /*affinity*/) noexcept {}
    void restore() noexcept {}
#endif
};

class LinuxThread final : public HostThread {
public:
    [[nodiscard]] bool confine(const CpuSet& fast) noexcept override {
        fast_ = to_native(fast);
        self_ = static_cast<pid_t>(::syscall(SYS_gettid));
        chose_ = others_on(fast_, self_);
        if (::sched_getaffinity(0, sizeof(before_), &before_) != 0 ||
            ::sched_setaffinity(0, sizeof(fast_), &fast_) != 0) {
            return false;
        }
        defaults_.set(before_);
        return true;
    }

    void restore() noexcept override {
        defaults_.restore();
        (void)::sched_setaffinity(self_, sizeof(before_), &before_);
    }

    [[nodiscard]] u32 free_inherited() noexcept override {
        u32 freed = 0;
        for (const pid_t thread : others_on(fast_, self_)) {
            if (std::ranges::find(chose_, thread) == chose_.end() &&
                ::sched_setaffinity(thread, sizeof(before_), &before_) == 0) {
                ++freed;
            }
        }
        return freed;
    }

    /// The second number of the scheduler's three: nanoseconds spent ready and not running.
    [[nodiscard]] Nanoseconds waited() const noexcept override {
        char text[96];
        const int file = ::open("/proc/thread-self/schedstat", O_RDONLY | O_CLOEXEC);
        if (file < 0) {
            return -1;
        }
        const ssize_t length = ::read(file, text, sizeof(text));
        (void)::close(file);
        const std::string_view line(text, length > 0 ? static_cast<usize>(length) : 0U);
        const usize gap = line.find(' ');
        Nanoseconds waited = -1;
        if (gap != std::string_view::npos) {
            (void)std::from_chars(line.data() + gap + 1, line.data() + line.size(), waited);
        }
        return waited;
    }

    void step_aside() noexcept override {
        (void)::sched_setaffinity(self_, sizeof(before_), &before_);
    }

    void step_back() noexcept override { (void)::sched_setaffinity(self_, sizeof(fast_), &fast_); }

private:
    cpu_set_t before_{};
    cpu_set_t fast_{};
    pid_t self_ = 0;
    /// Threads that had the fast cores, and no others, before this one did: their own choice.
    std::vector<pid_t> chose_;
    DefaultAffinity defaults_;
};

}  // namespace

void read_facts(CoreFacts& out) noexcept {
    cpu_set_t allowed;
    if (::sched_getaffinity(0, sizeof(allowed), &allowed) != 0) {
        return;  // More processors than a cpu_set_t has room for.
    }
    out.allowed = from_native(allowed);
    read_machine("/sys", out);
    out.limited = in_container() || has_quota("/proc/self/cgroup", "/sys/fs/cgroup");
}

const char* means() noexcept {
    return "affinity";
}

bool numbered() noexcept {
    return true;
}

std::unique_ptr<HostThread> make_host_thread() noexcept {
    return std::unique_ptr<HostThread>(new (std::nothrow) LinuxThread);
}

}  // namespace cy::cores
