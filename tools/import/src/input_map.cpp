// SPDX-License-Identifier: MIT
// Input assets: the source format, the identity manifest, and the importer. See input_map.h.
//
// The parser is a line at a time: split into words, dispatch on the first, and write into the
// action, context or binding the line belongs to. A line that is not understood stops the cook and
// names itself, because an input map that silently dropped a binding is a key that does nothing
// and a cache that faithfully keeps it doing nothing.

#include <cy/import/input_map.h>

#include <cy/core/memory/system_allocator.h>
#include <cy/servers/input/types.h>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace cy::import {
namespace {

constexpr std::string_view kSourceMagic = "cyinput";
constexpr std::string_view kIdentityMagic = "cyinput-identity";
constexpr std::string_view kExtensions[] = {".cyinput"};
constexpr assets::AssetKind kProduces[] = {assets::AssetKind::Input};

using Words = std::vector<std::string_view>;

[[nodiscard]] constexpr bool is_blank(char c) noexcept {
    return c == ' ' || c == '\t' || c == '\r';
}

/// One line's words, its comment already removed.
[[nodiscard]] Words split_words(std::string_view line) {
    Words words;
    usize at = 0;
    while (at < line.size()) {
        while (at < line.size() && is_blank(line[at])) {
            ++at;
        }
        const usize start = at;
        while (at < line.size() && !is_blank(line[at])) {
            ++at;
        }
        if (at > start) {
            words.push_back(line.substr(start, at - start));
        }
    }
    return words;
}

/// The lines of `text`, each split into words, comments removed. Empty lines are kept as empty so
/// a line number is an index plus one.
[[nodiscard]] std::vector<Words> split_lines(std::string_view text) {
    std::vector<Words> lines;
    while (true) {
        const usize end = text.find('\n');
        const std::string_view line = text.substr(0, end);
        lines.push_back(split_words(line.substr(0, line.find('#'))));
        if (end == std::string_view::npos) {
            break;
        }
        text = text.substr(end + 1U);
    }
    return lines;
}

/// The index of the first line with words, or the line count when there is none.
[[nodiscard]] usize first_content(const std::vector<Words>& lines) noexcept {
    usize index = 0;
    while (index < lines.size() && lines[index].empty()) {
        ++index;
    }
    return index;
}

/// True when `w` is exactly `<magic> 1`.
[[nodiscard]] bool is_magic(const Words& w, std::string_view magic) noexcept {
    return w.size() == 2 && w[0] == magic && w[1] == "1";
}

[[nodiscard]] bool parse_u32(std::string_view text, u32& out) noexcept {
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), out);
    return error == std::errc{} && end == text.data() + text.size();
}

/// A finite decimal number. `strtof` also reads infinities, not-a-numbers and base sixteen.
[[nodiscard]] bool parse_f32(std::string_view text, f32& out) {
    if (text.empty() || text.find_first_not_of("0123456789+-.eE") != std::string_view::npos) {
        return false;
    }
    const std::string copy(text);
    char* end = nullptr;
    out = std::strtof(copy.c_str(), &end);
    return end == copy.c_str() + copy.size() && std::isfinite(out);
}

/// The enumerator whose runtime name is `text`; false when there is none. `name` is the enum's own
/// name function, so the source format spells everything exactly as a diagnostic does.
template <typename Enum>
[[nodiscard]] bool enum_named(std::string_view text, u32 count, const char* (*name)(Enum) noexcept,
                              Enum& out) noexcept {
    for (u32 index = 0; index < count; ++index) {
        const auto candidate = static_cast<Enum>(index);
        if (text == name(candidate)) {
            out = candidate;
            return true;
        }
    }
    return false;
}

[[nodiscard]] Unexpected<Error> refuse(u32* line, u32 number, const char* why) {
    if (line != nullptr) {
        *line = number;
    }
    return fail(ErrorCode::InvalidArgument, why);
}

// --- The identity manifest -----------------------------------------------------------------------

[[nodiscard]] bool identity_entry(const Words& w, InputIdentity& out) {
    if (w.size() != 3 || (w[0] != "action" && w[0] != "removed") || !parse_u32(w[1], out.id) ||
        out.id == 0) {
        return false;
    }
    out.name = std::string(w[2]);
    out.removed = w[0] == "removed";
    return true;
}

