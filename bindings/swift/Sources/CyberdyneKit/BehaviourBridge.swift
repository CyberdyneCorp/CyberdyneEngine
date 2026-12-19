// BehaviourBridge.swift — a Swift class, as a `CyBehaviourVTable`. Tasks 3.2, 3.5, 3.7.
//
// This is the file where Swift stops. Everything above it is a class with lifecycle methods;
// everything below is six C function pointers and an opaque `void*`, which is what the engine
// stores and hands back.
//
// --- THE OWNERSHIP RULE, IN ONE PARAGRAPH ---------------------------------------------------------
//
// `create` returns `Unmanaged.passRetained(instance).toOpaque()`: the engine's `CyInstance` IS the
// +1 reference, and it is the only strong reference to a behaviour that the engine's side holds.
// `destroy` takes it back with `takeRetainedValue()`, which balances it. `fixed_update` and every
// other callback use `takeUnretainedValue()`, because they are called *while* the engine holds that
// reference and retaining again would only make a leak possible. That is `swift-scripting`'s "the
// engine SHALL hold behaviours weakly from the entity side" expressed in the only way the ABI can:
// the engine holds a pointer it never dereferences, and Swift's ARC holds the object.
//
// --- WHY THE REGISTRATION RECORD IS RETAINED FOREVER ----------------------------------------------
//
// `user_data` is a pointer the engine keeps for as long as the registration exists, and under the
// reload model a module image is NEVER unloaded — `cy/abi/module.h` explains why, at length, and it
// is a measurement rather than a preference. So the record is kept alive by `RetainedObjects`
// (CStrings.swift) and never released: releasing it would be releasing something the engine may
// still call through, and there is no later moment at which that becomes safe. The cost is one small allocation per behaviour type
// per generation, which is the same order as the 58-85 kB of address space each generation already
// costs.
//
// --- WHY EVERY THUNK CATCHES -----------------------------------------------------------------------
//
// A Swift error crossing a C function pointer is undefined; `-fno-exceptions` on the other side
// means there is no unwinder to meet it. So every thunk is total: it catches, it logs with the
// behaviour's name and the callback's, it disables the instance, and it returns a value the engine
// understands. `swift-scripting`: "SHALL disable that behaviour rather than terminating the
// process, in development builds."

import CyberdyneABI
import CyberdyneCore

/// One registered behaviour type, as this image knows it.
///
/// A class rather than a struct so that `Unmanaged` can carry it through `user_data`, and `final`
/// so that every call through it is direct.
final class BehaviourRegistration {
    let name: String
    let schema: UInt32
    let callbacks: CallbackSet
    /// True when the class declares `@Node` properties, which are resolved at `ready`.
    let resolvesNodes: Bool
    let make: (Entity) -> any BehaviourClass
    /// ABI 1.22: the exported property names, in the order the engine indexes them.
    let exportNames: [String]

    init(
        name: String, schema: UInt32, callbacks: CallbackSet, resolvesNodes: Bool = false,
        exportNames: [String] = [], make: @escaping (Entity) -> any BehaviourClass
    ) {
        self.name = name
        self.schema = schema
        self.callbacks = callbacks
        self.resolvesNodes = resolvesNodes
        self.exportNames = exportNames
        self.make = make
    }

    /// Report a callback that threw, and take the instance out of dispatch.
    func report(_ error: Error, in callback: String, on instance: Behaviour) {
        instance.isEnabled = false
        Log.error(
            "\(name).\(callback) failed: \(error). The instance is disabled; the engine keeps "
                + "running.")
    }
}

/// Registering Swift behaviour types with the engine.
public enum Behaviours {
    /// Every type registered by this image, in registration order. Held so that a diagnostic can
    /// list them and so that a test can assert what a module registered without asking the engine.
    public nonisolated(unsafe) private(set) static var registered: [String] = []

