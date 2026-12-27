// SPDX-License-Identifier: MIT
// Commander.swift — the player: a camera over the map, a selection, and the orders given to it.
//
// The pointer and the camera belong to the frame, so what is picked and where an order points are
// decided in `onUpdate`. An order changes the game, so it is kept and given in the next fixed step.

import CyberdyneKit

@Behaviour(name: "Commander", schema: 1)
final class Commander: Behaviour {
    /// Metres between two soldiers where they are sent.
    @Export(range: 0.8...5) var spacing: Float = 1.3
    /// The map's edge in metres; the camera looks at no ground beyond it.
    @Export(range: 16...512) var extent: Float = 96
    /// What the world shows of the game: its soldiers, those selected, the orders given, and how many
    /// of those last sent are there.
    @Export var soldiers: Int = 0
    @Export var selected: Int = 0
    @Export var orders: Int = 0
    @Export var arrived: Int = 0

    /// The banner that stands where the last order pointed.
    @Node("../Banner") var banner: Entity?

    private var army: [Entity] = []
    private var selection = Selection()
    private var marked: Set<Entity> = []
    private var order: (soldiers: [Entity], point: Vec3)?
    private var sent: [Entity] = []
    private var eye = StrategyCamera()
    private var screen: CommandScreen?

    override func onReady() throws {
        army = roster()
        soldiers = army.count
        eye = StrategyCamera(over: try Placement(entity, in: world).position(), extent: extent)
        screen = try CommandScreen(for: self)
    }

    /// Every soldier, by the names the editor gave them: "Soldier", "Soldier 2", "Soldier 3" and on.
    private func roster() -> [Entity] {
        var found: [Entity] = []
        while let next = SceneTree.find(
            found.isEmpty ? "../Soldier" : "../Soldier \(found.count + 1)", from: entity)
        {
            found.append(next)
        }
        return found
    }

    override func onUpdate(_ delta: Double) throws {
        guard let camera = try Camera.active() else { return }
        let pointer = try Input.pointer()
        eye.steer(
            pan: try Input.action("pan").axis2, turn: try Input.action("turn").scalar,
            pointer: pointer, viewport: try camera.view().viewport, delta: Float(delta))
        try camera.overridePose(eye.pose)
        try select(pointer, camera)
        if pointer.pressed.contains(.right), !pointer.isOverUI, !selection.chosen.isEmpty,
            let point = try Ground.hit(by: camera.ray(under: pointer))
        {
            order = (selection.chosen, point)
        }
        try mark()
        try screen?.show(
            CommandScreen.Contents(
                box: selection.box, soldiers: soldiers, selected: selection.chosen.count, sent: sent.count,
                arrived: arrived))
    }

    override func onFixedUpdate(_ delta: Double) throws {
        selected = selection.chosen.count
        if let given = order {
            order = nil
            try NavAgent.move(
                given.soldiers.map { NavAgent($0) }, to: given.point, spacing: spacing)
            sent = given.soldiers
            orders += 1
            if let banner {
                try Placement(banner, in: world).setPosition(given.point)
            }
        }
        arrived = try sent.filter { try NavAgent($0).state.status == .arrived }.count
    }

    /// A press on the world begins a pick, and its release makes it.
    private func select(_ pointer: Pointer, _ camera: Camera) throws {
        if try Input.action("everyone").justPressed {
            selection.replace(with: army)
        }
        if pointer.pressed.contains(.left), !pointer.isOverUI {
            selection.press(at: pointer.position)
        }
        selection.drag(to: pointer.position)
        if pointer.released.contains(.left), selection.isPicking {
            selection.release(
                at: pointer.position, over: try onScreen(camera),
                adding: try Input.modifiers().contains(.shift))
        }
    }

    /// The soldiers the camera sees, and where on the screen.
    private func onScreen(_ camera: Camera) throws -> [Selection.Candidate] {
        let places = try army.map { try Placement($0, in: world).position() }
        return zip(army, try camera.project(places))
            .filter { $1.isOnScreen && !$1.isBehind }
            .map { Selection.Candidate(entity: $0, at: $1.position) }
    }

    /// The selected are outlined, and nobody else.
    private func mark() throws {
        let wanted = Set(selection.chosen)
        guard let world, wanted != marked else { return }
        for soldier in marked.subtracting(wanted) {
            try world.clearHighlight(soldier)
        }
        for soldier in wanted.subtracting(marked) {
            try world.highlight(soldier, .selected(red: 72, green: 200, blue: 255))
        }
        marked = wanted
    }
}
