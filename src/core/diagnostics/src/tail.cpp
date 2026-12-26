// SPDX-License-Identifier: MIT
#include "tail.h"

#include <cy/core/diagnostics/field.h>
#include <cy/core/diagnostics/format.h>
#include <cy/core/diagnostics/source.h>

#include <atomic>
#include <cmath>
#include <cstring>

namespace cy::diag {
namespace {

using format::FieldRecord;
using format::RecordBody;
using format::RecordHeader;

std::atomic<bool> g_armed{false};
std::atomic<u8> g_ceiling{static_cast<u8>(Privacy::PotentiallyPersonal)};

/// A text buffer that truncates.
class Line {
public:
    Line(char* out, u32 capacity) noexcept : out_(out), capacity_(capacity) { out_[0] = '\0'; }

    void text(const char* value, u32 length) noexcept {
        for (u32 index = 0; index < length && length_ + 1 < capacity_; ++index) {
            out_[length_++] = value[index];
        }
        out_[length_] = '\0';
    }

    void text(const char* value) noexcept { text(value, static_cast<u32>(std::strlen(value))); }

    void number(u64 value) noexcept {
        char digits[20];
        u32 index = sizeof(digits);
        do {
            digits[--index] = static_cast<char>('0' + (value % 10));
            value /= 10;
        } while (value != 0);
        text(digits + index, static_cast<u32>(sizeof(digits)) - index);
    }

    void signed_number(i64 value) noexcept {
        if (value < 0) {
            text("-");
            number(~static_cast<u64>(value) + 1);
            return;
        }
        number(static_cast<u64>(value));
    }

    /// Three decimals, which is what a duration or a ratio in a log line is read to. A magnitude a
    /// u64 cannot hold is named rather than printed wrong.
    void real(f64 value) noexcept {
        constexpr f64 kLimit = 1.0e15;
        // Written so that a NaN fails it.
        const bool printable = value > -kLimit && value < kLimit;
        if (!printable) {
            text("<out of range>");
            return;
        }
        if (value < 0.0) {
            text("-");
            value = -value;
        }
        const auto thousandths = static_cast<u64>(std::llround(value * 1000.0));
        number(thousandths / 1000);
        text(".");
        const u64 rest = thousandths % 1000;
        number(rest / 100);
        number((rest / 10) % 10);
        number(rest % 10);
    }

    [[nodiscard]] char* cursor() noexcept { return out_ + length_; }
    [[nodiscard]] u32 room() const noexcept { return capacity_ - length_; }
    void advance(u32 bytes) noexcept { length_ += bytes; }

private:
    char* out_;
    u32 capacity_;
    u32 length_ = 0;
};

bool parse(const u8* record, u32 size, TailEntry& out) noexcept {
    if (size < format::kRecordFixedBytes) {
        return false;
    }
    RecordHeader header{};
    RecordBody body{};
    std::memcpy(&header, record, sizeof(header));
    std::memcpy(&body, record + sizeof(header), sizeof(body));
    out.timestamp_ns = body.timestamp_ns;
    out.a = body.a;
    out.b = body.b;
    out.name = header.name;
    out.category = body.category;
    out.kind = static_cast<EventKind>(header.kind);
    return true;
}

void render_value(Line& line, const FieldInfo& info, const FieldRecord& field, const u8* text,
                  u32 text_bytes) noexcept {
    switch (info.type) {
        case FieldType::Text: {
            const u32 offset = field.text_offset;
            if (offset > text_bytes || field.bits > text_bytes - offset) {
                return;
            }
            line.advance(copy_without_paths(line.cursor(), line.room(),
                                            reinterpret_cast<const char*>(text + offset),
                                            static_cast<u32>(field.bits)));
            return;
        }
        case FieldType::SignedInteger:
            line.signed_number(static_cast<i64>(field.bits));
            return;
        case FieldType::Real: {
            f64 value = 0.0;
            std::memcpy(&value, &field.bits, sizeof(value));
            line.real(value);
            return;
        }
        case FieldType::Boolean:
            line.text(field.bits != 0 ? "true" : "false");
            return;
        default:
            line.number(field.bits);
            return;
    }
}

/// `name=value` for every field the report's policy admits, and `name=<redacted>` for the rest, so
/// a gap is visible.
void render_fields(char* out, const u8* record, u32 size) noexcept {
    Line line(out, kTailTextBytes);
    RecordBody body{};
    std::memcpy(&body, record + sizeof(RecordHeader), sizeof(body));
    const u32 count = body.field_count;
    const u32 table_bytes = count * static_cast<u32>(sizeof(FieldRecord));
    if (format::kRecordFixedBytes + table_bytes + body.text_bytes > size) {
        return;
    }
    const u8* fields = record + format::kRecordFixedBytes;
    const u8* text = fields + table_bytes;
    const ExportPolicy policy = ExportPolicy::local().tighten(
        static_cast<Privacy>(g_ceiling.load(std::memory_order_relaxed)));
    for (u32 index = 0; index < count; ++index) {
        FieldRecord field{};
        std::memcpy(&field, fields + (index * sizeof(FieldRecord)), sizeof(field));
        FieldInfo info{};
        const bool known = lookup_field(field.field, info);
        line.text(index == 0 ? "" : " ");
        line.text(known ? info.name : "<unregistered>");
        line.text("=");
        if (!known || !policy.allows(info.privacy)) {
            line.text("<redacted>");
            continue;
        }
        render_value(line, info, field, text, body.text_bytes);
    }
}

/// A ring any thread may write, whose slots are published by sequence as the breadcrumb ring's are.
/// A writer owns its slot from claim() to publish(). One that finds the slot taken, or already
/// holding something newer, was lapped by the whole ring and drops its record rather than wait.
template <class Entry, u32 Capacity>
class TailRing {
public:
    struct Claim {
        Entry* entry = nullptr;  // null when the record is to be dropped
        u64 sequence = 0;
    };

