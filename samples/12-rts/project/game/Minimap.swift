// SPDX-License-Identifier: MIT
// Minimap.swift — the map in the lower right corner: the ground that the player's side has seen, their units and
// buildings, those of the enemy that it sees or remembers, what there is to gather, what the camera sees, and
// where somebody was just attacked. North is up, wherever the camera is turned.

import CyberdyneKit

final class Minimap {
    /// Something on it, in pixels.
    private struct Mark: Equatable {
        var x: Int
        var y: Int
        var width: Int
        var height: Int
        var colour: UIColour

        var layout: UILayout { .at(x: Float(x), y: Float(y), width: Float(width), height: Float(height)) }
    }

    /// One element of the screen, and what it shows.
    private struct Spot {
        let element: UIElement
        var mark: Mark?
    }

    /// Pixels: its edge, its frame's width, and those between it and the edges of the screen.
    static let size: Float = 192
    private static let frame: Float = 4
    private static let away: Float = 16
    /// How many cells of the ground lie along an edge, and rows of them that one frame looks at.
    private static let cells = 32
    private static let rowsAFrame = 4
    /// The most it marks at once, and the pieces that each side of what the camera sees is drawn with.
    private static let most = 420
    private static let pieces = 14
    private static let flashes = 4
    /// Seconds between two looks at where everybody is, and those that an attack flashes for.
    private static let pause = 0.1
    private static let flashing = 3.0
    /// Metres round an attack in which another is the same one.
    private static let near: Float = 14
    /// Metres over the lowest ground from which it is a hill's.
    private static let high: Float = 1.6

    // Alpha, red, green, blue, with the colour already multiplied by the alpha.
    private static let unknown: UIColour = 0xFF06_080A
    private static let rim: UIColour = 0xFF4A_6478
    private static let view: UIColour = 0xFFE8_F0F4
    private static let alarm: UIColour = 0xFFFF_4030
    private static let own: UIColour = 0xFF58_B8FF
    private static let foe: UIColour = 0xFFFF_5A40
    private static let gold: UIColour = 0xFFF0_C038
    private static let wood: UIColour = 0xFFB0_7840

    private let side: Int
    /// The map's edge in metres.
    private let extent: Float
    private let tree: UITree
    /// What each cell of the ground shows, once its side has seen it.
    private var ground: [UIColour?]
    private var tiles: [UIElement] = []
    private var spots: [Spot] = []
    private var outline: [Spot] = []
    private var rings: [Spot] = []
    /// The height of the ground in each cell, once it was measured.
    private var heights: [Float?]
    private var row = 0
    private var looks = 0
    private var sightings: Sightings
    private var wait = 0.0
    private var attacks: [(place: Vec3, age: Double)] = []

    /// What stands on it, by whose or what it is.
    struct Tally: Equatable {
        var friends = 0
        var foes = 0
        var sources = 0
    }
    private(set) var tally = Tally()
    /// How many pieces of the camera's outline are on it.
    var outlined: Int { outline.filter { $0.mark != nil }.count }

    /// What it has seen, where it is attacked and when it looks next. The ground it has drawn in a few frames.
    func keep(in archive: inout Archive) throws {
        try sightings.keep(in: &archive)
        try archive.keep(&looks)
        try archive.keep(&wait)
        try archive.keep(&attacks, blank: (Vec3(), 0)) {
            try $0.keep(&$1.place)
            try $0.keep(&$1.age)
        }
        try archive.keep(&tally.friends)
        try archive.keep(&tally.foes)
        try archive.keep(&tally.sources)
    }

    init(for owner: Behaviour, side: Int, extent: Float) throws {
        self.side = side
        self.extent = extent
        sightings = Sightings(of: side)
        ground = [UIColour?](repeating: nil, count: Minimap.cells * Minimap.cells)
        heights = [Float?](repeating: nil, count: Minimap.cells * Minimap.cells)
        tree = try owner.mountUI {
            Panel("minimap") {
                Panel("minimap-map") {
                    Minimap.layer("ground")
                    Minimap.layer("marks")
                    Minimap.layer("outline")
                    Minimap.layer("rings")
                }
                .layout(
                    .at(x: Minimap.frame, y: Minimap.frame, width: Minimap.size, height: Minimap.size)
                        .laying(.absolute))
                .style(UIStyle(background: Minimap.unknown, clipsChildren: true))
                .id("map")
            }
            .layout(
                UILayout.anchored(
                    min: Vec2(x: 1, y: 1), max: Vec2(x: 1, y: 1),
                    offsetMin: Vec2(
                        x: -Minimap.away - Minimap.size - 2 * Minimap.frame,
                        y: -Minimap.away - Minimap.size - 2 * Minimap.frame),
                    offsetMax: Vec2(x: -Minimap.away, y: -Minimap.away)
                ).laying(.absolute))
            .style(UIStyle(background: Minimap.rim, cornerRadius: 3))
            .id("minimap")
        }
        try fill(for: owner.entity)
    }

    private static func layer(_ id: String) -> any UINode {
        Panel(id)
            .layout(.at(x: 0, y: 0, width: size, height: size).laying(.absolute))
            .id(id)
    }

