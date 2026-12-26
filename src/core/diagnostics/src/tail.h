// SPDX-License-Identifier: MIT
#pragma once
// The last trace records and the last log lines, kept where a crash handler can read them.
//
// `diagnostics-profiling-and-crash` — "Crash artefacts" asks for the trace tail and the log tail.
// The records themselves live in two places when a process dies: the ones the consumer already took
// went to a file or an observer, and the ones it had not reached are still in the per-thread rings.
// So the consumer leaves the newest records here as it drains, into fixed storage, and the crash
// report merges that with what the rings still hold. A producer does nothing extra for either.
//
// WITH NO TRACE OPEN there is no consumer, and that is how a shipped game runs. Once a crash
// handler is installed the producer then writes here itself: every log line, and the records of the
// critical and important channels. Verbose and sampled records are left out, because they are the
// volume a closed trace exists to avoid.
//
// A log's fields are rendered when the record is copied, under the crash report's own export
// policy: a value the report may not carry is never put where the report could find it.

#include <cy/core/diagnostics/prelude.h>
#include <cy/core/diagnostics/privacy.h>
#include <cy/core/diagnostics/trace.h>

namespace cy::diag {

inline constexpr u32 kTraceTailCapacity = 64;
inline constexpr u32 kLogTailCapacity = 32;
inline constexpr u32 kTailTextBytes = 256;

struct TailEntry {
    u64 timestamp_ns = 0;
    u64 a = 0;
    u64 b = 0;
    NameId name = kInvalidName;
    CategoryId category = kInvalidCategory;
    u32 thread = 0;  // the operating system's identifier, as the report's `thread:` line is
    EventKind kind = EventKind::Padding;
};

struct LogTailEntry {
    TailEntry record;
    u8 ceiling = 0;                    // the policy ceiling the fields were rendered under
    char fields[kTailTextBytes] = {};  // "name=value name=value", redacted and free of paths
};

/// What the tails may render. Set when the crash handler is installed; the upload policy until
/// then.
void tail_set_policy(ExportPolicy policy) noexcept;

/// Whether a producer keeps records here while no trace is open. True while a crash handler is
/// installed, because nothing else reads them.
void tail_set_armed(bool armed) noexcept;
bool tail_is_armed() noexcept;

/// Keep one record. Called by the trace's consumer, and by any producer while no trace is open.
void tail_note(u32 thread, const u8* record, u32 size) noexcept;

/// The newest entries, oldest first: what the consumer left here merged by time with what the
/// per-thread rings still hold. Allocates nothing and takes no lock; the storage is static and
/// valid until the next call, so it is for the crash path and for tests.
const TailEntry* trace_tail(u32& count) noexcept;
const LogTailEntry* log_tail(u32& count) noexcept;

/// Reduce every absolute path in `text` to its file name, and control characters to spaces. The
/// result is truncated to `capacity`. A message may quote a path the engine did not write, and a
/// crash report carries none.
u32 copy_without_paths(char* out, u32 capacity, const char* text, u32 length) noexcept;

/// Hand every record still in a thread's ring to `visit`, without consuming it. In trace.cpp, which
/// owns the rings.
using TailVisitor = void (*)(u32 thread, const u8* record, u32 size) noexcept;
void visit_undrained(TailVisitor visit) noexcept;

const char* event_kind_name(EventKind kind) noexcept;

}  // namespace cy::diag