    Claim claim() noexcept {
        const u64 sequence = head_.fetch_add(1, std::memory_order_relaxed) + 1;
        Slot& slot = slots_[sequence % Capacity];
        const u64 before = slot.published.exchange(kWriting, std::memory_order_acq_rel);
        if (before == kWriting) {
            return {};
        }
        if (before > sequence) {
            slot.published.store(before, std::memory_order_release);
            return {};
        }
        return Claim{&slot.entry, sequence};
    }

    void publish(const Claim& claim) noexcept {
        slots_[claim.sequence % Capacity].published.store(claim.sequence,
                                                          std::memory_order_release);
    }

    /// Hands `visitor` a copy of each entry that no writer touched while it was copied: other
    /// threads go on logging while one of them writes the report.
    template <class Visitor>
    void visit(Visitor&& visitor) noexcept {
        const u64 latest = head_.load(std::memory_order_acquire);
        u64 sequence = (latest > Capacity) ? (latest - Capacity) + 1 : 1;
        for (; sequence <= latest; ++sequence) {
            Slot& slot = slots_[sequence % Capacity];
            if (slot.published.load(std::memory_order_acquire) != sequence) {
                continue;
            }
            const Entry copy = slot.entry;
            // A read-modify-write, so that the copy above cannot be ordered after this check.
            if (slot.published.fetch_add(0, std::memory_order_acq_rel) == sequence) {
                visitor(copy);
            }
        }
    }

private:
    static constexpr u64 kWriting = ~u64{0};
    struct Slot {
        std::atomic<u64> published{0};
        Entry entry;
    };
    Slot slots_[Capacity];
    std::atomic<u64> head_{0};
};

TailRing<TailEntry, kTraceTailCapacity> g_trace_ring;
TailRing<LogTailEntry, kLogTailCapacity> g_log_ring;

u64 stamp_of(const TailEntry& entry) noexcept {
    return entry.timestamp_ns;
}
u64 stamp_of(const LogTailEntry& entry) noexcept {
    return entry.record.timestamp_ns;
}

/// The newest `Capacity` entries in time order, whichever thread they came from.
template <class Entry, u32 Capacity>
class Newest {
public:
    void clear() noexcept { count_ = 0; }

    [[nodiscard]] bool wants(u64 stamp) const noexcept {
        return count_ < Capacity || stamp > stamp_of(entries_[0]);
    }

    void insert(const Entry& entry) noexcept {
        const u64 stamp = stamp_of(entry);
        if (!wants(stamp)) {
            return;
        }
        if (count_ >= Capacity) {
            for (u32 index = 1; index < Capacity; ++index) {
                entries_[index - 1] = entries_[index];
            }
            count_ = Capacity - 1;
        }
        u32 at = count_;
        while (at > 0 && stamp_of(entries_[at - 1]) > stamp) {
            entries_[at] = entries_[at - 1];
            --at;
        }
        entries_[at] = entry;
        ++count_;
    }

