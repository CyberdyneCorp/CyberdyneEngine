// SPDX-License-Identifier: MIT
// Soundscape.swift — what the player hears. Everyone says in a fixed step what they do that makes a noise, and
// the frame after plays some of it. Nothing asks what was heard, so a match is the same without this node.

import CyberdyneKit

@Behaviour(name: "Soundscape", schema: 1)
final class Soundscape: Behaviour {
    /// Whether there is music.
    @Export var music: Bool = true
    /// What the world shows of it: how often each noise was heard, the most voices on the map at once, and how
    /// often somebody whom the fog hides made one.
    @Export var swords: Int = 0
    @Export var bows: Int = 0
    @Export var arrows: Int = 0
    @Export var falls: Int = 0
    @Export var digs: Int = 0
    @Export var chops: Int = 0
    @Export var hammers: Int = 0
    @Export var razed: Int = 0
    @Export var finished: Int = 0
    @Export var trained: Int = 0
    @Export var alarms: Int = 0
    @Export var orders: Int = 0
    /// How many clicks of the screen's buttons sound just now.
    @Export var clicks: Int = 0
    @Export var voices: Int = 0
    @Export var hidden: Int = 0
    /// What plays: 0 nothing, 1 the theme, 2 victory's, 3 defeat's.
    @Export var tune: Int = 0

    nonisolated(unsafe) private(set) static weak var current: Soundscape?

    /// How near each other those of a kind count as one, and how many make it no louder.
    private static let together: Float = 6
    private static let crowded = 5
    /// The most it keeps of one frame's: far more than are looked at.
    private static let kept = 400
    private static let rise: Float = 3
    private static let fall: Float = 1.5

    private var ear: Ear?
    /// What was said since the last frame: the noises, who lost health, and whom a sword struck.
    private var heard: [Sound] = []
    private var hurt: [(who: Entity, hit: Sound)] = []
    private var cut: Set<Entity> = []
    private var chorus = Chorus()
    private var cues: [String: AudioCue] = [:]
    private var veiled = 0
    private var playing = 0
    private var theme: Voice?

    override func onReady() throws { Soundscape.current = self }

    override func onDestroy() throws {
        if Soundscape.current === self { Soundscape.current = nil }
    }

    // --- What happens ----------------------------------------------------------------------------

    /// Somebody of `side` makes a noise at `place`.
    static func hear(_ noise: Noise, at place: Vec3, of side: Int) {
        guard let current, current.heard.count < kept else { return }
        current.heard.append(Sound(noise: noise, place: place, side: side))
    }

    /// Somebody who has just struck did, with a sword or by shooting.
    static func strike(_ state: Combatant.State, shooting: Bool, at place: Vec3, of side: Int) {
        guard let current, state.struck else { return }
        hear(shooting ? .bow : .sword, at: place, of: side)
        if !shooting, let target = state.target { current.cut.insert(target) }
    }

    /// Somebody lost health: to an arrow, unless a sword struck them in the same steps.
    static func hurt(_ entity: Entity, at place: Vec3, of side: Int) {
        guard let current, current.hurt.count < kept else { return }
        current.hurt.append((entity, Sound(noise: .arrow, place: place, side: side)))
    }

    /// The player pressed something. It sounds on the screen and not on the map.
    static func press(_ noise: Noise) throws { try current?.press(noise) }

    /// Where the player hears from in this frame.
    static func listen(with ear: Ear) { current?.ear = ear }

    // --- The fixed step --------------------------------------------------------------------------

    /// Here, as exports are part of what two runs are compared by.
    override func onFixedUpdate(_ delta: Double) throws {
        func count(_ noise: Noise) -> Int { chorus.counts[noise.rawValue] }
        (swords, bows, arrows, falls) = (count(.sword), count(.bow), count(.arrow), count(.fall))
        (digs, chops, hammers, razed) = (count(.dig), count(.chop), count(.hammer), count(.raze))
        (finished, trained, alarms) = (count(.finished), count(.trained), count(.alarm))
        (orders, clicks) = (count(.order), chorus.sounding(.click))
        (voices, hidden, tune) = (chorus.most, veiled, playing)
    }

