// SPDX-License-Identifier: MIT
// `script.behaviour.exports` — the inspector's view of a Swift behaviour: each `@Export` property
// with the kind it crosses the ABI as and its range, read from the module through ABI 1.22's
// `behaviour_export` description. `swift-scripting`'s "Behaviour programming model".
//
// THE WIRE. Request: `u32 format (1), text behaviour`. Reply: `u32 format, text behaviour,
// u32 count`, then per export `text name, u32 CyVarType, u8 ranged, f64 min, f64 max` — min and max
// are zero when `ranged` is 0. A behaviour nobody registered is refused with
// `script.behaviour.unknown`; a host with no built module with `script.behaviour.unavailable`.
//
// An authored override is a field of the node's `ScriptBehaviour` component named as the export is
// (`class` names the behaviour). It saves with the world because it IS the world; Play applies it
// through `BehaviourRuntime::set_export`, which converts and range-checks it before the instance
// sees it. The editor's own commands write it (`script.set-export`,
// editor/crates/cy-editor-services).
#pragma once

#include <cy/abi/cy_abi.h>
#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/memory/array.h>

#include <string_view>

namespace cy::editor {

/// The version both sides of `script.behaviour.exports` write first; a request of another is
/// refused.
inline constexpr u32 kBehaviourWireFormat = 1;

/// Where the descriptions come from: the hosted runtime's loaded game module.
class BehaviourCatalogue {
public:
    BehaviourCatalogue() = default;
    virtual ~BehaviourCatalogue() = default;
    BehaviourCatalogue(const BehaviourCatalogue&) = delete;
    BehaviourCatalogue& operator=(const BehaviourCatalogue&) = delete;
    BehaviourCatalogue(BehaviourCatalogue&&) = delete;
    BehaviourCatalogue& operator=(BehaviourCatalogue&&) = delete;

    /// The exports of the registered behaviour `name`, in the module's order. The span lives until
    /// the module is unloaded or reloaded. NotFound for a behaviour nobody registered; Unavailable
    /// when there is no module to ask.
    [[nodiscard]] virtual Expected<Span<const CyExportDesc>, Error> exports(
        std::string_view name) noexcept = 0;
};

/// Why a `script.behaviour.*` request was not answered: a stable code and a sentence. Empty when it
/// was.
struct BehaviourRefusal {
    const char* code = nullptr;
    const char* detail = nullptr;

    [[nodiscard]] bool refused() const noexcept { return code != nullptr; }
};

/// Encode `exports` of `behaviour` as the reply above.
[[nodiscard]] Status encode_behaviour_exports(std::string_view behaviour,
                                              Span<const CyExportDesc> exports,
                                              Array<u8>& out) noexcept;

/// Answer one `script.behaviour.*` request into `reply`. `catalogue` may be null.
[[nodiscard]] BehaviourRefusal answer_behaviour(BehaviourCatalogue* catalogue,
                                                std::string_view operation, Span<const u8> payload,
                                                Array<u8>& reply) noexcept;

}  // namespace cy::editor
