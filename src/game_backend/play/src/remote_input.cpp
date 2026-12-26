// SPDX-License-Identifier: MIT
#include <cy/game_backend/remote_input.h>
#include <cy/servers/input/types.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <utility>

namespace cy::game_backend {
namespace {

/// The most events a batch holds: what the server's window accumulates between two ticks.
constexpr u32 kMostEvents = input::InputServerConfig{}.event_capacity;

/// Reads the batch's fields, and nothing past its end.
class Reader {
public:
    explicit Reader(Span<const u8> bytes) noexcept : bytes_(bytes) {}

    [[nodiscard]] bool byte(u8& out) noexcept {
        if (at_ >= bytes_.size()) {
            return false;
        }
        out = bytes_[at_++];
        return true;
    }

    [[nodiscard]] bool word(u32& out) noexcept {
        if (bytes_.size() - at_ < 4) {
            return false;
        }
        out = 0;
        for (u32 lane = 0; lane < 4; ++lane) {
            out |= static_cast<u32>(bytes_[at_++]) << (lane * 8U);
        }
        return true;
    }

    [[nodiscard]] bool text(std::string_view& out) noexcept {
        u32 length = 0;
        if (!word(length) || bytes_.size() - at_ < length) {
            return false;
        }
        out = {reinterpret_cast<const char*>(bytes_.data() + at_), length};
        at_ += length;
        return true;
    }

    [[nodiscard]] bool at_end() const noexcept { return at_ == bytes_.size(); }

private:
    Span<const u8> bytes_;
    usize at_ = 0;
};

/// Whether a control stays where it was put until it is let go, unlike the mouse's motion.
[[nodiscard]] bool is_held_control(input::Control control) noexcept {
    return control.kind == input::DeviceKind::Keyboard ||
           control.code <= static_cast<u16>(input::MouseControl::Extra2);
}

[[nodiscard]] Expected<input::DeviceId, Error> connect_device(input::InputServer& server,
                                                              input::DeviceKind kind,
                                                              std::string_view name,
                                                              Nanoseconds now) noexcept {
    input::DeviceDescription description;
    description.kind = kind;
    description.display_name = Name::intern(name);
    description.hardware_id = description.display_name;
    auto device = server.devices().connect(description, now);
    if (!device) {
        return device;
    }
    if (Status assigned = server.assign(*device, 0, now); !assigned) {
        return make_unexpected(assigned.error());
    }
    return device;
}

}  // namespace

Status RemoteInput::refuse(std::string why) noexcept {
    problem_ = std::move(why);
    return fail(ErrorCode::InvalidArgument, "the game input was refused");
}

Status RemoteInput::connect(Nanoseconds now) noexcept {
    if (connected_) {
        return ok();
    }
    const auto keyboard =
        connect_device(*server_, input::DeviceKind::Keyboard, "editor keyboard", now);
    if (!keyboard) {
        return make_unexpected(keyboard.error());
    }
    const auto mouse = connect_device(*server_, input::DeviceKind::Mouse, "editor mouse", now);
    if (!mouse) {
        return make_unexpected(mouse.error());
    }
    keyboard_ = *keyboard;
    mouse_ = *mouse;
    connected_ = true;
    return ok();
}

Status RemoteInput::decode(u32 schema_version, Span<const u8> batch, bool& focused,
                           std::vector<Event>& out) noexcept {
    if (schema_version != kRemoteInputSchema) {
        return refuse("game input schema " + std::to_string(schema_version) +
                      " is not one this runtime reads; it reads schema " +
                      std::to_string(kRemoteInputSchema));
    }
    Reader reader(batch);
    u8 focus = 0;
    u32 count = 0;
    if (!reader.byte(focus) || focus > 1 || !reader.word(count) || count > kMostEvents) {
        return refuse("the game input batch has no readable header");
    }
    focused = focus == 1;
    for (u32 index = 0; index < count; ++index) {
        std::string_view path;
        u32 bits = 0;
        if (!reader.text(path) || !reader.word(bits)) {
            return refuse("the game input batch ends inside event " + std::to_string(index));
        }
        const Event event{input::cook::parse_control_path(path), std::bit_cast<f32>(bits)};
        if (event.control.kind != input::DeviceKind::Keyboard &&
            event.control.kind != input::DeviceKind::Mouse) {
            return refuse("\"" + std::string(path) + "\" is not a key or a mouse control");
        }
        if (!std::isfinite(event.value)) {
            return refuse("\"" + std::string(path) + "\" has a value that is not a number");
        }
        out.push_back(event);
    }
    return reader.at_end() ? ok() : refuse("the game input batch has bytes after its last event");
}

f32 RemoteInput::scale_of(input::Control control) const noexcept {
    if (control == input::mouse_control(input::MouseControl::PositionX)) {
        return picture_.x;
    }
    return control == input::mouse_control(input::MouseControl::PositionY) ? picture_.y : 1.0F;
}

void RemoteInput::submit(const Event& event, Nanoseconds now) noexcept {
    input::DeviceEvent submitted;
    submitted.timestamp = now;
    submitted.device = event.control.kind == input::DeviceKind::Keyboard ? keyboard_ : mouse_;
    submitted.control = event.control;
    submitted.value = event.value * scale_of(event.control);
    server_->submit(submitted);
    if (!is_held_control(event.control)) {
        return;
    }
    const auto found = std::ranges::find(held_, event.control);
    if (event.value != 0.0F && found == held_.end()) {
        held_.push_back(event.control);
    } else if (event.value == 0.0F && found != held_.end()) {
        held_.erase(found);
    }
}

Status RemoteInput::accept(u32 schema_version, Span<const u8> batch, Nanoseconds now) noexcept {
    bool focused = false;
    std::vector<Event> events;
    if (Status decoded = decode(schema_version, batch, focused, events); !decoded) {
        release(now);
        return decoded;
    }
    if (Status ready = connect(now); !ready) {
        problem_ = ready.error().message;
        return ready;
    }
    for (const Event& event : events) {
        submit(event, now);
    }
    if (!focused) {
        release(now);
    }
    return ok();
}

void RemoteInput::release(Nanoseconds now) noexcept {
    const std::vector<input::Control> held = held_;
    for (const input::Control control : held) {
        submit({control, 0.0F}, now);
    }
}

}  // namespace cy::game_backend
