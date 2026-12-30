// SPDX-License-Identifier: MIT
// Play.swift — what a game asks of whoever plays it: to start its world over, or to end, ABI 1.27; and the
// state of its world, to go on from another day, ABI 1.28.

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

    /// The simulation as it stands between two steps: every node and what `Spawn` made, each
    /// behaviour's `@Export`s, everybody on their way, combat and the fog of war. What a behaviour
    /// keeps in other members is the game's to write beside it, and so is a check of its own file.
    ///
    /// ```swift
    /// override func onUpdate(_ delta: Double) throws {
    ///     if try Input.action("save").justPressed { try UserData.write("match", bytes: Play.state()) }
    /// }
    /// ```
    ///
    /// Asked in `onUpdate`. Throws `.unavailable` before the first step, while a state is being
    /// restored, and in a world that could not be put back: with characters or bodies that the
    /// solver moves; where a behaviour that was spawned in this play spawned or destroyed others in
    /// its `onReady`; where entities were made without `Spawn`; and after some 20,000 were spawned.
    public static func state() throws -> [UInt8] {
        let engine = try GameServices.engine()
        var size: UInt64 = 0
        try engine.playStateSave(buffer: nil, capacity: 0, out_size: &size)
        return try [UInt8](unsafeUninitializedCapacity: Int(size)) { buffer, count in
            try engine.playStateSave(buffer: buffer.baseAddress, capacity: size, out_size: &size)
            count = Int(size)
        }
    }

    /// Go on from a state of this world, asked in `onFixedUpdate` in its first step.
    ///
    /// When this returns everybody is there who was, and every `Entity` that was somebody's is
    /// theirs again. In the next step they hear `onReady`, and there the game puts back what it kept
    /// itself; at that step's end the engine puts back all the rest, over whatever the two steps did;
    /// and the step after it is the one that followed the saved one.
    ///
    /// Throws, having changed nothing, `.invalidArgument` for what is no state or a damaged one,
    /// `.versionMismatch` for one another version of the engine wrote, and `.notFound` for one of
    /// another world.
    public static func goOn(from state: [UInt8]) throws {
        let engine = try GameServices.engine()
        try state.withUnsafeBytes {
            try engine.playStateRestore(bytes: $0.baseAddress, size: UInt64($0.count))
        }
    }
}
