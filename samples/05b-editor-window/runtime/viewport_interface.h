// SPDX-License-Identifier: MIT
#pragma once
// The interface a game played in the editor draws with: the toolkit a packaged game's window gives
// it (samples/play), drawn into the viewport's picture. Made anew for each Play, so nothing one run
// put on the screen is there in the next.

#include <cy/game_backend/play_interface.h>
#include <cy/ui/paint.h>
#include <cy/ui/render/ui_renderer.h>

#include <memory>

#include "frame_overlay.h"
#include "play_ui.h"

namespace cy::sample::editor_window {

class ViewportInterface final : public FrameOverlay, public game_backend::PlayInterface {
public:
    explicit ViewportInterface(Allocator& allocator) noexcept
        : allocator_(&allocator), renderer_(allocator), buffer_(allocator) {}

    void bind(abi::Host& host) noexcept override;
    void clear() noexcept override;
    [[nodiscard]] Status frame(
        f32 seconds, Vec2 window, const CyInputPointer& pointer,
        const std::function<void(const CyUiEvent&)>& deliver) noexcept override;
    void show_bars(Span<const game_backend::WorldBar> bars) noexcept override {
        if (ui_ != nullptr) {
            ui_->show_bars(bars);
        }
    }
    [[nodiscard]] bool pointer_over() const noexcept override {
        return ui_ != nullptr && ui_->pointer_over();
    }

    /// Whether the picture has it: the Game view's does, the Editor view's does not.
    void show(bool shown) noexcept { shown_ = shown; }
    [[nodiscard]] Status create(const OverlayTarget& target) noexcept override;
    [[nodiscard]] Status declare(const rendering::pipeline::FrameRecorder& recorder,
                                 Span<const rendering::ResourceId> skinned,
                                 rendering::assembly::FrameSinks& sinks) noexcept override;
    [[nodiscard]] const ui::render::UiRenderReport& report() const noexcept {
        return renderer_.report();
    }

private:
    Allocator* allocator_;
    std::unique_ptr<play::PlayUi> ui_;
    ui::render::UiRenderer renderer_;
    ui::PrimitiveBuffer buffer_;
    u64 atlas_revision_ = ~u64{0};
    bool shown_ = false;
};

}  // namespace cy::sample::editor_window
