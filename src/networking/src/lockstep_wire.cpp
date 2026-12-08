// SPDX-License-Identifier: MIT
#include "lockstep_wire.h"

#include <cstring>

namespace cy::net::match_wire {

// --- Writer
// ---------------------------------------------------------------------------------------

void Writer::u8_(u8 value) noexcept {
    ok_ = ok_ && out_->push_back(value).has_value();
}

void Writer::u16_(u16 value) noexcept {
    u8_(static_cast<u8>(value & 0xFFU));
    u8_(static_cast<u8>(value >> 8U));
}

void Writer::u32_(u32 value) noexcept {
    for (u32 byte = 0; byte < 4; ++byte) {
        u8_(static_cast<u8>((value >> (byte * 8U)) & 0xFFU));
    }
}

void Writer::u64_(u64 value) noexcept {
    for (u32 byte = 0; byte < 8; ++byte) {
        u8_(static_cast<u8>((value >> (byte * 8U)) & 0xFFU));
    }
}

void Writer::bytes(Span<const u8> value) noexcept {
    ok_ = ok_ && out_->append(value).has_value();
}

void Writer::text(const char* value, u32 width) noexcept {
    const usize length = value == nullptr ? 0 : ::strnlen(value, width);
    for (u32 index = 0; index < width; ++index) {
        u8_(index < length ? static_cast<u8>(value[index]) : 0U);
    }
}

// --- Reader
// ---------------------------------------------------------------------------------------

bool Reader::take(usize size) noexcept {
    if (!ok_ || in_.size() - at_ < size) {
        ok_ = false;
        return false;
    }
    return true;
}

u8 Reader::u8_() noexcept {
    if (!take(1)) {
        return 0;
    }
    return in_[at_++];
}

u16 Reader::u16_() noexcept {
    const u16 low = u8_();
    const u16 high = u8_();
    return static_cast<u16>(low | (high << 8U));
}

u32 Reader::u32_() noexcept {
    u32 value = 0;
    for (u32 byte = 0; byte < 4; ++byte) {
        value |= static_cast<u32>(u8_()) << (byte * 8U);
    }
    return value;
}

u64 Reader::u64_() noexcept {
    u64 value = 0;
    for (u32 byte = 0; byte < 8; ++byte) {
        value |= static_cast<u64>(u8_()) << (byte * 8U);
    }
    return value;
}

void Reader::bytes(u8* out, u32 size) noexcept {
    if (!take(size)) {
        return;
    }
    std::memcpy(out, in_.data() + at_, size);
    at_ += size;
}

void Reader::text(char* out, u32 width) noexcept {
    if (!take(width)) {
        out[0] = '\0';
        return;
    }
    std::memcpy(out, in_.data() + at_, width);
    at_ += width;
    out[width - 1] = '\0';
}

u32 Reader::count(u32 most) noexcept {
    const u32 value = u16_();
    if (value > most) {
        ok_ = false;
        return 0;
    }
    return value;
}

// --- Hello
// ----------------------------------------------------------------------------------------

void write_hello(Writer& out, const Hello& hello) noexcept {
    out.u8_(static_cast<u8>(Type::Hello));
    out.u32_(hello.version);
    out.text(hello.platform, sizeof(hello.platform));
    out.text(hello.architecture, sizeof(hello.architecture));
    out.u64_(hello.build_id);
    out.u64_(hello.schema_set_hash);
    out.u8_(hello.profile);
    out.u64_(hello.content_hash);
    out.text(hello.name, kMaxPlayerName);
    out.u64_(hello.rejoin_token);
}

bool read_hello(Reader& in, Hello& out) noexcept {
    out.version = in.u32_();
    in.text(out.platform, sizeof(out.platform));
    in.text(out.architecture, sizeof(out.architecture));
    out.build_id = in.u64_();
    out.schema_set_hash = in.u64_();
    out.profile = in.u8_();
    out.content_hash = in.u64_();
    in.text(out.name, kMaxPlayerName);
    out.rejoin_token = in.u64_();
    return in.done();
}

// --- Settings and slots
// ---------------------------------------------------------------------------

void write_settings(Writer& out, const MatchSettings& settings) noexcept {
    out.u64_(settings.seed);
    out.u64_(settings.content_hash);
    out.text(settings.map, kMaxMapName);
    out.u8_(static_cast<u8>(settings.slot_count));
    for (u32 index = 0; index < settings.slot_count && index < kMaxMatchSlots; ++index) {
        out.u8_(static_cast<u8>(settings.slots[index].kind));
        out.u8_(settings.slots[index].team);
    }
    for (const u32 value :
         {settings.tick_rate, settings.send_interval_ticks, settings.min_delay_ticks,
          settings.max_delay_ticks, settings.delay_margin_ticks, settings.hash_interval,
          settings.drop_after_ms, settings.rejoin_lead_ticks}) {
        out.u32_(value);
    }
    out.u8_(static_cast<u8>(settings.drop_policy));
    out.u8_(static_cast<u8>(settings.desync_policy));
}

namespace {

/// The numbers a match cannot run with: no tick rate, a send interval of zero, bounds upside down.
[[nodiscard]] bool settings_sane(const MatchSettings& settings) noexcept {
    return settings.tick_rate != 0 && settings.send_interval_ticks != 0 &&
           settings.min_delay_ticks != 0 && settings.min_delay_ticks <= settings.max_delay_ticks &&
           settings.slot_count >= 1 && settings.slot_count <= kMaxMatchSlots;
}

}  // namespace

bool read_settings(Reader& in, MatchSettings& out) noexcept {
    out = MatchSettings{};
    out.seed = in.u64_();
    out.content_hash = in.u64_();
    in.text(out.map, kMaxMapName);
    out.slot_count = in.u8_();
    if (out.slot_count == 0 || out.slot_count > kMaxMatchSlots) {
        in.fail();
        return false;
    }
    for (u32 index = 0; index < out.slot_count; ++index) {
        out.slots[index].kind = in.enumerator(SlotKind::Closed);
        out.slots[index].team = in.u8_();
    }
    for (u32* value : {&out.tick_rate, &out.send_interval_ticks, &out.min_delay_ticks,
                       &out.max_delay_ticks, &out.delay_margin_ticks, &out.hash_interval,
                       &out.drop_after_ms, &out.rejoin_lead_ticks}) {
        *value = in.u32_();
    }
    out.drop_policy = in.enumerator(DropPolicy::Ai);
    out.desync_policy = in.enumerator(replay::DesyncPolicy::Continue);
    return in.ok() && settings_sane(out);
}

void write_slots(Writer& out, const MatchSlot* slots, u32 count) noexcept {
    for (u32 index = 0; index < count; ++index) {
        const MatchSlot& slot = slots[index];
        out.u8_(static_cast<u8>(slot.kind));
        out.u8_(slot.team);
        out.u8_(static_cast<u8>((slot.ready ? 1U : 0U) | (slot.connected ? 2U : 0U) |
                                (slot.dropped ? 4U : 0U) | (slot.ai ? 8U : 0U)));
        out.text(slot.name, kMaxPlayerName);
        out.u32_(slot.round_trip_ms);
    }
}

bool read_slots(Reader& in, MatchSlot* slots, u32 count) noexcept {
    for (u32 index = 0; index < count; ++index) {
        MatchSlot& slot = slots[index];
        slot.kind = in.enumerator(SlotKind::Closed);
        slot.team = in.u8_();
        const u8 flags = in.u8_();
        slot.ready = (flags & 1U) != 0;
        slot.connected = (flags & 2U) != 0;
        slot.dropped = (flags & 4U) != 0;
        slot.ai = (flags & 8U) != 0;
        in.text(slot.name, kMaxPlayerName);
        slot.round_trip_ms = in.u32_();
    }
    return in.ok();
}

// --- Commands and events
// --------------------------------------------------------------------------

void write_command(Writer& out, const MatchCommand& command, bool with_slot) noexcept {
    out.u64_(command.tick);
    if (with_slot) {
        out.u8_(command.slot);
    }
    out.u8_(command.size);
    out.bytes(command.payload());
}

bool read_command(Reader& in, MatchCommand& out, bool with_slot) noexcept {
    out = MatchCommand{};
    out.tick = in.u64_();
    if (with_slot) {
        out.slot = in.u8_();
        if (out.slot >= kMaxMatchSlots) {
            in.fail();
        }
    }
    out.size = in.u8_();
    if (out.size == 0 || out.size > kMaxMatchCommandBytes) {
        in.fail();
        return false;
    }
    in.bytes(out.bytes, out.size);
    return in.ok();
}

void write_event(Writer& out, const MatchEvent& event) noexcept {
    out.u64_(event.tick);
    out.u8_(static_cast<u8>(event.kind));
    out.u8_(event.slot);
    out.u32_(event.value);
}

bool read_event(Reader& in, MatchEvent& out) noexcept {
    out.tick = in.u64_();
    out.kind = in.enumerator(MatchEventKind::Delay);
    out.slot = in.u8_();
    out.value = in.u32_();
    if (out.slot != kNoSlot && out.slot >= kMaxMatchSlots) {
        in.fail();
    }
    return in.ok();
}

// --- Probes
// ---------------------------------------------------------------------------------------

void write_path(Writer& out, const ProbePath& path) noexcept {
    out.u8_(static_cast<u8>(path.depth));
    for (u32 index = 0; index < path.depth; ++index) {
        out.u8_(static_cast<u8>(path.levels[index]));
        out.u64_(path.ids[index]);
    }
}

bool read_path(Reader& in, ProbePath& out) noexcept {
    out = ProbePath{};
    out.depth = in.u8_();
    if (out.depth > kProbePathDepth) {
        in.fail();
        return false;
    }
    for (u32 index = 0; index < out.depth; ++index) {
        out.levels[index] = in.enumerator(determinism::HashLevel::Field);
        out.ids[index] = in.u64_();
    }
    return in.ok();
}

void write_child(Writer& out, const ProbeChild& child) noexcept {
    out.u8_(static_cast<u8>(child.level));
    out.u64_(child.id);
    out.u64_(child.hash);
    out.u8_(child.has_value ? 1U : 0U);
    if (child.has_value) {
        out.i64_(child.value);
    }
}

bool read_child(Reader& in, ProbeChild& out) noexcept {
    out = ProbeChild{};
    out.level = in.enumerator(determinism::HashLevel::Field);
    out.id = in.u64_();
    out.hash = in.u64_();
    out.has_value = in.u8_() != 0;
    if (out.has_value) {
        out.value = in.i64_();
    }
    return in.ok();
}

// --- The report
// -----------------------------------------------------------------------------------

void write_report(Writer& out, const DesyncReport& report) noexcept {
    out.u8_(static_cast<u8>(Type::Desync));
    out.u8_(static_cast<u8>((report.narrowed ? 1U : 0U) | (report.has_values ? 2U : 0U) |
                            (report.field.shape_mismatch ? 4U : 0U)));
    out.u64_(report.tick);
    out.u8_(report.slot);
    out.u8_(report.against);
    ProbePath path;
    path.depth = report.field.path.depth;
    for (u32 index = 0; index < path.depth; ++index) {
        path.levels[index] = report.field.path.levels[index];
        path.ids[index] = report.field.path.ids[index];
    }
    write_path(out, path);
    out.u64_(report.field.entity);
    out.u64_(report.field.component);
    out.u64_(report.field.field);
    out.text(report.component_name, kMaxPlayerName);
    out.text(report.field_name, kMaxPlayerName);
    out.u64_(report.diverged_hash);
    out.u64_(report.agreed_hash);
    out.i64_(report.diverged_value);
    out.i64_(report.agreed_value);
    out.u32_(report.probes);
}

bool read_report(Reader& in, DesyncReport& out) noexcept {
    out = DesyncReport{};
    out.detected = true;
    const u8 flags = in.u8_();
    out.narrowed = (flags & 1U) != 0;
    out.has_values = (flags & 2U) != 0;
    out.field.shape_mismatch = (flags & 4U) != 0;
    out.tick = in.u64_();
    out.slot = in.u8_();
    out.against = in.u8_();
    ProbePath path;
    if (!read_path(in, path)) {
        return false;
    }
    out.field.diverged = true;
    out.field.depth = path.depth;
    out.field.path.depth = path.depth;
    out.field.path.diverged = true;
    for (u32 index = 0; index < path.depth; ++index) {
        out.field.path.levels[index] = path.levels[index];
        out.field.path.ids[index] = path.ids[index];
        out.field.path.names[index] = "";
    }
    out.field.entity = in.u64_();
    out.field.component = in.u64_();
    out.field.field = in.u64_();
    in.text(out.component_name, kMaxPlayerName);
    in.text(out.field_name, kMaxPlayerName);
    // The names travel as the report's own text; `field`'s pointers stay empty, because a report
    // is copied and a pointer into its own array would follow the copy's source.
    out.diverged_hash = in.u64_();
    out.agreed_hash = in.u64_();
    out.diverged_value = in.i64_();
    out.agreed_value = in.i64_();
    out.probes = in.u32_();
    out.field.left = out.diverged_hash;
    out.field.right = out.agreed_hash;
    return in.done();
}

}  // namespace cy::net::match_wire
