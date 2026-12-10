// SPDX-License-Identifier: MIT
// NetworkTests.swift — `Network`'s facade through `FakeEngine`. ABI 1.19, issue #82.
//
// Each case checks that a call reaches its entry with the right raw values — the trigger in bit
// zero and the game's buttons above it, a session's spawns and address pinned for the call, a
// field list's names alive while the engine reads them — converts the answer, and turns a refusal
// into `CyberdyneError.status` or, where the API says so, into nil.

import CyberdyneABI
import CyberdyneCore
import XCTest

@testable import CyberdyneKit

/// What the fake entries saw.
private enum Seen {
    nonisolated(unsafe) static var submitted = CyNetInput()
    nonisolated(unsafe) static var session = CyNetSessionDesc()
    nonisolated(unsafe) static var spawns: [Float] = []
    nonisolated(unsafe) static var address = ""
    nonisolated(unsafe) static var keyFirst: UInt8 = 0
    nonisolated(unsafe) static var fieldNames: [String] = []
    nonisolated(unsafe) static var audiences: [UInt32] = []
    nonisolated(unsafe) static var shot = CyNetShot()
    nonisolated(unsafe) static var event = CyNetEvent()
    nonisolated(unsafe) static var control = CyNetControl()
    nonisolated(unsafe) static var controlled: CyNetPlayer = 0
}

final class NetworkTests: XCTestCase {
    override func setUp() {
        super.setUp()
        Seen.fieldNames = []
        Seen.audiences = []
        FakeEngine.install { table in
            table.net_launch = { _, out in
                guard let out else { return CY_RESULT_INVALID_ARGUMENT }
                out.pointee.request = CY_NET_LAUNCH_JOIN
                withUnsafeMutableBytes(of: &out.pointee.address) { bytes in
                    for (index, byte) in Array("10.0.0.2:27016".utf8).enumerated() {
                        bytes[index] = byte
                    }
                }
                withUnsafeMutableBytes(of: &out.pointee.server_key) { $0[0] = 0x5C }
                return CY_RESULT_OK
            }
            table.net_replicate = { _, _, component, fields, count in
                guard component == 7, let fields else {
                    return FakeEngine.fail(CY_RESULT_NOT_FOUND, "no such component")
                }
                for index in 0..<Int(count) {
                    Seen.fieldNames.append(String(cString: fields[index].name))
                    Seen.audiences.append(fields[index].audience)
                }
                return CY_RESULT_OK
            }
            table.net_host = { _, desc in
                guard let desc else { return CY_RESULT_INVALID_ARGUMENT }
                Seen.session = desc.pointee
                let count = Int(desc.pointee.spawn_count) * 3
                Seen.spawns = (0..<count).map { desc.pointee.spawns![$0] }
                return CY_RESULT_OK
            }
            table.net_join = { _, desc in
                guard let desc, let address = desc.pointee.address else {
                    return CY_RESULT_INVALID_ARGUMENT
                }
                Seen.session = desc.pointee
                Seen.address = String(cString: address)
                Seen.keyFirst = withUnsafeBytes(of: desc.pointee.server_key) { $0[0] }
                return CY_RESULT_OK
            }
            table.net_status = { _, out in
                guard let out else { return CY_RESULT_INVALID_ARGUMENT }
                out.pointee.role = CY_NET_ROLE_SERVER
                out.pointee.phase = CY_NET_PHASE_CONNECTED
                out.pointee.local_player = 1
                out.pointee.players = 3
                out.pointee.corrected = 4
                withUnsafeMutableBytes(of: &out.pointee.server_key) { $0[31] = 0xEE }
                return CY_RESULT_OK
            }
            table.net_players = { _, out, capacity, count in
                guard let count else { return CY_RESULT_INVALID_ARGUMENT }
                count.pointee = 2
                if let out, capacity >= 2 {
                    out[0].player = 1
                    out[0].flags = CY_NET_PLAYER_LOCAL | CY_NET_PLAYER_ACTIVE
                    out[1].player = 2
                    out[1].flags = 0
                    out[1].position = (1, 2, 3)
                    out[1].entity = 0x2_0000_0009
                }
                return CY_RESULT_OK
            }
            table.net_submit = { _, input in
                guard let input else { return CY_RESULT_INVALID_ARGUMENT }
                Seen.submitted = input.pointee
                return CY_RESULT_OK
            }
            table.net_input = { _, player, out in
                guard player == 2, let out else {
                    return FakeEngine.fail(CY_RESULT_NOT_FOUND, "nothing applied")
                }
                out.pointee.buttons = CY_NET_BUTTON_FIRE | (5 << 1)
                out.pointee.sequence = 41
                out.pointee.aim_direction = (0, 0, -1)
                return CY_RESULT_OK
            }
            table.net_hitscan = { _, shot, out in
                guard let shot, let out else { return CY_RESULT_INVALID_ARGUMENT }
                Seen.shot = shot.pointee
                out.pointee.kind = CY_NET_HIT_PLAYER
                out.pointee.player = 3
                out.pointee.distance = 8.5
                out.pointee.flags = 0
                return CY_RESULT_OK
            }
            table.net_send = { _, event in
                guard let event else { return CY_RESULT_INVALID_ARGUMENT }
                Seen.event = event.pointee
                return CY_RESULT_OK
            }
            table.net_events = { _, first, out, capacity, count in
                guard let count else { return CY_RESULT_INVALID_ARGUMENT }
                count.pointee = 2
                if let out, capacity >= 2 {
                    out[0].number = first
                    out[0].type = 1
                    out[0].values.1 = 2
                    out[1].number = first + 1
                    out[1].type = 9
                }
                return CY_RESULT_OK
            }
            table.net_control = { _, player, control in
                guard let control else { return CY_RESULT_INVALID_ARGUMENT }
                Seen.controlled = player
                Seen.control = control.pointee
                return CY_RESULT_OK
            }
        }
    }

