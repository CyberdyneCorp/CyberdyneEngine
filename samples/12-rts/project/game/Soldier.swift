// SPDX-License-Identifier: MIT
// Soldier.swift — one of an army, who fights with a sword or a bow: which it is, is in its numbers. Whom to
// fight is the engine's to find, and where to go the Commander's to say, to all it sends at once.

import CyberdyneKit

@Behaviour(name: "Soldier", schema: 1)
final class Soldier: Behaviour, Keeper {
    @Export(range: 0...12) var speed: Float = 4
    /// Whose it is.
    @Export(range: 0...7) var side: Int = 0
    /// What it can take, and what its armour takes off every hit.
    @Export(range: 1...10000) var health: Int = 60
    @Export(range: 0...100) var armour: Int = 2
    /// What it deals, the seconds between two blows, and the metres it reaches.
    @Export(range: 0...1000) var damage: Int = 10
    @Export(range: 0...30) var cooldown: Float = 1
    @Export(range: 0...60) var range: Float = 0.8
    /// The metres from which it sees an enemy by itself.
    @Export(range: 0...60) var sight: Float = 10
    /// Metres a second its arrows fly, and how high of how far: over a barracks from nine metres. With no
    /// speed it has a sword.
    @Export(range: 0...100) var arrowSpeed: Float = 0
    @Export(range: 0...2) var arrowArc: Float = 0.6

    /// Metres above the ground that it shoots from, and that it sees further than it goes to fight.
    private static let shoulder: Float = 1.4
    private static let margin: Float = 3

    private var trade: Trade { arrowSpeed > 0 ? .archer : .soldier }

    private var gait: Gait?
    private var wounds = Wounds()

    override func onReady() throws {
        gait = try Gait(entity, as: trade.rig, in: world, speed: speed)
        let arrow = Combatant.Projectile(
            speed: arrowSpeed, arc: arrowArc, rise: Soldier.shoulder,
            look: SceneTree.find("../Arrow", from: entity))
        try Combatant(entity).arm(
            .init(
                side: UInt32(side), health: UInt32(health), armour: UInt32(armour), damage: UInt32(damage),
                cooldown: cooldown, range: range, sight: sight,
                projectile: arrowSpeed > 0 ? arrow : nil))
        try FogOfWar.setVision(
            .init(team: Realm.team(side), revealRadius: Fixed(Int32(sight + Soldier.margin))), of: entity)
        Realm.of(side).enlist(entity)
        Session.enter(self)
    }

    func keep(in archive: inout Archive) throws {
        try gait?.keep(in: &archive)
        try wounds.keep(in: &archive)
    }

    override func onFixedUpdate(_ delta: Double) throws {
        guard try Session.runs() else { return }
        let state = try Combatant(entity).state
        let place = gait?.position ?? Vec3()
        Soundscape.strike(state, shooting: arrowSpeed > 0, at: place, of: side)
        wounds.feel(state, of: entity, at: place, side: side)
        guard state.isAlive else {
            Soundscape.hear(.fall, at: place, of: side)
            Realm.of(side).bury(entity)
            if let gait { try Fallen.leave(trade, of: side, at: gait.pose, beside: entity) }
            try Spawn.destroy(entity)
            return
        }
        let enemy = state.isEngaged ? state.target : nil
        try gait?.step(delta, facing: try enemy.map { try Placement($0, in: world).position() }, doing(state))
    }

    /// The blow is the engine's, and seen from the step in which it falls until the next would be got ready for.
    private func doing(_ state: Combatant.State) -> Doing {
        let between = max(Int((cooldown * 60).rounded()), 1)
        let follows = Int(state.cooldown) > (state.isEngaged ? 0 : between / 2)
        if state.struck || follows { return .strokes(.strike, begins: state.struck) }
        return state.isEngaged ? .ready : .nothing
    }

    override func onDestroy() throws {
        Session.leave(self)
        Realm.of(side).dismiss(entity)
    }
}
