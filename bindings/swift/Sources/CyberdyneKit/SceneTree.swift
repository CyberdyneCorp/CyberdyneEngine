// SPDX-License-Identifier: MIT
// SceneTree.swift — ABI 1.5's `node_find`, as a game writes it. `add-swift-m12-gaps`.
//
//     let camera = SceneTree.find("../Camera", from: entity)     // relative to a node
//     let player = SceneTree.find("/Level/Player")               // absolute, from the root
//     let stands = try SceneTree.pose(of: entity)                // in the world, whatever it is below
//
// Callable in every phase: the tree's shape is simulation state and names are unique among
// siblings, so a path names one node or none on every run. Most behaviours never call this directly
// — `@Node(path)` is resolved through it at `onReady`.

import CyberdyneABI
import CyberdyneCore

/// The engine's scene tree, as paths.
public enum SceneTree {
    /// The node `path` names — relative to `node`, or absolute when it starts with `/` — or nil when
    /// it does not resolve, when no scene is bound, or when no engine is.
    public static func find(_ path: String, from node: Entity = .null) -> Entity? {
        guard let engine = try? GameServices.engine(), !path.isEmpty else { return nil }
        var found = CY_ENTITY_NULL
        let resolved: Bool = path.withCString { text in
            (try? engine.nodeFind(from: node.bits, path: text, into: &found)) != nil
        }
        return resolved ? Entity(bits: found) : nil
    }

    /// Where `node` stands and how it is turned **in the world**, under everything it is below.
    ///
    /// `cy::scene::LocalTransform`, which a behaviour writes to move its node, is the place under the
    /// PARENT: the two are the same only for a node with no parent. Whatever takes a place in the
    /// world — `CharacterController.Description.start`, `NavAgent.move(to:)`, a ray, a sound — takes
    /// this one.
    ///
    /// It is the engine's `cy::scene::WorldTransform`, worked out once a tick after the behaviours
    /// have run. So it is right from `onReady` on, and a place written in this tick shows in the next.
    ///
    /// Throws when no engine is bound, or `node` is destroyed or not in the scene.
    public static func pose(of node: Entity) throws -> Pose {
        _ = try GameServices.engine()
        guard let world = Runtime.world else { throw CyberdyneError.invalidHandle }
        let component = world.find(component: "cy::scene::WorldTransform")
        // The reflected fields: rotation x, y, z, w, then translation x, y, z, then scale.
        func field(_ index: UInt32) throws -> Float {
            try world.float(node, component, field: index)
        }
        return Pose(
            position: Vec3(x: try field(4), y: try field(5), z: try field(6)),
            rotation: Quat(x: try field(0), y: try field(1), z: try field(2), w: try field(3)))
    }

    /// Draw `node` and what is below it, or stop drawing them. They are simulated either way.
    ///
    /// A write to the simulation, so make it in `onFixedUpdate`; the next picture has it.
    public static func setVisible(_ node: Entity, _ visible: Bool) throws {
        try setFlag(.visible, of: node, visible)
    }

    /// Simulate `node` and what is below it, or stop: one that is disabled has no body and is in
    /// nobody's way, and it is still drawn. The next step has it.
    public static func setEnabled(_ node: Entity, _ enabled: Bool) throws {
        try setFlag(.enabled, of: node, enabled)
    }

    /// Whether `node` itself is to be drawn: false for one shown below another that is not.
    public static func isVisible(_ node: Entity) throws -> Bool {
        try flag(.visible, of: node)
    }

    /// Whether `node` itself runs and is in the way: false for one that is switched off, whatever is
    /// said of those above it.
    public static func isEnabled(_ node: Entity) throws -> Bool {
        try flag(.enabled, of: node)
    }

    /// The fields of `cy::scene::NodeFlags`, in its order.
    private enum Flag: UInt32 {
        case visible = 0
        case enabled = 1
    }

    private static func flag(_ which: Flag, of node: Entity) throws -> Bool {
        let (world, flags) = try nodeFlags()
        return try world.value(node, flags, field: which.rawValue) == .bool(true)
    }

    private static func setFlag(_ which: Flag, of node: Entity, _ value: Bool) throws {
        let (world, flags) = try nodeFlags()
        try world.setValue(.bool(value), node, flags, field: which.rawValue)
    }

    private static func nodeFlags() throws -> (World, ComponentType) {
        _ = try GameServices.engine()
        guard let world = Runtime.world else { throw CyberdyneError.invalidHandle }
        return (world, world.find(component: "cy::scene::NodeFlags"))
    }
}
