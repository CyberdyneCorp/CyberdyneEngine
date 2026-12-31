// SPDX-License-Identifier: MIT
// Menu.swift — the way into a match and out of it: the title before one, the pause during one, the saves, the
// settings, and the question before a match is lost. The match knows nothing of it: a menu only has the world start
// over as something else (`Session`).

import CyberdyneKit

@Behaviour(name: "Menu", schema: 1)
final class Menu: Behaviour {
    /// Seconds of a match from one autosave to the next, 0 for none but on leaving.
    @Export(range: 0...3600) var autosaves: Int = 120
    /// What the world shows of it: its page, whether that says why something could not be done or that it was, and
    /// how many saves were written in this world.
    @Export var page: Int = 0
    @Export var told: Int = 0
    @Export var saved: Int = 0

    /// What is asked, what is done after a yes, and the page to go back to otherwise.
    private struct Question {
        let words: [String]
        let yes: String
        let back: MenuScreen.Page
        let then: () throws -> Void
    }

    /// The level of a new match, kept from one world to the next.
    nonisolated(unsafe) private static var level: Int?

    private var screen: MenuScreen?
    private var keys: InputContext?
    /// The page that belongs to what the world is, from which the others are reached.
    private var home = MenuScreen.Page.none
    private var question: Question?
    private var written = 0
    /// The step of the match that the next autosave is due in, and whether there is anywhere to save.
    private var due: Int?
    private var areKept: Bool?
    /// An autosave on its way to its file, which takes three frames so that none of them is a long one.
    private enum Errand {
        case seal(SaveFile)
        case write([UInt8])
    }
    private var errand: Errand?

    override func onReady() throws {
        Session.open(beside: entity)
        screen = try MenuScreen(for: self)
        keys = try Input.context("menu")
        if Session.isMenu { try turn(to: .title) }
        if Session.isReturning { try turn(to: .returning) }
    }

    override func onDestroy() throws { Session.close() }

    /// Here, as exports are part of what two runs are compared by.
    override func onFixedUpdate(_ delta: Double) throws {
        page = screen?.page.rawValue ?? 0
        told = screen?.isSaying == true ? 1 : 0
        saved = written
    }

    // --- The frame -------------------------------------------------------------------------------

    override func onUpdate(_ delta: Double) throws {
        if try Time.now.isClosing { return saveAtTheEnd() }
        let now: MenuScreen.Page =
            try Session.isReturning
            ? .returning : Session.isMenu ? .title : Time.now.isPaused ? .pause : .none
        if now != home { try turn(to: now) }
        guard home != .none, home != .returning else { return try saveNowAndThen() }
        try walk()
        guard let pressed = screen?.pressed() else { return }
        try Soundscape.press(.click)
        try answer(pressed)
    }

    /// The world is paused, or goes on, or it is another one.
    private func turn(to next: MenuScreen.Page) throws {
        let hadKeys = home == .title || home == .pause
        home = next
        let hasKeys = home == .title || home == .pause
        if let keys, hadKeys != hasKeys {
            if hasKeys { try Input.push(keys, priority: 2) } else { try Input.pop(keys) }
        }
        try show(next)
    }

    private func show(_ next: MenuScreen.Page) throws {
        guard let screen else { return }
        _ = screen.pressed()
        try screen.show(next)
        switch next {
        case .none, .returning: try screen.choose(nil)
        case .title:
            let save = Saves.areKept ? try Saves.latest() : nil
            try screen.offer(
                save.map { "\($0.slot.name)   \(Saves.words(for: $0.head))" }, level: level)
            try screen.choose(save == nil ? "menu-new" : "menu-go")
            if let word = Session.word {
                Log.warning(word)
                try screen.say(word)
            }
            Session.word = nil
        case .pause:
            try screen.offerSaving(!Match.isOver)
            try screen.choose(PauseMenu.resumeId)
        case .settings: try screen.choose(PauseMenu.masterVolumeId)
        case .load: try list("Load", toWrite: false)
        case .save: try list("Save", toWrite: true)
        case .question: try screen.choose("question-no")
        }
    }

    /// The arrows go from button to button, Enter presses one and Escape goes a page back. The window resumes a
    /// paused match by itself on Escape, whatever the page.
    private func walk() throws {
        for (key, way) in [
            ("menuUp", UIAction.navigateUp), ("menuDown", .navigateDown),
            ("menuLeft", .navigateLeft),
            ("menuRight", .navigateRight), ("menuAccept", .accept),
        ] where try Input.action(key).justPressed {
            _ = try UI.navigate(way)
        }
        if try Input.action("menuBack").justPressed, let page = screen?.page, page != home {
            try show(home)
        }
    }

    private func answer(_ button: MenuScreen.Button) throws {
        switch button {
        case .go: if let save = try Saves.latest() { try load(save.slot) }
        case .new: try begin()
        case .level(let level):
            Menu.level = level
            try show(.title)
            try screen?.choose("menu-level-\(level)")
        case .load: try show(.load)
        case .save: try show(.save)
        case .settings: try show(.settings)
        case .home: try leave { try Session.begin(.menu) }
        case .quit: try home == .title ? quit() : leave { [unowned self] in try quit() }
        case .back: try show(home)
        case .slot(let index): try pick(Saves.all[index])
        case .yes:
            let question = question
            self.question = nil
            if let question {
                try show(question.back)
                try question.then()
            }
        case .no: try show(question?.back ?? home)
        }
    }

    private func ask(_ words: [String], yes: String, _ then: @escaping () throws -> Void) throws {
        let back = screen?.page ?? home
        question = Question(words: words, yes: yes, back: back, then: then)
        try screen?.ask(words, yes: yes)
        try show(.question)
    }