    [[nodiscard]] const Entry* data() const noexcept { return entries_; }
    [[nodiscard]] u32 count() const noexcept { return count_; }

private:
    Entry entries_[Capacity];
    u32 count_ = 0;
};

Newest<TailEntry, kTraceTailCapacity> g_trace_newest;
Newest<LogTailEntry, kLogTailCapacity> g_log_newest;

void merge_trace(u32 thread, const u8* record, u32 size) noexcept {
    TailEntry entry;
    if (parse(record, size, entry) && g_trace_newest.wants(entry.timestamp_ns)) {
        entry.thread = thread;
        g_trace_newest.insert(entry);
    }
}

void merge_log(u32 thread, const u8* record, u32 size) noexcept {
    LogTailEntry entry;
    if (!parse(record, size, entry.record) || entry.record.kind != EventKind::Log ||
        !g_log_newest.wants(entry.record.timestamp_ns)) {
        return;
    }
    entry.record.thread = thread;
    entry.ceiling = g_ceiling.load(std::memory_order_relaxed);
    render_fields(entry.fields, record, size);
    g_log_newest.insert(entry);
}

bool ends_token(char character) noexcept {
    return character == ' ' || character == '"' || character == '\'' || character == '`' ||
           character == '(' || character == ')' || character == ',' || character == ';' ||
           character == '=' || character == '<' || character == '>' ||
           static_cast<unsigned char>(character) < 0x20;
}

bool is_separator(char character) noexcept {
    return character == '/' || character == '\\';
}

/// Whether an absolute path begins at `text[at]`: a separator, or a drive letter and a separator,
/// where a word could start.
bool path_starts(const char* text, u32 length, u32 at) noexcept {
    if (at != 0 && !ends_token(text[at - 1]) && text[at - 1] != ':') {
        return false;
    }
    if (is_separator(text[at])) {
        return at + 1 < length && !ends_token(text[at + 1]);
    }
    const char letter = text[at];
    const bool drive = (letter >= 'A' && letter <= 'Z') || (letter >= 'a' && letter <= 'z');
    return drive && at + 2 < length && text[at + 1] == ':' && is_separator(text[at + 2]);
}

}  // namespace

u32 copy_without_paths(char* out, u32 capacity, const char* text, u32 length) noexcept {
    if (capacity == 0) {
        return 0;
    }
    u32 written = 0;
    u32 at = 0;
    while (at < length && written + 1 < capacity) {
        if (path_starts(text, length, at)) {
            u32 name = at;
            for (; at < length && !ends_token(text[at]); ++at) {
                name = is_separator(text[at]) ? at + 1 : name;
            }
            at = name;
            if (at >= length || ends_token(text[at])) {
                continue;  // a directory with nothing after its last separator names nothing
            }
        }
        const char character = text[at++];
        out[written++] = static_cast<unsigned char>(character) < 0x20 ? ' ' : character;
    }
    out[written] = '\0';
    return written;
}

void tail_set_policy(ExportPolicy policy) noexcept {
    g_ceiling.store(static_cast<u8>(policy.ceiling()), std::memory_order_relaxed);
}

void tail_set_armed(bool armed) noexcept {
    g_armed.store(armed, std::memory_order_relaxed);
}

bool tail_is_armed() noexcept {
    return g_armed.load(std::memory_order_relaxed);
}

void tail_note(u32 thread, const u8* record, u32 size) noexcept {
    TailEntry entry;
    if (!parse(record, size, entry)) {
        return;
    }
    entry.thread = thread;
    if (const auto claim = g_trace_ring.claim(); claim.entry != nullptr) {
        *claim.entry = entry;
        g_trace_ring.publish(claim);
    }
    if (entry.kind != EventKind::Log) {
        return;
    }
    if (const auto claim = g_log_ring.claim(); claim.entry != nullptr) {
        claim.entry->record = entry;
        claim.entry->ceiling = g_ceiling.load(std::memory_order_relaxed);
        render_fields(claim.entry->fields, record, size);
        g_log_ring.publish(claim);
    }
}

const TailEntry* trace_tail(u32& count) noexcept {
    g_trace_newest.clear();
    g_trace_ring.visit([](const TailEntry& entry) { g_trace_newest.insert(entry); });
    visit_undrained(&merge_trace);
    count = g_trace_newest.count();
    return g_trace_newest.data();
}

const LogTailEntry* log_tail(u32& count) noexcept {
    g_log_newest.clear();
    const u8 ceiling = g_ceiling.load(std::memory_order_relaxed);
    g_log_ring.visit([ceiling](const LogTailEntry& entry) {
        if (entry.ceiling <= ceiling) {
            g_log_newest.insert(entry);
            return;
        }
        // Rendered before the project tightened the policy, so its values may not leave now.
        LogTailEntry redacted;
        redacted.record = entry.record;
        g_log_newest.insert(redacted);
    });
    visit_undrained(&merge_log);
    count = g_log_newest.count();
    return g_log_newest.data();
}

const char* event_kind_name(EventKind kind) noexcept {
    static constexpr const char* kNames[] = {
        "padding",    "scope.begin", "scope.end", "instant",    "counter",     "flow.begin",
        "flow.end",   "allocation",  "free",      "task.begin", "task.end",    "gpu.begin",
        "gpu.end",    "io.request",  "io.end",    "network",    "tick.begin",  "tick.end",
        "state.hash", "breadcrumb",  "log",       "loss",       "frame.begin", "frame.end"};
    const auto index = static_cast<usize>(kind);
    return index < sizeof(kNames) / sizeof(kNames[0]) ? kNames[index] : "unknown";
}

}  // namespace cy::diag