    /// Register one behaviour class.
    ///
    /// Called at `CY_INIT_LEVEL_SCENE`, which is where `native-abi` puts type registration and where
    /// a world exists to register against. Registering the same name twice in one generation
    /// replaces the vtable, which is the engine's rule (`CyEngine_T::register_behaviour`) and is
    /// what makes a reloaded module re-registering its types idempotent rather than an error.
    @discardableResult
    public static func register(_ type: any BehaviourClass.Type) throws -> BehaviourType {
        guard let interface = Runtime.interface, let engine = Runtime.engineHandle else {
            throw CyberdyneError.invalidHandle
        }
        let descriptions = exportDescriptions(of: type)
        let record = BehaviourRegistration(
            name: type.behaviourName, schema: type.behaviourSchema,
            callbacks: type.behaviourCallbacks, resolvesNodes: !type.nodePaths.isEmpty,
            exportNames: descriptions.map(\.name), make: { type.init(entity: $0) })
        var vtable = makeVTable(record)
        // The name is RETAINED, not borrowed: the host keeps the pointer. See CStrings.swift for
        // what the obvious `withCString` version did instead. The export descriptions are copied by
        // the engine during the call, so they are lent for its duration only; their names are
        // retained like the type's.
        let handle = descriptions.map(\.desc).withUnsafeBufferPointer { buffer in
            vtable.export_count = UInt32(buffer.count)
            vtable.exports = buffer.isEmpty ? nil : buffer.baseAddress
            return interface.registerBehaviour(
                engine: engine,
                name: RetainedCString.make(type.behaviourName),
                vtable: &vtable)
        }
        guard let handle else {
            throw CyberdyneError.fromLastError(.internal)
        }
        registered.append(type.behaviourName)
        return BehaviourType(handle, interface)
    }

    /// Forget what this image registered. Called from `cy_module_shutdown`; the engine drops its own
    /// copy of the vtables at the same point.
    static func forgetRegistrations() {
        registered.removeAll()
    }
}

// --- Exported properties (ABI 1.22) ----------------------------------------------------------------

/// What the engine is told about each `@Export` of a class: its name, the `CyVarType` it crosses as
/// and its range.
///
/// READ OFF A PROTOTYPE. The kind of a property and its `range:` live in the wrapper instance, not in
/// the type, so the registrar constructs one instance on the null entity and reads them. That runs
/// the class's stored-property initialisers and `init(entity:)` and nothing else — no `onCreate`,
/// no engine call — so a behaviour's `init` must not reach the engine, which it never could: the
/// entity it is handed is not yet attached to anything. The prototype is dropped at once.
private func exportDescriptions(
    of type: any BehaviourClass.Type
) -> [(name: String, desc: CyExportDesc)] {
    guard !type.exportedNames.isEmpty else { return [] }
    let prototype = type.init(entity: Entity(bits: CY_ENTITY_NULL))
    return type.exportedNames.compactMap { name in
        guard let storage = prototype.exportedStorage(named: name) else { return nil }
        var desc = CyExportDesc()
        desc.struct_size = UInt32(MemoryLayout<CyExportDesc>.size)
        desc.type = storage.exportedValue.type.rawValue
        if case .range(let range) = storage.exportedConstraint {
            desc.flags = ExportFlags.range.rawValue
            desc.range_min = range.lowerBound
            desc.range_max = range.upperBound
        }
        desc.name = RetainedCString.make(name)
        return (name, desc)
    }
}

// --- The vtable ------------------------------------------------------------------------------------

