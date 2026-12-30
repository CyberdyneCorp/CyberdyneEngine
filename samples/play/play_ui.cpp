// SPDX-License-Identifier: MIT
// play_ui.cpp — see play_ui.h.

#include "play_ui.h"

#include <cy/core/memory/ownership.h>
#include <cy/ui/input/text_keys.h>
#include <cy/ui/text/builtin_font.h>
#include <cy/ui/text/interface_font.h>
#include <cy_features.h>

#if defined(CY_TEXT)
#    include <cy/backends/text/complete_backend.h>
#endif

namespace cy::play {
namespace {

/// The first atlas page the interface's text is drawn from: the built-in font's one page, or the
/// interface font's coverage, distance-field and colour pages from here (`upload_text_atlases`).
constexpr u16 kTextPage = 1;

/// How long the saved settings wait for a game's menu to make its widgets: ten seconds at sixty
/// frames. A game with no menu has nothing to restore them into.
constexpr u32 kRestoreFrames = 600;

/// What is behind a health bar and round it.
constexpr u32 kBarBack = 0xD010'1418U;
constexpr f32 kBarEdge = 1.0F;

/// 0xRRGGBB, solid, as a primitive's colour.
[[nodiscard]] constexpr u32 solid(u32 colour) noexcept {
    return 0xFF00'0000U | colour;
}

/// The interface's text, and under all of it the bars: the content of the screen itself, which is
/// painted before anything on it.
class ScreenPainter final : public ui::ContentPainter {
public:
    ScreenPainter(ui::TextPainter& text, ui::ElementId screen,
                  Span<const game_backend::WorldBar> bars) noexcept
        : text_(&text), screen_(screen), bars_(bars) {}