    override func tearDown() {
        FakeEngine.uninstall()
        super.tearDown()
    }

    func testTheLaunchRequestCarriesTheAddressAndTheKey() throws {
        guard case .join(let address, let key) = try Network.launchRequest() else {
            return XCTFail("expected a join")
        }
        XCTAssertEqual(address, "10.0.0.2:27016")
        XCTAssertEqual(key.count, 32)
        XCTAssertEqual(key[0], 0x5C)
    }

    func testReplicatedFieldsReachTheEngineByNameWithTheirAudience() throws {
        try Network.replicate(
            ComponentType(id: 7), in: World(OpaquePointer(bitPattern: 0xA0)!, Runtime.interface!),
            fields: [.init("health"), .init("ammo", to: .owner), .init("aim", to: .others)])
        XCTAssertEqual(Seen.fieldNames, ["health", "ammo", "aim"])
        XCTAssertEqual(Seen.audiences, [0, 1, 2])
        XCTAssertThrowsError(
            try Network.replicate(
                ComponentType(id: 8),
                in: World(OpaquePointer(bitPattern: 0xA0)!, Runtime.interface!),
                fields: [.init("health")]))
    }

    func testHostingPassesTheSpawnsAndJoiningTheAddressAndKey() throws {
        let avatar = Entity(bits: 0x1_0000_0004)
        try Network.host(
            .init(
                avatar: avatar, maxPlayers: 4, height: 1.8, interpolationDelay: 0.1,
                spawns: [Vec3(x: 1, y: 0, z: 2), Vec3(x: -3, y: 0, z: 4)], port: 27016))
        XCTAssertEqual(Seen.session.avatar, avatar.bits)
        XCTAssertEqual(Seen.session.max_players, 4)
        XCTAssertEqual(Seen.session.port, 27016)
        XCTAssertEqual(Seen.spawns, [1, 0, 2, -3, 0, 4])
        XCTAssertEqual(Seen.session.struct_size, UInt32(MemoryLayout<CyNetSessionDesc>.size))

        var key = [UInt8](repeating: 0, count: 32)
        key[0] = 0x77
        try Network.join("127.0.0.1:27016", key: key, .init(avatar: avatar))
        XCTAssertEqual(Seen.address, "127.0.0.1:27016")
        XCTAssertEqual(Seen.keyFirst, 0x77)
    }

