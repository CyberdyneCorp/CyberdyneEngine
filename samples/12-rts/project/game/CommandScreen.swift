// SPDX-License-Identifier: MIT
// CommandScreen.swift — what is drawn over the map: the box being dragged, and a line about the army.

import CyberdyneKit

final class CommandScreen {
    struct Contents: Equatable {
        var box: UIRect?
        var soldiers = 0
        var selected = 0
        var sent = 0
        var arrived = 0
    }

    /// Alpha, red, green, blue, with the colour already multiplied by the alpha.
    private static let text: UIColour = 0xFFE8_F0F4
    private static let panel: UIColour = 0xB00B_0E12
    private static let boxBorder: UIColour = 0xFF48_C8FF
    private static let boxFill: UIColour = 0x280B_1F28

    private let tree: UITree
    private var shown: Contents?

    init(for owner: Behaviour) throws {
        tree = try owner.mountUI {
            Panel("army") {
                Label("", colour: CommandScreen.text, scale: 2, name: "army-line").id("line")
            }
            .layout(.at(x: 16, y: 16, width: 520, height: 36))
            .style(UIStyle(background: CommandScreen.panel, cornerRadius: 4))
            Panel("selection-box")
                .style(
                    UIStyle(background: CommandScreen.boxFill, border: CommandScreen.boxBorder)
                )
                .visibility(.collapsed)
                .id("box")
        }
    }

    func show(_ contents: Contents) throws {
        guard contents != shown else { return }
        try tree["line"].setText(line(contents), colour: CommandScreen.text, scale: 2)
        if let box = contents.box {
            try tree["box"].setLayout(
                .at(x: box.x, y: box.y, width: box.width, height: box.height))
        }
        try tree["box"].setShown(contents.box != nil)
        shown = contents
    }

    private func line(_ contents: Contents) -> String {
        let chosen = "\(contents.selected) of \(contents.soldiers) selected"
        guard contents.sent > 0 else { return chosen }
        return chosen + "  \(contents.arrived) of \(contents.sent) there"
    }
}
