// SPDX-License-Identifier: MIT
// StrategyCamera.swift — the camera over the map: a point on the ground it looks at, a heading round
// that point and a distance from it. Keys and the screen's edges pan, the wheel zooms, and Q, E or a
// drag of the middle button turns.

import CyberdyneKit

#if canImport(Darwin)
import Darwin
#elseif canImport(Glibc)
import Glibc
#elseif canImport(ucrt)
import ucrt
#endif

struct StrategyCamera {
    private static let nearest: Float = 14
    private static let farthest: Float = 70
    /// Radians it looks down by.
    private static let pitch: Float = 0.96
    /// The share of the distance a notch of the wheel is.
    private static let zoomStep: Float = 0.12
    private static let radiansPerPixel: Float = 0.005
    private static let radiansPerSecond: Float = 1.6
    /// Its pace over the ground: this many times its distance, a second.
    private static let pace: Float = 0.75
    /// Metres it keeps from the map's edge.
    private static let margin: Float = 6
    /// How far it is behind the menu, and the radians a second it goes round there.
    private static let idle: Float = 30
    private static let idling: Float = 0.03
    /// How near an edge of the screen the pointer pans, in pixels.
    private static let edge: Float = 6

    /// The point on the ground it looks at, and how far from there it is.
    private(set) var focus = Vec3()
    private(set) var distance: Float = 34
    private var heading: Float = 0
    private var extent: Float = 0

    init() {}

    init(over point: Vec3, extent: Float) {
        focus = point
        self.extent = extent
    }

    mutating func keep(in archive: inout Archive) throws {
        try archive.keep(&focus)
        try archive.keep(&distance)
        try archive.keep(&heading)
    }

    /// Slowly round what it looks at: what is behind the menu.
    mutating func drift(_ delta: Float) {
        distance = StrategyCamera.idle
        heading += StrategyCamera.idling * delta
    }

    /// Looks at `point` from now on.
    mutating func look(at point: Vec3) {
        focus = Vec3(x: clamped(point.x), y: focus.y, z: clamped(point.z))
    }

    /// One frame of the player's hand. The screen's edges do not pan while the pointer is `busy`.
    mutating func steer(
        pan keys: Vec2, turn: Float, pointer: Pointer, viewport: Vec4, busy: Bool, delta: Float
    ) {
        let edges = busy ? Vec2() : StrategyCamera.edges(pointer, viewport)
        let across = min(max(keys.x + edges.x, -1), 1) * StrategyCamera.pace * distance * delta
        let ahead = min(max(keys.y + edges.y, -1), 1) * StrategyCamera.pace * distance * delta
        heading -= turn * StrategyCamera.radiansPerSecond * delta
        if pointer.buttons.contains(.middle) {
            heading -= pointer.delta.x * StrategyCamera.radiansPerPixel
        }
        let sine = sinf(heading)
        let cosine = cosf(heading)
        focus.x = clamped(focus.x + cosine * across - sine * ahead)
        focus.z = clamped(focus.z - sine * across - cosine * ahead)
        let zoomed = distance * (1 - StrategyCamera.zoomStep * pointer.wheel.y)
        distance = min(max(zoomed, StrategyCamera.nearest), StrategyCamera.farthest)
    }

    /// The eye, looking down at the focus: the heading about the vertical, then the pitch.
    var pose: Pose {
        let back = cosf(StrategyCamera.pitch) * distance
        let eye = Vec3(
            x: focus.x + sinf(heading) * back,
            y: focus.y + sinf(StrategyCamera.pitch) * distance,
            z: focus.z + cosf(heading) * back)
        let yaw = (sine: sinf(heading * 0.5), cosine: cosf(heading * 0.5))
        let down = (sine: sinf(-StrategyCamera.pitch * 0.5), cosine: cosf(StrategyCamera.pitch * 0.5))
        return Pose(
            position: eye,
            rotation: Quat(
                x: yaw.cosine * down.sine, y: yaw.sine * down.cosine, z: -yaw.sine * down.sine,
                w: yaw.cosine * down.cosine))
    }

    /// The corners of the picture, one after another round it.
    static func corners(of viewport: Vec4) -> [Vec2] {
        let (right, bottom) = (viewport.x + viewport.z, viewport.y + viewport.w)
        return [
            Vec2(x: viewport.x, y: viewport.y), Vec2(x: right, y: viewport.y), Vec2(x: right, y: bottom),
            Vec2(x: viewport.x, y: bottom),
        ]
    }

    /// Where `ray` meets the level that it looks at, or far along it when it looks over that.
    func ground(along ray: Ray) -> Vec3 {
        let steep = -ray.direction.y
        let metres = steep > 0.01 ? (ray.origin.y - focus.y) / steep : 1000
        return Vec3(
            x: ray.origin.x + ray.direction.x * metres, y: focus.y, z: ray.origin.z + ray.direction.z * metres)
    }

    private func clamped(_ place: Float) -> Float {
        min(max(place, StrategyCamera.margin), extent - StrategyCamera.margin)
    }

    /// Which way the pointer leans on the picture's edges, right and up positive.
    private static func edges(_ pointer: Pointer, _ viewport: Vec4) -> Vec2 {
        guard pointer.isPresent, pointer.isInWindow else { return Vec2() }
        func lean(_ at: Float, _ from: Float, _ length: Float) -> Float {
            if at < from + edge { return -1 }
            return at > from + length - edge ? 1 : 0
        }
        return Vec2(
            x: lean(pointer.position.x, viewport.x, viewport.z),
            y: -lean(pointer.position.y, viewport.y, viewport.w))
    }
}
