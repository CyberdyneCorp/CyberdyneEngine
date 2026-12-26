// SPDX-License-Identifier: MIT
#include <cy/vfx/stored.h>

#include <cy/core/memory/hash.h>
#include <cy/core/serialize/record.h>

#include <string_view>

#include "access.h"

namespace cy::vfx {
namespace {

using serialize::RecordReader;
using serialize::RecordWriter;

/// "CYFX"
constexpr u32 kMagic = 0x5846'5943;
constexpr const char* kDamaged = "a stored effect is damaged";
constexpr u16 kNoSlot = 0xFFFFU;
constexpr u32 kStageBits = (1U << static_cast<u32>(Stage::Count)) - 1U;

/// A count of things of at least `size` bytes each: one no file
/// this long can hold is refused before anything is allocated for it.
[[nodiscard]] bool take_count(RecordReader& reader, u64 size, u32& out) noexcept {
    out = reader.take_u32();
    return reader.holds(out, size);
}

[[nodiscard]] Name take_name(RecordReader& reader) noexcept {
    return Name::intern(reader.take_text());
}

void put_floats(RecordWriter& writer, const f32 (&values)[4]) noexcept {
    for (const f32 value : values) {
        writer.put_f32(value);
    }
}

void put_slots(RecordWriter& writer, Span<const u16> slots) noexcept {
    writer.put_u32(static_cast<u32>(slots.size()));
    for (const u16 slot : slots) {
        writer.put_u16(slot);
    }
}

/// Slots of a program of `count`, or `kNoSlot`.
[[nodiscard]] bool take_slots(RecordReader& reader, u32 count, Array<u16>& out) noexcept {
    u32 size = 0;
    if (!take_count(reader, sizeof(u16), size)) {
        return false;
    }
    for (u32 index = 0; index < size; ++index) {
        const u16 slot = reader.take_u16();
        if ((slot >= count && slot != kNoSlot) || !out.push_back(slot)) {
            return false;
        }
    }
    return true;
}

void put_layout(RecordWriter& writer, const AttributeLayout& layout) noexcept {
    writer.put_u32(static_cast<u32>(layout.slots().size()));
    for (const AttributeSlot& slot : layout.slots()) {
        writer.put_text(slot.name.text()).put_u16(slot.type);
        writer.put_u8(static_cast<u8>(slot.precision)).put_u8(slot.read ? 1 : 0);
        writer.put_u8(slot.written ? 1 : 0).put_u8(slot.elided ? 1 : 0);
    }
    writer.put_u64(layout.digest());
}

/// Built again by the layout's own steps, and the same only if its digest is.
[[nodiscard]] bool take_layout(RecordReader& reader, u32 capacity, Allocator& allocator,
                               AttributeLayout& out) noexcept {
    u32 count = 0;
    if (!take_count(reader, 10, count) || count > kMaxKernelWrites) {
        return false;
    }
    Array<Name> kept(allocator);
    for (u32 index = 0; index < count; ++index) {
        AttributeDecl decl;
        decl.name = take_name(reader);
        const u16 type = reader.take_u16();
        const u8 precision = reader.take_u8();
        const bool read = reader.take_u8() != 0;
        const bool written = reader.take_u8() != 0;
        const bool elided = reader.take_u8() != 0;
        if (reader.failed() || type >= VfxTypeCount || out.find(decl.name) != nullptr ||
            precision == static_cast<u8>(Precision::Auto) ||
            precision > static_cast<u8>(Precision::Snorm16)) {
            return false;
        }
        decl.override_precision = static_cast<Precision>(precision);
        if (!out.touch(decl.name, type, read, written) || !out.declare(decl) ||
            (!elided && !kept.push_back(decl.name))) {
            return false;
        }
    }
    out.eliminate_dead(kept.span());
    return out.resolve(capacity) && out.digest() == reader.take_u64();
}

void put_step(RecordWriter& writer, const KernelStep& step) noexcept {
    writer.put_u16(static_cast<u16>(step.op)).put_u16(static_cast<u16>(step.type));
    writer.put_u16(step.a).put_u16(step.b).put_u16(step.c).put_u16(step.d).put_u16(step.dst);
    writer.put_f32(step.value.x).put_f32(step.value.y).put_f32(step.value.z);
    writer.put_f32(step.value.w).put_u32(step.value.mask).put_text(step.symbol.text());
}

/// An operand is a slot an earlier step filled: a program in order reads nothing it has not made.
[[nodiscard]] bool take_step(RecordReader& reader, u32 index, KernelStep& out) noexcept {
    out.op = static_cast<OpId>(reader.take_u16());
    out.type = static_cast<TypeId>(reader.take_u16());
    bool ordered = true;
    for (u16* operand : {&out.a, &out.b, &out.c, &out.d}) {
        *operand = reader.take_u16();
        ordered = ordered && (*operand < index || *operand == kNoSlot);
    }
    out.dst = reader.take_u16();
    out.value.x = reader.take_f32();
    out.value.y = reader.take_f32();
    out.value.z = reader.take_f32();
    out.value.w = reader.take_f32();
    out.value.mask = reader.take_u32();
    out.symbol = take_name(reader);
    return !reader.failed() && ordered && out.dst == index && out.op < VfxOpCount &&
           out.type < VfxTypeCount;
}

void put_kernel(RecordWriter& writer, const VfxKernel& kernel) noexcept {
    writer.put_text(kernel.name().text()).put_u8(kernel.stages()).put_u64(kernel.digest());
    writer.put_u32(static_cast<u32>(kernel.program().size()));
    for (const KernelStep& step : kernel.program()) {
        put_step(writer, step);
    }
    writer.put_u32(static_cast<u32>(kernel.writes().size()));
    for (const KernelWrite& write : kernel.writes()) {
        writer.put_text(write.attribute.text());
    }
    writer.put_u32(static_cast<u32>(kernel.events().size()));
    for (const KernelEvent& event : kernel.events()) {
        writer.put_text(event.channel.text());
    }
    put_slots(writer, kernel.write_slots());
    put_slots(writer, kernel.event_slots());
    put_slots(writer, kernel.event_payload_slots());
    writer.put_u16(kernel.kill_slot()).put_u16(kernel.spawn_slot());
}

[[nodiscard]] bool take_program(RecordReader& reader, VfxKernel& out) noexcept {
    u32 steps = 0;
    if (!take_count(reader, 38, steps) || steps >= kNoSlot) {
        return false;
    }
    for (u32 index = 0; index < steps; ++index) {
        KernelStep step;
        if (!take_step(reader, index, step) || !KernelAccess::program(out).push_back(step)) {
            return false;
        }
    }
    KernelAccess::set_slots(out, steps);
    return true;
}

[[nodiscard]] bool take_effects(RecordReader& reader, VfxKernel& out) noexcept {
    u32 writes = 0;
    if (!take_count(reader, sizeof(u32), writes)) {
        return false;
    }
    for (u32 index = 0; index < writes; ++index) {
        if (!KernelAccess::writes(out).push_back({take_name(reader), index})) {
            return false;
        }
    }
    u32 events = 0;
    if (!take_count(reader, sizeof(u32), events)) {
        return false;
    }
    for (u32 index = 0; index < events; ++index) {
        if (!KernelAccess::events(out).push_back({take_name(reader), writes + index})) {
            return false;
        }
    }
    return true;
}

[[nodiscard]] bool take_kernel(RecordReader& reader, VfxKernel& out) noexcept {
    KernelAccess::set_name(out, take_name(reader));
    const u8 stages = reader.take_u8();
    if (reader.failed() || (stages & ~kStageBits) != 0) {
        return false;
    }
    for (u32 stage = 0; stage < static_cast<u32>(Stage::Count); ++stage) {
        if ((stages & (1U << stage)) != 0) {
            KernelAccess::add_stage(out, static_cast<Stage>(stage));
        }
    }
    KernelAccess::set_digest(out, reader.take_u64());
    if (!take_program(reader, out) || !take_effects(reader, out)) {
        return false;
    }
    const u32 slots = out.slot_count();
    if (!take_slots(reader, slots, KernelAccess::write_slots(out)) ||
        !take_slots(reader, slots, KernelAccess::event_slots(out)) ||
        !take_slots(reader, slots, KernelAccess::event_payload_slots(out))) {
        return false;
    }
    const u16 kill = reader.take_u16();
    const u16 spawn = reader.take_u16();
    KernelAccess::set_kill_slot(out, kill);
    KernelAccess::set_spawn_slot(out, spawn);
    return !reader.failed() && (kill < slots || kill == kNoSlot) &&
           (spawn < slots || spawn == kNoSlot);
}

void put_emitter(RecordWriter& writer, const CompiledEmitter& emitter) noexcept {
    writer.put_text(emitter.name().text()).put_u8(static_cast<u8>(emitter.path()));
    writer.put_u8(emitter.renderer()).put_u32(emitter.capacity()).put_u64(emitter.digest());
    put_layout(writer, emitter.layout());
    writer.put_u32(static_cast<u32>(emitter.kernels().size()));
    for (const VfxKernel& kernel : emitter.kernels()) {
        put_kernel(writer, kernel);
    }
}

[[nodiscard]] bool take_emitter(RecordReader& reader, Allocator& allocator,
                                CompiledEmitter& out) noexcept {
    CompiledAccess::set_name(out, take_name(reader));
    const u8 path = reader.take_u8();
    CompiledAccess::set_renderer(out, reader.take_u8());
    CompiledAccess::set_capacity(out, reader.take_u32());
    CompiledAccess::set_digest(out, reader.take_u64());
    if (reader.failed() || path > static_cast<u8>(SimulationPath::CpuRequired)) {
        return false;
    }
    CompiledAccess::set_path(out, static_cast<SimulationPath>(path));
    if (!take_layout(reader, out.capacity(), allocator, CompiledAccess::layout(out))) {
        return false;
    }
    u32 kernels = 0;
    if (!take_count(reader, 16, kernels)) {
        return false;
    }
    for (u32 index = 0; index < kernels; ++index) {
        VfxKernel kernel(allocator, vfx_domain());
        if (!take_kernel(reader, kernel) ||
            !CompiledAccess::kernels(out).push_back(std::move(kernel))) {
            return false;
        }
    }
    return true;
}

void put_declarations(RecordWriter& writer, const CompiledSystem& system) noexcept {
    const ScalabilityPolicy& policy = system.scalability();
    writer.put_text(system.name().text()).put_u8(static_cast<u8>(system.importance()));
    writer.put_f32(policy.min_spawn_scale).put_f32(policy.min_simulation_hz);
    writer.put_u32(policy.reserved_particles).put_u8(policy.may_drop_sorting ? 1 : 0);
    writer.put_u8(policy.may_reduce_collision ? 1 : 0);
    writer.put_u8(policy.may_reduce_feature_level ? 1 : 0).put_u64(system.cook_key());
    writer.put_u32(static_cast<u32>(system.parameters().size()));
    for (const ParameterDecl& each : system.parameters()) {
        writer.put_text(each.name.text()).put_text(each.type.text());
        put_floats(writer, each.value);
        writer.put_u8(each.exposed ? 1 : 0).put_text(each.emitter.text());
        writer.put_text(each.shader_name.text());
    }
    writer.put_u32(static_cast<u32>(system.channels().size()));
    for (const EventChannelDecl& each : system.channels()) {
        writer.put_text(each.name.text()).put_u32(each.max_events_per_frame);
        writer.put_u32(each.max_chain_depth).put_u8(each.readback ? 1 : 0);
    }
}

[[nodiscard]] bool take_parameters(RecordReader& reader, CompiledSystem& out) noexcept {
    u32 count = 0;
    if (!take_count(reader, 33, count)) {
        return false;
    }
    for (u32 index = 0; index < count; ++index) {
        ParameterDecl each;
        each.name = take_name(reader);
        each.type = take_name(reader);
        for (f32& value : each.value) {
            value = reader.take_f32();
        }
        each.exposed = reader.take_u8() != 0;
        each.emitter = take_name(reader);
        each.shader_name = take_name(reader);
        if (!CompiledAccess::parameters(out).push_back(each)) {
            return false;
        }
    }
    return true;
}

[[nodiscard]] bool take_channels(RecordReader& reader, CompiledSystem& out) noexcept {
    u32 count = 0;
    if (!take_count(reader, 13, count)) {
        return false;
    }
    for (u32 index = 0; index < count; ++index) {
        EventChannelDecl each;
        each.name = take_name(reader);
        each.max_events_per_frame = reader.take_u32();
        each.max_chain_depth = reader.take_u32();
        each.readback = reader.take_u8() != 0;
        if (!CompiledAccess::channels(out).push_back(each)) {
            return false;
        }
    }
    return true;
}

[[nodiscard]] bool take_declarations(RecordReader& reader, CompiledSystem& out) noexcept {
    CompiledAccess::set_name(out, take_name(reader));
    const u8 importance = reader.take_u8();
    ScalabilityPolicy policy;
    policy.min_spawn_scale = reader.take_f32();
    policy.min_simulation_hz = reader.take_f32();
    policy.reserved_particles = reader.take_u32();
    policy.may_drop_sorting = reader.take_u8() != 0;
    policy.may_reduce_collision = reader.take_u8() != 0;
    policy.may_reduce_feature_level = reader.take_u8() != 0;
    CompiledAccess::set_scalability(out, policy);
    CompiledAccess::set_cook_key(out, reader.take_u64());
    if (reader.failed() || importance >= static_cast<u8>(ImportanceClass::Count)) {
        return false;
    }
    CompiledAccess::set_importance(out, static_cast<ImportanceClass>(importance));
    return take_parameters(reader, out) && take_channels(reader, out);
}

[[nodiscard]] bool take_system(RecordReader& reader, CompiledSystem& out) noexcept {
    u32 emitters = 0;
    if (!take_declarations(reader, out) || !take_count(reader, 32, emitters)) {
        return false;
    }
    for (u32 index = 0; index < emitters; ++index) {
        CompiledEmitter emitter(out.allocator());
        if (!take_emitter(reader, out.allocator(), emitter) ||
            !CompiledAccess::emitters(out).push_back(std::move(emitter))) {
            return false;
        }
    }
    return reader.complete();
}

}  // namespace

Status write_stored_system(const CompiledSystem& system, Array<u8>& out) noexcept {
    Array<u8> body(out.allocator());
    RecordWriter content(body);
    put_declarations(content, system);
    content.put_u32(static_cast<u32>(system.emitters().size()));
    for (const CompiledEmitter& emitter : system.emitters()) {
        put_emitter(content, emitter);
    }
    if (!content.status()) {
        return content.status();
    }
    out.clear();
    RecordWriter writer(out);
    return writer.put_u32(kMagic)
        .put_u32(kStoredSystemVersion)
        .put_u32(graph::kIrVersion)
        .put_u64(hash_bytes(body.data(), body.size(), 0))
        .put_text({reinterpret_cast<const char*>(body.data()), body.size()})
        .status();
}

Expected<CompiledSystem, Error> read_stored_system(Span<const u8> bytes,
                                                   Allocator& allocator) noexcept {
    RecordReader file(bytes);
    if (file.take_u32() != kMagic) {
        return fail(ErrorCode::InvalidArgument, "a stored effect is not in this format");
    }
    const u32 version = file.take_u32();
    const u32 ir = file.take_u32();
    if (!file.failed() && (version != kStoredSystemVersion || ir != graph::kIrVersion)) {
        return fail(ErrorCode::Unsupported,
                    "a stored effect is of another version; package the world again");
    }
    const u64 recorded = file.take_u64();
    const std::string_view body = file.take_text();
    if (!file.complete() || recorded != hash_bytes(body.data(), body.size(), 0)) {
        return fail(ErrorCode::InvalidArgument, kDamaged);
    }
    RecordReader reader({reinterpret_cast<const u8*>(body.data()), body.size()});
    CompiledSystem system(allocator);
    if (!take_system(reader, system)) {
        return fail(ErrorCode::InvalidArgument, kDamaged);
    }
    return system;
}

}  // namespace cy::vfx