    // --- Beginning and leaving -------------------------------------------------------------------

    private var level: Int { Menu.level ?? Match.current?.level ?? 1 }

    private func begin() throws {
        let level = self.level
        guard Saves.areKept, let old = try Saves.look(at: Saves.auto).head else {
            return try Session.begin(.match(level: level))
        }
        try ask(
            ["A new match will write over the autosave:", Saves.words(for: old)], yes: "New match"
        ) {
            try Session.begin(.match(level: level))
        }
    }

    /// Leaves a match, which is saved first. One that cannot be is lost, and that is asked about.
    private func leave(_ then: @escaping () throws -> Void) throws {
        Menu.level = Match.current?.level
        if Match.isOver { return try then() }
        if save(to: Saves.auto) { return try then() }
        try ask(["The match cannot be saved here.", "It will be lost."], yes: "Leave it", then)
    }

    private func quit() throws {
        do {
            try Play.quit()
        } catch CyberdyneError.status(.unavailable, _) {
            // The editor's Play is its author's to end.
            try screen?.say("Press Stop to leave Play")
        }
    }

    // --- Saves -----------------------------------------------------------------------------------

    /// The game's own place is there to load from, and not to write to.
    private func list(_ title: String, toWrite: Bool) throws {
        let kept = Saves.areKept
        let lines = try Saves.all.map { slot -> MenuScreen.Line in
            guard kept else { return .init(text: slot.name, isOpen: false) }
            switch try Saves.look(at: slot) {
            case .empty:
                return .init(text: "\(slot.name)   empty", isOpen: toWrite && slot != Saves.auto)
            case .match(let head):
                return .init(
                    text: "\(slot.name)   \(Saves.words(for: head))",
                    isOpen: !toWrite || slot != Saves.auto)
            case .refused(let refusal):
                Log.warning("\(slot.name) \(refusal.words)")
                return .init(
                    text: "\(slot.name) \(refusal.words)", isOpen: toWrite && slot != Saves.auto)
            }
        }
        try screen?.list(title, lines)
        try screen?.choose(lines.firstIndex(where: \.isOpen).map { "slot-\($0)" } ?? "slots-back")
        if !kept {
            try screen?.say("Matches are saved in the packaged game, not in the editor's Play")
        }
    }

    private func pick(_ slot: Saves.Slot) throws {
        guard screen?.page == .save else {
            guard home == .pause, !Match.isOver else { return try load(slot) }
            return try ask(
                ["Load \(slot.name)?", "The match you are in will be lost."], yes: "Load"
            ) { [unowned self] in
                try load(slot)
            }
        }
        guard case .match(let old) = try Saves.look(at: slot) else { return try write(slot) }
        try ask(["Write over \(slot.name)?", Saves.words(for: old)], yes: "Write over") {
            [unowned self] in
            try write(slot)
        }
    }

    private func write(_ slot: Saves.Slot) throws {
        let isWritten = save(to: slot)
        try show(.save)
        try screen?.say(isWritten ? "Saved in \(slot.name)" : "\(slot.name) could not be written")
    }

    /// Reads the whole of it first: what is refused leaves the match as it is.
    private func load(_ slot: Saves.Slot) throws {
        do {
            guard let file = try Saves.read(slot) else { return try show(home) }
            try Session.begin(.save(file, name: slot.name))
        } catch let refusal as SaveFile.Refusal {
            Log.warning("\(slot.name) \(refusal.words)")
            try screen?.say("\(slot.name) \(refusal.words)")
        }
    }

    /// Whether the match is in `slot` now. What was there stays otherwise.
    private func save(to slot: Saves.Slot) -> Bool {
        // What is on its way there is older.
        if slot == Saves.auto { errand = nil }
        return attempt(slot) {
            guard let file = try take() else { return false }
            try Saves.write(try file.bytes(), to: slot)
            written += 1
            return true
        }
    }

    /// The match as it stands, if there is one.
    private func take() throws -> SaveFile? {
        try Match.current.map { match in
            try Session.file(.init(date: Saves.now, level: match.level, seconds: match.now / 60))
        }
    }

    private func attempt(_ slot: Saves.Slot, _ step: () throws -> Bool) -> Bool {
        do { return try step() } catch {
            Log.warning("\(slot.name) was not saved: \(error)")
            return false
        }
    }

    /// The window is being closed, and there is nobody left to ask. A match that is on its way out already is not
    /// kept again, nor is one on its way in.
    private func saveAtTheEnd() {
        guard !Session.isMenu, !Session.isReturning, !Session.isEnding, !Match.isOver, Saves.areKept else { return }
        _ = save(to: Saves.auto)
    }

    private func saveNowAndThen() throws {
        if let errand {
            self.errand = nil
            _ = attempt(Saves.auto) { try run(errand) }
            return
        }
        guard autosaves > 0, home == .none, let match = Match.current, !Match.isOver else { return }
        let areKept = areKept ?? Saves.areKept
        self.areKept = areKept
        guard areKept else { return }
        let due = due ?? match.now + autosaves * 60
        self.due = due
        guard match.now >= due else { return }
        self.due = match.now + autosaves * 60
        _ = attempt(Saves.auto) {
            errand = try take().map(Errand.seal)
            return true
        }
    }

    private func run(_ errand: Errand) throws -> Bool {
        switch errand {
        case .seal(let file): self.errand = .write(try file.bytes())
        case .write(let bytes):
            try Saves.write(bytes, to: Saves.auto)
            written += 1
        }
        return true
    }
}