[[nodiscard]] bool issued(const InputIdentityManifest& manifest, u32 id) noexcept {
    return std::ranges::any_of(manifest.entries,
                               [id](const InputIdentity& entry) { return entry.id == id; });
}

// --- The source ----------------------------------------------------------------------------------

/// The parser's state: the context and binding the next line adds to.
struct SourceState {
    const InputIdentityManifest* manifest = nullptr;
    input::InputTables* tables = nullptr;
    bool in_context = false;
    bool in_binding = false;
    std::vector<std::string> action_names;
    /// The line each binding began on, in table order.
    std::vector<u32> binding_lines;
};

[[nodiscard]] Status parse_action(SourceState& state, const Words& w) {
    if (w.size() < 3) {
        return fail(ErrorCode::InvalidArgument, "an action line is `action <name> <type> ...`");
    }
    input::CookedAction action;
    action.name = Name::intern(w[1]);
    if (!enum_named(w[2], static_cast<u32>(input::ActionValueType::Count),
                    &input::action_value_type_name, action.type)) {
        return fail(ErrorCode::InvalidArgument,
                    "an action's value type is not one the input "
                    "layer declares (Digital, Scalar, Axis2, Axis3)");
    }
    for (usize at = 3; at < w.size(); ++at) {
        if (w[at] == "frame") {
            action.in_command_frame = true;
        } else if (w[at] == "buffer" && at + 1 < w.size() &&
                   parse_f32(w[at + 1], action.buffer_window_seconds)) {
            ++at;
        } else {
            return fail(ErrorCode::InvalidArgument, "an action option is `frame` or `buffer <s>`");
        }
    }
    for (const std::string& existing : state.action_names) {
        if (existing == w[1]) {
            return fail(ErrorCode::AlreadyExists, "an action is declared twice");
        }
    }
    const u32 id = state.manifest->find(w[1]);
    if (id == 0) {
        return fail(ErrorCode::NotFound,
                    "an action the identity manifest has not assigned; assign it "
                    "(assign_input_identities) and review the manifest's diff");
    }
    action.stable_id = input::ActionStableId{id};
    state.action_names.emplace_back(w[1]);
    return state.tables->actions.push_back(action);
}

constexpr const char* kContextLine =
    "a context line is `context <name> [priority <n>] [cursor held|free]`";

/// The option at `at` and its value. Each may be said once, the priority first.
[[nodiscard]] Status parse_context_option(const Words& w, usize at, input::CookedContext& context) {
    const std::string_view value = at + 1 < w.size() ? w[at + 1] : std::string_view();
    if (at == 2 && w[at] == "priority" && !value.empty()) {
        const auto [end, error] =
            std::from_chars(value.data(), value.data() + value.size(), context.priority);
        return error == std::errc{} && end == value.data() + value.size()
                   ? ok()
                   : fail(ErrorCode::InvalidArgument, "a context's priority is an integer");
    }
    if (at + 2 == w.size() && w[at] == "cursor" && (value == "held" || value == "free")) {
        context.cursor = value == "free" ? input::CursorMode::Free : input::CursorMode::Held;
        return ok();
    }
    return fail(ErrorCode::InvalidArgument, kContextLine);
}

[[nodiscard]] Status parse_context(SourceState& state, const Words& w) {
    input::CookedContext context;
    if (w.size() < 2) {
        return fail(ErrorCode::InvalidArgument, kContextLine);
    }
    for (usize at = 2; at < w.size(); at += 2) {
        if (Status read = parse_context_option(w, at, context); !read) {
            return read;
        }
    }
    context.name = Name::intern(w[1]);
    context.first_binding = static_cast<u32>(state.tables->bindings.size());
    state.in_context = true;
    state.in_binding = false;
    return state.tables->contexts.push_back(context);
}

[[nodiscard]] bool parse_schemes(std::string_view list, u8& out) noexcept {
    out = 0;
    while (!list.empty()) {
        const usize comma = list.find(',');
        input::SchemeKind scheme{};
        if (!enum_named(list.substr(0, comma), static_cast<u32>(input::SchemeKind::Count),
                        &input::scheme_kind_name, scheme)) {
            return false;
        }
        out = static_cast<u8>(out | input::scheme_mask(scheme));
        list = comma == std::string_view::npos ? std::string_view{} : list.substr(comma + 1U);
    }
    return out != 0;
}

