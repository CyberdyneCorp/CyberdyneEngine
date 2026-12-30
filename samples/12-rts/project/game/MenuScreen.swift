// SPDX-License-Identifier: MIT
// MenuScreen.swift — the pages of the menu: the title, the pause, the settings, the saves and a question. It shows
// what it is told and says what was pressed, by the pointer or by the keys.
//
// The sliders and the box of the settings have the names that the game's window looks for: it moves them to what
// the player chose before, hears every change, and keeps it. Its Resume is the window's too.

import CyberdyneKit

final class MenuScreen {
    enum Page: Int, CaseIterable {
        case none
        case title
        case pause
        case settings
        case load
        case save
        case question
        /// A match on its way back, over which there is nothing to choose.
        case returning
    }

    enum Button: Equatable {
        case go
        case new
        case level(Int)
        case load
        case save
        case settings
        case home
        case quit
        case back
        /// One of `Saves.all`.
        case slot(Int)
        case yes
        case no
    }

    /// A line of the page of saves.
    struct Line: Equatable {
        var text: String
        var isOpen: Bool
    }

    /// What a button's handler leaves for the next frame to read.
    private var last: Button?
    private let document: UIDocument
    private(set) var page = Page.none
    private(set) var isSaying = false

    init(for owner: Behaviour) throws {
        try UI.loadStylesheet(MenuScreen.look)
        document = try owner.loadUI(document: MenuScreen.pages)
        try document["menu"].setShown(false)
        for (id, button) in MenuScreen.buttons {
            owner.on(.click, of: document[id]) { [unowned self] _ in last = button }
        }
    }

    private static let buttons: [(String, Button)] =
        [
            ("menu-go", .go), ("menu-new", .new), ("menu-load", .load),
            ("menu-settings", .settings),
            ("menu-quit", .quit), ("pause-save", .save), ("pause-load", .load),
            ("pause-settings", .settings),
            ("pause-home", .home), ("pause-quit", .quit), ("settings-back", .back),
            ("slots-back", .back),
            ("question-yes", .yes), ("question-no", .no),
        ] + Temper.names.indices.map { ("menu-level-\($0)", .level($0)) }
        + Saves.all.indices.map { ("slot-\($0)", .slot($0)) }

    /// The button pressed since this was last asked.
    func pressed() -> Button? {
        defer { last = nil }
        return last
    }

    // --- What it shows ---------------------------------------------------------------------------

    /// Shows `next` and nothing else, with the first of its buttons chosen for the keys.
    func show(_ next: Page) throws {
        page = next
        try document["menu"].setShown(next != .none)
        let shown = next == .save ? Page.load : next
        for (id, one) in [
            ("page-title", Page.title), ("page-pause", .pause), ("page-settings", .settings),
            ("page-slots", .load),
            ("page-question", .question), ("page-returning", .returning),
        ] {
            try document[id].setShown(one == shown)
        }
        // Behind the title the map is to be seen.
        try document["menu"].setClasses(
            next == .title ? "behind" : next == .returning ? "covered" : "veiled")
        try say("")
    }

    /// Chooses the button `id` for the keys, or none.
    func choose(_ id: String?) throws {
        if let id { try document[id].focus() } else { try UI.clearFocus() }
    }

    /// Something that could not be done, or that was, on the page that is shown.
    func say(_ word: String) throws {
        isSaying = !word.isEmpty
        for page in ["title", "pause", "slots"] { try document["\(page)-word"].setText(word) }
    }

    /// The title page: the save there is to go on with, if any, and the level that a new match has.
    func offer(_ save: String?, level: Int) throws {
        try document["menu-go"].setShown(save != nil)
        try document["menu-go-line"].setShown(save != nil)
        try document["menu-go-line"].setText(save ?? "")
        for index in Temper.names.indices {
            try document["menu-level-\(index)"].setClasses(
                index == level ? "level chosen" : "level")
        }
    }

    /// The pause page of a match that goes on, or of one that is over, which there is nothing of to save.
    func offerSaving(_ isOffered: Bool) throws { try document["pause-save"].setEnabled(isOffered) }

    func list(_ title: String, _ lines: [Line]) throws {
        try document["slots-title"].setText(title)
        for (index, line) in lines.enumerated() {
            try document["slot-\(index)"].setText(line.text)
            try document["slot-\(index)"].setEnabled(line.isOpen)
        }
    }