private func makeVTable(_ record: BehaviourRegistration) -> CyBehaviourVTable {
    var vtable = CyBehaviourVTable()
    vtable.struct_size = UInt32(MemoryLayout<CyBehaviourVTable>.size)
    vtable.schema_version = record.schema
    vtable.create = behaviourCreate
    vtable.destroy = behaviourDestroy
    vtable.fixed_update = behaviourFixedUpdate
    // ABI 1.3: a class that did not write `onUpdate` registers no frame callback, and the engine
    // then never schedules it for a frame — `swift-scripting`'s "Unimplemented callback costs
    // nothing", decided here rather than by a call that returns at once.
    vtable.frame_update = record.callbacks.contains(.update) ? behaviourFrameUpdate : nil
    vtable.serialize = behaviourSerialize
    vtable.deserialize = behaviourDeserialize
    // ABI 1.5: the tree callbacks, each registered only when the class wrote it — so a behaviour
    // with no `onEnable` is never called on an enable. `ready` is also registered for a class with
    // `@Node` properties, because resolving them is what `ready` is for.
    let callbacks = record.callbacks
    vtable.enter_tree = callbacks.contains(.enterTree) ? behaviourEnterTree : nil
    vtable.ready = callbacks.contains(.ready) || record.resolvesNodes ? behaviourReady : nil
    vtable.enable = callbacks.contains(.enable) ? behaviourEnable : nil
    vtable.disable = callbacks.contains(.disable) ? behaviourDisable : nil
    vtable.exit_tree = callbacks.contains(.exitTree) ? behaviourExitTree : nil
    // ABI 1.6: registered for every class, because a button's action is attached at run time by
    // `mountUI` — no compile-time answer says whether a class will own one. An entity that owns no
    // element is never sent an event, so the entry costs nothing until it is used.
    vtable.ui_event = behaviourUIEvent
    // ABI 1.21: registered only for a class that wrote a collision callback, so a contact of an
    // entity whose behaviours take none costs no call.
    vtable.collision = callbacks.isDisjoint(with: .collisions) ? nil : behaviourCollision
    // ABI 1.22: the descriptions themselves are attached by `register`; the two entries exist for a
    // class with any export.
    if !record.exportNames.isEmpty {
        vtable.get_export = behaviourGetExport
        vtable.set_export = behaviourSetExport
    }
    // Retained for the life of the image. See the header comment; there is no later safe release.
    vtable.user_data = RetainedObjects.opaque(record)
    return vtable
}

private func registration(_ userData: UnsafeMutableRawPointer?) -> BehaviourRegistration? {
    guard let userData else { return nil }
    return Unmanaged<BehaviourRegistration>.fromOpaque(userData).takeUnretainedValue()
}

private func instance(_ raw: CyInstance?) -> (any BehaviourClass)? {
    guard let raw else { return nil }
    return Unmanaged<Behaviour>.fromOpaque(raw).takeUnretainedValue() as? any BehaviourClass
}

private let behaviourCreate:
    @convention(c) (CyEngine?, CyEntity, UnsafeMutableRawPointer?)
        -> CyInstance? = { _, entity, userData in
            guard let record = registration(userData) else { return nil }
            let object = record.make(Entity(bits: entity))
            if record.callbacks.contains(.create) {
                do {
                    try object.onCreate()
                } catch {
                    record.report(error, in: "onCreate", on: object)
                }
            }
            // Retained as `Behaviour` rather than as `any BehaviourClass`: `Unmanaged` needs a class
            // type, and the existential is not one. `destroy` takes it back at the same type, so the
            // pair balances; the concrete class is reached again through `instance(_:)`.
            let retained: Behaviour = object
            return Unmanaged.passRetained(retained).toOpaque()
        }

private let behaviourDestroy:
    @convention(c) (CyInstance?, UnsafeMutableRawPointer?)
        -> Void = { raw, userData in
            guard let raw, let record = registration(userData) else { return }
            let object = Unmanaged<Behaviour>.fromOpaque(raw).takeRetainedValue()
            if record.callbacks.contains(.destroy), object.isEnabled {
                do {
                    try object.onDestroy()
                } catch {
                    record.report(error, in: "onDestroy", on: object)
                }
            }
        }

private let behaviourFixedUpdate:
    @convention(c) (CyInstance?, Float, UnsafeMutableRawPointer?)
        -> Void = { raw, delta, userData in
            guard let record = registration(userData), let object = instance(raw) else { return }
            guard object.isEnabled, record.callbacks.contains(.fixedUpdate) else { return }
            do {
                try object.onFixedUpdate(Double(delta))
            } catch {
                record.report(error, in: "onFixedUpdate", on: object)
            }
        }