[[nodiscard]] bool parse_binding_option(const Words& w, usize& at, input::Binding& binding) {
    if (w[at] == "passthrough") {
        binding.consume = false;
        return true;
    }
    if (at + 1 >= w.size()) {
        return false;
    }
    if (w[at] == "schemes") {
        return parse_schemes(w[++at], binding.schemes);
    }
    if (w[at] == "interpretation") {
        constexpr u32 kInterpretations = static_cast<u32>(input::Interpretation::Rate) + 1U;
        return enum_named(w[++at], kInterpretations, &input::interpretation_name,
                          binding.interpretation);
    }
    return false;
}

[[nodiscard]] Status parse_binding(SourceState& state, const Words& w) {
    if (!state.in_context) {
        return fail(ErrorCode::InvalidArgument, "a binding before any context");
    }
    if (w.size() < 3) {
        return fail(ErrorCode::InvalidArgument, "a binding line is `binding <action> <kind> ...`");
    }
    input::Binding binding;
    binding.action = input::kInvalidAction;
    for (usize index = 0; index < state.action_names.size(); ++index) {
        if (state.action_names[index] == w[1]) {
            binding.action = static_cast<input::ActionId>(index);
        }
    }
    if (binding.action == input::kInvalidAction) {
        return fail(ErrorCode::NotFound, "a binding names an action no line above declares");
    }
    if (!enum_named(w[2], static_cast<u32>(input::BindingKind::Count), &input::binding_kind_name,
                    binding.kind)) {
        return fail(ErrorCode::InvalidArgument,
                    "a binding kind is Simple, Axis1D, Axis2D, Radial, "
                    "Chord or Sequence");
    }
    for (usize at = 3; at < w.size(); ++at) {
        if (!parse_binding_option(w, at, binding)) {
            return fail(ErrorCode::InvalidArgument,
                        "a binding option is `schemes <A,B>`, `interpretation <kind>` or "
                        "`passthrough`");
        }
    }
    state.in_binding = true;
    ++state.tables->contexts[state.tables->contexts.size() - 1].binding_count;
    return state.tables->bindings.push_back(binding);
}

[[nodiscard]] input::Binding& current(SourceState& state) noexcept {
    return state.tables->bindings[state.tables->bindings.size() - 1];
}

/// Up to three numbers after `first` into `out`, keeping `out`'s defaults for any not written.
[[nodiscard]] bool parse_numbers(const Words& w, usize first, f32* out, usize capacity) {
    if (w.size() > first + capacity) {
        return false;
    }
    for (usize at = first; at < w.size(); ++at) {
        if (!parse_f32(w[at], out[at - first])) {
            return false;
        }
    }
    return true;
}

[[nodiscard]] Status parse_control(SourceState& state, const Words& w) {
    input::Binding& binding = current(state);
    if (w.size() < 2 || binding.component_count == input::kMaxComponents) {
        return fail(ErrorCode::InvalidArgument,
                    "a control line is `control <path> [x y z]`, at most four per binding");
    }
    input::BindingComponent component;
    component.control = input::cook::parse_control_path(w[1]);
    if (!component.control.is_valid() || component.control.code == 0) {
        return fail(ErrorCode::NotFound, "a control path the input layer has no control for");
    }
    f32 weight[3] = {1.0F, 0.0F, 0.0F};
    if (!parse_numbers(w, 2, weight, 3)) {
        return fail(ErrorCode::InvalidArgument, "a control's weight is up to three numbers");
    }
    component.weight = Vec3{weight[0], weight[1], weight[2]};
    binding.components[binding.component_count++] = component;
    return ok();
}

[[nodiscard]] Status parse_processor(SourceState& state, const Words& w) {
    input::Binding& binding = current(state);
    input::Processor processor;
    if (w.size() < 2 || binding.processor_count == input::kMaxProcessors ||
        !enum_named(w[1], static_cast<u32>(input::ProcessorKind::Count),
                    &input::processor_kind_name, processor.kind) ||
        processor.kind == input::ProcessorKind::None) {
        return fail(ErrorCode::InvalidArgument,
                    "a processor line is `processor <kind> [a] [b]`, at most six per binding");
    }
    f32 parameters[2] = {0.0F, 0.0F};
    if (!parse_numbers(w, 2, parameters, 2)) {
        return fail(ErrorCode::InvalidArgument, "a processor takes up to two numbers");
    }
    processor.a = parameters[0];
    processor.b = parameters[1];
    binding.processors[binding.processor_count++] = processor;
    return ok();
}

