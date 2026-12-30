// SPDX-License-Identifier: MIT
// CommandScreen.swift — what is drawn over the map: the stock, a line about the units, what the player is
// told, the buttons for what is selected, and the box being dragged.

import CyberdyneKit

final class CommandScreen {
    /// The building selected.
    struct Post: Equatable {
        var plan: Plan
        /// Of what it is at: being built, or training the first of those that wait.
        var progress: Float
        var isDone: Bool
        var queued: Int
        /// Whom it trains.
        var courses: [Course]
    }

    struct Contents: Equatable {
        var box: UIRect?
        var stock = Stock()
        var units = 0
        var idle = 0
        var soldiers = 0
        var selected = 0
        var hands = 0
        var sent = 0
        var arrived = 0
        var lost = 0
        var choosing: Plan?
        var word = ""
        var told = 0
        var post: Post?
        /// How many units each control group has.
        var groups: [Int] = []
    }

    enum Button {
        case barracks
        case storehouse
        case train
        case trainOther
    }

    /// Alpha, red, green, blue, with the colour already multiplied by the alpha.
    private static let text: UIColour = 0xFFE8_F0F4
    private static let faint: UIColour = 0xFFA8_B4BC
    private static let warning: UIColour = 0xFFFF_C860
    private static let gold: UIColour = 0xFFF0_B428
    private static let wood: UIColour = 0xFFA0_6C38
    private static let panel: UIColour = 0xC00C_1014
    private static let raised: UIColour = 0xF026_3440
    private static let edge: UIColour = 0xFF4A_6478
    private static let boxBorder: UIColour = 0xFF48_C8FF
    private static let boxFill: UIColour = 0x280B_1F28
    /// Seconds that what the player is told stays.
    private static let telling = 5.0

    /// What a button's handler leaves for the next frame to read.
    private final class Presses {
        var last: Button?
    }

    private let tree: UITree
    private let presses: Presses
    private var shown: Contents?
    private var toldFor = 0.0

    init(for owner: Behaviour) throws {
        let presses = Presses()
        self.presses = presses
        tree = try owner.mountUI {
            CommandScreen.stockBar()
            Label("", colour: CommandScreen.text, scale: 2, name: "army-line")
                .layout(.at(x: 24, y: 64, width: 700, height: 20))
                .id("line")
            Label("", colour: CommandScreen.text, scale: 2, name: "orders-line")
                .layout(.at(x: 24, y: 88, width: 900, height: 20))
                .id("orders")
            Label("", colour: CommandScreen.text, scale: 2, name: "groups-line")
                .layout(.at(x: 24, y: 142, width: 900, height: 20))
                .id("groups")
            Panel("word") {
                Label("", colour: CommandScreen.warning, scale: 2, name: "word-line").id("word")
            }
            .layout(
                UILayout.anchored(
                    min: Vec2(x: 0.5, y: 0), max: Vec2(x: 0.5, y: 0), offsetMin: Vec2(x: -400, y: 100),
                    offsetMax: Vec2(x: 400, y: 136)
                ).flex(.row, align: .centre, padding: UIInsets(horizontal: 16, vertical: 4)))
            .style(UIStyle(background: CommandScreen.panel, cornerRadius: 4))
            .visibility(.collapsed)
            .id("word-panel")
            CommandScreen.workerPanel(presses)
            CommandScreen.postPanel(presses)
            Panel("selection-box")
                .style(UIStyle(background: CommandScreen.boxFill, border: CommandScreen.boxBorder))
                .visibility(.collapsed)
                .id("box")
        }
    }

    /// The button pressed since this was last asked.
    func pressed() -> Button? {
        defer { presses.last = nil }
        return presses.last
    }

    // --- Its parts -------------------------------------------------------------------------------

    private static func stockBar() -> any UINode {
        Panel("stock") {
            swatch(gold)
            Label("", colour: text, scale: 2, name: "gold").layout(UILayout().sized(width: 150)).id("gold")
            swatch(wood)
            Label("", colour: text, scale: 2, name: "wood").layout(UILayout().sized(width: 150)).id("wood")
            Label("", colour: text, scale: 2, name: "units").id("units")
        }
        .layout(
            UILayout.at(x: 16, y: 16, width: 620, height: 40)
                .flex(.row, gap: 10, align: .centre, padding: UIInsets(horizontal: 12, vertical: 4)))
        .style(UIStyle(background: panel, cornerRadius: 4))
    }

    private static func swatch(_ colour: UIColour) -> any UINode {
        Panel("swatch")
            .layout(UILayout().sized(width: 16, height: 16))
            .style(UIStyle(background: colour, cornerRadius: 3))
    }

    private static func workerPanel(_ presses: Presses) -> any UINode {
        corner("workers-panel", height: 132) {
            Label("", colour: faint, scale: 2, name: "hands").id("hands")
            button(title(.barracks, key: "B"), id: "barracks") { presses.last = .barracks }
            button(title(.storehouse, key: "H"), id: "storehouse") { presses.last = .storehouse }
        }
    }

    private static func postPanel(_ presses: Presses) -> any UINode {
        corner("post-panel", height: 152) {
            Label("", colour: faint, scale: 2, name: "post").id("post")
            ProgressBar(0, name: "post-progress")
                .layout(UILayout().sized(height: 10))
                .style(UIStyle(background: raised, cornerRadius: 3, accent: gold))
                .id("post-progress")
            button("", id: "train") { presses.last = .train }
            button("", id: "train-other") { presses.last = .trainOther }
        }
    }

