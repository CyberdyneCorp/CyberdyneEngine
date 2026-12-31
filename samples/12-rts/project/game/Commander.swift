// SPDX-License-Identifier: MIT
// Commander.swift — the player: a camera over the map, a selection, and the orders given to it.
//
// The pointer and the camera belong to the frame, so what is picked and where an order points are
// decided in `onUpdate`. An order changes the game, so it is kept and given in the next fixed step.

import CyberdyneKit

@Behaviour(name: "Commander", schema: 1)
final class Commander: Behaviour, Keeper {
    /// Metres between two soldiers where they are sent.
    @Export(range: 0.8...5) var spacing: Float = 1.3
    /// The map's edge in metres; the camera looks at no ground beyond it.
    @Export(range: 16...512) var extent: Float = 96
    /// Metres of ground past that edge, on every side: hills and woods to look at, where nobody goes.
    @Export(range: 0...512) var surroundings: Float = 156
    /// Whose units these are.
    @Export(range: 0...7) var side: Int = 0
    /// What the world shows of the game: its soldiers, those selected, the orders given, and how many
    /// of those last sent are there.
    @Export var soldiers: Int = 0
    @Export var selected: Int = 0
    @Export var orders: Int = 0
    @Export var arrived: Int = 0
    /// How many units and buildings fell in battle.
    @Export var lost: Int = 0
    /// And of the economy: its workers, its buildings, its stock, and how often it was told something.
    @Export var workers: Int = 0
    @Export var buildings: Int = 0
    @Export var gold: Int = 0
    @Export var wood: Int = 0
    @Export var told: Int = 0
    /// Whether the building it is choosing a place for may stand where it points: 0 none, 1 no, 2 yes.
    @Export var site: Int = 0
    /// Of the minimap: the marks on it for its own, for the enemy's and for what there is to gather, the pieces
    /// of the camera's outline, and the attacks that it flashed for. Where the camera looks, and how many units
    /// are in the control groups, one in two of them counted twice.
    @Export var friends: Int = 0
    @Export var foes: Int = 0
    @Export var sources: Int = 0
    @Export var outline: Int = 0
    @Export var attacks: Int = 0
    @Export var looksAt: Vec3 = Vec3()
    @Export var grouped: Int = 0
    /// How often a corner of the picture showed no ground: a frame may count four times.
    @Export var pastTheEnd: Int = 0

    /// The banner that stands where the last order pointed.
    @Node("../Banner") var banner: Entity?

    private var realm = Realm.of(0)
    private var quartermaster: Quartermaster?
    private var selection = Selection()
    /// The building selected, when no unit is.
    private var post: Building?
    private var marked: Set<Entity> = []
    /// Of those that fell, how many it has let go of.
    private var mourned = 0
    private var given: [Order] = []
    private var sent: [Entity] = []
    private var eye = StrategyCamera()
    private var hasLooked = false
    private var screen: CommandScreen?
    /// The building it is choosing a place for, and where the pointer has it.
    private var choosing: Plan?
    /// The keys it has only while it chooses: Escape, which pauses the game at any other time.
    private var placing: InputContext?
    private var aim: Vec3?
    private var pictures: SitePictures?
    private var groups = ControlGroups()
    private var minimap: Minimap?
    /// Whether the pointer holds the camera on the minimap.
    private var scrolls = false
    /// Where its own were hurt since the last frame, some of it, and the attacks it was shown.
    private var wounds: [Vec3] = []
    private var flashed = 0
    /// Whether an order was given since the last frame, and not refused.
    private var confirms = false

    /// The most of one frame's that it looks at: an attack is one flash, however many it hurts.
    private static let kept = 32

    override func onReady() throws {
        realm = Realm.of(side)
        // At once: the workers bank after this has had its step.
        realm.counted = { [weak self] stock in self?.count(stock) }
        realm.wounded = { [weak self] place in self?.feel(place) }
        count(realm.stock)
        quartermaster = try Quartermaster(realm, extent: extent, spacing: spacing, beside: entity)
        pictures = SitePictures(beside: entity)
        eye = StrategyCamera(
            over: try Placement(entity, in: world).position(), extent: extent, surroundings: surroundings)
        Session.enter(self)
        Session.open(beside: entity)
        if Session.isMenu {
            // Only the map, and all of it.
            eye = StrategyCamera(
                over: Vec3(x: extent / 2, y: 0, z: extent / 2), extent: extent, surroundings: surroundings)
        } else {
            screen = try CommandScreen(for: self)
            minimap = try Minimap(for: self, side: side, extent: extent)
        }
        placing = try Input.context("placing")
        // The picture is what this side sees.
        try FogOfWar.show(team: Session.isMenu ? 0 : Realm.team(side))
        for side in 0..<2 {
            try Combatant.showHealth(ofSide: UInt32(side), colour: Realm.colour(of: side))
        }
    }