[[nodiscard]] Status parse_modifier(SourceState& state, const Words& w) {
    input::Modifier& modifier = current(state).modifier;
    if (w.size() < 2 || w.size() > 4 ||
        !enum_named(w[1], static_cast<u32>(input::ModifierKind::Count), &input::modifier_kind_name,
                    modifier.kind)) {
        return fail(ErrorCode::InvalidArgument,
                    "a modifier line is `modifier <kind> [setting-or-state] [fallback]`");
    }
    if (w.size() >= 3) {
        modifier.key = Name::intern(w[2]);
    }
    if (w.size() == 4 && !parse_f32(w[3], modifier.fallback)) {
        return fail(ErrorCode::InvalidArgument, "a modifier's fallback is a number");
    }
    return ok();
}

[[nodiscard]] bool trigger_option(input::TriggerSpec& trigger, std::string_view key,
                                  std::string_view value) {
    if (key == "actuation") {
        return parse_f32(value, trigger.actuation_threshold);
    }
    if (key == "duration") {
        return parse_f32(value, trigger.duration_seconds);
    }
    return key == "threshold" && parse_f32(value, trigger.threshold);
}

[[nodiscard]] Status parse_trigger(SourceState& state, const Words& w) {
    input::TriggerSpec& trigger = current(state).trigger;
    const bool named =
        w.size() >= 2 && enum_named(w[1], static_cast<u32>(input::TriggerKind::Count),
                                    &input::trigger_kind_name, trigger.kind);
    if (!named || w.size() % 2 != 0) {
        return fail(ErrorCode::InvalidArgument,
                    "a trigger line is `trigger <kind> [actuation|duration|threshold <value>]...`");
    }
    for (usize at = 2; at + 1 < w.size(); at += 2) {
        if (!trigger_option(trigger, w[at], w[at + 1])) {
            return fail(ErrorCode::InvalidArgument,
                        "a trigger option is `actuation`, `duration` "
                        "or `threshold`, then a number");
        }
    }
    return ok();
}

/// A line inside a binding: its controls, processors, modifier and trigger.
[[nodiscard]] Status parse_binding_line(SourceState& state, const Words& w) {
    if (!state.in_binding) {
        return fail(ErrorCode::InvalidArgument,
                    "a control, processor, modifier or trigger line "
                    "outside a binding");
    }
    if (w[0] == "control") {
        return parse_control(state, w);
    }
    if (w[0] == "processor") {
        return parse_processor(state, w);
    }
    if (w[0] == "modifier") {
        return parse_modifier(state, w);
    }
    return parse_trigger(state, w);
}

[[nodiscard]] bool is_binding_line(std::string_view keyword) noexcept {
    return keyword == "control" || keyword == "processor" || keyword == "modifier" ||
           keyword == "trigger";
}

[[nodiscard]] Status parse_source_line(SourceState& state, const Words& w) {
    if (w[0] == "identity") {
        return w.size() == 2 ? ok() : fail(ErrorCode::InvalidArgument, "`identity <path>`");
    }
    if (w[0] == "action") {
        if (state.in_context) {
            return fail(ErrorCode::InvalidArgument, "every action is declared before any context");
        }
        return parse_action(state, w);
    }
    if (w[0] == "context") {
        return parse_context(state, w);
    }
    if (w[0] == "binding") {
        return parse_binding(state, w);
    }
    if (is_binding_line(w[0])) {
        return parse_binding_line(state, w);
    }
    return fail(ErrorCode::InvalidArgument, "a keyword the input format does not have");
}

/// The first binding with no control, or the binding count. It produces nothing: the same rule
/// `MappingContext::add` keeps at runtime, enforced where the line is.
[[nodiscard]] usize first_unbound(const input::InputTables& tables) noexcept {
    usize index = 0;
    while (index < tables.bindings.size() && tables.bindings[index].component_count != 0) {
        ++index;
    }
    return index;
}