/// `frame_update`, ABI 1.3: one variable-rate frame, dispatched to `onUpdate` during the frame-update
/// phase — the phase in which the pointer and the camera answer.
private let behaviourFrameUpdate:
    @convention(c) (CyInstance?, Float, UnsafeMutableRawPointer?)
        -> Void = { raw, delta, userData in
            guard let record = registration(userData), let object = instance(raw) else { return }
            guard object.isEnabled, record.callbacks.contains(.update) else { return }
            do {
                try object.onUpdate(Double(delta))
            } catch {
                record.report(error, in: "onUpdate", on: object)
            }
        }

/// One of the argument-free tree callbacks, with the bridge's guarantees: nothing on a disabled
/// instance or one whose class did not write it, and a thrown error disables rather than escapes.
private func treeCallback(
    _ raw: CyInstance?, _ userData: UnsafeMutableRawPointer?, _ callback: CallbackSet,
    _ name: String, _ call: (any BehaviourClass) throws -> Void
) {
    guard let record = registration(userData), let object = instance(raw) else { return }
    guard object.isEnabled, record.callbacks.contains(callback) else { return }
    do {
        try call(object)
    } catch {
        record.report(error, in: name, on: object)
    }
}

private let behaviourEnterTree: @convention(c) (CyInstance?, UnsafeMutableRawPointer?) -> Void = {
    raw, userData in
    treeCallback(raw, userData, .enterTree, "onEnterTree") { try $0.onEnterTree() }
}

/// `ready`: resolve every `@Node` against the behaviour's own node, THEN `onReady` — so a
/// behaviour reads its references in `onReady` and finds them filled, or nil for a path that does
/// not resolve. An unresolved path is a warning, not a failure: `swift-scripting` asks for nil.
private let behaviourReady: @convention(c) (CyInstance?, UnsafeMutableRawPointer?) -> Void = {
    raw, userData in
    guard let record = registration(userData), let object = instance(raw) else { return }
    for reference in object.nodeReferences() where !reference.resolveNode(from: object.entity) {
        Log.warning(
            "\(record.name): @Node(\"\(reference.path)\") does not resolve from its node; it "
                + "stays nil.")
    }
    treeCallback(raw, userData, .ready, "onReady") { try $0.onReady() }
}

private let behaviourEnable: @convention(c) (CyInstance?, UnsafeMutableRawPointer?) -> Void = {
    raw, userData in
    treeCallback(raw, userData, .enable, "onEnable") { try $0.onEnable() }
}

private let behaviourDisable: @convention(c) (CyInstance?, UnsafeMutableRawPointer?) -> Void = {
    raw, userData in
    treeCallback(raw, userData, .disable, "onDisable") { try $0.onDisable() }
}

private let behaviourExitTree: @convention(c) (CyInstance?, UnsafeMutableRawPointer?) -> Void = {
    raw, userData in
    treeCallback(raw, userData, .exitTree, "onExitTree") { try $0.onExitTree() }
}

/// `ui_event`, ABI 1.6: a click runs the action the button was mounted with; ABI 1.12: any event runs
/// the handler `on(_:of:run:)` registered for its widget and kind; then `onUIEvent` if the class
/// wrote it. A throw from any of them disables the instance, as from any callback.
private let behaviourUIEvent:
    @convention(c) (CyInstance?, UnsafePointer<CyUiEvent>?, UnsafeMutableRawPointer?)
        -> Void = { raw, event, userData in
            guard let record = registration(userData), let object = instance(raw), let event,
                let value = UIEvent(event.pointee)
            else { return }
            guard object.isEnabled else { return }
            do {
                if value.kind == .click, let action = object.uiHandlers[value.element.raw] {
                    try action(value)
                }
                if let handler = object.uiEventHandlers[value.element.raw]?[value.kind] {
                    try handler(value)
                }
                if record.callbacks.contains(.uiEvent) {
                    try object.onUIEvent(value)
                }
            } catch {
                record.report(error, in: "onUIEvent", on: object)
            }
        }