    override func onDestroy() throws {
        Session.leave(self)
        Session.close()
        Realm.disband()
    }

    func keep(in archive: inout Archive) throws {
        try quartermaster?.keep(in: &archive)
        try selection.keep(in: &archive)
        // One that fell in this step is let go of in the frame after.
        if !archive.isReading, let one = post, realm.building(one.entity) == nil { post = nil }
        try archive.keep(&post, among: realm.buildings)
        try archive.keep(&mourned)
        var notes = given.map(OrderNote.init)
        try archive.keep(&notes, blank: OrderNote()) { try $1.keep(in: &$0) }
        if archive.isReading { given = notes.compactMap { $0.order(to: realm) } }
        try archive.keep(&sent)
        try eye.keep(in: &archive)
        try groups.keep(in: &archive)
        try minimap?.keep(in: &archive)
        try archive.keep(&flashed)
        // The plan in hand, for which Escape is the game's.
        var (plan, aim) = (choosing, self.aim)
        try archive.keep(&plan, blank: .barracks) { try $0.keep(&$1) }
        try archive.keep(&aim)
        try pictures?.keep(in: &archive)
        guard archive.isReading else { return }
        try hold(plan)
        self.aim = aim
    }

    // --- The frame -------------------------------------------------------------------------------

    override func onUpdate(_ delta: Double) throws {
        guard let camera = try Camera.active() else { return }
        // The picture goes on behind the menu, and nothing else does.
        if try Session.isMenu || Session.isReturning || Time.now.isPaused {
            if Session.isMenu { eye.drift(Float(delta)) }
            try camera.overridePose(eye.pose)
            return
        }
        mourn()
        let pointer = try Input.pointer()
        let view = try camera.view()
        try steer(pointer, view, delta)
        try camera.overridePose(eye.pose)
        Soundscape.listen(with: Ear(eye: eye.pose.position, focus: eye.focus, distance: eye.distance, side: side))
        if confirms { try Soundscape.press(.order) }
        confirms = false
        groups.advance(delta)
        try listen()
        try listenForGroups()
        if choosing != nil {
            try choose(pointer, camera)
        } else {
            try select(pointer, camera)
            try direct(pointer, camera)
        }
        try mark()
        try warn(camera)
        try screen?.show(contents(), after: delta)
        let corners = try StrategyCamera.corners(of: view.viewport).map { try camera.ray(through: $0) }
        // The first frame's rays are of a camera that has not been anywhere yet.
        if hasLooked { pastTheEnd += try corners.filter { try Ground.met(by: $0) == nil }.count }
        hasLooked = true
        try minimap?.show(realm, corners: corners.map(eye.ground(along:)), after: delta)
    }

    /// The camera, by the keys, the screen's edges and the wheel, or by the pointer on the minimap: from a press
    /// on it to the release, wherever the pointer goes meanwhile.
    private func steer(_ pointer: Pointer, _ view: CameraView, _ delta: Double) throws {
        let isThere = try isOnMinimap(pointer)
        if pointer.pressed.contains(.left), isThere { scrolls = true }
        if scrolls, let minimap { eye.look(at: try minimap.spot(under: pointer.position)) }
        eye.steer(
            pan: try Input.action("pan").axis2, turn: try Input.action("turn").scalar, pointer: pointer,
            view: view, busy: scrolls || isThere, delta: Float(delta))
        if !pointer.buttons.contains(.left) { scrolls = false }
    }

    private func isOnMinimap(_ pointer: Pointer) throws -> Bool {
        try minimap?.contains(pointer.position) ?? false
    }

    private func feel(_ place: Vec3) {
        if wounds.count < Commander.kept { wounds.append(place) }
    }

