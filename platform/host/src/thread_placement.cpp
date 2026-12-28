// SPDX-License-Identifier: MIT
// The decision and its bookkeeping, the same on every system. What differs is cores/.

#include <cy/platform/thread_placement.h>

#include <cstdio>
#include <new>

#include "cores/host_cores.h"
#include "crowd_watch.h"

namespace cy {
namespace {

constexpr Nanoseconds kBetweenLooks = 1'000'000'000;

[[nodiscard]] PlacementOutcome outcome_of(CoreVerdict verdict) noexcept {
    switch (verdict) {
        case CoreVerdict::Fast:
            return PlacementOutcome::Placed;
        case CoreVerdict::OneKind:
            return PlacementOutcome::OneKind;
        case CoreVerdict::Unknown:
            return PlacementOutcome::Unknown;
        case CoreVerdict::Restricted:
            return PlacementOutcome::Restricted;
        case CoreVerdict::TooFew:
            return PlacementOutcome::TooFew;
    }
    return PlacementOutcome::Unknown;
}

}  // namespace

const char* placement_outcome_name(PlacementOutcome outcome) noexcept {
    switch (outcome) {
        case PlacementOutcome::Off:
            return "off";
        case PlacementOutcome::Placed:
            return "fast";
        case PlacementOutcome::OneKind:
            return "one-kind";
        case PlacementOutcome::Unknown:
            return "unknown";
        case PlacementOutcome::Restricted:
            return "restricted";
        case PlacementOutcome::TooFew:
            return "too-few";
        case PlacementOutcome::Refused:
            return "refused";
    }
    return "unknown";
}

void format_placement(const PlacementReport& report, char* buffer, usize capacity) noexcept {
    char list[128];
    const usize length = format_cpu_list(report.fast, list, sizeof(list));
    (void)std::snprintf(buffer, capacity, "main=%s cpus=%s of=%u means=%s freed=%u aside=%u",
                        placement_outcome_name(report.outcome), length == 0 ? "any" : list,
                        report.processors, report.means, report.freed, report.aside);
}

MainThreadPlacement::MainThreadPlacement() noexcept = default;

MainThreadPlacement::~MainThreadPlacement() {
    release();
}

const PlacementReport& MainThreadPlacement::place() noexcept {
    if (report_.outcome != PlacementOutcome::Off) {
        return report_;
    }
    CoreFacts facts;
    cores::read_facts(facts);
    const CoreChoice choice = choose_fast_cores(facts);
    report_.outcome = outcome_of(choice.verdict);
    report_.processors = cores::numbered() ? facts.allowed.count() : 0U;
    if (choice.verdict != CoreVerdict::Fast) {
        return report_;
    }
    host_ = cores::make_host_thread();
    crowd_.reset(new (std::nothrow) cores::CrowdWatch);
    if (host_ == nullptr || crowd_ == nullptr || !host_->confine(choice.fast)) {
        host_.reset();
        report_.outcome = PlacementOutcome::Refused;
        return report_;
    }
    report_.means = cores::means();
    if (cores::numbered()) {
        report_.fast = choice.fast;
    }
    return report_;
}

void MainThreadPlacement::tick(Nanoseconds now) noexcept {
    if (host_ == nullptr) {
        return;
    }
    if (crowd_->due(now)) {
        make_room(crowd_->look(now, host_->waited()));
    }
    if (now < next_look_) {
        return;
    }
    next_look_ = now + kBetweenLooks;
    report_.freed += host_->free_inherited();
}

void MainThreadPlacement::make_room(cores::CrowdMove move) noexcept {
    if (move == cores::CrowdMove::StepAside) {
        // First, as in `release`: what inherited is told by having the fast cores.
        report_.freed += host_->free_inherited();
        host_->step_aside();
        ++report_.aside;
    } else if (move == cores::CrowdMove::StepBack) {
        host_->step_back();
    }
}

void MainThreadPlacement::release() noexcept {
    if (host_ == nullptr) {
        return;
    }
    // Before the main thread has its own back: what inherited is told by having the fast cores.
    report_.freed += host_->free_inherited();
    host_->restore();
    host_.reset();
}

}  // namespace cy
