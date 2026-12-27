// SPDX-License-Identifier: MIT
// loss_message.cpp — see loss_message.h.

#include "loss_message.h"

#include <cy/core/diagnostics/crash.h>
#include <cy/core/platform/system_integration.h>

#include <cstdio>

namespace cy::play {

std::string loss_message(const char* report) {
    std::string text =
        "The graphics card stopped responding, and the game cannot continue.\n\n"
        "Start the game again to go on. If this keeps happening, update the graphics driver and "
        "close other programs that use the graphics card.";
    if (report != nullptr && *report != '\0') {
        text += "\n\nA report of what the graphics card was doing was saved to:\n";
        text += report;
    }
    return text;
}

void tell_device_lost(DisplayServer& display, WindowId window, const char* title,
                      bool person) noexcept {
    const std::string text = loss_message(diag::last_crash_report_path());
    std::fprintf(stderr, "play: %s\n", text.c_str());
    if (!person || !display.has_feature(Feature::NativeMessageDialog)) {
        return;
    }
    MessageDialogDescription dialog;
    dialog.window = static_cast<u32>(window);
    dialog.severity = MessageSeverity::Error;
    dialog.title = title;
    dialog.text = text.c_str();
    // The words are on stderr already, so a dialogue the desktop refused loses nothing.
    (void)display.show_message_dialog(dialog);
}

}  // namespace cy::play