    /// Every new attack on one of its own flashes on the minimap, and is told of when the camera does not see it.
    private func warn(_ camera: Camera) throws {
        defer { wounds.removeAll(keepingCapacity: true) }
        for place in wounds where minimap?.flash(at: place) == true {
            flashed += 1
            let point = try camera.project(place)
            if point.isBehind || !point.isOnScreen { Soundscape.hear(.alarm, at: place, of: side) }
        }
    }

    /// A number picks its group, Control makes the selected one, and Shift adds them to it.
    private func listenForGroups() throws {
        for group in 0..<ControlGroups.count where try Input.action("group\(group + 1)").justPressed {
            let held = try Input.modifiers()
            let wish: ControlGroups.Wish = held.contains(.ctrl) ? .set : held.contains(.shift) ? .add : .recall
            switch groups.press(group, wish, with: selection.chosen) {
            case .select(let units): pick(units)
            case .visit(let units):
                pick(units)
                if let middle = try middle(of: units) { eye.look(at: middle) }
            case .nothing(let word): realm.say(word)
            case nil: break
            }
        }
    }

    /// Where the one of `units` is who is nearest to the middle of all.
    private func middle(of units: [Entity]) throws -> Vec3? {
        let places = try units.map { try Placement($0, in: world).position() }
        let sum = places.reduce(Vec3()) { Vec3(x: $0.x + $1.x, y: 0, z: $0.z + $1.z) }
        let mean = Vec3(x: sum.x / Float(places.count), y: 0, z: sum.z / Float(places.count))
        return places.min { $0.away(from: mean) < $1.away(from: mean) }
    }

    /// The keys, and the buttons that do the same.
    private func listen() throws {
        let pressed = screen?.pressed()
        if pressed != nil { try Soundscape.press(.click) }
        func asked(_ action: String, _ button: CommandScreen.Button) throws -> Bool {
            try Input.action(action).justPressed || pressed == button
        }
        if try Input.action("everyone").justPressed { pick(realm.soldiers) }
        if try Input.action("workers").justPressed { pick(realm.workers.map(\.entity)) }
        if try asked("barracks", .barracks) { try plan(.barracks) }
        if try asked("storehouse", .storehouse) { try plan(.storehouse) }
        for (place, button) in [CommandScreen.Button.train, .trainOther].enumerated() {
            guard try asked(place == 0 ? "train" : "trainOther", button), let post,
                post.courses.count > place
            else { continue }
            given.append(.train(post, post.courses[place].trade))
        }
        if try Input.action("cancel").justPressed { try hold(nil) }
        if try Input.action("stop").justPressed { command(.stop) }
        if try Input.action("hold").justPressed { command(.hold) }
    }

    private func command(_ order: Combatant.Order) {
        if !selection.chosen.isEmpty { given.append(.command(selection.chosen, order)) }
    }

    /// Lets go of whoever fell since it last did.
    private func mourn() {
        guard realm.fallen != mourned else { return }
        mourned = realm.fallen
        let living = Set(realm.units)
        selection.keep { living.contains($0) }
        groups.keep { living.contains($0) }
        sent.removeAll { !living.contains($0) }
        if let one = post, realm.building(one.entity) == nil { post = nil }
        // Their outlines went with them.
        marked = marked.filter { living.contains($0) || $0 == post?.look }
    }

    private func pick(_ units: [Entity]) {
        selection.replace(with: units)
        post = nil
    }

    private func plan(_ building: Plan) throws {
        guard !hands.isEmpty else {
            realm.say("Select workers to build a \(building.name)")
            return
        }
        try hold(building)
    }

    /// Takes a building in hand to choose its place, or lets go of it.
    private func hold(_ plan: Plan?) throws {
        if let placing, (plan == nil) != (choosing == nil) {
            if plan == nil { try Input.pop(placing) } else { try Input.push(placing, priority: 1) }
        }
        choosing = plan
        aim = nil
    }

    /// The workers among those selected.
    private var hands: [Worker] { selection.chosen.compactMap { realm.worker($0) } }

