// SPDX-License-Identifier: MIT
#pragma once
// The interface an authored world's game draws with: what a host that has one lends
// `AuthoredPlay`. A host without one binds none, and a behaviour that makes a widget is told the
// service is unavailable.

#include <cy/abi/host.h>
#include <cy/core/base/expected.h>
#include <cy/core/math/vec.h>
#include <cy/core/memory/array.h>
#include <cy/game_backend/world_bar.h>

#include <functional>

namespace cy::game_backend {

class PlayInterface {
public:
    virtual ~PlayInterface() = default;

    /// Becomes `host`'s interface service. Before a behaviour is made.
    virtual void bind(abi::Host& host) noexcept = 0;
    /// The game stopped: everything its behaviours made is gone from the screen.
    virtual void clear() noexcept = 0;
    /// Once a frame, before the behaviours' `onUpdate`: lay out over `window`, route `pointer`, and
    /// hand each event to `deliver`, so a click reaches its owner in the frame it was made.
    [[nodiscard]] virtual Status frame(
        f32 seconds, Vec2 window, const CyInputPointer& pointer,
        const std::function<void(const CyUiEvent&)>& deliver) noexcept = 0;
    /// The bars of the frame being made, drawn under every widget. One without a way to draws none.
    virtual void show_bars(Span<const WorldBar> /*bars*/) noexcept {}
    /// Whether the pointer is over a widget, and so not over the world.
    [[nodiscard]] virtual bool pointer_over() const noexcept = 0;
};

}  // namespace cy::game_backend
