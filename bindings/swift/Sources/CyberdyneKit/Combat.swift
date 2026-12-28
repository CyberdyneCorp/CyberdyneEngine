// SPDX-License-Identifier: MIT
// Combat.swift — combat of a game made in the editor, ABI 1.25 and 1.26: who fights, with what, and the
// orders they are given.
//
// Give an entity its numbers with `arm`, and the engine does the rest in every fixed step: whom it
// sees, whether it goes after them, when it strikes and what a hit takes. A unit must be a `NavAgent`
// first; a structure stands where its entity was. The game's part is to say who has which numbers, to
// order them, and to read `state`: one that is not alive is out of everybody's way, and stays to be
// asked about until the game destroys its entity.

import CyberdyneABI
import CyberdyneCore

/// An entity that fights, or is fought.
public struct Combatant: Hashable, Sendable {
    /// Its entity.
    public let entity: Entity

    /// Treats `entity` as one that is armed, or is about to be.
    public init(_ entity: Entity) {
        self.entity = entity
    }

    /// What it shoots, which flies to its target and strikes when it gets there. Nothing between the two
    /// stops it.
    public struct Projectile: Equatable, Sendable {
        /// Metres a second over the ground.
        public var speed: Float
        /// How high it flies above a straight line, of how far it goes: with 0.5, five metres on its way to
        /// somebody ten metres off.
        public var arc: Float
        /// Metres that it leaves from: above the ground under a unit, or above a structure's own place.
        public var rise: Float
        /// The entity whose model it has, drawn with its -Z ahead. It need not be visible itself. Nil for one
        /// that is not seen.
        public var look: Entity?

        /// One that flies `speed` metres a second.
        public init(speed: Float, arc: Float = 0, rise: Float = 0, look: Entity? = nil) {
            self.speed = speed
            self.arc = arc
            self.rise = rise
            self.look = look
        }
    }

    /// What it fights with, and what it takes to bring it down.
    public struct Arms: Equatable, Sendable {
        /// Whose it is. Those of other sides are its enemies, and cannot walk through it.
        public var side: UInt32
        /// What it begins with, and the most it has. At least 1.
        public var health: UInt32
        /// Taken off every hit, which still takes one point.
        public var armour: UInt32
        /// What a hit takes, before armour. Zero for one that is fought and does not fight.
        public var damage: UInt32
        /// Seconds between two hits.
        public var cooldown: Float
        /// Metres it reaches, from its edge to its target's.
        public var range: Float
        /// Metres from which it sees an enemy for itself, the same way.
        public var sight: Float
        /// For a structure, half its width along x and half its depth along z. Nil for a unit.
        public var structure: Vec2?
        /// Metres to its top: from the ground under a unit, or from a structure's own place. Nil for a
        /// person's.
        public var height: Float?
        /// What it shoots. Nil for one whose hits land at once.
        public var projectile: Projectile?

        /// One that does not fight, unless given `damage`.
        public init(
            side: UInt32, health: UInt32, armour: UInt32 = 0, damage: UInt32 = 0,
            cooldown: Float = 0, range: Float = 0, sight: Float = 0, structure: Vec2? = nil,
            height: Float? = nil, projectile: Projectile? = nil
        ) {
            self.side = side
            self.health = health
            self.armour = armour
            self.damage = damage
            self.cooldown = cooldown
            self.range = range
            self.sight = sight
            self.structure = structure
            self.height = height
            self.projectile = projectile
        }

        var raw: CyCombatSpec {
            var raw = CyCombatSpec()
            raw.struct_size = UInt32(MemoryLayout<CyCombatSpec>.size)
            raw.side = side
            raw.health = health
            raw.armour = armour
            raw.damage = damage
            raw.cooldown = cooldown
            raw.range = range
            raw.sight = sight
            if let structure {
                raw.flags = CY_COMBAT_STRUCTURE
                raw.half_extents = (structure.x, structure.y)
            }
            raw.height = height ?? 0
            if let projectile {
                raw.projectile_speed = projectile.speed
                raw.projectile_arc = projectile.arc
                raw.projectile_rise = projectile.rise
                raw.projectile = projectile.look?.bits ?? 0
            }
            return raw
        }
    }