    /// The pointer has the building: the left button puts it there, the right one lets it go.
    private func choose(_ pointer: Pointer, _ camera: Camera) throws {
        guard let plan = choosing else { return }
        aim = pointer.isOverUI ? nil : try Ground.hit(by: camera.ray(under: pointer))
        if pointer.pressed.contains(.right) {
            try hold(nil)
        } else if pointer.pressed.contains(.left), let aim, let site = try Site(plan, at: aim) {
            given.append(.found(site, hands))
        }
    }

    /// A right click sends the selected to what is under it, and at whom is under it when that is an enemy.
    /// With Control they fight whom they meet on the way. On the minimap it is the same, but for the units
    /// there, who are too small to pick.
    private func direct(_ pointer: Pointer, _ camera: Camera) throws {
        guard pointer.pressed.contains(.right), let hit = try hit(under: pointer, camera) else { return }
        if let post {
            given.append(.rally(post, hit.point))
        } else if selection.chosen.isEmpty {
            return
        } else if let enemy = try enemy(under: pointer, or: hit, camera) {
            command(.attack(enemy))
        } else if try Input.modifiers().contains(.ctrl) {
            command(.attackMove(to: hit.point))
        } else {
            given += Commander.orders(for: selection.chosen, hands, at: hit, of: realm)
        }
    }

    /// What is under the pointer, on the map or on the minimap.
    private func hit(under pointer: Pointer, _ camera: Camera) throws -> Physics.Hit? {
        if let minimap, try isOnMinimap(pointer) { return try Ground.top(at: minimap.spot(under: pointer.position)) }
        guard !pointer.isOverUI, let hit = try Ground.met(by: camera.ray(under: pointer)) else { return nil }
        // Nobody can go to the hills round the map: what is meant is the nearest place on it.
        let inside = Vec3(x: played(hit.point.x), y: hit.point.y, z: played(hit.point.z))
        return inside == hit.point ? hit : try Ground.top(at: inside)
    }

    /// `place` along either side of the map, kept a step from its edge.
    private func played(_ place: Float) -> Float { min(max(place, 1), extent - 1) }

    /// The enemy unit that a click there picks, or else the building. Those under the fog are not there for
    /// the player, and the ground is.
    private func enemy(under pointer: Pointer, or hit: Physics.Hit, _ camera: Camera) throws -> Entity? {
        let enemies = Realm.enemies(of: side)
        let known = try isOnMinimap(pointer) ? [] : try enemies.flatMap(\.units).filter(isKnown)
        if let unit = Selection.nearest(to: pointer.position, in: try onScreen(known, camera)) { return unit }
        return try enemies.compactMap { $0.building(under: hit)?.entity }.first(where: isKnown)
    }

    /// Whether the player's side sees `enemy`, or remembers it.
    private func isKnown(_ enemy: Entity) throws -> Bool {
        try FogOfWar.sight(team: Realm.team(side), of: enemy) != .hidden
    }

    /// Workers work where there is work. Everyone else goes there.
    private static func orders(
        for units: [Entity], _ hands: [Worker], at hit: Physics.Hit, of realm: Realm
    ) -> [Order] {
        let work: Order
        if let source = Source.at(hit.entity) {
            work = .gather(hands, source)
        } else if let building = realm.building(under: hit), !building.isDone || building.plan.stores {
            work = .help(hands, building)
        } else {
            return [.command(units, .move(to: hit.point))]
        }
        let busy = Set(hands.map(\.entity))
        let rest = units.filter { !busy.contains($0) }
        return (hands.isEmpty ? [] : [work]) + (rest.isEmpty ? [] : [.command(rest, .move(to: hit.point))])
    }

    /// A press on the world begins a pick, and its release makes it.
    private func select(_ pointer: Pointer, _ camera: Camera) throws {
        if pointer.pressed.contains(.left), !pointer.isOverUI {
            selection.press(at: pointer.position)
        }
        selection.drag(to: pointer.position)
        guard pointer.released.contains(.left), selection.isPicking else { return }
        let isClick = selection.box == nil
        selection.release(
            at: pointer.position, over: try onScreen(realm.units, camera),
            adding: try Input.modifiers().contains(.shift))
        post = nil
        if isClick, selection.chosen.isEmpty, let hit = try Ground.met(by: camera.ray(under: pointer)) {
            post = realm.building(under: hit)
        }
    }