/// `collision`, ABI 1.21: one contact, to the callback its phase and trigger flag name, when the
/// class wrote that callback. A throw disables the instance, as from any callback.
private let behaviourCollision:
    @convention(c) (CyInstance?, UnsafePointer<CyCollisionEvent>?, UnsafeMutableRawPointer?)
        -> Void = { raw, event, userData in
            guard let record = registration(userData), let object = instance(raw), let event,
                let value = Collision(event.pointee)
            else { return }
            guard object.isEnabled else { return }
            let (callback, name) = value.callback
            guard record.callbacks.contains(callback) else { return }
            do {
                switch callback {
                case .collisionEnter: try object.onCollisionEnter(value)
                case .collisionStay: try object.onCollisionStay(value)
                case .collisionExit: try object.onCollisionExit(value)
                case .triggerEnter: try object.onTriggerEnter(value)
                case .triggerStay: try object.onTriggerStay(value)
                default: try object.onTriggerExit(value)
                }
            } catch {
                record.report(error, in: name, on: object)
            }
        }

/// `serialize(self, NULL, 0, ud)` returns the byte count required and writes nothing; that is how
/// the host sizes the blob, and it is why this builds the blob before it looks at `capacity`.
/// The storage behind export `index` of an instance, or nil for an index the class does not have.
private func exportedStorage(
    _ raw: CyInstance?, _ index: UInt32, _ userData: UnsafeMutableRawPointer?
) -> (any ExportedStorage)? {
    guard let record = registration(userData), let object = instance(raw),
        Int(index) < record.exportNames.count
    else { return nil }
    return object.exportedStorage(named: record.exportNames[Int(index)])
}

/// `get_export`, ABI 1.22: the property's current value. A string is built by the engine's
/// `var_make_string`, and the caller releases it.
private let behaviourGetExport:
    @convention(c) (CyInstance?, UInt32, UnsafeMutablePointer<CyVar>?, UnsafeMutableRawPointer?)
        -> Int32 = { raw, index, out, userData in
            guard let out, let storage = exportedStorage(raw, index, userData),
                let made = storage.exportedValue.makeCyVar()
            else { return CY_RESULT_INVALID_ARGUMENT.rawValue32 }
            out.pointee = made
            return CY_RESULT_OK.rawValue32
        }

/// `set_export`, ABI 1.22: an authored override. The engine has already converted the value to the
/// declared type and checked its range; a value of another kind is still refused here rather than
/// reinterpreted.
private let behaviourSetExport:
    @convention(c) (CyInstance?, UInt32, UnsafePointer<CyVar>?, UnsafeMutableRawPointer?)
        -> Int32 = { raw, index, value, userData in
            guard let value, let storage = exportedStorage(raw, index, userData),
                let read = Value(reading: value.pointee), storage.assign(read)
            else { return CY_RESULT_INVALID_ARGUMENT.rawValue32 }
            return CY_RESULT_OK.rawValue32
        }

private let behaviourSerialize:
    @convention(c) (CyInstance?, UnsafeMutablePointer<UInt8>?, UInt32, UnsafeMutableRawPointer?)
        -> UInt32 = { raw, buffer, capacity, userData in
            guard let record = registration(userData), let object = instance(raw) else { return 0 }
            var writer = BlobWriter(schema: record.schema)
            for (name, value) in object.exportedValues() {
                writer.write(name, value)
            }
            let bytes = writer.finish()
            let required = UInt32(bytes.count)
            guard let buffer, capacity >= required else { return required }
            buffer.update(from: bytes, count: bytes.count)
            return required
        }

private let behaviourDeserialize:
    @convention(c) (CyInstance?, UnsafePointer<UInt8>?, UInt32, UInt32, UnsafeMutableRawPointer?)
        -> Int32 = { raw, buffer, size, fromSchema, userData in
            guard let record = registration(userData), let object = instance(raw), let buffer else {
                return CY_RESULT_INVALID_ARGUMENT.rawValue32
            }
            // THE CHECK THE LOADER RELIES ON. A blob written by a schema newer than this code is not a
            // migration this code can perform; saying so is what makes the reload be rejected with the
            // previous generation kept live. `native-abi`'s "Incompatible reload".
            if fromSchema > record.schema {
                return CY_RESULT_SCHEMA_TOO_NEW.rawValue32
            }
            do {
                let restored = try restore(object, buffer, size, record)
                if record.callbacks.contains(.afterReload) {
                    try object.onAfterReload(restored: restored)
                }
                return CY_RESULT_OK.rawValue32
            } catch let error as BlobError {
                Log.error("\(record.name): the saved state could not be read (\(error))")
                return CY_RESULT_INVALID_ARGUMENT.rawValue32
            } catch {
                record.report(error, in: "onAfterReload", on: object)
                return CY_RESULT_OK.rawValue32
            }
        }

