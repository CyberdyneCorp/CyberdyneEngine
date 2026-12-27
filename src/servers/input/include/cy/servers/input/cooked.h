// SPDX-License-Identifier: MIT
#pragma once
// Cooked input tables: what an authored input asset becomes, and how the runtime installs it.
//
// `input-and-actions` — "Input assets and cooking": actions, contexts, bindings, processors and
// triggers "SHALL be authored as assets and **cooked**: names resolved to stable identifiers,
// control paths resolved to device and control identifiers, and processor chains flattened into
// compact tables. Runtime SHALL perform no string lookup, path parsing, or asset search in the
// evaluation path."
//
// --- THE TWO HALVES, AND WHICH ONE LIVES HERE ----------------------------------------------------
//
// The COOK — reading a `.cyinput` source, resolving every name against the asset's identity
// manifest and every control path through `cook::parse_control_path` — is a build step and lives
// with the other importers (`tools/import/include/cy/import/input_map.h`). It writes the bytes
// below into the derived data cache.
//
// The RUNTIME half is this file: the bytes' layout, their reader, and `install_input_tables`, which
// declares the actions and registers the contexts exactly as a hand-written host would. What the
// reader touches is numbers: an action's stable id, a control's device kind and code, a processor's
// kind and two floats. The only text in the payload is each action's and context's NAME, kept for
// diagnostics and the rebinding menu, and the setting a `SettingScale` modifier names — both
// interned at install, which is load time, never in `resolve_tick`.
//
// --- WHY A BINDING NAMES AN ACTION BY ITS INDEX IN THE TABLE ------------------------------------
//
// `Binding::action` is the dense runtime `ActionId`, which is not persistent (action.h). In the
// payload it is the index of the action in this table instead, and `install_input_tables` maps it
// to whatever dense id the registry hands back. So a game that declares a few actions in code
// before installing a cooked table still gets every binding pointed at the right action.

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/memory/allocator.h>
#include <cy/core/memory/array.h>
#include <cy/core/values/name.h>
#include <cy/servers/input/action.h>
#include <cy/servers/input/binding.h>

namespace cy::input {

class InputServer;

/// The payload's version. Moved whenever the layout below changes; a reader refuses another one.
inline constexpr u32 kCookedInputVersion = 2;

/// One action, as cooked.
struct CookedAction {
    Name name;
    /// From the asset's identity manifest. Never derived from `name`.
    ActionStableId stable_id;
    ActionValueType type = ActionValueType::Digital;
    f32 buffer_window_seconds = 0.0F;
    bool in_command_frame = false;
};

/// One context, as cooked: a name, a default priority and a run of `InputTables::bindings`.
struct CookedContext {
    Name name;
    i32 priority = 0;
    CursorMode cursor = CursorMode::Held;
    u32 first_binding = 0;
    u32 binding_count = 0;
};

/// The cooked form of one input asset. `Binding::action` is an index into `actions`.
struct InputTables {
    explicit InputTables(Allocator& allocator) noexcept
        : actions(allocator), contexts(allocator), bindings(allocator) {}

    Array<CookedAction> actions;
    Array<CookedContext> contexts;
    Array<Binding> bindings;
};

/// Write `tables` as the cooked payload: little-endian, field by field, with no padding and no
/// pointer, so the bytes are the same on every machine that cooks the same asset.
[[nodiscard]] Status encode_input_tables(const InputTables& tables, Array<u8>& out) noexcept;

/// Read a cooked payload. Refuses another version, a truncated payload, an enumerator out of range
/// and a binding naming an action the table does not have.
[[nodiscard]] Status decode_input_tables(Span<const u8> bytes, InputTables& out) noexcept;

/// What installing a table produced: the dense id of each of its actions, in table order, and the
/// handle of each of its contexts.
struct InstalledInput {
    explicit InstalledInput(Allocator& allocator) noexcept
        : actions(allocator), contexts(allocator) {}

    Array<ActionId> actions;
    Array<ContextHandle> contexts;

    /// The handle of the context cooked under `name`, or a null handle. Load time, not evaluation.
    [[nodiscard]] ContextHandle context(const InputTables& tables, Name name) const noexcept;
};

/// Declare every action of `tables` on `server` and register every context, before
/// `finalize_declarations()`. Contexts are registered, not pushed: which are on a user's stack is
/// the game's to say, at the priority it chooses or at `CookedContext::priority`.
///
/// Call it after any action the game declares in code and before `finalize_declarations()`, which
/// sizes each user's records from the final action count.
[[nodiscard]] Status install_input_tables(InputServer& server, const InputTables& tables,
                                          Allocator& allocator, InstalledInput& out) noexcept;

}  // namespace cy::input
