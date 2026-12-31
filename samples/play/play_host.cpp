// SPDX-License-Identifier: MIT
// play_host.cpp — see play_host.h.

#include "play_host.h"

#include "loss_message.h"

#include <cy/platform/host_loop.h>
#include <cy/platform/sdl3_display_server.h>
#include <cy/platform/sdl3_event_injector.h>
#include <cy/platform/sdl3_input_source.h>
#include <cy/platform/sdl3_platform.h>
#include <cy/servers/audio/server.h>
#include <cy/ship/settings.h>

#include <algorithm>
#include <chrono>
#include <cstdio>

#include "bindings_file.h"
#include "input_script.h"

namespace cy::play {
namespace {

[[nodiscard]] f64 since_ms(std::chrono::steady_clock::time_point start) noexcept {
    return std::chrono::duration<f64, std::milli>(std::chrono::steady_clock::now() - start).count();
}

[[nodiscard]] FrameTimes summarise(std::vector<f64> samples) noexcept {
    FrameTimes times;
    if (samples.empty()) {
        return times;
    }
    times.frames = samples.size();
    f64 sum = 0.0;
    for (const f64 sample : samples) {
        sum += sample;
    }
    times.mean = sum / static_cast<f64>(samples.size());
    std::ranges::sort(samples);
    const auto at = [&](f64 quantile) {
        const auto index = static_cast<usize>(quantile * static_cast<f64>(samples.size() - 1U));
        return samples[index];
    };
    times.p50 = at(0.50);
    times.p99 = at(0.99);
    times.worst = samples.back();
    return times;
}

}  // namespace

/// The platform's half: SDL's process services, its display, its input and the injector a script
/// pushes through, and the presenter.
struct PlayHost::Platform {
    Sdl3Platform process;
    Sdl3DisplayServer display;
    Sdl3InputSource source;
    Sdl3EventInjector inject;
    InputScript script;
    WindowId window = kInvalidWindow;
    std::unique_ptr<Presenter> presenter;
    bool process_up = false;
    bool display_up = false;
};

PlayHost::PlayHost(Allocator& allocator) noexcept : allocator_(&allocator) {}

PlayHost::~PlayHost() {
    close();
}

DisplayServer& PlayHost::display() noexcept {
    return platform_->display;
}

rhi::Device* PlayHost::device() noexcept {
    return platform_ != nullptr && platform_->presenter != nullptr ? platform_->presenter->device()
                                                                   : nullptr;
}

void PlayHost::read_settings(PlayOptions& options) noexcept {
    if (options.settings == nullptr) {
        return;
    }
    SettingsLoad load = load_settings(options.settings);
    settings_ = std::move(load.settings);
    settings_source_ = load.source;
    report_.settings_source = load.source;
    if (!load.reason.empty()) {
        std::fprintf(stderr, "play: settings: %s: %s; the defaults are used\n", options.settings,
                     load.reason.c_str());
    }
    // A display named on the command line wins over the saved one.
    if (!options.window_given && settings_.window_width != 0U && settings_.window_height != 0U) {
        options.window_width = static_cast<i32>(settings_.window_width);
        options.window_height = static_cast<i32>(settings_.window_height);
    }
    // And is what the menu's restore shows and the file keeps.
    if (options.fullscreen_given) {
        settings_.fullscreen = options.fullscreen;
    } else {
        options.fullscreen = settings_.fullscreen;
    }
}

Status PlayHost::open(const PlayOptions& options) noexcept {
    options_ = options;
    read_settings(options_);
    if (options_.audio != AudioMode::Off) {
        audio_ = std::make_unique<PlayAudio>(
            PlayAudio::platform_device(*allocator_, options_.audio == AudioMode::Simulated));
    }
    ClockSettings settings;
    settings.fixed = options.fixed_clock;
    clock_ = FixedStepClock(settings);
    platform_ = std::make_unique<Platform>();
    Platform& platform = *platform_;
    if (Status started = platform.process.initialise(0, nullptr); !started) {
        return started;
    }
    platform.process_up = true;
    if (options.headless) {
        // Read by SDL when its video starts, below: the dummy driver's windows are real to SDL and
        // to everything above it, and draw nowhere.
        if (Status chosen = platform.process.set_environment_variable("SDL_VIDEODRIVER", "dummy");
            !chosen) {
            return chosen;
        }
        options_.draw = false;
    }
    if (Status started = platform.display.initialise(); !started) {
        return started;
    }
    platform.display_up = true;
    WindowDescription window;
    window.title = options.title;
    window.size = Extent{options_.window_width, options_.window_height};
    window.flags = WindowFlags::Resizable;
    window.mode = options_.fullscreen ? WindowMode::Fullscreen : WindowMode::Windowed;
    window.vsync = options.vsync ? VSyncMode::Enabled : VSyncMode::Disabled;
    const Expected<WindowId, Error> made = platform.display.create_window(window);
    if (!made) {
        return make_unexpected(made.error());
    }
    platform.window = *made;
    if (options.icon.pixels != nullptr) {
        const Status taken = platform.display.set_window_icon(platform.window, options.icon);
        // Copied: the display server reuses the buffer its message is in.
        icon_refused_ = taken ? "" : taken.error().message;
    }
    ui_ = std::make_unique<PlayUi>(*allocator_);
    if (Status started = ui_->start(); !started) {
        return started;
    }
    ui_->attach_desktop(platform.display);
    if (options.input_script != nullptr) {
        if (Status loaded = platform.script.load(options.input_script); !loaded) {
            return loaded;
        }
    }
    open_ = true;
    if (!options_.draw) {
        return ok();
    }
    // Without the Vulkan renderer the presenter is presenter_unavailable.cpp's, and refuses.
    platform.presenter = std::make_unique<Presenter>(*allocator_);
    PresenterOptions presenting;
    presenting.vsync = options.vsync;
    presenting.validation = options.validation;
    presenting.overlap = options.overlap;
    presenting.srgb_picture = options.srgb_picture;
    presenting.pipelines = options.pipelines;
    presenting.application = options.title;
    return platform.presenter->start(platform.display, platform.window, ui_.get(), presenting);
}

Status PlayHost::attach(PlayGame& game) noexcept {
    game_ = &game;
    Platform& platform = *platform_;
    input::InputServer& input = game.input();
    // A script is the run's only hand: the desktop's own mouse is held in relative mode here, and
    // what it moved would be added to the script's.
    platform.source.read_script_only(options_.input_script != nullptr);
    if (Status attached = platform.source.attach(input); !attached) {
        return attached;
    }
    // EXPLICIT ASSIGNMENT, which `input-and-actions` requires: the platform registered the
    // keyboard and the mouse unassigned, and this host gives them to its one player.
    const Nanoseconds now = platform.process.monotonic_nanoseconds();
    for (const input::DeviceId device : {platform.source.keyboard(), platform.source.mouse()}) {
        if (Status assigned = input.assign(device, 0, now); !assigned) {
            return assigned;
        }
    }
    // The saved rebinding first, then a rebinding file over it.
    if (options_.settings != nullptr) {
        if (const std::string why = restore_bindings(input, 0, settings_); !why.empty()) {
            std::fprintf(stderr, "play: settings: %s\n", why.c_str());
        }
        ui_->track_settings(&settings_);
    }
    if (Status mixed = attach_audio(game); !mixed) {
        return mixed;
    }
    if (options_.bindings != nullptr) {
        const BindingsResult rebound = apply_bindings_file(input, 0, options_.bindings);
        if (!rebound.error.empty()) {
            std::fprintf(stderr, "play: %s: %s\n", options_.bindings, rebound.error.c_str());
            return fail(ErrorCode::InvalidArgument, "the rebinding file was refused");
        }
        std::fprintf(stderr, "play: %u binding(s) from %s\n", rebound.applied, options_.bindings);
    }
    return ok();
}

Status PlayHost::attach_audio(PlayGame& game) noexcept {
    audio::AudioServer* server = game.audio_server();
    // Only where there is a device or a player's volumes: a headless run with neither mixes as a
    // scripted one does.
    if (server == nullptr || (audio_ == nullptr && options_.settings == nullptr)) {
        return ok();
    }
    if (Status attached = mix_.attach(*server, game.audio_adapter()); !attached) {
        return attached;
    }
    mix_.apply(settings_);
    return ok();
}

Status PlayHost::meet_new_world() noexcept {
    if (options_.settings != nullptr) {
        ui_->track_settings(&settings_);
    }
    return attach_audio(*game_);
}

void PlayHost::apply_settings(u32 changed) noexcept {
    if (changed == kNoChange) {
        return;
    }
    settings_dirty_ = true;
    if ((changed & kVolumeChanged) != 0U) {
        mix_.apply(settings_);
    }
    // The window as it is: a restore that names the mode it opened in changes nothing.
    if ((changed & kDisplayChanged) != 0U && settings_.fullscreen != options_.fullscreen) {
        options_.fullscreen = settings_.fullscreen;
        (void)platform_->display.set_window_mode(platform_->window, settings_.fullscreen
                                                                        ? WindowMode::Fullscreen
                                                                        : WindowMode::Windowed);
    }
}

void PlayHost::write_settings() noexcept {
    if (options_.settings == nullptr) {
        return;
    }
    if (game_ != nullptr) {
        if (const std::string why = capture_bindings(game_->input(), 0, settings_); !why.empty()) {
            std::fprintf(stderr, "play: settings: %s\n", why.c_str());
        }
    }
    if (!settings_.fullscreen) {
        const Vec2 size = viewport();
        settings_.window_width = static_cast<u32>(size.x);
        settings_.window_height = static_cast<u32>(size.y);
    }
    if (const std::string why = save_settings(options_.settings, settings_, settings_source_);
        !why.empty()) {
        std::fprintf(stderr, "play: settings: %s: %s\n", options_.settings, why.c_str());
        return;
    }
    settings_source_ = SettingsSource::File;
    settings_dirty_ = false;
    ++report_.settings_saves;
    if (options_.ship_settings == nullptr) {
        return;
    }
    // A packaged game's display flags come from settings.cfg ahead of everything else: the
    // player's choice is written there too, or the next launch would undo it.
    const std::string size =
        std::to_string(settings_.window_width) + "x" + std::to_string(settings_.window_height);
    std::string error;
    if (!ship::store_setting(options_.ship_settings, "window", size, error) ||
        !ship::store_setting(options_.ship_settings, "fullscreen",
                             settings_.fullscreen ? "on" : "off", error)) {
        std::fprintf(stderr, "play: settings: %s\n", error.c_str());
    }
}

void PlayHost::assign_gamepads() noexcept {
    input::InputServer& input = game_->input();
    const input::DeviceRegistry& devices = input.devices();
    for (u32 index = 0; index < devices.count(); ++index) {
        const input::DeviceRecord& record = devices.at(index);
        if (record.connected && record.description.kind == input::DeviceKind::Gamepad &&
            record.user == input::kNoUser) {
            (void)input.assign(record.id, 0, platform_->process.monotonic_nanoseconds());
        }
    }
}

void PlayHost::scan_pause_keys() noexcept {
    // EACH EVENT ONCE: the window is scanned every frame, and a paused frame drains it at the same
    // tick, so the scan is keyed on the server's resolution count rather than on the tick.
    const input::InputServer& input = game_->input();
    if (input.resolutions() != scanned_window_) {
        scanned_window_ = input.resolutions();
        scanned_ = 0;
    }
    const auto& pending = input.pending();
    for (usize index = scanned_; index < pending.size(); ++index) {
        if (toggles_pause(input, pending[index], pause_.paused())) {
            pause_.toggle();
            report_.resumes += pause_.paused() ? 0U : 1U;
        }
    }
    scanned_ = pending.size();
}

Status PlayHost::window_events() noexcept {
    Platform& platform = *platform_;
    WindowEvent event;
    while (platform.display.poll_event(event)) {
        switch (event.type) {
            case WindowEventType::CloseRequested:
                report_.closed = true;
                platform.process.request_exit(0);
                break;
            case WindowEventType::FocusLost:
                if (options_.pause_on_focus_loss) {
                    pause_.focus_lost();
                }
                break;
            case WindowEventType::FocusGained:
                pause_.focus_gained();
                break;
            case WindowEventType::Resized:
                ++report_.resizes;
                if (platform.presenter != nullptr) {
                    if (Status resized = platform.presenter->resize(event.size); !resized) {
                        return resized;
                    }
                }
                break;
            default:
                break;
        }
    }
    return ok();
}

void PlayHost::hold_mouse() noexcept {
    Platform& platform = *platform_;
    // A game that points at things keeps the cursor (`input::CursorMode`).
    const bool hold =
        pause_.hold_mouse() && game_->input().cursor_mode(0) == input::CursorMode::Held;
    if (hold == held_ || !platform.display.has_feature(Feature::RelativeMouse)) {
        return;
    }
    if (platform.display.set_window_relative_mouse(platform.window, hold)) {
        held_ = hold;
        report_.relative_mouse = report_.relative_mouse || hold;
    }
}

void PlayHost::sync_text_input() noexcept {
    const bool typing = ui_->wants_text_input();
    if (typing) {
        ui_->place_text_input(platform_->display, platform_->window);
    }
    if (typing == typing_) {
        return;
    }
    // A platform with no text services refuses; the field then simply receives nothing, which is
    // the same as a player not typing, so the refusal is not the run's failure.
    if (platform_->display.set_window_text_input(platform_->window, typing)) {
        typing_ = typing;
        report_.text_input = report_.text_input || typing;
    }
}

Vec2 PlayHost::viewport() const noexcept {
    const Expected<Extent, Error> size = platform_->display.window_size(platform_->window);
    if (!size || size->width <= 0 || size->height <= 0) {
        return Vec2{static_cast<f32>(options_.window_width),
                    static_cast<f32>(options_.window_height)};
    }
    return Vec2{static_cast<f32>(size->width), static_cast<f32>(size->height)};
}

Status PlayHost::simulate(const StepPlan& plan, Nanoseconds now) noexcept {
    if (pause_.paused()) {
        ++report_.paused_frames;
        return game_->drain(now);
    }
    for (u32 tick = 0; tick < plan.ticks; ++tick) {
        const bool again = game_->starts_over();
        if (Status ticked = game_->tick(now); !ticked) {
            return ticked;
        }
        // Asked in the frame before, or by an earlier tick of this one.
        if (again && !game_->starts_over()) {
            if (Status met = meet_new_world(); !met) {
                return met;
            }
        }
    }
    report_.ticks += plan.ticks;
    report_.max_ticks_in_frame = std::max(report_.max_ticks_in_frame, plan.ticks);
    report_.dropped_ticks += plan.dropped;
    return ok();
}

Status PlayHost::present_frame(f64& waited_ms) noexcept {
    waited_ms = 0.0;
    Platform& platform = *platform_;
    if (platform.presenter == nullptr && !options_.draw_unseen) {
        return ok();
    }
    const Expected<PresentSource, Error> picture = game_->draw();
    if (!picture) {
        return make_unexpected(picture.error());
    }
    if (platform.presenter == nullptr) {
        return ok();
    }
    const bool capture = options_.capture_every != 0U && frame_ % options_.capture_every == 0U;
    const Expected<PresentResult, Error> shown = platform.presenter->present(*picture, capture);
    if (!shown) {
        return make_unexpected(shown.error());
    }
    report_.presented += shown->presented ? 1U : 0U;
    waited_ms = shown->present_ms;
    if (capture && shown->presented && on_capture) {
        const Presenter& presenter = *platform.presenter;
        const std::vector<u32>& pixels = presenter.captured();
        if (Status written = on_capture(frame_, Span<const u32>(pixels.data(), pixels.size()),
                                        presenter.captured_width(), presenter.captured_height());
            !written) {
            return written;
        }
        ++report_.captured;
    }
    return ok();
}

bool PlayHost::watched() const noexcept {
    return !options_.headless && options_.input_script == nullptr && options_.frame_limit == 0 &&
           options_.capture_every == 0;
}

void PlayHost::record_time(const FramePhases& phases) noexcept {
    const bool warm = frame_ < options_.warm_frames;
    if (options_.frame_log != nullptr) {
        log_.add(frame_, warm, phases, game_->frame_scopes());
    }
    if (warm) {
        return;
    }
    frame_ms_.push_back(phases.whole);
    work_ms_.push_back(phases.work());
}

Status PlayHost::frame() noexcept {
    Platform& platform = *platform_;
    const auto started = std::chrono::steady_clock::now();
    const bool was_paused = pause_.paused();
    ScriptTarget target;
    target.inject = &platform.inject;
    target.native_window = platform.display.native_window_id(platform.window);
    target.display = &platform.display;
    target.window = static_cast<u32>(platform.window);
    const Expected<bool, Error> scripted = platform.script.run(frame_, target);
    if (!scripted) {
        return make_unexpected(scripted.error());
    }
    platform.display.pump_events();
    if (Status handled = window_events(); !handled) {
        return handled;
    }
    scan_pause_keys();
    if (pause_.paused() && game_->starts_over()) {
        pause_.resume();
        ++report_.resumes;
    }
    assign_gamepads();
    hold_mouse();
    const Nanoseconds now = platform.process.monotonic_nanoseconds();
    const f64 wall =
        last_ == 0 ? clock_.settings().step_seconds : static_cast<f64>(now - last_) / 1.0e9;
    last_ = now;
    if (audio_ != nullptr) {
        audio_->pump(wall);
    }
    const StepPlan plan = clock_.advance(wall, pause_.paused());
    FramePhases phases;
    phases.input = since_ms(started);
    if (Status simulated = simulate(plan, now); !simulated) {
        return simulated;
    }
    phases.simulate = since_ms(started) - phases.input;
    FrameClock clock;
    clock.seconds = plan.frame_seconds;
    clock.interpolation = plan.interpolation;
    clock.ticks = pause_.paused() ? 0U : plan.ticks;
    clock.paused = pause_.paused();
    clock.closing = report_.closed;
    clock.viewport = viewport();
    if (Status framed = game_->frame(clock); !framed) {
        return framed;
    }
    sync_text_input();
    const f64 framed_at = since_ms(started);
    phases.update = framed_at - phases.input - phases.simulate;
    const UiRequests requests = ui_->take_requests();
    apply_settings(requests.settings);
    if (requests.resume && pause_.paused()) {
        pause_.resume();
        ++report_.resumes;
    }
    // The menu closed on a change: kept now, not only at the end, which a crash would not reach.
    if (was_paused && !pause_.paused() && settings_dirty_) {
        write_settings();
    }
    if (requests.quit) {
        report_.quit_by_menu = true;
        platform.process.request_exit(0);
    }
    if (Status shown = present_frame(phases.present); !shown) {
        return shown;
    }
    phases.whole = since_ms(started);
    phases.draw = phases.whole - framed_at - phases.present;
    record_time(phases);
    ++frame_;
    if (*scripted || game_->finished()) {
        platform.process.request_exit(0);
    }
    return ok();
}

bool PlayHost::wants_fast_cores() const noexcept {
    return options_.cores == MainThreadCores::Fast ||
           (options_.cores == MainThreadCores::WhenDrawing && options_.draw);
}

Expected<PlayReport, Error> PlayHost::run() noexcept {
    if (!open_ || game_ == nullptr) {
        return fail(ErrorCode::InvalidArgument, "open the play host and attach a game first");
    }
    HostLoopOptions loop;
    loop.frame_limit = options_.frame_limit;
    // The device starts now: the game's sounds have their buses (`attach`).
    if (audio_ != nullptr) {
        audio_->release();
    }
    // Last, so that the game's workers and the device's threads were made by a thread that had the
    // whole machine.
    MainThreadPlacement cores;
    if (wants_fast_cores()) {
        (void)cores.place();
    }
    const HostLoopResult ran = run_host_loop(platform_->process, loop, [this, &cores] {
        if (failure_) {
            failure_ = frame();
        }
        if (!failure_) {
            platform_->process.request_exit(1);
        }
        cores.tick(last_);
    });
    cores.release();
    report_.cores = cores.report();
    write_settings();
    if (audio_ != nullptr) {
        report_.audio = audio_->report();
    }
    if (!failure_) {
        if (rhi::Device* const drawn = device(); drawn != nullptr && drawn->is_lost()) {
            tell_device_lost(platform_->display, platform_->window, options_.title, watched());
        }
        return make_unexpected(failure_.error());
    }
    report_.frames = ran.frames;
    report_.pauses = pause_.pauses();
    report_.focus_pauses = pause_.focus_pauses();
    report_.events_forwarded = platform_->source.forwarded();
    report_.events_injected = platform_->inject.pushed();
    report_.events_turned_away = platform_->source.turned_away();
    report_.text_events = platform_->source.text_events();
    report_.text_typed = ui_->typed();
    if (options_.frame_log != nullptr && !log_.write(options_.frame_log)) {
        std::fprintf(stderr, "play: the frame log %s could not be written\n", options_.frame_log);
    }
    report_.frame = summarise(frame_ms_);
    report_.work = summarise(work_ms_);
    const Vec2 size = viewport();
    report_.window_width = static_cast<u32>(size.x);
    report_.window_height = static_cast<u32>(size.y);
    if (platform_->presenter != nullptr) {
        report_.validation_errors = platform_->presenter->validation_errors();
    }
    return report_;
}

void PlayHost::close() noexcept {
    if (platform_ == nullptr) {
        return;
    }
    Platform& platform = *platform_;
    // The input source closes the pads it opened BEFORE the injector detaches its virtual one:
    // SDL frees a virtual joystick's device when it is detached, and a gamepad still open on it
    // would then be closed through freed memory.
    platform.source.detach();
    platform.inject.detach_gamepad();
    platform.presenter.reset();
    ui_.reset();
    if (platform.window != kInvalidWindow) {
        (void)platform.display.set_window_relative_mouse(platform.window, false);
        platform.display.destroy_window(platform.window);
        platform.window = kInvalidWindow;
    }
    if (platform.display_up) {
        platform.display.shutdown();
    }
    if (platform.process_up) {
        platform.process.shutdown();
    }
    platform_.reset();
    // Last: a game host's mixer borrows it, and is gone by now.
    audio_.reset();
    open_ = false;
}

}  // namespace cy::play
