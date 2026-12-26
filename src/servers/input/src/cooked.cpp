// SPDX-License-Identifier: MIT
// Cooked input tables: the payload's layout, its reader, and installing it. See cooked.h.
//
// THE LAYOUT, in order, every integer little-endian and every float its IEEE 754 bits as a u32:
//
//   "CYIN" u32 version
//   u32 action count     { text name, u32 stable id, u8 type, f32 buffer window, u8 in frame }
//   u32 context count    { text name, i32 priority, u8 cursor, u32 first binding, u32 binding count
//   } u32 binding count    { u32 action index, u8 kind, u8 interpretation, u8 schemes, u8 consume,
//                          u8 components, u8 processors,
//                          components × { u8 device kind, u16 code, f32 × 3 weight },
//                          processors × { u8 kind, f32 a, f32 b },
//                          u8 modifier kind, text modifier key, f32 modifier fallback,
//                          u8 trigger kind, f32 actuation, f32 duration, f32 threshold }
//
// where `text` is a u16 byte length and the bytes. Written field by field, never as a struct, so
// padding and the host's byte order never reach the cache.

#include <cy/servers/input/cooked.h>

#include <cy/servers/input/server.h>

#include <algorithm>
#include <cstring>

namespace cy::input {
namespace {

constexpr u8 kMagic[4] = {'C', 'Y', 'I', 'N'};

class Writer {
public:
    explicit Writer(Array<u8>& out) noexcept : out_(&out) {}

    void u8v(u8 value) noexcept { ok_ = ok_ && out_->push_back(value).has_value(); }
    void u16v(u16 value) noexcept {
        u8v(static_cast<u8>(value & 0xFFU));
        u8v(static_cast<u8>(value >> 8U));
    }
    void u32v(u32 value) noexcept {
        for (u32 shift = 0; shift < 32U; shift += 8U) {
            u8v(static_cast<u8>((value >> shift) & 0xFFU));
        }
    }
    void f32v(f32 value) noexcept {
        u32 bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        u32v(bits);
    }
    void text(Name name) noexcept {
        const std::string_view view = name.text();
        u16v(static_cast<u16>(view.size()));
        for (const char c : view) {
            u8v(static_cast<u8>(c));
        }
    }
    [[nodiscard]] bool ok() const noexcept { return ok_; }

private:
    Array<u8>* out_;
    bool ok_ = true;
};

class Reader {
public:
    explicit Reader(Span<const u8> bytes) noexcept : bytes_(bytes) {}

