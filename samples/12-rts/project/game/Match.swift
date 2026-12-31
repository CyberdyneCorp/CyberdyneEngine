// SPDX-License-Identifier: MIT
// Match.swift — when the game is over and who has won it, and what the player may do then: play again, or
// leave. A map without a match goes on for ever.

import CyberdyneKit

@Behaviour(name: "Match", schema: 1)
final class Match: Behaviour, Keeper {
    /// Whose victory is a victory on the screen.
    @Export(range: 0...7) var player: Int = 0
    /// Who has won: 0 while they play, 1 and 2 for the first side and the second, 3 for neither.
    @Export var winner: Int = 0
    /// The step it ended in.
    @Export var ended: Int = 0
    /// The buildings that the loser still had then, none of which train anybody.
    @Export var left: Int = 0
    /// What the player read on the screen in the last frame: 0 while they play, 1 victory, 2 defeat, 3 neither's.
    @Export var shown: Int = 0

    nonisolated(unsafe) private(set) static weak var current: Match?
    static var isOver: Bool { current?.winner ?? 0 != 0 }
    /// What the end is for the player, nil while they play.
    static var ending: MatchScreen.Outcome? {
        guard let current, current.winner != 0 else { return nil }
        return current.winner == 3 ? .draw : current.winner == current.player + 1 ? .victory : .defeat
    }

    /// The sides report in the first step, each building for itself.
    private static let opening = 5

    /// The steps it has gone on for.
    private(set) var now = 0
    private var screen: MatchScreen?
    /// The level the player asked for in a frame, for the next step.
    private var asked: Int?

    override func onReady() throws {
        Match.current = self
        Session.enter(self)
        Session.open(beside: entity)
        asked = Session.level
        if !Session.isMenu { screen = try MatchScreen(for: self, hasMenu: Session.hasMenu) }
    }

    override func onDestroy() throws {
        Session.leave(self)
        if Match.current === self { Match.current = nil }
        Session.close()
    }

    func keep(in archive: inout Archive) throws {
        try archive.keep(&now)
        try archive.keep(&asked)
    }

    /// How good the player's opponent is.
    var level: Int { asked ?? opponent?.level ?? 0 }

    private var opponent: Opponent? { Opponent.all.first { $0.side != player } }

    // --- The fixed step --------------------------------------------------------------------------

    override func onFixedUpdate(_ delta: Double) throws {
        guard try Session.runs() else { return }
        now += 1
        // Here, as exports are part of what two runs are compared by, and not in the frame.
        shown = screen?.outcome?.rawValue ?? 0
        if let level = asked { opponent?.level = level }
        asked = nil
        guard winner == 0, now > Match.opening else { return }
        winner = Match.verdict(Realm.of(0).stands, Realm.of(1).stands)
        if winner == 0, Match.isSpent { winner = 3 }
        guard winner != 0 else { return }
        ended = now
        left = winner == 3 ? 0 : Realm.of(2 - winner).buildings.count
    }

    /// Whether nobody fights any more and nobody ever will: both would stand for ever.
    private static var isSpent: Bool {
        let left = Source.left
        return ![Realm.of(0), Realm.of(1)].contains { $0.canFight(gathering: left) }
    }

    /// Who has won, by who still has a building that trains somebody.
    private static func verdict(_ first: Bool, _ second: Bool) -> Int {
        switch (first, second) {
        case (true, true): return 0
        case (true, false): return 1
        case (false, true): return 2
        case (false, false): return 3
        }
    }

    // --- The frame -------------------------------------------------------------------------------

    override func onUpdate(_ delta: Double) throws {
        guard !Session.isReturning, try !Time.now.isPaused else { return }
        let pressed = screen?.pressed()
        if pressed != nil { try Soundscape.press(.click) }
        try listen(pressed)
        try screen?.show(level: asked ?? opponent?.level, Match.ending.map(summary))
    }

    private func listen(_ pressed: MatchScreen.Button?) throws {
        for (level, action) in ["easy", "normal", "hard"].enumerated() {
            if try Input.action(action).justPressed || pressed == .level(level) { asked = level }
        }
        guard winner != 0 else { return }
        if try Input.action("again").justPressed || pressed == .again {
            try Session.begin(.match(level: asked ?? opponent?.level))
        } else if pressed == .menu {
            try Session.begin(.menu)
        } else if pressed == .quit {
            do {
                try Play.quit()
            } catch CyberdyneError.status(.unavailable, _) {
                // The editor's Play is its author's to end.
                try screen?.refuse("Press Stop to leave Play")
            }
        }
    }

    private func summary(of outcome: MatchScreen.Outcome) -> MatchScreen.Summary {
        MatchScreen.Summary(
            outcome: outcome, seconds: ended / 60,
            sides: [player, 1 - player].map { side in
                let realm = Realm.of(side)
                return .init(
                    trained: realm.trained, lost: realm.fallen, gathered: realm.gathered.gold + realm.gathered.wood)
            })
    }
}
