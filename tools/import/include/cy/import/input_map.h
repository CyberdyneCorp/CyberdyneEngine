// SPDX-License-Identifier: MIT
#ifndef CY_IMPORT_INPUT_MAP_H
#define CY_IMPORT_INPUT_MAP_H
// Input assets: a `.cyinput` source cooked into the input server's tables.
//
// `input-and-actions` — "Input assets and cooking": "Actions, contexts, bindings, processors,
// triggers, and schemes SHALL be authored as assets and **cooked**: names resolved to stable
// identifiers, control paths resolved to device and control identifiers, and processor chains
// flattened into compact tables. ... Input assets SHALL participate in the derived data cache and
// the identity manifest like other content."
//
// --- WHY AN IMPORTER
// ------------------------------------------------------------------------------
//
// For the reason `primitive.h` gives: an input map that is an entry in `ImporterRegistry` reaches
// the same pipeline, the same `import_derivation_key` and the same `DerivedCache` as a glTF, and a
// re-cook happens exactly when the source, the identity manifest or this importer's version change.
// There is no second cache and no second key to keep honest. What leaves this module is the payload
// `cy/servers/input/cooked.h` reads; the runtime never sees the text below.
//
// --- THE SOURCE FORMAT
// ----------------------------------------------------------------------------
//
//     cyinput 1
//     identity fps.cyinput-ids                  the asset's identity manifest, beside it
//
//     action player.move Axis2 frame            name, value type, options: `frame`, `buffer <s>`
//     action player.jump Digital buffer 0.15
//
//     context gameplay priority 0
//     binding player.move Axis2D                action, kind, options: `schemes <A,B>`,
//       control keyboard/a -1 0                   `interpretation <Absolute|Delta|Rate>`,
//       control keyboard/d 1 0                    `passthrough` (does not consume)
//       control keyboard/s 0 -1
//       control keyboard/w 0 1
//     binding player.move Radial schemes Gamepad
//       control gamepad/leftStickX 1 0          a path, then the weight (default 1 0 0)
//       control gamepad/leftStickY 0 1
//       processor RadialDeadZone 0.15           kind, a, b
//       trigger Down actuation 0.001            kind, `actuation`, `duration`, `threshold`
//     binding camera.look Simple
//       control mouse/moveX
//       modifier SettingScale look.sensitivity 1   kind, the setting or state, the fallback
//
// Every enumerator is spelled as the runtime's own name function spells it (`Axis2D`,
// `RadialDeadZone`, `Hold`), so a cooked table and its source read the same. Indentation is
// decoration; `#` begins a comment. A keyword the format does not know, a control path the input
// layer has no control for, and an action nothing declared are ERRORS naming the line.
//
// --- THE IDENTITY MANIFEST ----------------------------------------------------------------------
//
//     cyinput-identity 1
//     next 4
//     action 1 player.move
//     action 2 player.jump
//     removed 3 player.dash
//
// The `identity/manifest.toml` rules, for input actions: an identifier is an OPAQUE NUMBER assigned
// on first sight — never a hash of the name — so a rename is a reviewed edit of this file's name
// and nothing else, and every saved rebinding profile keeps resolving. `removed` is a tombstone and
// its number is never issued again; `next` stays above every number ever issued. The cook REFUSES
// an action the manifest has not assigned, which is what keeps a shipping cook from inventing an
// identity; `assign_input_identities` is the step that assigns, and its output is a diff to review.

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/import/importer.h>
#include <cy/servers/input/cooked.h>

#include <string>
#include <string_view>
#include <vector>

namespace cy::import {

/// One line of an identity manifest.
struct InputIdentity {
    u32 id = 0;
    std::string name;
    bool removed = false;
};

/// A parsed identity manifest.
struct InputIdentityManifest {
    u32 next = 1;
    std::vector<InputIdentity> entries;

    /// The live identifier of `name`, or zero.
    [[nodiscard]] u32 find(std::string_view name) const noexcept;
};

/// Parse a manifest. On failure `line` (when given) names the offending line.
[[nodiscard]] Expected<InputIdentityManifest, Error> parse_input_identity(std::string_view text,
                                                                          u32* line = nullptr);

/// The manifest as text, in the order its entries were issued.
[[nodiscard]] std::string format_input_identity(const InputIdentityManifest& manifest);

/// Give every action `source` declares that `manifest` has not assigned the next identifier, and
/// return how many were assigned. The ONLY function that issues an identifier: the cook refuses an
/// unassigned action rather than calling this, so a new action is a reviewed manifest diff.
[[nodiscard]] Expected<u32, Error> assign_input_identities(std::string_view source,
                                                           InputIdentityManifest& manifest,
                                                           u32* line = nullptr);

/// The path of the identity manifest a source names on its `identity` line.
[[nodiscard]] Expected<std::string, Error> input_identity_path(std::string_view source,
                                                               u32* line = nullptr);

/// Cook a source against its manifest into `out`. On failure `line` names the source's line.
[[nodiscard]] Status cook_input_source(std::string_view source,
                                       const InputIdentityManifest& manifest,
                                       input::InputTables& out, u32* line = nullptr);

/// `.cyinput` → `AssetKind::Input`, through the pipeline every other importer uses. The identity
/// manifest is read through the resolver, so editing it invalidates the cooked tables by name.
class InputImporter final : public Importer {
public:
    [[nodiscard]] ImporterInfo info() const noexcept override;
    [[nodiscard]] OptionsSchema schema() const noexcept override;
    [[nodiscard]] Status import(const ImportRequest& request, ImportResult& out) noexcept override;
};

}  // namespace cy::import

#endif  // CY_IMPORT_INPUT_MAP_H