    func testStatusAndPlayersConvertTheEnginesAnswer() throws {
        let status = try Network.status
        XCTAssertTrue(status.isServer)
        XCTAssertTrue(status.isPlaying)
        XCTAssertEqual(status.localPlayer, Network.PlayerID(raw: 1))
        XCTAssertEqual(status.corrected, 4)
        XCTAssertEqual(status.serverKey.last, 0xEE)
        let players = try Network.players
        XCTAssertEqual(players.count, 2)
        XCTAssertTrue(players[0].isLocal)
        XCTAssertTrue(players[0].isActive)
        XCTAssertFalse(players[1].isActive)
        XCTAssertEqual(players[1].position, Vec3(x: 1, y: 2, z: 3))
        XCTAssertEqual(players[1].entity, Entity(bits: 0x2_0000_0009))
    }

    func testAnInputPutsTheTriggerInBitZeroAndTheGamesButtonsAbove() throws {
        try Network.submit(
            .init(
                velocity: Vec2(x: 4, y: -2), jumpSpeed: 5, height: 1.1,
                aimOrigin: Vec3(x: 0, y: 1.6, z: 0), aimDirection: Vec3(x: 0, y: 0, z: -1),
                fire: true, buttons: 0b101))
        XCTAssertEqual(Seen.submitted.buttons, CY_NET_BUTTON_FIRE | (0b101 << 1))
        XCTAssertEqual(Seen.submitted.velocity.0, 4)
        XCTAssertEqual(Seen.submitted.velocity.1, -2)
        XCTAssertEqual(Seen.submitted.jump_speed, 5)
        XCTAssertEqual(Seen.submitted.aim_origin.1, 1.6)

        let applied = try XCTUnwrap(Network.input(of: Network.PlayerID(raw: 2)))
        XCTAssertTrue(applied.fire)
        XCTAssertEqual(applied.buttons, 5)
        XCTAssertEqual(applied.sequence, 41)
        // Nothing applied for that player: nil, not an error.
        XCTAssertNil(try Network.input(of: Network.PlayerID(raw: 3)))
    }

    func testAShotEventsAndControlsRoundTrip() throws {
        let hit = try Network.hitscan(
            range: 120, filter: Physics.Filter(layer: 3, mask: 0b111))
        XCTAssertEqual(hit.kind, .player)
        XCTAssertEqual(hit.player, Network.PlayerID(raw: 3))
        XCTAssertEqual(hit.distance, 8.5)
        XCTAssertEqual(Seen.shot.range, 120)
        XCTAssertEqual(Seen.shot.layer, 3)
        XCTAssertEqual(Seen.shot.mask, 0b111)
        XCTAssertEqual(Seen.shot.player, 0)

        try Network.send(4, to: Network.PlayerID(raw: 2), values: [1, 2, 3])
        XCTAssertEqual(Seen.event.type, 4)
        XCTAssertEqual(Seen.event.to, 2)
        XCTAssertEqual(Seen.event.values.2, 3)

        let events = try Network.events(from: 10)
        XCTAssertEqual(events.map(\.number), [10, 11])
        XCTAssertEqual(events[0].values.count, 8)
        XCTAssertEqual(events[0].values[1], 2)

        try Network.respawn(Network.PlayerID(raw: 2), at: Vec3(x: 6, y: 0, z: 6))
        XCTAssertEqual(Seen.controlled, 2)
        XCTAssertEqual(Seen.control.flags, CY_NET_CONTROL_TELEPORT)
        XCTAssertEqual(Seen.control.feet.0, 6)
        try Network.setActive(Network.PlayerID(raw: 2), false)
        XCTAssertEqual(Seen.control.flags, CY_NET_CONTROL_INACTIVE)
    }
}
