// SPDX-License-Identifier: MIT
// frame_log.cpp — see frame_log.h.

#include "frame_log.h"

#include <cmath>
#include <cstdio>
#include <limits>

namespace cy::play {
namespace {

void append_number(std::string& out, f64 value) {
    out += ',';
    if (std::isnan(value)) {
        return;  // a scope the game did not report this frame
    }
    char text[32];
    (void)std::snprintf(text, sizeof(text), "%.3f", value);
    out += text;
}

/// The value of the scope named `name` in `scopes`, or NaN when the frame has none.
[[nodiscard]] f64 scope_value(Span<const FrameScope> scopes, const std::string& name) noexcept {
    for (const FrameScope& scope : scopes) {
        if (name == scope.name) {
            return scope.value;
        }
    }
    return std::numeric_limits<f64>::quiet_NaN();
}

}  // namespace

void FrameLog::add(u64 frame, bool warm, const FramePhases& phases, Span<const FrameScope> scopes) {
    if (rows_.empty()) {
        for (const FrameScope& scope : scopes) {
            scope_names_.emplace_back(scope.name);
        }
    }
    Row row;
    row.frame = frame;
    row.warm = warm;
    row.phases = phases;
    row.scopes.reserve(scope_names_.size());
    for (const std::string& name : scope_names_) {
        row.scopes.push_back(scope_value(scopes, name));
    }
    rows_.push_back(std::move(row));
}

std::string FrameLog::csv() const {
    std::string out = "frame,warm,input,simulate,update,draw,present,work,frame_ms";
    for (const std::string& name : scope_names_) {
        out += ',';
        out += name;
    }
    out += '\n';
    for (const Row& row : rows_) {
        out += std::to_string(row.frame);
        out += row.warm ? ",1" : ",0";
        const FramePhases& phases = row.phases;
        for (const f64 value : {phases.input, phases.simulate, phases.update, phases.draw,
                                phases.present, phases.work(), phases.whole}) {
            append_number(out, value);
        }
        for (const f64 value : row.scopes) {
            append_number(out, value);
        }
        out += '\n';
    }
    return out;
}

bool FrameLog::write(const char* path) const {
    std::FILE* file = std::fopen(path, "wb");
    if (file == nullptr) {
        return false;
    }
    const std::string text = csv();
    const bool written = std::fwrite(text.data(), 1, text.size(), file) == text.size();
    return std::fclose(file) == 0 && written;
}

}  // namespace cy::play