/// Restore by name, returning the names that were actually found.
///
/// A key this class no longer has is skipped, and a property the blob does not carry keeps the
/// default its declaration gave it — which is the whole migration story, and the only one that
/// works. See Serialization.swift, item 1.
private func restore(
    _ object: any BehaviourClass, _ buffer: UnsafePointer<UInt8>, _ size: UInt32,
    _ record: BehaviourRegistration
) throws -> Set<String> {
    var reader = try BlobReader(UnsafeRawBufferPointer(start: buffer, count: Int(size)))
    var restored: Set<String> = []
    while let entry = try reader.next() {
        guard let storage = object.exportedStorage(named: entry.key) else {
            // A key this class no longer has. `onMigrate` is the one chance to claim it — a rename
            // is otherwise a silent loss, because by-name restore cannot see that two names mean
            // the same field.
            if record.callbacks.contains(.migrate), try object.onMigrate(entry.key, entry.value) {
                restored.insert(entry.key)
            }
            continue
        }
        if storage.assign(entry.value) {
            restored.insert(entry.key)
        } else {
            Log.warning(
                "\(record.name).\(entry.key) changed type between schemas; the saved value "
                    + "was dropped and the property keeps its default.")
        }
    }
    return restored
}

extension CyResult {
    /// `CyBehaviourVTable.deserialize` returns `int32_t`, and `CyResult`'s raw type is the C enum's
    /// underlying type: `UInt32` on Linux and macOS, `Int32` under MSVC. Every value is non-negative.
    /// Named rather than open-coded at three call sites so the conversion is stated once.
    var rawValue32: Int32 { Int32(bitPattern: UInt32(rawValue)) }
}

// --- Driving a callback by hand ---------------------------------------------------------------

extension Behaviour {
    /// Drive one lifecycle callback by hand, with the same guarantees the engine's own thunks give:
    /// nothing is called on a class that did not write it, nothing is called on a disabled instance,
    /// and a thrown error disables the instance rather than escaping into C.
    ///
    /// The engine drives every callback itself since ABI 1.5 (the vtable thunks above). This stays
    /// for a test, or a tool, that wants one callback without a scene tree behind it.
    ///
    /// `delta` is ignored by every callback that does not take one.
    public func dispatch(_ callback: CallbackSet, delta: Double = 0) {
        guard isEnabled, let typed = self as? any BehaviourClass,
            type(of: typed).behaviourCallbacks.contains(callback)
        else { return }
        do {
            try invoke(callback, delta)
        } catch {
            isEnabled = false
            let name = callback.names.first ?? "a callback"
            Log.error(
                "\(type(of: typed).behaviourName).\(name) failed: \(error). The instance is "
                    + "disabled; the engine keeps running.")
        }
    }

    private func invoke(_ callback: CallbackSet, _ delta: Double) throws {
        switch callback {
        case .create: try onCreate()
        case .enterTree: try onEnterTree()
        case .ready: try onReady()
        case .enable: try onEnable()
        case .disable: try onDisable()
        case .fixedUpdate: try onFixedUpdate(delta)
        case .update: try onUpdate(delta)
        case .exitTree: try onExitTree()
        case .destroy: try onDestroy()
        default:
            // `.afterReload` and `.migrate` take arguments this cannot supply, and a set with more
            // than one member names no single callback. Both are programmer error rather than a
            // runtime condition, so they are reported and ignored — a module that traps takes the
            // engine's process with it.
            Log.warning("dispatch(\(callback.names)) is not a single argument-free callback")
        }
    }
}
