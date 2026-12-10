// SPDX-License-Identifier: MIT
#pragma once
// The online lockstep match's messages on the wire. Internal to src/networking.
//
// Little-endian, field by field, every read bounds-checked: a message that ends early, names a slot
// past the settings' count, carries a command larger than `kMaxMatchCommandBytes` or an enumerator
// out of range is MALFORMED, counted and dropped whole — nothing of it is applied.

#include <cy/core/base/types.h>
#include <cy/core/memory/array.h>
#include <cy/networking/lockstep_match.h>

namespace cy::net::match_wire {

/// The message's first byte. Client to host below 20, host to client from 20.
enum class Type : u8 {
    Hello = 1,
    Ready = 2,
    Turn = 3,
    Hash = 4,
    ProbeReply = 5,
    PauseRequest = 6,
    Welcome = 20,
    Lobby = 21,
    Start = 22,
    Frames = 23,
    Probe = 24,
    Desync = 25,
    Refused = 26,
};

/// Bumped when a message's layout changes; a Hello with another version is `Incompatible`.
inline constexpr u32 kVersion = 1;
/// The most commands, events or probe children one message carries.
inline constexpr u32 kMaxEntries = 4096;

class Writer {
public:
    explicit Writer(Array<u8>& out) noexcept : out_(&out) { out_->clear(); }

    void u8_(u8 value) noexcept;
    void u16_(u16 value) noexcept;
    void u32_(u32 value) noexcept;
    void u64_(u64 value) noexcept;
    void i64_(i64 value) noexcept { u64_(static_cast<u64>(value)); }
    void bytes(Span<const u8> value) noexcept;
    /// A fixed-width text field: `width` bytes, NUL-padded.
    void text(const char* value, u32 width) noexcept;
    [[nodiscard]] bool ok() const noexcept { return ok_; }
    [[nodiscard]] Span<const u8> span() const noexcept { return out_->span(); }

private:
    Array<u8>* out_;
    bool ok_ = true;
};

class Reader {
public:
    explicit Reader(Span<const u8> in) noexcept : in_(in) {}

    [[nodiscard]] u8 u8_() noexcept;
    [[nodiscard]] u16 u16_() noexcept;
    [[nodiscard]] u32 u32_() noexcept;
    [[nodiscard]] u64 u64_() noexcept;
    [[nodiscard]] i64 i64_() noexcept { return static_cast<i64>(u64_()); }
    /// `size` bytes into `out`.
    void bytes(u8* out, u32 size) noexcept;
    /// A fixed-width text field into `out` (`width` bytes), always NUL-terminated.
    void text(char* out, u32 width) noexcept;
    /// Every byte was read and none was missing.
    [[nodiscard]] bool done() const noexcept { return ok_ && at_ == in_.size(); }
    [[nodiscard]] bool ok() const noexcept { return ok_; }
    /// An enumerator, refused past `last`.
    template <class E>
    [[nodiscard]] E enumerator(E last) noexcept {
        const u8 raw = u8_();
        if (raw > static_cast<u8>(last)) {
            ok_ = false;
        }
        return static_cast<E>(ok_ ? raw : 0U);
    }
    /// A count, refused past `most`.
    [[nodiscard]] u32 count(u32 most) noexcept;
    void fail() noexcept { ok_ = false; }

private:
    [[nodiscard]] bool take(usize size) noexcept;

    Span<const u8> in_;
    usize at_ = 0;
    bool ok_ = true;
};

/// The joining peer's identity and request.
struct Hello {
    u32 version = kVersion;
    char platform[16] = {};
    char architecture[16] = {};
    u64 build_id = 0;
    u64 schema_set_hash = 0;
    u8 profile = 0;
    u64 content_hash = 0;
    char name[kMaxPlayerName] = {};
    u64 rejoin_token = 0;
};

void write_hello(Writer& out, const Hello& hello) noexcept;
[[nodiscard]] bool read_hello(Reader& in, Hello& out) noexcept;

void write_settings(Writer& out, const MatchSettings& settings) noexcept;
[[nodiscard]] bool read_settings(Reader& in, MatchSettings& out) noexcept;

void write_slots(Writer& out, const MatchSlot* slots, u32 count) noexcept;
[[nodiscard]] bool read_slots(Reader& in, MatchSlot* slots, u32 count) noexcept;

void write_command(Writer& out, const MatchCommand& command, bool with_slot) noexcept;
[[nodiscard]] bool read_command(Reader& in, MatchCommand& out, bool with_slot) noexcept;

void write_event(Writer& out, const MatchEvent& event) noexcept;
[[nodiscard]] bool read_event(Reader& in, MatchEvent& out) noexcept;

void write_path(Writer& out, const ProbePath& path) noexcept;
[[nodiscard]] bool read_path(Reader& in, ProbePath& out) noexcept;

void write_child(Writer& out, const ProbeChild& child) noexcept;
[[nodiscard]] bool read_child(Reader& in, ProbeChild& out) noexcept;

void write_report(Writer& out, const DesyncReport& report) noexcept;
[[nodiscard]] bool read_report(Reader& in, DesyncReport& out) noexcept;

}  // namespace cy::net::match_wire
