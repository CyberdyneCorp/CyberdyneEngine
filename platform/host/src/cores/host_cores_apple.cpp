// SPDX-License-Identifier: MIT
// macOS and iOS: a quality of service.
//
// No interface names a core, and none is needed: a user-interactive thread is scheduled on the
// performance cores while there is work for them. A thread made without attributes starts at the
// default class, so nothing the main thread makes has to be freed.

#include "host_cores.h"

#include <pthread/qos.h>
#include <sys/qos.h>
#include <sys/sysctl.h>

#include <new>

namespace cy::cores {
namespace {

/// Zero when the system has no such number.
[[nodiscard]] u32 system_number(const char* name) noexcept {
    int value = 0;
    size_t size = sizeof(value);
    return ::sysctlbyname(name, &value, &size, nullptr, 0) == 0 && value > 0
               ? static_cast<u32>(value)
               : 0U;
}

class AppleThread final : public HostThread {
public:
    [[nodiscard]] bool confine(const CpuSet& /*fast*/) noexcept override {
        const qos_class_t now = ::qos_class_self();
        before_ = now == QOS_CLASS_UNSPECIFIED ? QOS_CLASS_DEFAULT : now;
        return ::pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0) == 0;
    }
    void restore() noexcept override { (void)::pthread_set_qos_class_self_np(before_, 0); }
    [[nodiscard]] u32 free_inherited() noexcept override { return 0; }

private:
    qos_class_t before_ = QOS_CLASS_DEFAULT;
};

}  // namespace

void read_facts(CoreFacts& out) noexcept {
    // Level 0 is the fastest. The numbers given to the processors are this function's own.
    const u32 levels = system_number("hw.nperflevels");
    const u32 fast = system_number("hw.perflevel0.logicalcpu");
    const u32 all = system_number("hw.logicalcpu");
    for (u32 cpu = 0; cpu < all && cpu < kMostCpus; ++cpu) {
        out.present.add(cpu);
        out.core[cpu] = cpu;
        out.rank[cpu] = levels < 2 || cpu < fast ? 1U : 0U;
    }
    out.allowed = out.present;
    out.ranking = levels == 0 ? CoreRanking::Unknown : CoreRanking::Class;
    // Somebody started the process in the background, as `taskpolicy -b` does.
    const qos_class_t now = ::qos_class_self();
    out.limited = now == QOS_CLASS_BACKGROUND || now == QOS_CLASS_UTILITY;
}

const char* means() noexcept {
    return "qos";
}

bool numbered() noexcept {
    return false;
}

std::unique_ptr<HostThread> make_host_thread() noexcept {
    return std::unique_ptr<HostThread>(new (std::nothrow) AppleThread);
}

}  // namespace cy::cores