    /// Its elements are made once, and from then on only moved.
    private func fill(for owner: Entity) throws {
        let edge = Minimap.size / Float(Minimap.cells)
        for index in 0..<Minimap.cells {
            let strip = try UI.create(.panel, in: tree["ground"], name: "minimap-row", owner: owner)
            try strip.setLayout(
                .at(x: 0, y: Float(index) * edge, width: Minimap.size, height: edge).laying(.absolute))
            for column in 0..<Minimap.cells {
                let tile = try UI.create(.panel, in: strip, name: "minimap-tile", owner: owner)
                try tile.setLayout(.at(x: Float(column) * edge, y: 0, width: edge, height: edge))
                tiles.append(tile)
            }
        }
        func made(_ count: Int, in layer: String) throws -> [Spot] {
            try (0..<count).map { _ in
                let element = try UI.create(.panel, in: tree[layer], name: "minimap-spot", owner: owner)
                try element.setShown(false)
                return Spot(element: element)
            }
        }
        spots = try made(Minimap.most, in: "marks")
        outline = try made(4 * Minimap.pieces, in: "outline")
        rings = try made(Minimap.flashes, in: "rings")
    }

    // --- What the pointer does -------------------------------------------------------------------

    /// Its place on the screen, without the frame. The interface has the whole window and the picture may have
    /// less, so where it is drawn is asked and not computed.
    private var place: UIRect { get throws { try tree["map"].rect } }

    /// Whether `point` of the screen is on it.
    func contains(_ point: Vec2) throws -> Bool { try place.contains(point) }

    /// The place on the ground that `point` of the screen is, or is nearest to, at no height.
    func spot(under point: Vec2) throws -> Vec3 {
        let place = try place
        func along(_ at: Float, _ from: Float) -> Float {
            min(max((at - from) / Minimap.size, 0), 1) * extent
        }
        return Vec3(x: along(point.x, place.x), y: 0, z: along(point.y, place.y))
    }

    // --- What it shows ---------------------------------------------------------------------------

    /// Somebody of the player's is attacked at `place`. Whether it is news: not when one flashes there.
    func flash(at place: Vec3) -> Bool {
        if attacks.contains(where: { $0.place.away(from: place) <= Minimap.near }) { return false }
        if attacks.count == Minimap.flashes { attacks.removeFirst() }
        attacks.append((place, 0))
        return true
    }

    /// One frame of it, `delta` seconds after the last; the camera sees the ground between `corners`.
    func show(_ realm: Realm, corners: [Vec3], after delta: Double) throws {
        try showGround()
        try sightings.look(looks % Sightings.shares, at: looks)
        looks += 1
        wait -= delta
        if wait <= 0, looks >= Sightings.shares {
            wait = Minimap.pause
            try showMarks(realm)
        }
        try show(lines(round: corners), with: &outline)
        try showAttacks(after: delta)
    }

    /// A few rows of the ground, by how the side knows it.
    private func showGround() throws {
        for _ in 0..<Minimap.rowsAFrame {
            for column in 0..<Minimap.cells { try showTile(row * Minimap.cells + column) }
            row = (row + 1) % Minimap.cells
        }
    }

    private func showTile(_ index: Int) throws {
        let metres = extent / Float(Minimap.cells)
        let centre = Vec3(
            x: (Float(index % Minimap.cells) + 0.5) * metres, y: 0,
            z: (Float(index / Minimap.cells) + 0.5) * metres)
        let known = try FogOfWar.cell(team: Realm.team(side), at: centre.onMap)
        guard known != .unexplored else { return }
        // Of ground that nobody saw not even the height is asked.
        let height = try heights[index] ?? Ground.height(at: centre)
        heights[index] = height
        let colour = Minimap.colour(of: height, seen: known == .visible)
        guard colour != ground[index] else { return }
        ground[index] = colour
        try tiles[index].setStyle(UIStyle(background: colour))
    }

    /// Green in the plain and grey on the hills, the higher the lighter, and darker where nobody looks now.
    private static func colour(of height: Float, seen: Bool) -> UIColour {
        let light = min(max(height / 8, 0), 1)
        let plain = height < high
        let red = (plain ? 62 : 104) + 60 * light
        let green = (plain ? 92 : 98) + 60 * light
        let blue = (plain ? 44 : 88) + 60 * light
        let share: Float = seen ? 1 : 0.5
        return 0xFF00_0000 | UInt32(red * share) << 16 | UInt32(green * share) << 8 | UInt32(blue * share)
    }

    /// Everybody of the player's, and of the enemy who is in the sightings.
    private func showMarks(_ realm: Realm) throws {
        var marks: [Mark] = sightings.sources.map {
            mark($0.ground, $0.goods == .gold ? Minimap.gold : Minimap.wood)
        }
        marks += realm.buildings.map { mark($0.ground, Minimap.own) }
        marks += sightings.posts.map { mark($0.ground, Minimap.foe) }
        let theirs = sightings.units.filter { looks - $0.tick <= 2 * Sightings.shares }
        let ours = try realm.units.map { try Placement($0, in: Runtime.world).position() }
        marks += crowd(ours, Minimap.own) + crowd(theirs.map(\.place), Minimap.foe)
        try show(marks, with: &spots)
        tally = count()
    }