    /// A panel in the lower left corner, for what is selected.
    private static func corner(
        _ id: String, height: Float, @UIBuilder _ children: () -> [any UINode]
    ) -> any UINode {
        Panel(id, children)
            .layout(
                UILayout.anchored(
                    min: Vec2(x: 0, y: 1), max: Vec2(x: 0, y: 1), offsetMin: Vec2(x: 16, y: -16 - height),
                    offsetMax: Vec2(x: 536, y: -16)
                ).flex(.column, gap: 8, padding: UIInsets(10)))
            .style(UIStyle(background: panel, cornerRadius: 4))
            .visibility(.collapsed)
            .id(id)
    }

    private static func button(
        _ title: String, id: String, _ action: @escaping () -> Void
    ) -> any UINode {
        CyberdyneKit.Button(title, colour: text, scale: 2, name: "command") { _ in action() }
            .layout(
                UILayout().flex(.row, align: .centre, padding: UIInsets(horizontal: 10, vertical: 0))
                    .sized(height: 36))
            .style(UIStyle(background: raised, border: edge, cornerRadius: 3))
            .id(id)
    }

    /// A button writes from its very edge.
    private static func title(_ plan: Plan, key: String) -> String {
        "  \(key)   \(plan.name): \(plan.price.words)"
    }

    // --- What it shows ---------------------------------------------------------------------------

    /// Shows `contents`, `delta` seconds after the last ones.
    func show(_ contents: Contents, after delta: Double) throws {
        try tell(contents, delta)
        guard contents != shown else { return }
        try showStock(contents)
        try tree["line"].setText(line(contents), colour: CommandScreen.text, scale: 2)
        // Workers have a panel of their own.
        let fights = contents.selected > contents.hands
        try tree["orders"].setText(
            fights ? "Right click: go, or attack. With Ctrl: go and fight. X: stop. C: hold" : "",
            colour: CommandScreen.text, scale: 2)
        try write("groups", groupsLine(contents))
        try showPanels(contents)
        if let box = contents.box {
            try tree["box"].setLayout(
                .at(x: box.x, y: box.y, width: box.width, height: box.height))
        }
        try tree["box"].setShown(contents.box != nil)
        shown = contents
    }

    /// What the player was told last, for a while.
    private func tell(_ contents: Contents, _ delta: Double) throws {
        if contents.told != shown?.told ?? 0 {
            toldFor = CommandScreen.telling
            try tree["word"].setText(contents.word, colour: CommandScreen.warning, scale: 2)
            try tree["word-panel"].setShown(true)
        } else if toldFor > 0 {
            toldFor -= delta
            if toldFor <= 0 { try tree["word-panel"].setShown(false) }
        }
    }

    private func showStock(_ contents: Contents) throws {
        guard contents.stock != shown?.stock || contents.units != shown?.units else { return }
        try write("gold", "Gold \(contents.stock.gold)")
        try write("wood", "Wood \(contents.stock.wood)")
        try write("units", "Units \(contents.units) of \(Realm.limit)")
    }

    private func showPanels(_ contents: Contents) throws {
        try tree["workers-panel"].setShown(contents.post == nil && contents.hands > 0)
        try write("hands", hint(contents), CommandScreen.faint)
        try tree["post-panel"].setShown(contents.post != nil)
        guard let post = contents.post else { return }
        try write("post", state(of: post), CommandScreen.faint)
        try tree["post-progress"].setProgress(post.progress)
        for (place, (id, key)) in [("train", "T"), ("train-other", "R")].enumerated() {
            let course = post.courses.count > place ? post.courses[place] : nil
            try tree[id].setShown(post.isDone && course != nil)
            guard let course else { continue }
            try write(id, "  \(key)   Train \(course.trade.one): \(course.price.words)")
        }
    }

    private func write(_ id: String, _ text: String, _ colour: UIColour = CommandScreen.text) throws {
        try tree[id].setText(text, colour: colour, scale: 2)
    }

    /// The control groups there are, or how to make one.
    private func groupsLine(_ contents: Contents) -> String {
        let groups = contents.groups.enumerated().filter { $0.element > 0 }.map { "\($0.offset + 1): \($0.element)" }
        if !groups.isEmpty { return "Groups  " + groups.joined(separator: "   ") }
        return contents.selected > 0 ? "Ctrl and 1 to 9: a group of them. The number: that group" : ""
    }

    private func hint(_ contents: Contents) -> String {
        guard let plan = contents.choosing else {
            return contents.hands == 1 ? "1 worker" : "\(contents.hands) workers"
        }
        return "Click where the \(plan.name) goes"
    }

    private func state(of post: Post) -> String {
        guard post.isDone else { return "\(post.plan.name), being built" }
        guard !post.courses.isEmpty else { return "\(post.plan.name): workers bring what they gather" }
        return post.queued == 0 ? post.plan.name : "\(post.plan.name): \(post.queued) in training"
    }

    private func line(_ contents: Contents) -> String {
        var line = "\(contents.selected) selected"
        if contents.idle > 0 { line += ", \(contents.idle) workers idle" }
        if contents.lost > 0 { line += ", \(contents.lost) lost" }
        guard contents.sent > 0 else { return line }
        return line + ", \(contents.arrived) of \(contents.sent) there"
    }
}