    [[nodiscard]] u8 u8v() noexcept {
        if (at_ >= bytes_.size()) {
            ok_ = false;
            return 0;
        }
        return bytes_[at_++];
    }
    [[nodiscard]] u16 u16v() noexcept {
        const u16 low = u8v();
        return static_cast<u16>(low | static_cast<u16>(u8v() << 8U));
    }
    [[nodiscard]] u32 u32v() noexcept {
        u32 value = 0;
        for (u32 shift = 0; shift < 32U; shift += 8U) {
            value |= static_cast<u32>(u8v()) << shift;
        }
        return value;
    }
    [[nodiscard]] f32 f32v() noexcept {
        const u32 bits = u32v();
        f32 value = 0.0F;
        std::memcpy(&value, &bits, sizeof(value));
        return value;
    }
    [[nodiscard]] Name text() noexcept {
        const u16 length = u16v();
        if (!ok_ || bytes_.size() - at_ < length) {
            ok_ = false;
            return Name{};
        }
        const auto* start = reinterpret_cast<const char*>(bytes_.data() + at_);
        at_ += length;
        return length == 0 ? Name{} : Name::intern(std::string_view(start, length));
    }
    /// A u8 that must be below `count`; anything else fails the read.
    [[nodiscard]] u8 enumerator(u32 count) noexcept {
        const u8 value = u8v();
        ok_ = ok_ && value < count;
        return value;
    }
    [[nodiscard]] bool ok() const noexcept { return ok_; }
    [[nodiscard]] bool done() const noexcept { return at_ == bytes_.size(); }

private:
    Span<const u8> bytes_;
    usize at_ = 0;
    bool ok_ = true;
};

/// `Interpretation` has no `Count`; Rate is its last enumerator.
constexpr u32 kInterpretations = static_cast<u32>(Interpretation::Rate) + 1U;

void write_binding(Writer& out, const Binding& binding) noexcept {
    out.u32v(binding.action);
    out.u8v(static_cast<u8>(binding.kind));
    out.u8v(static_cast<u8>(binding.interpretation));
    out.u8v(binding.schemes);
    out.u8v(binding.consume ? 1U : 0U);
    out.u8v(binding.component_count);
    out.u8v(binding.processor_count);
    for (u8 index = 0; index < binding.component_count; ++index) {
        const BindingComponent& component = binding.components[index];
        out.u8v(static_cast<u8>(component.control.kind));
        out.u16v(component.control.code);
        out.f32v(component.weight.x);
        out.f32v(component.weight.y);
        out.f32v(component.weight.z);
    }
    for (u8 index = 0; index < binding.processor_count; ++index) {
        out.u8v(static_cast<u8>(binding.processors[index].kind));
        out.f32v(binding.processors[index].a);
        out.f32v(binding.processors[index].b);
    }
    out.u8v(static_cast<u8>(binding.modifier.kind));
    out.text(binding.modifier.key);
    out.f32v(binding.modifier.fallback);
    out.u8v(static_cast<u8>(binding.trigger.kind));
    out.f32v(binding.trigger.actuation_threshold);
    out.f32v(binding.trigger.duration_seconds);
    out.f32v(binding.trigger.threshold);
}

void read_components(Reader& in, Binding& binding) noexcept {
    for (u8 index = 0; index < binding.component_count; ++index) {
        BindingComponent& component = binding.components[index];
        component.control.kind =
            static_cast<DeviceKind>(in.enumerator(static_cast<u32>(DeviceKind::Count)));
        component.control.code = in.u16v();
        component.weight.x = in.f32v();
        component.weight.y = in.f32v();
        component.weight.z = in.f32v();
    }
    for (u8 index = 0; index < binding.processor_count; ++index) {
        binding.processors[index].kind =
            static_cast<ProcessorKind>(in.enumerator(static_cast<u32>(ProcessorKind::Count)));
        binding.processors[index].a = in.f32v();
        binding.processors[index].b = in.f32v();
    }
}

[[nodiscard]] bool read_binding(Reader& in, u32 action_count, Binding& binding) noexcept {
    binding.action = in.u32v();
    binding.kind = static_cast<BindingKind>(in.enumerator(static_cast<u32>(BindingKind::Count)));
    binding.interpretation = static_cast<Interpretation>(in.enumerator(kInterpretations));
    binding.schemes = in.u8v();
    binding.consume = in.u8v() != 0;
    binding.component_count = in.u8v();
    binding.processor_count = in.u8v();
    if (binding.component_count > kMaxComponents || binding.processor_count > kMaxProcessors) {
        return false;
    }
    read_components(in, binding);
    binding.modifier.kind =
        static_cast<ModifierKind>(in.enumerator(static_cast<u32>(ModifierKind::Count)));
    binding.modifier.key = in.text();
    binding.modifier.fallback = in.f32v();
    binding.trigger.kind =
        static_cast<TriggerKind>(in.enumerator(static_cast<u32>(TriggerKind::Count)));
    binding.trigger.actuation_threshold = in.f32v();
    binding.trigger.duration_seconds = in.f32v();
    binding.trigger.threshold = in.f32v();
    return in.ok() && binding.action < action_count;
}

[[nodiscard]] bool read_header(Reader& in) noexcept {
    for (const u8 expected : kMagic) {
        if (in.u8v() != expected) {
            return false;
        }
    }
    return in.u32v() == kCookedInputVersion && in.ok();
}

[[nodiscard]] Status read_actions(Reader& in, InputTables& out) noexcept {
    const u32 count = in.u32v();
    for (u32 index = 0; index < count && in.ok(); ++index) {
        CookedAction action;
        action.name = in.text();
        action.stable_id = ActionStableId{in.u32v()};
        action.type =
            static_cast<ActionValueType>(in.enumerator(static_cast<u32>(ActionValueType::Count)));
        action.buffer_window_seconds = in.f32v();
        action.in_command_frame = in.u8v() != 0;
        if (Status pushed = out.actions.push_back(action); !pushed) {
            return pushed;
        }
    }
    return ok();
}

[[nodiscard]] Status read_contexts(Reader& in, InputTables& out) noexcept {
    const u32 count = in.u32v();
    for (u32 index = 0; index < count && in.ok(); ++index) {
        CookedContext context;
        context.name = in.text();
        context.priority = static_cast<i32>(in.u32v());
        context.cursor =
            static_cast<CursorMode>(in.enumerator(static_cast<u32>(CursorMode::Free) + 1U));
        context.first_binding = in.u32v();
        context.binding_count = in.u32v();
        if (Status pushed = out.contexts.push_back(context); !pushed) {
            return pushed;
        }
    }
    return ok();
}

[[nodiscard]] Status read_bindings(Reader& in, InputTables& out) noexcept {
    const u32 count = in.u32v();
    const auto actions = static_cast<u32>(out.actions.size());
    for (u32 index = 0; index < count && in.ok(); ++index) {
        Binding binding;
        if (!read_binding(in, actions, binding)) {
            return fail(ErrorCode::InvalidArgument,
                        "input: a cooked binding is malformed or names an action the table lacks");
        }
        if (Status pushed = out.bindings.push_back(binding); !pushed) {
            return pushed;
        }
    }
    return ok();
}

/// Every context's run of bindings lies inside the binding table.
[[nodiscard]] bool contexts_fit(const InputTables& tables) noexcept {
    const auto bindings = static_cast<u64>(tables.bindings.size());
    return std::ranges::all_of(tables.contexts, [bindings](const CookedContext& context) {
        return static_cast<u64>(context.first_binding) + context.binding_count <= bindings;
    });
}

[[nodiscard]] Expected<ContextHandle, Error> register_one(InputServer& server,
                                                          const InputTables& tables,
                                                          const CookedContext& cooked,
                                                          const InstalledInput& installed,
                                                          Allocator& allocator) noexcept {
    MappingContext context(allocator);
    context.set_name(cooked.name);
    context.set_cursor(cooked.cursor);
    for (u32 index = 0; index < cooked.binding_count; ++index) {
        Binding binding = tables.bindings[cooked.first_binding + index];
        binding.action = installed.actions[binding.action];
        if (Status added = context.add(binding); !added) {
            return make_unexpected(added.error());
        }
    }
    return server.register_context(std::move(context));
}

}  // namespace

Status encode_input_tables(const InputTables& tables, Array<u8>& out) noexcept {
    Writer writer(out);
    for (const u8 byte : kMagic) {
        writer.u8v(byte);
    }
    writer.u32v(kCookedInputVersion);
    writer.u32v(static_cast<u32>(tables.actions.size()));
    for (const CookedAction& action : tables.actions) {
        writer.text(action.name);
        writer.u32v(action.stable_id.value);
        writer.u8v(static_cast<u8>(action.type));
        writer.f32v(action.buffer_window_seconds);
        writer.u8v(action.in_command_frame ? 1U : 0U);
    }
    writer.u32v(static_cast<u32>(tables.contexts.size()));
    for (const CookedContext& context : tables.contexts) {
        writer.text(context.name);
        writer.u32v(static_cast<u32>(context.priority));
        writer.u8v(static_cast<u8>(context.cursor));
        writer.u32v(context.first_binding);
        writer.u32v(context.binding_count);
    }
    writer.u32v(static_cast<u32>(tables.bindings.size()));
    for (const Binding& binding : tables.bindings) {
        write_binding(writer, binding);
    }
    return writer.ok() ? ok() : fail(ErrorCode::OutOfMemory, "input: could not grow the payload");
}

Status decode_input_tables(Span<const u8> bytes, InputTables& out) noexcept {
    Reader in(bytes);
    if (!read_header(in)) {
        return fail(ErrorCode::InvalidArgument,
                    "input: not a cooked input table of this version; re-cook the asset");
    }
    if (Status read = read_actions(in, out); !read) {
        return read;
    }
    if (Status read = read_contexts(in, out); !read) {
        return read;
    }
    if (Status read = read_bindings(in, out); !read) {
        return read;
    }
    if (!in.ok() || !in.done() || !contexts_fit(out)) {
        return fail(ErrorCode::InvalidArgument,
                    "input: a cooked input table is truncated or malformed");
    }
    return ok();
}

ContextHandle InstalledInput::context(const InputTables& tables, Name name) const noexcept {
    for (usize index = 0; index < tables.contexts.size() && index < contexts.size(); ++index) {
        if (tables.contexts[index].name == name) {
            return contexts[index];
        }
    }
    return ContextHandle{};
}

Status install_input_tables(InputServer& server, const InputTables& tables, Allocator& allocator,
                            InstalledInput& out) noexcept {
    for (const CookedAction& cooked : tables.actions) {
        ActionDeclaration declaration;
        declaration.name = cooked.name;
        declaration.stable_id = cooked.stable_id;
        declaration.type = cooked.type;
        declaration.buffer_window_seconds = cooked.buffer_window_seconds;
        declaration.in_command_frame = cooked.in_command_frame;
        Expected<ActionId, Error> declared = server.actions().declare(declaration);
        if (!declared) {
            return make_unexpected(declared.error());
        }
        if (Status pushed = out.actions.push_back(*declared); !pushed) {
            return pushed;
        }
    }
    for (const CookedContext& cooked : tables.contexts) {
        Expected<ContextHandle, Error> registered =
            register_one(server, tables, cooked, out, allocator);
        if (!registered) {
            return make_unexpected(registered.error());
        }
        if (Status pushed = out.contexts.push_back(*registered); !pushed) {
            return pushed;
        }
    }
    return ok();
}

}  // namespace cy::input