/// The source's action names, for assignment: every `action` line's second word.
[[nodiscard]] Expected<std::vector<std::string>, Error> source_action_names(std::string_view source,
                                                                            u32* line) {
    const std::vector<Words> lines = split_lines(source);
    std::vector<std::string> names;
    for (usize index = 0; index < lines.size(); ++index) {
        const Words& w = lines[index];
        if (!w.empty() && w[0] == "action") {
            if (w.size() < 2) {
                return refuse(line, static_cast<u32>(index + 1), "an action line with no name");
            }
            names.emplace_back(w[1]);
        }
    }
    return names;
}

[[nodiscard]] std::string_view as_text(Span<const u8> bytes) noexcept {
    return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

[[nodiscard]] Status report_at(ImportResult& out, const char* code, const Error& error,
                               std::string_view file, u32 line) noexcept {
    char subject[ImportDiagnostic::kSubjectCapacity] = {};
    (void)std::snprintf(subject, sizeof(subject), "%.*s:%u", static_cast<int>(file.size()),
                        file.data(), line);
    return out.report(ImportSeverity::Error, code, error.message, subject);
}

}  // namespace

// --- The identity manifest -----------------------------------------------------------------------

u32 InputIdentityManifest::find(std::string_view name) const noexcept {
    for (const InputIdentity& entry : entries) {
        if (!entry.removed && entry.name == name) {
            return entry.id;
        }
    }
    return 0;
}

namespace {

/// One manifest line after the magic: `next`, or an entry. Refuses a duplicate id or live name.
[[nodiscard]] Status parse_identity_line(InputIdentityManifest& manifest, const Words& w,
                                         bool& next) {
    if (w[0] == "next" && w.size() == 2 && parse_u32(w[1], manifest.next)) {
        next = true;
        return ok();
    }
    InputIdentity entry;
    if (!identity_entry(w, entry)) {
        return fail(ErrorCode::InvalidArgument,
                    "an identity line is `action <id> <name>` or `removed <id> <name>`");
    }
    if (issued(manifest, entry.id) || (!entry.removed && manifest.find(entry.name) != 0)) {
        return fail(ErrorCode::AlreadyExists, "an identifier or a live name appears twice");
    }
    manifest.entries.push_back(std::move(entry));
    return ok();
}

/// The line number a failure at `index` reports, written where the caller asked for it.
Status at_line(Status status, u32* line, usize index) noexcept {
    if (!status && line != nullptr) {
        *line = static_cast<u32>(index + 1);
    }
    return status;
}

}  // namespace

Expected<InputIdentityManifest, Error> parse_input_identity(std::string_view text, u32* line) {
    const std::vector<Words> lines = split_lines(text);
    const usize first = first_content(lines);
    if (first == lines.size() || !is_magic(lines[first], kIdentityMagic)) {
        return refuse(line, static_cast<u32>(first + 1),
                      "an input identity manifest begins `cyinput-identity 1`");
    }
    InputIdentityManifest manifest;
    bool next = false;
    for (usize index = first + 1; index < lines.size(); ++index) {
        if (lines[index].empty()) {
            continue;
        }
        if (Status parsed = at_line(parse_identity_line(manifest, lines[index], next), line, index);
            !parsed) {
            return make_unexpected(parsed.error());
        }
    }
    if (!next) {
        return refuse(line, static_cast<u32>(lines.size()),
                      "an input identity manifest needs its magic line and a `next` line");
    }
    const bool recycles = std::ranges::any_of(
        manifest.entries, [&](const InputIdentity& entry) { return entry.id >= manifest.next; });
    if (recycles) {
        return refuse(line, 0,
                      "`next` is not above every identifier ever issued; lowering it would "
                      "recycle one");
    }
    return manifest;
}

std::string format_input_identity(const InputIdentityManifest& manifest) {
    std::string text = "cyinput-identity 1\n";
    text += "next " + std::to_string(manifest.next) + "\n";
    for (const InputIdentity& entry : manifest.entries) {
        text += entry.removed ? "removed " : "action ";
        text += std::to_string(entry.id) + " " + entry.name + "\n";
    }
    return text;
}

