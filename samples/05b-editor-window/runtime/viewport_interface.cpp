// SPDX-License-Identifier: MIT
#include "viewport_interface.h"

#include <cy/core/base/diagnostic_sink.h>
#include <cy/ui/render/text_atlas.h>

#include "authored_ui.h"

namespace cy::sample::editor_window {

void ViewportInterface::bind(abi::Host& host) noexcept {
    ui_ = std::make_unique<play::PlayUi>(*allocator_);
    if (Status started = ui_->start(); !started) {
        // The game plays without one, and its behaviours are told so.
        emit_diagnostic(DiagnosticSeverity::Warning, "play", started.error().message);
        ui_.reset();
        return;
    }
    atlas_revision_ = ~u64{0};
    ui_->bind(host);
}

void ViewportInterface::clear() noexcept {
    ui_.reset();
}

Status ViewportInterface::frame(f32 seconds, Vec2 window, const CyInputPointer& pointer,
                                const std::function<void(const CyUiEvent&)>& deliver) noexcept {
    return ui_ == nullptr ? ok() : play::AuthoredUi::route(*ui_, seconds, window, pointer, deliver);
}

Status ViewportInterface::create(const OverlayTarget& target) noexcept {
    if (!ui::render::UiRenderer::supported(*target.device)) {
        return ok();
    }
    ui::render::UiRendererDescription description;
    description.width = target.width;
    description.height = target.height;
    description.output_format = target.format;
    return renderer_.create(*target.device, description);
}

Status ViewportInterface::declare(const rendering::pipeline::FrameRecorder& /*recorder*/,
                                  Span<const rendering::ResourceId> /*skinned*/,
                                  rendering::assembly::FrameSinks& sinks) noexcept {
    if (!shown_ || ui_ == nullptr || !renderer_.ready()) {
        return ok();
    }
    if (Status settled = ui_->settle(); !settled) {
        return settled;
    }
    const Vec2 size = ui_->viewport();
    ui::FlattenReport flattened{};
    if (Status flat = ui::flatten(ui_->store(), ui::Rect{0.0F, 0.0F, size.x, size.y}, buffer_,
                                  flattened, &ui_->text());
        !flat) {
        return flat;
    }
    // After the text is laid out, which is what puts new glyphs on the pages.
    if (const u64 revision = ui_->text().atlas_revision(); revision != atlas_revision_) {
        atlas_revision_ = revision;
        if (Status uploaded = ui::render::upload_text_atlases(renderer_, ui_->text()); !uploaded) {
            return uploaded;
        }
    }
    // The game's pixels are the picture's (`ScriptRuntime::set_picture`).
    if (Status submitted = renderer_.submit(buffer_, 1.0F); !submitted) {
        return submitted;
    }
    sinks.ui = renderer_.stage();
    return ok();
}

}  // namespace cy::sample::editor_window
