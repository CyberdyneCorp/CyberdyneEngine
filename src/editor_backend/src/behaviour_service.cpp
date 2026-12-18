// SPDX-License-Identifier: MIT
// The `script.behaviour.*` operations. See cy/editor/behaviour_service.h.

#include <cy/editor/behaviour_service.h>

#include "service_wire.h"

namespace cy::editor {
namespace {

BehaviourRefusal refused(const char* code, const char* detail) noexcept {
    return BehaviourRefusal{code, detail};
}

BehaviourRefusal exports(BehaviourCatalogue* catalogue, Span<const u8> payload,
                         Array<u8>& reply) noexcept {
    wire::Reader reader(payload);
    const u32 format = reader.read_u32();
    const std::string_view behaviour = reader.read_text();
    if (!reader.complete() || behaviour.empty()) {
        return refused("script.request.malformed", "an export listing is format and a behaviour");
    }
    if (format != kBehaviourWireFormat) {
        return refused("script.schema.unsupported", "this engine reads behaviour format 1");
    }
    if (catalogue == nullptr) {
        return refused("script.behaviour.unavailable", "this host runs no Swift module");
    }
    Expected<Span<const CyExportDesc>, Error> listed = catalogue->exports(behaviour);
    if (!listed) {
        return listed.error().code == ErrorCode::NotFound
                   ? refused("script.behaviour.unknown",
                             "no loaded module registers that behaviour")
                   : refused("script.behaviour.unavailable", listed.error().message);
    }
    if (Status encoded = encode_behaviour_exports(behaviour, *listed, reply); !encoded) {
        return refused("script.behaviour.unavailable", encoded.error().message);
    }
    return {};
}

}  // namespace

Status encode_behaviour_exports(std::string_view behaviour, Span<const CyExportDesc> exports,
                                Array<u8>& out) noexcept {
    out.clear();
    wire::Writer writer(out);
    writer.u32v(kBehaviourWireFormat).text(behaviour).u32v(static_cast<u32>(exports.size()));
    for (const CyExportDesc& desc : exports) {
        const bool ranged = (desc.flags & CY_EXPORT_RANGE) != 0;
        writer.text(desc.name).u32v(desc.type).u8v(ranged ? 1 : 0);
        writer.f64v(ranged ? desc.range_min : 0.0).f64v(ranged ? desc.range_max : 0.0);
    }
    return writer.status();
}

BehaviourRefusal answer_behaviour(BehaviourCatalogue* catalogue, std::string_view operation,
                                  Span<const u8> payload, Array<u8>& reply) noexcept {
    if (operation == "script.behaviour.exports") {
        return exports(catalogue, payload, reply);
    }
    return refused("script.operation.unsupported", "this engine does not serve that operation");
}

}  // namespace cy::editor