Expected<u32, Error> assign_input_identities(std::string_view source,
                                             InputIdentityManifest& manifest, u32* line) {
    Expected<std::vector<std::string>, Error> names = source_action_names(source, line);
    if (!names) {
        return make_unexpected(names.error());
    }
    u32 assigned = 0;
    for (const std::string& name : *names) {
        if (manifest.find(name) != 0) {
            continue;
        }
        manifest.entries.push_back(InputIdentity{manifest.next, name, false});
        ++manifest.next;
        ++assigned;
    }
    return assigned;
}

Expected<std::string, Error> input_identity_path(std::string_view source, u32* line) {
    const std::vector<Words> lines = split_lines(source);
    for (const Words& w : lines) {
        if (!w.empty() && w[0] == "identity" && w.size() == 2) {
            return std::string(w[1]);
        }
    }
    return refuse(line, 1, "an input asset names its identity manifest: `identity <path>`");
}

Status cook_input_source(std::string_view source, const InputIdentityManifest& manifest,
                         input::InputTables& out, u32* line) {
    const std::vector<Words> lines = split_lines(source);
    const usize first = first_content(lines);
    if (first == lines.size() || !is_magic(lines[first], kSourceMagic)) {
        return refuse(line, static_cast<u32>(first == lines.size() ? 1 : first + 1),
                      "an input asset begins `cyinput 1`");
    }
    SourceState state;
    state.manifest = &manifest;
    state.tables = &out;
    for (usize index = first + 1; index < lines.size(); ++index) {
        if (lines[index].empty()) {
            continue;
        }
        if (Status parsed = at_line(parse_source_line(state, lines[index]), line, index); !parsed) {
            return parsed;
        }
        if (lines[index][0] == "binding") {
            state.binding_lines.push_back(static_cast<u32>(index + 1));
        }
    }
    if (const usize unbound = first_unbound(out); unbound < out.bindings.size()) {
        return refuse(line, state.binding_lines[unbound], "a binding with no control");
    }
    return ok();
}

// --- The importer --------------------------------------------------------------------------------

ImporterInfo InputImporter::info() const noexcept {
    ImporterInfo info;
    info.name = "input";
    info.version = 2;
    info.extensions = Span<const std::string_view>(kExtensions);
    info.produces = Span<const assets::AssetKind>(kProduces);
    info.description =
        "Cooks a .cyinput input map — actions, contexts, bindings, processors, modifiers and "
        "triggers — into the input server's tables: every action's stable id from the asset's "
        "identity manifest, every control path resolved, every chain flattened. The runtime reads "
        "numbers and parses nothing.";
    return info;
}

OptionsSchema InputImporter::schema() const noexcept {
    return OptionsSchema{};
}

Status InputImporter::import(const ImportRequest& request, ImportResult& out) noexcept {
    const std::string_view source = as_text(request.bytes);
    const std::string_view file = request.source.view();
    u32 line = 0;
    Expected<std::string, Error> identity_path = input_identity_path(source, &line);
    if (!identity_path) {
        return report_at(out, "malformed-input", identity_path.error(), file, line);
    }
    // THROUGH THE RESOLVER, so the manifest is a recorded dependency: assigning or renaming an
    // action invalidates this asset's cooked tables, naming the manifest as the reason.
    Expected<Span<const u8>, Error> identity_bytes = request.resolver->read(*identity_path);
    if (!identity_bytes) {
        return out.report(ImportSeverity::Error, "missing-input-identity",
                          "the input asset's identity manifest could not be read", *identity_path);
    }
    Expected<InputIdentityManifest, Error> manifest =
        parse_input_identity(as_text(*identity_bytes), &line);
    if (!manifest) {
        return report_at(out, "malformed-input-identity", manifest.error(), *identity_path, line);
    }
    Allocator& allocator = system_allocator(MemoryDomain::Assets);
    input::InputTables tables(allocator);
    if (Status cooked = cook_input_source(source, *manifest, tables, &line); !cooked) {
        return report_at(out, "malformed-input", cooked.error(), file, line);
    }
    Array<u8> payload(allocator);
    if (Status encoded = input::encode_input_tables(tables, payload); !encoded) {
        return encoded;
    }
    return out.add(assets::AssetKind::Input, "input", std::move(payload), true);
}

}  // namespace cy::import