    private func count() -> Tally {
        var tally = Tally()
        for mark in spots.compactMap(\.mark) {
            switch mark.colour {
            case Minimap.own: tally.friends += 1
            case Minimap.foe: tally.foes += 1
            default: tally.sources += 1
            }
        }
        return tally
    }

    /// The units at `places`. Those who stand together are one mark.
    private func crowd(_ places: [Vec3], _ colour: UIColour) -> [Mark] {
        var taken: Set<Int> = []
        return places.map { mark($0, 4, colour) }.filter {
            taken.insert($0.x / 3 * 1024 + $0.y / 3).inserted
        }
    }

    private func mark(_ point: Vec3, _ size: Int, _ colour: UIColour) -> Mark {
        let scale = Minimap.size / extent
        return Mark(
            x: Int(point.x * scale) - size / 2, y: Int(point.z * scale) - size / 2, width: size, height: size,
            colour: colour)
    }

    private func mark(_ ground: Footprint, _ colour: UIColour) -> Mark {
        let scale = Minimap.size / extent
        let (wide, deep) = (max(ground.half.x * scale, 3), max(ground.half.y * scale, 3))
        return Mark(
            x: Int(ground.centre.x * scale - wide), y: Int(ground.centre.z * scale - deep), width: Int(2 * wide),
            height: Int(2 * deep), colour: colour)
    }

    /// The edges of what the camera sees, as far as they are on the map: each is a stair of level or upright
    /// pieces, as a panel cannot lean.
    private func lines(round corners: [Vec3]) -> [Mark] {
        corners.indices.flatMap { corner -> [Mark] in
            let (from, to) = (corners[corner], corners[(corner + 1) % corners.count])
            guard let shown = shares(from: from, to: to) else { return [] }
            let step = (shown.upperBound - shown.lowerBound) / Float(Minimap.pieces)
            let (across, along) = (to.x - from.x, to.z - from.z)
            return (0..<Minimap.pieces).map { piece in
                let middle = shown.lowerBound + (Float(piece) + 0.5) * step
                return line(
                    at: Vec3(x: from.x + across * middle, y: 0, z: from.z + along * middle), across * step,
                    along * step)
            }
        }
    }

    /// The part of the way from one place to another that lies on the map, in shares of it.
    private func shares(from: Vec3, to: Vec3) -> ClosedRange<Float>? {
        var (first, last): (Float, Float) = (0, 1)
        for (start, length) in [(from.x, to.x - from.x), (from.z, to.z - from.z)] {
            guard abs(length) > 0.001 else {
                if start < 0 || start > extent { return nil }
                continue
            }
            let (one, other) = (-start / length, (extent - start) / length)
            (first, last) = (max(first, min(one, other)), min(last, max(one, other)))
        }
        return first < last ? first...last : nil
    }

    /// A piece of a line with its middle at `point`, as long as the longer of its two ways.
    private func line(at point: Vec3, _ across: Float, _ along: Float) -> Mark {
        let scale = Minimap.size / extent
        let (wide, deep) = (abs(across) * scale, abs(along) * scale)
        let isLevel = wide >= deep
        let (width, height) = (isLevel ? Int(wide) + 2 : 2, isLevel ? 2 : Int(deep) + 2)
        return Mark(
            x: Int(point.x * scale) - width / 2, y: Int(point.z * scale) - height / 2, width: width,
            height: height, colour: Minimap.view)
    }

    /// Moves `spots` to `marks`, and hides those there are too many of.
    private func show(_ marks: [Mark], with spots: inout [Spot]) throws {
        for index in spots.indices {
            let mark = index < marks.count ? marks[index] : nil
            let old = spots[index].mark
            guard mark != old else { continue }
            spots[index].mark = mark
            let element = spots[index].element
            guard let mark else {
                try element.setShown(false)
                continue
            }
            if old == nil { try element.setShown(true) }
            if old?.colour != mark.colour { try element.setStyle(UIStyle(background: mark.colour)) }
            try element.setLayout(mark.layout)
        }
    }

    /// A ring that closes in on where it happens, once a second.
    private func showAttacks(after delta: Double) throws {
        for index in attacks.indices { attacks[index].age += delta }
        attacks.removeAll { $0.age > Minimap.flashing }
        for index in rings.indices {
            let element = rings[index].element
            guard index < attacks.count else {
                if rings[index].mark != nil { try element.setShown(false) }
                rings[index].mark = nil
                continue
            }
            let phase = attacks[index].age.truncatingRemainder(dividingBy: 1)
            let ring = mark(attacks[index].place, 34 - Int(24 * phase), Minimap.alarm)
            if rings[index].mark == nil {
                try element.setShown(true)
                try element.setStyle(UIStyle(border: Minimap.alarm, borderWidth: 2, cornerRadius: 3))
            }
            rings[index].mark = ring
            try element.setLayout(ring.layout)
        }
    }
}