    [[nodiscard]] Status paint_content(ui::ElementId element, const ui::Rect& rect,
                                       Array<ui::Primitive>& out) noexcept override {
        if (element != screen_) {
            return text_->paint_content(element, rect, out);
        }
        for (const game_backend::WorldBar& bar : bars_) {
            const Vec2 corner = bar.middle - (bar.size * 0.5F);
            ui::Primitive back;
            back.bounds = {corner.x - kBarEdge, corner.y - kBarEdge, bar.size.x + (2.0F * kBarEdge),
                           bar.size.y + (2.0F * kBarEdge)};
            back.colour = kBarBack;
            ui::Primitive full;
            full.bounds = {corner.x, corner.y, bar.size.x * bar.left, bar.size.y};
            full.colour = solid(bar.colour);
            if (Status kept = out.push_back(back); !kept) {
                return kept;
            }
            if (Status kept = out.push_back(full); !kept) {
                return kept;
            }
        }
        return ok();
    }

private:
    ui::TextPainter* text_;
    ui::ElementId screen_;
    Span<const game_backend::WorldBar> bars_;
};

}  // namespace

#if defined(CY_TEXT)
struct PlayUi::Backend {
    text::CompleteTextBackend complete;
};
#else
struct PlayUi::Backend {};
#endif

PlayUi::PlayUi(Allocator& allocator) noexcept
    : allocator_(&allocator),
      text_(allocator),
      store_(allocator),
      bars_(allocator),
      resume_(Name::intern("play-resume")),
      quit_(Name::intern("play-quit")) {
    settings_.mode = ui::ScaleMode::FixedPixel;
}

// The members go in reverse: the toolkit and the adapter before the store and the painter, the
// painter before the server it rasterises through, the server before its backend.
PlayUi::~PlayUi() = default;

Status PlayUi::start_text() noexcept {
#if defined(CY_TEXT)
    // THE INTERFACE FONT, a distance field, so a menu reads at any window size; the built-in
    // bitmap font behind it in the chain, and alone where the build has no complete text backend.
    backend_ = std::make_unique<Backend>();
    text::TextServerConfig config;
    config.atlas.initial_extent = 512;
    if (backend_->complete.start() && server_.start_with(config, backend_->complete) &&
        text_.start(server_, text::FontSource{ui::interface_font_bytes(), 0},
                    ui::interface_font_desc(), kTextPage, 16.0F)) {
        return ok();
    }
    server_.stop();
    backend_->complete.stop();
#endif
    if (Status started = server_.start(text::TextServerConfig{}); !started) {
        return started;
    }
    return text_.start(server_, ui::builtin_font(), kTextPage);
}

Status PlayUi::start() noexcept {
    if (Status text = start_text(); !text) {
        return text;
    }
    auto root = store_.create(ui::kNoElement, Name::intern("screen"));
    if (!root) {
        return make_unexpected(root.error());
    }
    root_ = *root;
    store_.layout_input(root_)->model = ui::LayoutModel::Absolute;
    adapter_ = std::make_unique<game_backend::UiAdapter>(*allocator_, store_, text_, root_);
    if (Status started = adapter_->start(); !started) {
        return started;
    }
    // ONE SCREEN: the toolkit's widgets under the same root as the elements, so a document's
    // anchors are the window's, as a HUD element's are.
    toolkit_ = std::make_unique<ui::Toolkit>(*allocator_, store_, text_);
    if (Status started = toolkit_->start(root_); !started) {
        return started;
    }
    resolver_ = std::make_unique<ui::FileDocumentResolver>(*allocator_, ".");
    adapter_->attach_toolkit(toolkit_.get(), resolver_.get());
    return ok();
}

void PlayUi::bind(abi::Host& host) noexcept {
    game_backend::bind(host, adapter_.get());
}

void PlayUi::unbind(abi::Host& host) noexcept {
    game_backend::bind(host, nullptr);
}

void PlayUi::clear() noexcept {
    adapter_->clear();
    bars_.clear();
    requests_ = UiRequests{};
}

Status PlayUi::frame(f32 seconds, Vec2 viewport, const UiPointer& pointer,
                     const std::function<void(const CyUiEvent&)>& deliver) noexcept {
    viewport_ = viewport;
    if (Status laid = adapter_->frame(seconds, settings_, viewport); !laid) {
        return laid;
    }
    if (Status routed =
            adapter_->route_pointer(pointer.position, pointer.pressed, pointer.released);
        !routed) {
        return routed;
    }
    restore();
    adapter_->drain_events([&](const CyUiEvent& event) noexcept {
        note(event);
        deliver(event);
    });
    return ok();
}

void PlayUi::show_bars(Span<const game_backend::WorldBar> bars) noexcept {
    bars_.clear();
    for (const game_backend::WorldBar& bar : bars) {
        // One that finds no room is not drawn.
        (void)bars_.push_back(bar);
    }
}

Status PlayUi::flatten(ui::PrimitiveBuffer& out) noexcept {
    ScreenPainter painter(text_, root_, bars_.span());
    ui::FlattenReport report{};
    return ui::flatten(store_, ui::Rect{0.0F, 0.0F, viewport_.x, viewport_.y}, out, report,
                       &painter);
}

void PlayUi::note(const CyUiEvent& event) noexcept {
    const ui::WidgetId widget = toolkit_->widget_of(game_backend::element_of(event.element));
    const Name id = toolkit_->id_of(widget);
    if (event.kind == CY_UI_EVENT_CHANGED && player_ != nullptr) {
        requests_.settings |= note_widget(id.text(), toolkit_->value(widget), *player_);
        return;
    }
    if (event.kind != CY_UI_EVENT_CLICK) {
        return;
    }
    requests_.resume = requests_.resume || id == resume_;
    requests_.quit = requests_.quit || id == quit_;
}

void PlayUi::track_settings(PlayerSettings* settings) noexcept {
    player_ = settings;
    restore_frames_ = settings != nullptr ? kRestoreFrames : 0U;
}

void PlayUi::restore() noexcept {
    if (restore_frames_ == 0U || player_ == nullptr) {
        return;
    }
    --restore_frames_;
    const std::vector<WidgetValue> values = widget_values(*player_);
    bool any = false;
    for (const WidgetValue& value : values) {
        const ui::WidgetId widget = toolkit_->find(toolkit_->root(), value.id);
        any = any || widget.is_valid();
        if (widget.is_valid()) {
            (void)toolkit_->change_value(widget, value.value);
        }
    }
    restore_frames_ = any ? 0U : restore_frames_;
}

Status PlayUi::settle() noexcept {
    return adapter_->layout(settings_, viewport_);
}

UiRequests PlayUi::take_requests() noexcept {
    const UiRequests taken = requests_;
    requests_ = UiRequests{};
    return taken;
}

u32 PlayUi::type(Span<const input::TextEvent> text, Span<const input::KeyEvent> keys) noexcept {
    const u32 taken = ui::type_into(*toolkit_, text, keys);
    typed_ += taken;
    return taken;
}

void PlayUi::attach_desktop(DisplayServer& display) noexcept {
    clipboard_ = std::make_unique<ui::SystemClipboard>(*allocator_, display);
    toolkit_->set_clipboard(clipboard_.get());
}

void PlayUi::place_text_input(DisplayServer& display, WindowId window) const noexcept {
    // Where it could not be placed the platform puts its candidates where it likes.
    (void)ui::place_text_input(display, window, *toolkit_, ui::resolve_scale(settings_, viewport_),
                               {});
}

bool PlayUi::wants_text_input() const noexcept {
    return toolkit_ != nullptr && toolkit_->wants_text_input();
}

bool PlayUi::pointer_over() const noexcept {
    return adapter_ != nullptr && adapter_->pointer_over();
}

}  // namespace cy::play
