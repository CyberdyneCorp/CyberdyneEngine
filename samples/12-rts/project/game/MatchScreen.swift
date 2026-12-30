// SPDX-License-Identifier: MIT
// MatchScreen.swift — what is drawn of the match itself: how hard the opponent is, and once it is over who has
// won, how both did, and the way on.

import CyberdyneKit

final class MatchScreen {
    enum Outcome: Int {
        case victory = 1
        case defeat
        case draw
    }

    struct Side: Equatable {
        var trained: Int
        var lost: Int
        var gathered: Int
    }

    struct Summary: Equatable {
        var outcome: Outcome
        var seconds: Int
        /// The player's, then the other's.
        var sides: [Side]
    }

    enum Button: Equatable {
        case level(Int)
        case again
        case menu
        case quit
    }

    /// Alpha, red, green, blue, with the colour already multiplied by the alpha.
    private static let text: UIColour = 0xFFE8_F0F4
    private static let faint: UIColour = 0xFFA8_B4BC
    private static let warning: UIColour = 0xFFFF_C860
    private static let won: UIColour = 0xFFF0_B428
    private static let lost: UIColour = 0xFFF0_5038
    private static let veil: UIColour = 0x9804_0608
    private static let panel: UIColour = 0xF00C_1014
    private static let bar: UIColour = 0xC00C_1014
    private static let raised: UIColour = 0xF026_3440
    private static let edge: UIColour = 0xFF4A_6478
    private static let levels = ["Easy", "Normal", "Hard"]

    /// What a button's handler leaves for the next frame to read.
    private final class Presses {
        var last: Button?
    }

    private let tree: UITree
    private let presses: Presses
    private var level: Int?
    private var shown: Summary?

    /// The way to the menu is there where the map has one.
    init(for owner: Behaviour, hasMenu: Bool) throws {
        let presses = Presses()
        self.presses = presses
        tree = try owner.mountUI {
            MatchScreen.levelBar(presses)
            Panel("end-veil") { MatchScreen.endPanel(presses) }
                .layout(
                    UILayout.anchored(
                        min: Vec2(x: 0, y: 0), max: Vec2(x: 1, y: 1), offsetMin: Vec2(), offsetMax: Vec2()
                    ).laying(.absolute))
                .style(UIStyle(background: MatchScreen.veil))
                .visibility(.collapsed)
                .id("end")
        }
        if !hasMenu { try tree["home"].setShown(false) }
    }

    /// The button pressed since this was last asked.
    func pressed() -> Button? {
        defer { presses.last = nil }
        return presses.last
    }

    /// The end it shows, nil while it shows none.
    var outcome: Outcome? { shown?.outcome }

    // --- Its parts -------------------------------------------------------------------------------

    private static func levelBar(_ presses: Presses) -> any UINode {
        Panel("levels") {
            for (place, name) in levels.enumerated() {
                button("F\(place + 1) \(name)", id: "level-\(place)", width: 132) { presses.last = .level(place) }
            }
        }
        .layout(
            UILayout.anchored(
                min: Vec2(x: 1, y: 0), max: Vec2(x: 1, y: 0), offsetMin: Vec2(x: -448, y: 16),
                offsetMax: Vec2(x: -16, y: 64)
            ).flex(.row, gap: 8, align: .centre, padding: UIInsets(horizontal: 10, vertical: 6)))
        .style(UIStyle(background: bar, cornerRadius: 4))
        .visibility(.collapsed)
        .id("levels")
    }

    private static func endPanel(_ presses: Presses) -> any UINode {
        Panel("end-panel") {
            Label("", colour: text, scale: 6, name: "outcome").id("outcome")
            line("reason")
            line("time")
            line("ours")
            line("theirs")
            Panel("end-buttons") {
                button("Play again", id: "again", width: 190) { presses.last = .again }
                button("Main menu", id: "home", width: 190) { presses.last = .menu }
                button("Quit", id: "quit", width: 190) { presses.last = .quit }
            }
            .layout(UILayout().flex(.row, gap: 16, align: .centre).sized(height: 52))
            line("refusal")
        }
        // High enough for every line, the last too: where they do not fit, the buttons move under the pointer.
        .layout(
            UILayout.anchored(
                min: Vec2(x: 0.5, y: 0.5), max: Vec2(x: 0.5, y: 0.5), offsetMin: Vec2(x: -330, y: -230),
                offsetMax: Vec2(x: 330, y: 230)
            ).flex(.column, gap: 14, align: .centre, padding: UIInsets(24)))
        .style(UIStyle(background: panel, border: edge, cornerRadius: 6))
    }

    private static func line(_ id: String) -> any UINode {
        Label("", colour: faint, scale: 2, name: id).id(id)
    }

    private static func button(
        _ title: String, id: String, width: Float, _ action: @escaping () -> Void
    ) -> any UINode {
        // A button's text begins at its very edge.
        CyberdyneKit.Button("  \(title)", colour: text, scale: 2, name: id) { _ in action() }
            .layout(UILayout().sized(width: width, height: 36))
            .style(UIStyle(background: raised, border: edge, cornerRadius: 3))
            .id(id)
    }

    // --- What it shows ---------------------------------------------------------------------------

    /// The level of the player's opponent, nil for none, and how the match ended, nil while it goes on.
    func show(level: Int?, _ summary: Summary?) throws {
        if level != self.level { try showLevel(level) }
        guard summary != shown else { return }
        shown = summary
        try tree["end"].setShown(summary != nil)
        guard let summary else { return }
        let (title, colour, reason) = MatchScreen.words(for: summary.outcome)
        try tree["outcome"].setText(title, colour: colour, scale: 6)
        try write("reason", reason, MatchScreen.text)
        try write("time", "After \(summary.seconds / 60) min \(summary.seconds % 60) s")
        for (id, name, side) in together(["ours", "theirs"], ["You", "Opponent"], summary.sides) {
            try write(id, "\(name): \(side.trained) trained, \(side.lost) lost, \(side.gathered) gathered")
        }
    }

    /// Why a button did nothing.
    func refuse(_ word: String) throws { try write("refusal", word, MatchScreen.warning) }

    private func showLevel(_ level: Int?) throws {
        self.level = level
        try tree["levels"].setShown(level != nil)
        for place in MatchScreen.levels.indices {
            try tree["level-\(place)"].setStyle(
                UIStyle(
                    background: MatchScreen.raised, border: place == level ? MatchScreen.won : MatchScreen.edge,
                    cornerRadius: 3))
        }
    }

    private static func words(for outcome: Outcome) -> (String, UIColour, String) {
        switch outcome {
        case .victory: return ("VICTORY", won, "Every keep and barracks of theirs has fallen")
        case .defeat: return ("DEFEAT", lost, "Your last keep and barracks have fallen")
        case .draw: return ("DRAW", text, "Neither side can win any more")
        }
    }

    private func write(_ id: String, _ text: String, _ colour: UIColour = MatchScreen.faint) throws {
        try tree[id].setText(text, colour: colour, scale: 2)
    }

    private func together<A, B, C>(_ first: [A], _ second: [B], _ third: [C]) -> [(A, B, C)] {
        zip(zip(first, second), third).map { ($0.0, $0.1, $1) }
    }
}
