// SPDX-License-Identifier: MIT
// Sounds.swift — which sounds the game has, how many of each may be heard at once, and which of those that
// happen are. Asks the engine for nothing, so what is chosen follows from what it is told.

import CyberdyneKit

/// What can be heard. Each has a few cues in audio/cues, its name with a number.
enum Noise: Int, CaseIterable {
    case sword, bow, arrow, fall, dig, chop, hammer, raze
    case finished, trained, alarm
    case click, order

    /// How a noise is kept from becoming a din.
    struct Manner {
        /// How many cues it has, one after another in turn. One has no number in its name.
        var variants = 1
        /// How many of it sound at once, how long each takes, and the seconds from one to the next.
        var voices: Int
        var seconds: Double
        var gap: Double
    }

    var manner: Manner {
        switch self {
        case .sword: return Manner(variants: 4, voices: 5, seconds: 0.45, gap: 0.07)
        case .bow: return Manner(variants: 2, voices: 2, seconds: 0.1, gap: 0.09)
        case .arrow: return Manner(variants: 2, voices: 3, seconds: 0.24, gap: 0.08)
        case .fall: return Manner(variants: 4, voices: 2, seconds: 0.66, gap: 0.3)
        case .dig: return Manner(variants: 3, voices: 2, seconds: 0.45, gap: 0.16)
        case .chop: return Manner(variants: 2, voices: 2, seconds: 0.3, gap: 0.16)
        case .hammer: return Manner(variants: 3, voices: 2, seconds: 0.22, gap: 0.13)
        case .raze: return Manner(voices: 2, seconds: 1.3, gap: 0.4)
        case .finished: return Manner(voices: 1, seconds: 0.8, gap: 1)
        case .trained: return Manner(voices: 1, seconds: 0.55, gap: 1)
        case .alarm: return Manner(voices: 1, seconds: 2.2, gap: 10)
        case .click: return Manner(voices: 2, seconds: 0.1, gap: 0.05)
        case .order: return Manner(voices: 1, seconds: 0.15, gap: 0.1)
        }
    }

    /// What the player is told, and hears wherever the camera is.
    var isNotice: Bool { self == .finished || self == .trained || self == .alarm }

    /// Whether it is the screen's and not the map's.
    var isOnScreen: Bool { self == .click || self == .order }

    /// The cue of its `count`th time.
    func cue(_ count: Int) -> String {
        manner.variants == 1 ? "\(self)" : "\(self)-\(count % manner.variants + 1)"
    }
}

/// One thing that made a noise.
struct Sound {
    let noise: Noise
    let place: Vec3
    let side: Int
}

/// Where the player hears from: over the ground they look at.
struct Ear {
    let eye: Vec3
    let focus: Vec3
    /// Metres from the eye to the focus.
    let distance: Float
    let side: Int

    /// The metres at which a cue is as loud as it was made: the engine's voices fall off with one over the
    /// distance, and the map's bus and its cues are that much louder.
    private static let full: Float = 16
    /// Beyond so many of its distances from the focus nothing is heard.
    private static let reach: Float = 1.5
    /// How fast it fades to there.
    private static let fading: Float = 1.5

    func hears(_ place: Vec3) -> Bool { focus.away(from: place) <= Ear.reach * distance }

    /// Where to put a voice for something at `place`, so that it comes from there and is loud by where the
    /// player looks: the eye is far above the map, and by its own distance everything would be as faint. Full
    /// in the middle of the picture, two fifths at its edge and a quarter where it ends; fainter from higher
    /// up. A notice is never less than a half. Several at once are louder than one.
    func voice(at place: Vec3, isNotice: Bool, crowd: Int) -> Vec3 {
        let aside = focus.away(from: place) / distance
        let far = 1 + Ear.fading * aside * aside
        let fade = isNotice ? min(far, 2) : far
        let height = 0.5 + 0.5 * distance / 34
        let metres = Ear.full * height * fade / (1 + 0.15 * Float(min(crowd, 5) - 1))
        let (x, y, z) = (place.x - eye.x, place.y - eye.y, place.z - eye.z)
        let scale = metres / max((x * x + y * y + z * z).squareRoot(), 0.001)
        return Vec3(x: eye.x + x * scale, y: eye.y + y * scale, z: eye.z + z * scale)
    }
}

/// Who sounds, and until when. By its own clock and by how long each noise takes, and not by what the device
/// says, so that the same is chosen with sound and without.
struct Chorus {
    private var now = 0.0
    private var ends: [Noise: [Double]] = [:]
    private var last: [Noise: Double] = [:]
    /// How many of each there have been, and the most of the map's at once.
    private(set) var counts = [Int](repeating: 0, count: Noise.allCases.count)
    private(set) var most = 0

    mutating func advance(_ delta: Double) {
        now += delta
        for noise in ends.keys { ends[noise]?.removeAll { $0 <= now } }
    }

    func sounding(_ noise: Noise) -> Int { ends[noise]?.count ?? 0 }

    func hasRoom(for noise: Noise) -> Bool {
        let manner = noise.manner
        if let last = last[noise], now - last < manner.gap { return false }
        return sounding(noise) < manner.voices
    }

    /// Takes a place for one, and the cue it is to have.
    mutating func take(_ noise: Noise) -> String {
        ends[noise, default: []].append(now + noise.manner.seconds)
        last[noise] = now
        most = max(most, ends.reduce(0) { $0 + ($1.key.isOnScreen ? 0 : $1.value.count) })
        defer { counts[noise.rawValue] += 1 }
        return noise.cue(counts[noise.rawValue])
    }
}
