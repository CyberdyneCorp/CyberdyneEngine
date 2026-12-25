// SPDX-License-Identifier: MIT
#pragma once

/// shared_workers.h — the one job system the editor's engine runs, for whoever needs it.
///
/// A process may run one job system. The ground reads its layers' images on it and Play's animation
/// loads its rigs on it, and each once started its own: a world with a painted ground could not
/// enter Play. Main thread only.

#include <cy/core/base/expected.h>
#include <cy/core/jobs/job_system.h>

#include <memory>

namespace cy::sample::editor_window {

/// The running job system, started by the first that asks and stopped when the last lets go.
[[nodiscard]] inline Expected<std::shared_ptr<jobs::JobSystem>, Error> shared_workers() noexcept {
    static std::weak_ptr<jobs::JobSystem> running;
    if (std::shared_ptr<jobs::JobSystem> held = running.lock()) {
        return held;
    }
    auto made = std::make_shared<jobs::JobSystem>();
    if (Status started = made->start(jobs::JobSystemConfig{}); !started) {
        return make_unexpected(started.error());
    }
    running = made;
    return made;
}

}  // namespace cy::sample::editor_window