    /// What units may be told.
    public enum Order: Equatable, Sendable {
        /// Go there, whoever is met.
        case move(to: Vec3)
        /// Go there, fight whoever is met, and go on.
        case attackMove(to: Vec3)
        /// Fight that one until it falls, wherever it goes, and then attack-move to where it fell.
        case attack(Entity)
        /// Stand, and fight whoever comes in sight.
        case stop
        /// Stand whatever happens, and fight whoever comes in range.
        case hold

        var raw: CyCombatOrder {
            var raw = CyCombatOrder()
            raw.struct_size = UInt32(MemoryLayout<CyCombatOrder>.size)
            switch self {
            case .move(let point):
                raw.kind = CombatOrderKind.move.rawValue
                raw.point = (point.x, point.y, point.z)
            case .attackMove(let point):
                raw.kind = CombatOrderKind.attackMove.rawValue
                raw.point = (point.x, point.y, point.z)
            case .attack(let target):
                raw.kind = CombatOrderKind.attack.rawValue
                raw.target = target.bits
            case .stop: raw.kind = CombatOrderKind.stop.rawValue
            case .hold: raw.kind = CombatOrderKind.hold.rawValue
            }
            return raw
        }
    }

    /// What it is at.
    public struct State: Equatable, Sendable {
        /// It has health left.
        public var isAlive: Bool
        /// Its target was in its range in the last fixed step.
        public var isEngaged: Bool
        /// It was on its way to its target.
        public var isChasing: Bool
        /// It struck, or shot.
        public var struck: Bool
        /// Whose it is.
        public var side: UInt32
        /// What it is about.
        public var stance: CombatStance
        /// What it has left: zero once it is dead.
        public var health: UInt32
        /// What it began with, for a bar to be drawn against.
        public var maxHealth: UInt32
        /// Fixed steps until it may strike again.
        public var cooldown: UInt32
        /// How many it has brought down.
        public var kills: UInt32
        /// Whom it fights.
        public var target: Entity?

        init(_ raw: CyCombatState) {
            isAlive = raw.flags & CY_COMBAT_ALIVE != 0
            isEngaged = raw.flags & CY_COMBAT_ENGAGED != 0
            isChasing = raw.flags & CY_COMBAT_CHASING != 0
            struck = raw.flags & CY_COMBAT_STRUCK != 0
            side = raw.side
            stance = CombatStance(rawValue: raw.stance) ?? .idle
            health = raw.health
            maxHealth = raw.max_health
            cooldown = raw.cooldown
            kills = raw.kills
            target = raw.target == 0 ? nil : Entity(bits: raw.target)
        }
    }

    /// Give it its numbers. Again, for one that is armed: it has the new ones, and keeps the harm it has
    /// taken. At load or in a fixed update. Throws `.notFound` for a unit that is not a ``NavAgent``.
    public func arm(_ arms: Arms) throws {
        var raw = arms.raw
        try GameServices.engine().combatArm(entity: entity.bits, spec: &raw)
    }

    /// What it is at. Throws `.notFound` when it was never armed.
    public var state: State {
        get throws {
            var raw = CyCombatState()
            raw.struct_size = UInt32(MemoryLayout<CyCombatState>.size)
            try GameServices.engine().combatState(entity: entity.bits, into: &raw)
            return State(raw)
        }
    }

    /// Give it `health` points, or as many as it can have. Not zero, which only a hit brings, and nothing to
    /// one that is dead. At load or in a fixed update.
    public func setHealth(_ health: UInt32) throws {
        try GameServices.engine().combatSetHealth(entity: entity.bits, health: health)
    }

    /// Draw a health bar of `colour`, 0xRRGGBB, over everybody of `side` who is hurt or highlighted, from now
    /// on. In any phase.
    public static func showHealth(ofSide side: UInt32, colour: UInt32) throws {
        try GameServices.engine().combatShowSide(side: side, colour: colour)
    }

    /// Tell `units` to do `order`, as one group where it sends them somewhere: each gets a place of its
    /// own there, `spacing` metres from the next (zero: from their radii). Fixed update only. The dead
    /// are passed over. Throws `.notFound`, and orders nobody, when one of them is not an armed unit.
    public static func order(_ units: [Combatant], _ order: Order, spacing: Float = 0) throws {
        let entities = units.map(\.entity.bits)
        var raw = order.raw
        raw.spacing = spacing
        let engine = try GameServices.engine()
        try entities.withUnsafeBufferPointer { entities in
            try engine.combatOrder(
                entities: entities.baseAddress, count: UInt32(entities.count), order: &raw)
        }
    }
}
