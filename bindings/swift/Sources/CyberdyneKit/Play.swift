// SPDX-License-Identifier: MIT
// Play.swift — what a game asks of whoever plays it: to start its world over, or to end. ABI 1.27.

import CyberdyneABI
import CyberdyneCore

/// The play this game runs in.
///
/// ```swift
/// Button("Play again") { try? Play.restart() }
/// ```
public enum Play {
    /// Start the world over, as it was authored: every node, body and behaviour is made again and the
    /// clock is at zero. This step and this frame go on to their end, and the next step is the new
    /// world's first. What the module keeps in statics is not the world's, and stays.
    ///
    /// Throws `.unavailable` where a world is played only once.
    public static func restart() throws {
        try GameServices.engine().playRequest(request: PlayRequest.restart.rawValue)
    }

    /// End the game, and close the window it has, once this frame is shown.
    ///
    /// Throws `.unavailable` in the editor's Play: its author ends that.
    public static func quit() throws {
        try GameServices.engine().playRequest(request: PlayRequest.quit.rawValue)
    }
}