    func ask(_ question: [String], yes: String) throws {
        for (index, id) in ["question-first", "question-second"].enumerated() {
            try document[id].setText(question.count > index ? question[index] : "")
        }
        try document["question-yes"].setText(yes)
    }

    // --- Its parts -------------------------------------------------------------------------------

    /// Several of the same, each on a line of its own under a line that is indented by `deep`.
    private static func lines(_ deep: Int, _ each: [String]) -> String {
        each.joined(separator: "\n" + String(repeating: " ", count: deep))
    }

    private static let levels = lines(
        6,
        Temper.names.enumerated().map {
            "button #menu-level-\($0.offset) .level text=\"\($0.element)\""
        })
    private static let slots = lines(
        4, Saves.all.indices.map { "button #slot-\($0) .wide text=\"\"" })
    private static let volumes = lines(
        4,
        [
            (PauseMenu.masterVolumeId, "All sound"), (PauseMenu.musicVolumeId, "Music"),
            (PauseMenu.sfxVolumeId, "Effects"),
        ].flatMap { id, name in
            [
                "row .setting", "  label .setting-name text=\"\(name)\"",
                "  slider #\(id) min=0 max=1 step=0.05 value=1",
            ]
        })

    private static let pages = """
        cyui 1
        panel #menu anchor=[0, 0, 1, 1]
          column #page-title .card anchor=[0, 0.5, 0, 0.5] offset=[64, -265, 504, 265]
            label .name text="RIDGE"
            label .faint text="Take the red camp before it takes yours"
            button #menu-go .primary .wide text="Continue"
            label #menu-go-line .faint text=""
            button #menu-new .wide text="New match"
            row .levels
              \(levels)
            button #menu-load .wide text="Load"
            button #menu-settings .wide text="Settings"
            button #menu-quit .wide text="Quit"
            label #title-word .warning text=""
          column #page-pause .card anchor=[0.5, 0.5, 0.5, 0.5] offset=[-200, -195, 200, 195]
            label .heading text="Paused"
            button #\(PauseMenu.resumeId) .primary .wide text="Resume"
            button #pause-save .wide text="Save"
            button #pause-load .wide text="Load"
            button #pause-settings .wide text="Settings"
            button #pause-home .wide text="Main menu"
            button #pause-quit .wide text="Quit"
            label #pause-word .warning text=""
          column #page-settings .card anchor=[0.5, 0.5, 0.5, 0.5] offset=[-230, -150, 230, 150]
            label .heading text="Settings"
            \(volumes)
            checkbox #\(PauseMenu.fullscreenId) .setting-name text="Full screen"
            button #settings-back .wide text="Back"
          column #page-slots .card anchor=[0.5, 0.5, 0.5, 0.5] offset=[-320, -200, 320, 200]
            label #slots-title .heading text=""
            \(slots)
            button #slots-back .wide text="Back"
            label #slots-word .warning text=""
          column #page-question .card anchor=[0.5, 0.5, 0.5, 0.5] offset=[-300, -80, 300, 80]
            label #question-first .question text=""
            label #question-second .faint text=""
            row .answers
              button #question-yes .danger .answer text="Yes"
              button #question-no .answer text="Cancel"
          column #page-returning anchor=[0.5, 0.5, 0.5, 0.5] offset=[-60, -20, 60, 20]
            label .faint text="Loading"

        """

    /// In the colours of what else is on the screen.
    private static let look = """
        .behind { background-color: #00000000; }
        .veiled { background-color: #040608a8; }
        .covered { background-color: #06080a; }
        .card {
            background-color: #0c1014e8; border-color: #4a6478; border-width: 1; corner-radius: 6;
            padding-left: 24; padding-right: 24; padding-top: 20; padding-bottom: 20; gap: 10;
        }
        .name { color: #f0b428; font-size: 48; }
        .heading { font-size: 28; }
        .faint { color: #a8b4bc; font-size: 17; }
        .question { font-size: 20; }
        .warning { color: #ffc860; font-size: 17; }
        .wide { min-height: 38; font-size: 19; }
        .levels { gap: 8; }
        .level { min-height: 34; flex-grow: 1; font-size: 17; }
        .chosen { border-color: #f0b428; }
        .setting { gap: 12; align-items: center; min-height: 32; }
        .setting-name { min-width: 130; font-size: 18; }
        .setting slider { flex-grow: 1; }
        .answers { gap: 12; }
        .answer { min-height: 38; min-width: 170; font-size: 18; }
        """
}