    // --- The frame -------------------------------------------------------------------------------

    override func onUpdate(_ delta: Double) throws {
        chorus.advance(delta)
        try accompany()
        heard += hurt.filter { !cut.contains($0.who) }.map(\.hit)
        defer {
            heard.removeAll(keepingCapacity: true)
            hurt.removeAll(keepingCapacity: true)
            cut.removeAll(keepingCapacity: true)
        }
        guard let ear, !heard.isEmpty else { return }
        for noise in Noise.allCases where chorus.hasRoom(for: noise) {
            try choose(among: heard.filter { $0.noise == noise }, ear)
        }
    }

    /// Plays the one nearest to where the player looks that they may hear, louder for those round it.
    private func choose(among sounds: [Sound], _ ear: Ear) throws {
        let near = sounds.filter { $0.noise.isNotice || ear.hears($0.place) }
            .map { (sound: $0, away: ear.focus.away(from: $0.place)) }
            .sorted { $0.away < $1.away }
            .map(\.sound)
        // However many hidden ones are nearer: they keep nobody quiet.
        guard let index = try near.firstIndex(where: { try isKnown($0, to: ear.side) }) else { return }
        let first = near[index]
        var crowd = 1
        for other in near[(index + 1)...] where crowd < Soundscape.crowded {
            guard other.place.away(from: first.place) <= Soundscape.together else { continue }
            if try isKnown(other, to: ear.side) { crowd += 1 }
        }
        let place = ear.voice(at: first.place, isNotice: first.noise.isNotice, crowd: crowd)
        _ = try play(chorus.take(first.noise), at: place)
    }

    /// Whether the player's side may hear it: its own always, a notice of nobody else's, and of the others
    /// what happens where it sees.
    private func isKnown(_ sound: Sound, to side: Int) throws -> Bool {
        if sound.side == side { return true }
        if sound.noise.isNotice { return false }
        if try FogOfWar.isVisible(team: Realm.team(side), at: sound.place.onMap) { return true }
        veiled += 1
        return false
    }

    private func press(_ noise: Noise) throws {
        guard chorus.hasRoom(for: noise) else { return }
        _ = try play(chorus.take(noise))
    }

    /// The theme while they play, and once somebody has won what fits the player's screen.
    private func accompany() throws {
        guard music else { return }
        let wanted: Int
        switch Match.ending {
        case nil: wanted = 1
        case .victory: wanted = 2
        case .defeat: wanted = 3
        case .draw: wanted = 0
        }
        guard wanted != playing else { return }
        playing = wanted
        try theme?.stop(fadeOut: Soundscape.fall)
        theme = nil
        switch wanted {
        case 1: theme = try play("theme", options: PlayOptions(fadeIn: Soundscape.rise))
        case 2: _ = try play("victory")
        case 3: _ = try play("defeat")
        default: break
        }
    }

    /// A machine without sound plays the same game.
    private func play(
        _ name: String, at place: Vec3? = nil, options: PlayOptions = PlayOptions()
    ) throws -> Voice? {
        do {
            let cue = try cues[name] ?? Audio.cue(name)
            cues[name] = cue
            guard let place else { return try Audio.play(cue, options: options) }
            return try Audio.play(cue, at: place, options: options)
        } catch CyberdyneError.status(.unavailable, _) {
            return nil
        }
    }
}

/// What one takes, step by step. Its side is told of it as well.
struct Wounds {
    private var health: UInt32?

    mutating func keep(in archive: inout Archive) throws { try archive.keep(&health) }

    /// The harm done to `entity` since it was last asked.
    mutating func feel(
        _ state: Combatant.State, of entity: Entity, at place: @autoclosure () throws -> Vec3, side: Int
    ) rethrows {
        defer { health = state.health }
        guard let health, state.health < health else { return }
        let place = try place()
        Soundscape.hurt(entity, at: place, of: side)
        Realm.of(side).wounded?(place)
    }
}