    /// Those of `units` the camera sees, and where on the screen.
    private func onScreen(_ units: [Entity], _ camera: Camera) throws -> [Selection.Candidate] {
        let places = try units.map { try Placement($0, in: world).position() }
        let soldiers = realm.soldiers.count
        return zip(units, try camera.project(places)).enumerated()
            .filter { $1.1.isOnScreen && !$1.1.isBehind }
            .map { Selection.Candidate(entity: $1.0, at: $1.1.position, fights: $0 < soldiers) }
    }

    /// The selected are outlined, and nobody else.
    private func mark() throws {
        let wanted = Set(selection.chosen + (post.map { [$0.look] } ?? []))
        guard let world, wanted != marked else { return }
        for soldier in marked.subtracting(wanted) {
            try world.clearHighlight(soldier)
        }
        for soldier in wanted.subtracting(marked) {
            try world.highlight(soldier, .selected(red: 72, green: 200, blue: 255))
        }
        marked = wanted
    }

    private func contents() -> CommandScreen.Contents {
        var shown = CommandScreen.Contents()
        shown.box = selection.box
        shown.stock = realm.stock
        shown.units = realm.population
        shown.idle = realm.workers.filter(\.isIdle).count
        shown.soldiers = soldiers
        shown.selected = selection.chosen.count
        shown.hands = hands.count
        shown.sent = sent.count
        shown.arrived = arrived
        shown.lost = realm.fallen
        shown.choosing = choosing
        shown.word = realm.word
        shown.told = realm.told
        shown.groups = groups.sizes
        shown.post = post.map {
            CommandScreen.Post(
                plan: $0.plan, progress: $0.isDone ? $0.schooling : $0.progress, isDone: $0.isDone,
                queued: $0.queued, courses: $0.courses)
        }
        return shown
    }

    // --- The fixed step --------------------------------------------------------------------------

    override func onFixedUpdate(_ delta: Double) throws {
        guard try Session.runs() else { return }
        mourn()
        selected = selection.chosen.count
        // Nobody gives orders once the match is over.
        if Match.isOver { given = [] }
        try quartermaster?.follow()
        for order in given {
            let done = try quartermaster?.carry(out: order) ?? false
            confirms = confirms || done
            try note(order, done: done)
        }
        given = []
        try showSite()
        // Who fell in the last step is no agent any more, and is let go of in the next.
        arrived = sent.filter { (try? NavAgent($0).state.status) == .arrived }.count
        report()
    }

    private func note(_ order: Order, done: Bool) throws {
        switch order {
        case .command(let units, let what):
            guard done else { return }
            orders += 1
            let place = try destination(of: what)
            sent = place == nil ? [] : units
            if let banner, let place { try Placement(banner, in: world).setPosition(place) }
        case .found(_, let workers):
            guard done else { return }
            release(workers)
            try hold(nil)
        case .gather(let workers, _), .help(let workers, _): release(workers)
        case .rally, .train: break
        }
    }

    /// Where an order sends those it is given to.
    private func destination(of order: Combatant.Order) throws -> Vec3? {
        switch order {
        case .move(let point), .attackMove(let point): return point
        case .attack(let enemy): return try Placement(enemy, in: world).position()
        case .stop, .hold: return nil
        }
    }

    /// Whoever was given work is no longer on the way to where they were sent.
    private func release(_ workers: [Worker]) {
        sent.removeAll { unit in workers.contains { $0.entity == unit } }
    }

    private func showSite() throws {
        let place = try choosing.flatMap { plan in try aim.flatMap { try Site(plan, at: $0) } }
        let allowed = try place.map { try $0.refusal(on: extent, for: side) == nil } ?? false
        try pictures?.show(place, allowed: allowed)
        site = place == nil ? 0 : allowed ? 2 : 1
    }

    private func count(_ stock: Stock) {
        gold = stock.gold
        wood = stock.wood
    }

    private func report() {
        soldiers = realm.soldiers.count
        workers = realm.workers.count
        buildings = realm.buildings.count
        told = realm.told
        lost = realm.fallen
        let marks = minimap?.tally ?? Minimap.Tally()
        (friends, foes, sources) = (marks.friends, marks.foes, marks.sources)
        (outline, attacks) = (minimap?.outlined ?? 0, flashed)
        (looksAt, grouped) = (eye.focus, groups.sizes.reduce(0, +))
    }
}
