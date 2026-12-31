// SPDX-License-Identifier: MIT
// Fallen.swift — what is left of who falls: they go down where they stood, lie there for a while and are gone. A node
// of its own, which nothing in the rules knows of: who fell is out of the world in the step in which they always were.

import CyberdyneKit

@Behaviour(name: "Fallen", schema: 1)
final class Fallen: Behaviour, Keeper {
    /// Whose body it is: a `Rig`.
    @Export var unit: String = "swordsman"
    @Export(range: 0...7) var side: Int = 0

    /// Fixed steps after which one begins to sink, and is gone. Going down takes 54.
    private static let lying = 240
    private static let gone = 300
    /// Metres it sinks by a step at the end.
    private static let sinking: Float = 0.01

    private var motion: Motion?
    private var age = 0

    /// Leaves the body of `one`, who stood at `pose`. On a map without a pattern of it, nothing.
    static func leave(_ trade: Trade, of side: Int, at pose: Pose, beside one: Entity) throws {
        guard let pattern = try Realm.of(side).pattern(of: "Fallen \(trade.pattern)", beside: one) else { return }
        let body = try pattern.instantiate(at: pose)
        // At once, or it would be seen standing, and by those who may not see it.
        _ = try prepare(body, as: trade.rig, of: side)
    }

    /// The motion of falling, and no sight of its own: like the living, it is hidden where nobody sees it.
    private static func prepare(_ body: Entity, as rig: Rig, of side: Int) throws -> Motion {
        try FogOfWar.setVision(.init(team: Realm.team(side), revealRadius: Fixed(0)), of: body)
        var motion = try Motion(of: body, as: rig)
        try motion.begin(.fall, over: 0)
        return motion
    }

    override func onReady() throws {
        motion = try Fallen.prepare(entity, as: Rig(rawValue: unit) ?? .swordsman, of: side)
        Session.enter(self)
    }

    override func onDestroy() throws { Session.leave(self) }

    func keep(in archive: inout Archive) throws {
        try archive.keep(&age)
        try motion?.keep(in: &archive)
    }

    override func onFixedUpdate(_ delta: Double) throws {
        guard try Session.runs() else { return }
        age += 1
        if age >= Fallen.gone { return try Spawn.destroy(entity) }
        guard age > Fallen.lying else { return }
        let place = try Placement(entity, in: world)
        var at = try place.position()
        at.y -= Fallen.sinking
        try place.setPosition(at)
    }
}
