// GENERATED FILE — DO NOT EDIT.
//
// Written by tools/gen/swift/overlay_gen.py from src/abi/include/cy/abi/cy_abi.h, through the
// description tools/abi/abi_describe.py produces and tools/abi/abi_gate.py diffs against
// src/abi/abi_baseline.json. Edit the C header or the generator; regenerate with
// `just generate-swift`, and `just generate-swift --check` fails when this file is stale.

import CyberdyneABI

// The typed wrappers over the ABI's opaque handles.
//
// Which entries land on which wrapper is DERIVED rather than listed: an entry whose first parameter
// is a `CyWorld` is a method on `World`, and one whose first parameter is not a handle at all stays
// on `Interface`. So appending a `world_*` entry to `CyInterface` puts a method on `World` with no
// edit here, and appending one that takes no handle does not.
//
// A wrapper is a handle plus the table to reach it through; it owns nothing and keeps nothing
// alive. `swift-scripting`: "A `Node` or entity wrapper is a **handle**, not an owning reference;
// holding one does not keep the entity alive."

public struct BehaviourType: @unchecked Sendable {
    public let raw: CyBehaviourType
    public let interface: Interface

    @inlinable
    public init(_ raw: CyBehaviourType, _ interface: Interface) {
        self.raw = raw
        self.interface = interface
    }

    @inlinable
    public func generation() -> UInt32 {
        interface.behaviourGeneration(type: raw)
    }

    @inlinable
    public func exportCount() -> UInt32 {
        interface.behaviourExportCount(type: raw)
    }

    @inlinable
    public func export(index: UInt32, into: UnsafeMutablePointer<CyExportDesc>?) throws {
        try interface.behaviourExport(type: raw, index: index, into: into)
    }
}

public struct Engine: @unchecked Sendable {
    public let raw: CyEngine
    public let interface: Interface

    @inlinable
    public init(_ raw: CyEngine, _ interface: Interface) {
        self.raw = raw
        self.interface = interface
    }

    @inlinable
    public func log(severity: UInt32, message: UnsafePointer<CChar>?) {
        interface.log(engine: raw, severity: severity, message: message)
    }

    @inlinable
    public func varMakeString(utf8: UnsafePointer<CChar>?, length: UInt64) -> CyVar {
        interface.varMakeString(engine: raw, utf8: utf8, length: length)
    }

    @inlinable
    public func varMakeBytes(data: UnsafeRawPointer?, size: UInt64) -> CyVar {
        interface.varMakeBytes(engine: raw, data: data, size: size)
    }

    @inlinable
    public func varLiveCount() -> UInt64 {
        interface.varLiveCount(engine: raw)
    }

    @inlinable
    public func world() -> CyWorld? {
        interface.engineWorld(engine: raw)
    }

    @inlinable
    public func registerBehaviour(name: UnsafePointer<CChar>?, vtable: UnsafePointer<CyBehaviourVTable>?) -> CyBehaviourType? {
        interface.registerBehaviour(engine: raw, name: name, vtable: vtable)
    }

    @inlinable
    public func findBehaviour(name: UnsafePointer<CChar>?) -> CyBehaviourType? {
        interface.findBehaviour(engine: raw, name: name)
    }

    @inlinable
    public func serviceOpen(into: UnsafeMutablePointer<CyServiceSession?>?) throws {
        try interface.serviceOpen(engine: raw, into: into)
    }

    @inlinable
    public func serviceClose(session: CyServiceSession) {
        interface.serviceClose(engine: raw, session: session)
    }

    @inlinable
    public func serviceSubmit(session: CyServiceSession, request: UnsafePointer<CyServiceRequest>?) throws {
        try interface.serviceSubmit(engine: raw, session: session, request: request)
    }

    @inlinable
    public func serviceCancel(session: CyServiceSession, requestId: UInt64) throws {
        try interface.serviceCancel(engine: raw, session: session, requestId: requestId)
    }

    @inlinable
    public func servicePoll(session: CyServiceSession, event: UnsafeMutablePointer<CyServiceEvent>?, hasEvent: UnsafeMutablePointer<Bool>?) throws {
        try interface.servicePoll(engine: raw, session: session, event: event, hasEvent: hasEvent)
    }

    @inlinable
    public func timeGet(into: UnsafeMutablePointer<CyTime>?) throws {
        try interface.timeGet(engine: raw, into: into)
    }

    @inlinable
    public func inputFindAction(name: UnsafePointer<CChar>?, into: UnsafeMutablePointer<CyInputAction>?) throws {
        try interface.inputFindAction(engine: raw, name: name, into: into)
    }

    @inlinable
    public func inputActionState(user: UInt32, action: CyInputAction, into: UnsafeMutablePointer<CyInputActionState>?) throws {
        try interface.inputActionState(engine: raw, user: user, action: action, into: into)
    }

    @inlinable
    public func inputActionStateByName(user: UInt32, name: UnsafePointer<CChar>?, into: UnsafeMutablePointer<CyInputActionState>?) throws {
        try interface.inputActionStateByName(engine: raw, user: user, name: name, into: into)
    }

    @inlinable
    public func inputPointer(user: UInt32, into: UnsafeMutablePointer<CyInputPointer>?) throws {
        try interface.inputPointer(engine: raw, user: user, into: into)
    }

    @inlinable
    public func inputModifiers(user: UInt32, into: UnsafeMutablePointer<UInt32>?) throws {
        try interface.inputModifiers(engine: raw, user: user, into: into)
    }

    @inlinable
    public func inputFindContext(name: UnsafePointer<CChar>?, into: UnsafeMutablePointer<CyInputContext>?) throws {
        try interface.inputFindContext(engine: raw, name: name, into: into)
    }

    @inlinable
    public func inputPushContext(user: UInt32, context: CyInputContext, priority: Int32) throws {
        try interface.inputPushContext(engine: raw, user: user, context: context, priority: priority)
    }

    @inlinable
    public func inputPopContext(user: UInt32, context: CyInputContext) throws {
        try interface.inputPopContext(engine: raw, user: user, context: context)
    }

    @inlinable
    public func cameraActive(into: UnsafeMutablePointer<CyCamera>?) throws {
        try interface.cameraActive(engine: raw, into: into)
    }

    @inlinable
    public func cameraView(camera: CyCamera, into: UnsafeMutablePointer<CyCameraView>?) throws {
        try interface.cameraView(engine: raw, camera: camera, into: into)
    }

    @inlinable
    public func cameraScreenToRay(camera: CyCamera, screen: UnsafePointer<Float>?, into: UnsafeMutablePointer<CyRay>?) throws {
        try interface.cameraScreenToRay(engine: raw, camera: camera, screen: screen, into: into)
    }

    @inlinable
    public func cameraWorldToScreen(camera: CyCamera, points: UnsafePointer<Float>?, count: UInt32, into: UnsafeMutablePointer<CyScreenPoint>?) throws {
        try interface.cameraWorldToScreen(engine: raw, camera: camera, points: points, count: count, into: into)
    }

    @inlinable
    public func cameraSetTarget(camera: CyCamera, target: UnsafePointer<CyCameraTarget>?) throws {
        try interface.cameraSetTarget(engine: raw, camera: camera, target: target)
    }

    @inlinable
    public func cameraSetPose(camera: CyCamera, pose: UnsafePointer<CyPose>?) throws {
        try interface.cameraSetPose(engine: raw, camera: camera, pose: pose)
    }

    @inlinable
    public func cameraClearPose(camera: CyCamera) throws {
        try interface.cameraClearPose(engine: raw, camera: camera)
    }

    @inlinable
    public func physicsRaycast(ray: UnsafePointer<CyRay>?, filter: UnsafePointer<CyQueryFilter>?, into: UnsafeMutablePointer<CyPhysicsHit>?, hasHit: UnsafeMutablePointer<Bool>?) throws {
        try interface.physicsRaycast(engine: raw, ray: ray, filter: filter, into: into, hasHit: hasHit)
    }

    @inlinable
    public func physicsRaycastAll(ray: UnsafePointer<CyRay>?, filter: UnsafePointer<CyQueryFilter>?, into: UnsafeMutablePointer<CyPhysicsHit>?, capacity: UInt32, count: UnsafeMutablePointer<UInt32>?) throws {
        try interface.physicsRaycastAll(engine: raw, ray: ray, filter: filter, into: into, capacity: capacity, count: count)
    }

    @inlinable
    public func physicsShapeCast(shape: UnsafePointer<CyShape>?, start: UnsafePointer<CyPose>?, direction: UnsafePointer<Float>?, maxDistance: Float, filter: UnsafePointer<CyQueryFilter>?, into: UnsafeMutablePointer<CyPhysicsHit>?, hasHit: UnsafeMutablePointer<Bool>?) throws {
        try interface.physicsShapeCast(engine: raw, shape: shape, start: start, direction: direction, maxDistance: maxDistance, filter: filter, into: into, hasHit: hasHit)
    }

    @inlinable
    public func physicsOverlap(shape: UnsafePointer<CyShape>?, pose: UnsafePointer<CyPose>?, filter: UnsafePointer<CyQueryFilter>?, into: UnsafeMutablePointer<CyEntity>?, capacity: UInt32, count: UnsafeMutablePointer<UInt32>?) throws {
        try interface.physicsOverlap(engine: raw, shape: shape, pose: pose, filter: filter, into: into, capacity: capacity, count: count)
    }

    @inlinable
    public func navFindPath(request: UnsafePointer<CyNavPathRequest>?, into: UnsafeMutablePointer<Float>?, capacity: UInt32, result: UnsafeMutablePointer<CyNavPathResult>?) throws {
        try interface.navFindPath(engine: raw, request: request, into: into, capacity: capacity, result: result)
    }

    @inlinable
    public func navRequestPath(request: UnsafePointer<CyNavPathRequest>?, into: UnsafeMutablePointer<CyNavQuery>?) throws {
        try interface.navRequestPath(engine: raw, request: request, into: into)
    }

    @inlinable
    public func navPollPath(query: CyNavQuery, into: UnsafeMutablePointer<Float>?, capacity: UInt32, result: UnsafeMutablePointer<CyNavPathResult>?) throws {
        try interface.navPollPath(engine: raw, query: query, into: into, capacity: capacity, result: result)
    }

    @inlinable
    public func navCancelPath(query: CyNavQuery) throws {
        try interface.navCancelPath(engine: raw, query: query)
    }

    @inlinable
    public func navAgentConfigure(entity: CyEntity, params: UnsafePointer<CyNavAgentParams>?) throws {
        try interface.navAgentConfigure(engine: raw, entity: entity, params: params)
    }

    @inlinable
    public func navAgentMoveTo(entity: CyEntity, target: UnsafePointer<Float>?) throws {
        try interface.navAgentMoveTo(engine: raw, entity: entity, target: target)
    }

    @inlinable
    public func navAgentStop(entity: CyEntity) throws {
        try interface.navAgentStop(engine: raw, entity: entity)
    }

    @inlinable
    public func navAgentState(entity: CyEntity, into: UnsafeMutablePointer<CyNavAgentState>?) throws {
        try interface.navAgentState(engine: raw, entity: entity, into: into)
    }

    @inlinable
    public func audioFindCue(name: UnsafePointer<CChar>?, into: UnsafeMutablePointer<CyAudioCue>?) throws {
        try interface.audioFindCue(engine: raw, name: name, into: into)
    }

    @inlinable
    public func audioPlay(play: UnsafePointer<CyAudioPlay>?, voice: UnsafeMutablePointer<CyAudioVoice>?) throws {
        try interface.audioPlay(engine: raw, play: play, voice: voice)
    }

    @inlinable
    public func audioStop(voice: CyAudioVoice, fadeOut: Float) throws {
        try interface.audioStop(engine: raw, voice: voice, fadeOut: fadeOut)
    }

    @inlinable
    public func audioVoicePlaying(voice: CyAudioVoice) -> Bool {
        interface.audioVoicePlaying(engine: raw, voice: voice)
    }

    @inlinable
    public func audioFindBus(name: UnsafePointer<CChar>?, into: UnsafeMutablePointer<CyAudioBus>?) throws {
        try interface.audioFindBus(engine: raw, name: name, into: into)
    }

    @inlinable
    public func audioSetBusVolume(bus: CyAudioBus, volume: Float, fade: Float) throws {
        try interface.audioSetBusVolume(engine: raw, bus: bus, volume: volume, fade: fade)
    }

    @inlinable
    public func spawnResolve(asset: UnsafePointer<CChar>?, into: UnsafeMutablePointer<CyPrefab>?) throws {
        try interface.spawnResolve(engine: raw, asset: asset, into: into)
    }

    @inlinable
    public func spawnInstantiate(prefab: CyPrefab, params: UnsafePointer<CySpawnParams>?, root: UnsafeMutablePointer<CyEntity>?) throws {
        try interface.spawnInstantiate(engine: raw, prefab: prefab, params: params, root: root)
    }

    @inlinable
    public func spawnInstantiateMany(prefab: CyPrefab, parent: CyEntity, poses: UnsafePointer<CyPose>?, count: UInt32, roots: UnsafeMutablePointer<CyEntity>?) throws {
        try interface.spawnInstantiateMany(engine: raw, prefab: prefab, parent: parent, poses: poses, count: count, roots: roots)
    }

    @inlinable
    public func spawnDestroy(root: CyEntity) throws {
        try interface.spawnDestroy(engine: raw, root: root)
    }

    @inlinable
    public func vfxEffectParameterSet(entity: CyEntity, emitter: UnsafePointer<CChar>?, parameter: UnsafePointer<CChar>?, value: UnsafePointer<CyVar>?) throws {
        try interface.vfxEffectParameterSet(engine: raw, entity: entity, emitter: emitter, parameter: parameter, value: value)
    }

    @inlinable
    public func vfxEffectParameterGet(entity: CyEntity, emitter: UnsafePointer<CChar>?, parameter: UnsafePointer<CChar>?, into: UnsafeMutablePointer<CyVar>?) throws {
        try interface.vfxEffectParameterGet(engine: raw, entity: entity, emitter: emitter, parameter: parameter, into: into)
    }

    @inlinable
    public func registerSystem(desc: UnsafePointer<CySystemDesc>?) throws {
        try interface.registerSystem(engine: raw, desc: desc)
    }

    @inlinable
    public func nodeFind(from: CyEntity, path: UnsafePointer<CChar>?, into: UnsafeMutablePointer<CyEntity>?) throws {
        try interface.nodeFind(engine: raw, from: from, path: path, into: into)
    }

    @inlinable
    public func physicsApplyForce(entity: CyEntity, force: UnsafePointer<Float>?) throws {
        try interface.physicsApplyForce(engine: raw, entity: entity, force: force)
    }

    @inlinable
    public func physicsApplyImpulse(entity: CyEntity, impulse: UnsafePointer<Float>?, point: UnsafePointer<Float>?) throws {
        try interface.physicsApplyImpulse(engine: raw, entity: entity, impulse: impulse, point: point)
    }

    @inlinable
    public func physicsApplyTorque(entity: CyEntity, torque: UnsafePointer<Float>?) throws {
        try interface.physicsApplyTorque(engine: raw, entity: entity, torque: torque)
    }

    @inlinable
    public func physicsSetVelocity(entity: CyEntity, linear: UnsafePointer<Float>?, angular: UnsafePointer<Float>?) throws {
        try interface.physicsSetVelocity(engine: raw, entity: entity, linear: linear, angular: angular)
    }

    @inlinable
    public func physicsGetVelocity(entity: CyEntity, linear: UnsafeMutablePointer<Float>?, angular: UnsafeMutablePointer<Float>?) throws {
        try interface.physicsGetVelocity(engine: raw, entity: entity, linear: linear, angular: angular)
    }

    @inlinable
    public func characterCreate(entity: CyEntity, desc: UnsafePointer<CyCharacterDesc>?) throws {
        try interface.characterCreate(engine: raw, entity: entity, desc: desc)
    }

    @inlinable
    public func characterDestroy(entity: CyEntity) throws {
        try interface.characterDestroy(engine: raw, entity: entity)
    }

    @inlinable
    public func characterMove(entity: CyEntity, input: UnsafePointer<CyCharacterInput>?) throws {
        try interface.characterMove(engine: raw, entity: entity, input: input)
    }

    @inlinable
    public func characterState(entity: CyEntity, into: UnsafeMutablePointer<CyCharacterState>?) throws {
        try interface.characterState(engine: raw, entity: entity, into: into)
    }

    @inlinable
    public func uiRoot(into: UnsafeMutablePointer<CyUiElement>?) throws {
        try interface.uiRoot(engine: raw, into: into)
    }

    @inlinable
    public func uiCreate(parent: CyUiElement, desc: UnsafePointer<CyUiElementDesc>?, into: UnsafeMutablePointer<CyUiElement>?) throws {
        try interface.uiCreate(engine: raw, parent: parent, desc: desc, into: into)
    }

    @inlinable
    public func uiDestroy(element: CyUiElement) throws {
        try interface.uiDestroy(engine: raw, element: element)
    }

    @inlinable
    public func uiSetLayout(element: CyUiElement, layout: UnsafePointer<CyUiLayout>?) throws {
        try interface.uiSetLayout(engine: raw, element: element, layout: layout)
    }

    @inlinable
    public func uiSetStyle(element: CyUiElement, style: UnsafePointer<CyUiStyle>?) throws {
        try interface.uiSetStyle(engine: raw, element: element, style: style)
    }

    @inlinable
    public func uiSetText(element: CyUiElement, text: UnsafePointer<CChar>?, colour: UInt32, pixelScale: UInt32) throws {
        try interface.uiSetText(engine: raw, element: element, text: text, colour: colour, pixelScale: pixelScale)
    }

    @inlinable
    public func uiSetImage(element: CyUiElement, page: UInt32, uv: UnsafePointer<Float>?) throws {
        try interface.uiSetImage(engine: raw, element: element, page: page, uv: uv)
    }

    @inlinable
    public func uiSetProgress(element: CyUiElement, value: Float) throws {
        try interface.uiSetProgress(engine: raw, element: element, value: value)
    }

    @inlinable
    public func uiSetVisibility(element: CyUiElement, visibility: UInt32) throws {
        try interface.uiSetVisibility(engine: raw, element: element, visibility: visibility)
    }

    @inlinable
    public func uiSetOpacity(element: CyUiElement, opacity: Float) throws {
        try interface.uiSetOpacity(engine: raw, element: element, opacity: opacity)
    }

    @inlinable
    public func uiElementRect(element: CyUiElement, into: UnsafeMutablePointer<Float>?) throws {
        try interface.uiElementRect(engine: raw, element: element, into: into)
    }

    @inlinable
    public func uiHitTest(position: UnsafePointer<Float>?, into: UnsafeMutablePointer<CyUiElement>?) throws {
        try interface.uiHitTest(engine: raw, position: position, into: into)
    }

    @inlinable
    public func uiFocus(into: UnsafeMutablePointer<CyUiElement>?) throws {
        try interface.uiFocus(engine: raw, into: into)
    }

    @inlinable
    public func uiSetFocus(element: CyUiElement) throws {
        try interface.uiSetFocus(engine: raw, element: element)
    }

    @inlinable
    public func animationAttach(entity: CyEntity, desc: UnsafePointer<CyAnimatorDesc>?) throws {
        try interface.animationAttach(engine: raw, entity: entity, desc: desc)
    }

    @inlinable
    public func animationDetach(entity: CyEntity) throws {
        try interface.animationDetach(engine: raw, entity: entity)
    }

    @inlinable
    public func animationPlay(entity: CyEntity, state: UnsafePointer<CChar>?, crossfade: Float) throws {
        try interface.animationPlay(engine: raw, entity: entity, state: state, crossfade: crossfade)
    }

    @inlinable
    public func animationStop(entity: CyEntity, blend: Float) throws {
        try interface.animationStop(engine: raw, entity: entity, blend: blend)
    }

    @inlinable
    public func animationSetFloat(entity: CyEntity, parameter: UnsafePointer<CChar>?, value: Float) throws {
        try interface.animationSetFloat(engine: raw, entity: entity, parameter: parameter, value: value)
    }

    @inlinable
    public func animationSetBool(entity: CyEntity, parameter: UnsafePointer<CChar>?, value: Bool) throws {
        try interface.animationSetBool(engine: raw, entity: entity, parameter: parameter, value: value)
    }

    @inlinable
    public func animationFireTrigger(entity: CyEntity, parameter: UnsafePointer<CChar>?) throws {
        try interface.animationFireTrigger(engine: raw, entity: entity, parameter: parameter)
    }

    @inlinable
    public func animationGetFloat(entity: CyEntity, parameter: UnsafePointer<CChar>?, into: UnsafeMutablePointer<Float>?) throws {
        try interface.animationGetFloat(engine: raw, entity: entity, parameter: parameter, into: into)
    }

    @inlinable
    public func animationState(entity: CyEntity, into: UnsafeMutablePointer<CyAnimatorState>?) throws {
        try interface.animationState(engine: raw, entity: entity, into: into)
    }

    @inlinable
    public func animationEvents(into: UnsafeMutablePointer<CyAnimationEvent>?, capacity: UInt32, count: UnsafeMutablePointer<UInt32>?) throws {
        try interface.animationEvents(engine: raw, into: into, capacity: capacity, count: count)
    }

    @inlinable
    public func animationRootMotion(entity: CyEntity, into: UnsafeMutablePointer<CyRootMotion>?) throws {
        try interface.animationRootMotion(engine: raw, entity: entity, into: into)
    }

    @inlinable
    public func animationTakeRootMotion(entity: CyEntity, into: UnsafeMutablePointer<CyRootMotion>?) throws {
        try interface.animationTakeRootMotion(engine: raw, entity: entity, into: into)
    }

    @inlinable
    public func animationSetRootMotion(entity: CyEntity, mode: UInt32) throws {
        try interface.animationSetRootMotion(engine: raw, entity: entity, mode: mode)
    }

    @inlinable
    public func animationJointPose(entity: CyEntity, joint: UnsafePointer<CChar>?, into: UnsafeMutablePointer<CyPose>?) throws {
        try interface.animationJointPose(engine: raw, entity: entity, joint: joint, into: into)
    }

    @inlinable
    public func lockstepEnlist(desc: UnsafePointer<CyLockstepUnitDesc>?, into: UnsafeMutablePointer<UInt32>?) throws {
        try interface.lockstepEnlist(engine: raw, desc: desc, into: into)
    }

    @inlinable
    public func lockstepOrder(order: UnsafePointer<CyLockstepOrder>?) throws {
        try interface.lockstepOrder(engine: raw, order: order)
    }

    @inlinable
    public func lockstepUnit(unit: UInt32, into: UnsafeMutablePointer<CyLockstepUnit>?) throws {
        try interface.lockstepUnit(engine: raw, unit: unit, into: into)
    }

    @inlinable
    public func lockstepStatus(into: UnsafeMutablePointer<CyLockstepStatus>?) throws {
        try interface.lockstepStatus(engine: raw, into: into)
    }

    @inlinable
    public func giGetSettings(into: UnsafeMutablePointer<CyGiSettings>?) throws {
        try interface.giGetSettings(engine: raw, into: into)
    }

    @inlinable
    public func giSetSettings(settings: UnsafePointer<CyGiSettings>?) throws {
        try interface.giSetSettings(engine: raw, settings: settings)
    }

    @inlinable
    public func giVolumeCreate(desc: UnsafePointer<CyGiVolumeDesc>?, into: UnsafeMutablePointer<CyGiVolume>?) throws {
        try interface.giVolumeCreate(engine: raw, desc: desc, into: into)
    }

    @inlinable
    public func giVolumeUpdate(volume: CyGiVolume, desc: UnsafePointer<CyGiVolumeDesc>?) throws {
        try interface.giVolumeUpdate(engine: raw, volume: volume, desc: desc)
    }

    @inlinable
    public func giVolumeDestroy(volume: CyGiVolume) throws {
        try interface.giVolumeDestroy(engine: raw, volume: volume)
    }

    @inlinable
    public func giObjectSetClass(entity: CyEntity, klass: UInt32) throws {
        try interface.giObjectSetClass(engine: raw, entity: entity, klass: klass)
    }

    @inlinable
    public func giObjectClass(entity: CyEntity, into: UnsafeMutablePointer<UInt32>?) throws {
        try interface.giObjectClass(engine: raw, entity: entity, into: into)
    }

    @inlinable
    public func giEmissionSet(entity: CyEntity, material: UInt64, mode: UInt32) throws {
        try interface.giEmissionSet(engine: raw, entity: entity, material: material, mode: mode)
    }

    @inlinable
    public func giSampleIrradiance(position: UnsafePointer<Float>?, normal: UnsafePointer<Float>?, into: UnsafeMutablePointer<CyGiIrradiance>?) throws {
        try interface.giSampleIrradiance(engine: raw, position: position, normal: normal, into: into)
    }

    @inlinable
    public func giStatus(into: UnsafeMutablePointer<CyGiStatus>?) throws {
        try interface.giStatus(engine: raw, into: into)
    }

    @inlinable
    public func fogSetVision(entity: CyEntity, vision: UnsafePointer<CyFogVision>?) throws {
        try interface.fogSetVision(engine: raw, entity: entity, vision: vision)
    }

    @inlinable
    public func fogGetVision(entity: CyEntity, into: UnsafeMutablePointer<CyFogVision>?) throws {
        try interface.fogGetVision(engine: raw, entity: entity, into: into)
    }

    @inlinable
    public func fogCell(team: UInt32, position: UnsafePointer<CyFixedVec2>?, into: UnsafeMutablePointer<UInt32>?) throws {
        try interface.fogCell(engine: raw, team: team, position: position, into: into)
    }

    @inlinable
    public func fogSight(team: UInt32, entity: CyEntity, into: UnsafeMutablePointer<UInt32>?) throws {
        try interface.fogSight(engine: raw, team: team, entity: entity, into: into)
    }

    @inlinable
    public func fogStatus(into: UnsafeMutablePointer<CyFogStatus>?) throws {
        try interface.fogStatus(engine: raw, into: into)
    }

    @inlinable
    public func lightSpawn(desc: UnsafePointer<CyLightDesc>?, into: UnsafeMutablePointer<CyLight>?) throws {
        try interface.lightSpawn(engine: raw, desc: desc, into: into)
    }

    @inlinable
    public func lightUpdate(light: CyLight, desc: UnsafePointer<CyLightDesc>?) throws {
        try interface.lightUpdate(engine: raw, light: light, desc: desc)
    }

    @inlinable
    public func lightDestroy(light: CyLight) throws {
        try interface.lightDestroy(engine: raw, light: light)
    }

    @inlinable
    public func lightAlive(light: CyLight, into: UnsafeMutablePointer<UInt32>?) throws {
        try interface.lightAlive(engine: raw, light: light, into: into)
    }

    @inlinable
    public func lightStatus(into: UnsafeMutablePointer<CyLightStatus>?) throws {
        try interface.lightStatus(engine: raw, into: into)
    }

    @inlinable
    public func uiLoadDocument(parent: CyUiElement, desc: UnsafePointer<CyUiDocumentDesc>?, into: UnsafeMutablePointer<CyUiElement>?) throws {
        try interface.uiLoadDocument(engine: raw, parent: parent, desc: desc, into: into)
    }

    @inlinable
    public func uiLoadStylesheet(text: UnsafePointer<CChar>?, size: UInt64) throws {
        try interface.uiLoadStylesheet(engine: raw, text: text, size: size)
    }

    @inlinable
    public func uiFind(scope: CyUiElement, id: UnsafePointer<CChar>?, into: UnsafeMutablePointer<CyUiElement>?) throws {
        try interface.uiFind(engine: raw, scope: scope, id: id, into: into)
    }

    @inlinable
    public func uiCreateWidget(parent: CyUiElement, desc: UnsafePointer<CyUiWidgetDesc>?, into: UnsafeMutablePointer<CyUiElement>?) throws {
        try interface.uiCreateWidget(engine: raw, parent: parent, desc: desc, into: into)
    }

    @inlinable
    public func uiWidgetSetText(widget: CyUiElement, text: UnsafePointer<CChar>?) throws {
        try interface.uiWidgetSetText(engine: raw, widget: widget, text: text)
    }

    @inlinable
    public func uiWidgetText(widget: CyUiElement, buffer: UnsafeMutablePointer<CChar>?, capacity: UInt32, size: UnsafeMutablePointer<UInt32>?) throws {
        try interface.uiWidgetText(engine: raw, widget: widget, buffer: buffer, capacity: capacity, size: size)
    }

    @inlinable
    public func uiWidgetSetValue(widget: CyUiElement, value: Float) throws {
        try interface.uiWidgetSetValue(engine: raw, widget: widget, value: value)
    }

    @inlinable
    public func uiWidgetValue(widget: CyUiElement, into: UnsafeMutablePointer<Float>?) throws {
        try interface.uiWidgetValue(engine: raw, widget: widget, into: into)
    }

    @inlinable
    public func uiWidgetSetSelected(widget: CyUiElement, index: UInt32) throws {
        try interface.uiWidgetSetSelected(engine: raw, widget: widget, index: index)
    }

    @inlinable
    public func uiWidgetSelected(widget: CyUiElement, into: UnsafeMutablePointer<UInt32>?) throws {
        try interface.uiWidgetSelected(engine: raw, widget: widget, into: into)
    }

    @inlinable
    public func uiWidgetSetItems(widget: CyUiElement, items: UnsafePointer<UnsafePointer<CChar>?>?, count: UInt32) throws {
        try interface.uiWidgetSetItems(engine: raw, widget: widget, items: items, count: count)
    }

    @inlinable
    public func uiWidgetSetEnabled(widget: CyUiElement, enabled: UInt32) throws {
        try interface.uiWidgetSetEnabled(engine: raw, widget: widget, enabled: enabled)
    }

    @inlinable
    public func uiWidgetSetClasses(widget: CyUiElement, classes: UnsafePointer<CChar>?) throws {
        try interface.uiWidgetSetClasses(engine: raw, widget: widget, classes: classes)
    }

    @inlinable
    public func uiWidgetOpen(widget: CyUiElement, open: UInt32) throws {
        try interface.uiWidgetOpen(engine: raw, widget: widget, open: open)
    }

    @inlinable
    public func uiWidgetAnimate(widget: CyUiElement, animation: UnsafePointer<CyUiAnimation>?) throws {
        try interface.uiWidgetAnimate(engine: raw, widget: widget, animation: animation)
    }

    @inlinable
    public func uiNavigate(action: UInt32, consumed: UnsafeMutablePointer<UInt32>?) throws {
        try interface.uiNavigate(engine: raw, action: action, consumed: consumed)
    }

    @inlinable
    public func firstPersonConfigure(camera: CyCamera, desc: UnsafePointer<CyFirstPersonDesc>?) throws {
        try interface.firstPersonConfigure(engine: raw, camera: camera, desc: desc)
    }

    @inlinable
    public func firstPersonInput(camera: CyCamera, input: UnsafePointer<CyFirstPersonInput>?) throws {
        try interface.firstPersonInput(engine: raw, camera: camera, input: input)
    }

    @inlinable
    public func firstPersonKick(camera: CyCamera, pitch: Float, yaw: Float) throws {
        try interface.firstPersonKick(engine: raw, camera: camera, pitch: pitch, yaw: yaw)
    }

    @inlinable
    public func firstPersonReset(camera: CyCamera, yaw: Float, pitch: Float) throws {
        try interface.firstPersonReset(engine: raw, camera: camera, yaw: yaw, pitch: pitch)
    }

    @inlinable
    public func firstPersonState(camera: CyCamera, into: UnsafeMutablePointer<CyFirstPersonState>?) throws {
        try interface.firstPersonState(engine: raw, camera: camera, into: into)
    }

    @inlinable
    public func firstPersonRelease(camera: CyCamera) throws {
        try interface.firstPersonRelease(engine: raw, camera: camera)
    }

    @inlinable
    public func viewmodelConfigure(camera: CyCamera, desc: UnsafePointer<CyViewmodelDesc>?) throws {
        try interface.viewmodelConfigure(engine: raw, camera: camera, desc: desc)
    }

    @inlinable
    public func viewmodelGet(camera: CyCamera, into: UnsafeMutablePointer<CyViewmodelDesc>?) throws {
        try interface.viewmodelGet(engine: raw, camera: camera, into: into)
    }

    @inlinable
    public func animationAimAt(entity: CyEntity, target: UnsafePointer<CChar>?, point: UnsafePointer<Float>?) throws {
        try interface.animationAimAt(engine: raw, entity: entity, target: target, point: point)
    }

    @inlinable
    public func animationFootPlacement(entity: CyEntity, index: UInt32, into: UnsafeMutablePointer<CyFootPlacement>?) throws {
        try interface.animationFootPlacement(engine: raw, entity: entity, index: index, into: into)
    }

    @inlinable
    public func effectFind(name: UnsafePointer<CChar>?, into: UnsafeMutablePointer<CyEffect>?) throws {
        try interface.effectFind(engine: raw, name: name, into: into)
    }

    @inlinable
    public func effectPlay(effect: CyEffect, play: UnsafePointer<CyEffectPlay>?) throws {
        try interface.effectPlay(engine: raw, effect: effect, play: play)
    }

    @inlinable
    public func decalFindMaterial(name: UnsafePointer<CChar>?, into: UnsafeMutablePointer<CyDecalMaterial>?) throws {
        try interface.decalFindMaterial(engine: raw, name: name, into: into)
    }

    @inlinable
    public func decalSpawn(desc: UnsafePointer<CyDecalDesc>?, into: UnsafeMutablePointer<CyDecal>?) throws {
        try interface.decalSpawn(engine: raw, desc: desc, into: into)
    }

    @inlinable
    public func decalStatus(into: UnsafeMutablePointer<CyDecalStatus>?) throws {
        try interface.decalStatus(engine: raw, into: into)
    }

    @inlinable
    public func lockstepArm(unit: UInt32, desc: UnsafePointer<CyLockstepCombatDesc>?) throws {
        try interface.lockstepArm(engine: raw, unit: unit, desc: desc)
    }

    @inlinable
    public func lockstepFortify(desc: UnsafePointer<CyLockstepStructureDesc>?, into: UnsafeMutablePointer<UInt32>?) throws {
        try interface.lockstepFortify(engine: raw, desc: desc, into: into)
    }

    @inlinable
    public func lockstepCombatant(unit: UInt32, into: UnsafeMutablePointer<CyLockstepCombatant>?) throws {
        try interface.lockstepCombatant(engine: raw, unit: unit, into: into)
    }

    @inlinable
    public func lockstepStructure(structure: UInt32, into: UnsafeMutablePointer<CyLockstepStructure>?) throws {
        try interface.lockstepStructure(engine: raw, structure: structure, into: into)
    }

    @inlinable
    public func lockstepEvents(first: UInt64, into: UnsafeMutablePointer<CyLockstepEvent>?, capacity: UInt32, count: UnsafeMutablePointer<UInt32>?) throws {
        try interface.lockstepEvents(engine: raw, first: first, into: into, capacity: capacity, count: count)
    }

    @inlinable
    public func lockstepProjectiles(into: UnsafeMutablePointer<CyLockstepProjectile>?, capacity: UInt32, count: UnsafeMutablePointer<UInt32>?) throws {
        try interface.lockstepProjectiles(engine: raw, into: into, capacity: capacity, count: count)
    }

    @inlinable
    public func inputRebindBegin(user: UInt32, action: CyInputAction, scheme: UInt32, slot: UInt32, conflict: UInt32) throws {
        try interface.inputRebindBegin(engine: raw, user: user, action: action, scheme: scheme, slot: slot, conflict: conflict)
    }

    @inlinable
    public func inputRebindPoll(user: UInt32, into: UnsafeMutablePointer<CyInputRebind>?) throws {
        try interface.inputRebindPoll(engine: raw, user: user, into: into)
    }

    @inlinable
    public func inputRebindCancel(user: UInt32) throws {
        try interface.inputRebindCancel(engine: raw, user: user)
    }

    @inlinable
    public func inputBinding(user: UInt32, action: CyInputAction, scheme: UInt32, slot: UInt32, buffer: UnsafeMutablePointer<CChar>?, capacity: UInt32, size: UnsafeMutablePointer<UInt32>?) throws {
        try interface.inputBinding(engine: raw, user: user, action: action, scheme: scheme, slot: slot, buffer: buffer, capacity: capacity, size: size)
    }

    @inlinable
    public func inputProfileSave(user: UInt32, buffer: UnsafeMutablePointer<CChar>?, capacity: UInt32, size: UnsafeMutablePointer<UInt32>?) throws {
        try interface.inputProfileSave(engine: raw, user: user, buffer: buffer, capacity: capacity, size: size)
    }

    @inlinable
    public func inputProfileLoad(user: UInt32, text: UnsafePointer<CChar>?, size: UInt64) throws {
        try interface.inputProfileLoad(engine: raw, user: user, text: text, size: size)
    }

    @inlinable
    public func inputProfileReset(user: UInt32) throws {
        try interface.inputProfileReset(engine: raw, user: user)
    }

    @inlinable
    public func videoGetSettings(into: UnsafeMutablePointer<CyVideoSettings>?) throws {
        try interface.videoGetSettings(engine: raw, into: into)
    }

    @inlinable
    public func videoSetSettings(settings: UnsafePointer<CyVideoSettings>?) throws {
        try interface.videoSetSettings(engine: raw, settings: settings)
    }

    @inlinable
    public func videoModes(modes: UnsafeMutablePointer<CyVideoMode>?, capacity: UInt32, count: UnsafeMutablePointer<UInt32>?) throws {
        try interface.videoModes(engine: raw, modes: modes, capacity: capacity, count: count)
    }

    @inlinable
    public func userDataWrite(name: UnsafePointer<CChar>?, bytes: UnsafeRawPointer?, size: UInt64) throws {
        try interface.userDataWrite(engine: raw, name: name, bytes: bytes, size: size)
    }

    @inlinable
    public func userDataRead(name: UnsafePointer<CChar>?, buffer: UnsafeMutableRawPointer?, capacity: UInt64, size: UnsafeMutablePointer<UInt64>?) throws {
        try interface.userDataRead(engine: raw, name: name, buffer: buffer, capacity: capacity, size: size)
    }

    @inlinable
    public func uiWidgetSetTooltip(widget: CyUiElement, text: UnsafePointer<CChar>?) throws {
        try interface.uiWidgetSetTooltip(engine: raw, widget: widget, text: text)
    }

    @inlinable
    public func audioFindTrack(name: UnsafePointer<CChar>?, into: UnsafeMutablePointer<CyAudioTrack>?) throws {
        try interface.audioFindTrack(engine: raw, name: name, into: into)
    }

    @inlinable
    public func audioStreamPlay(play: UnsafePointer<CyAudioStreamPlay>?, stream: UnsafeMutablePointer<CyAudioStream>?) throws {
        try interface.audioStreamPlay(engine: raw, play: play, stream: stream)
    }

    @inlinable
    public func audioStreamStop(stream: CyAudioStream, fadeOut: Float) throws {
        try interface.audioStreamStop(engine: raw, stream: stream, fadeOut: fadeOut)
    }

    @inlinable
    public func audioStreamSeek(stream: CyAudioStream, seconds: Double) throws {
        try interface.audioStreamSeek(engine: raw, stream: stream, seconds: seconds)
    }

    @inlinable
    public func audioStreamSetVolume(stream: CyAudioStream, volume: Float, fade: Float) throws {
        try interface.audioStreamSetVolume(engine: raw, stream: stream, volume: volume, fade: fade)
    }

    @inlinable
    public func audioStreamState(stream: CyAudioStream, into: UnsafeMutablePointer<CyAudioStreamState>?) throws {
        try interface.audioStreamState(engine: raw, stream: stream, into: into)
    }

    @inlinable
    public func netLaunch(into: UnsafeMutablePointer<CyNetLaunch>?) throws {
        try interface.netLaunch(engine: raw, into: into)
    }

    @inlinable
    public func netReplicate(world: CyWorld, component: CyComponentTypeId, fields: UnsafePointer<CyNetField>?, count: UInt32) throws {
        try interface.netReplicate(engine: raw, world: world, component: component, fields: fields, count: count)
    }

    @inlinable
    public func netHost(desc: UnsafePointer<CyNetSessionDesc>?) throws {
        try interface.netHost(engine: raw, desc: desc)
    }

    @inlinable
    public func netJoin(desc: UnsafePointer<CyNetSessionDesc>?) throws {
        try interface.netJoin(engine: raw, desc: desc)
    }

    @inlinable
    public func netLeave() throws {
        try interface.netLeave(engine: raw)
    }

    @inlinable
    public func netStatus(into: UnsafeMutablePointer<CyNetStatus>?) throws {
        try interface.netStatus(engine: raw, into: into)
    }

    @inlinable
    public func netPlayers(into: UnsafeMutablePointer<CyNetPlayerInfo>?, capacity: UInt32, count: UnsafeMutablePointer<UInt32>?) throws {
        try interface.netPlayers(engine: raw, into: into, capacity: capacity, count: count)
    }

    @inlinable
    public func netSubmit(input: UnsafePointer<CyNetInput>?) throws {
        try interface.netSubmit(engine: raw, input: input)
    }

    @inlinable
    public func netInput(player: CyNetPlayer, into: UnsafeMutablePointer<CyNetInput>?) throws {
        try interface.netInput(engine: raw, player: player, into: into)
    }

    @inlinable
    public func netHitscan(shot: UnsafePointer<CyNetShot>?, into: UnsafeMutablePointer<CyNetHit>?) throws {
        try interface.netHitscan(engine: raw, shot: shot, into: into)
    }

    @inlinable
    public func netSend(event: UnsafePointer<CyNetEvent>?) throws {
        try interface.netSend(engine: raw, event: event)
    }

    @inlinable
    public func netEvents(first: UInt64, into: UnsafeMutablePointer<CyNetEvent>?, capacity: UInt32, count: UnsafeMutablePointer<UInt32>?) throws {
        try interface.netEvents(engine: raw, first: first, into: into, capacity: capacity, count: count)
    }

    @inlinable
    public func netControl(player: CyNetPlayer, control: UnsafePointer<CyNetControl>?) throws {
        try interface.netControl(engine: raw, player: player, control: control)
    }

    @inlinable
    public func netMatchStatus(into: UnsafeMutablePointer<CyNetMatchStatus>?) throws {
        try interface.netMatchStatus(engine: raw, into: into)
    }

    @inlinable
    public func netMatchSlot(index: UInt32, into: UnsafeMutablePointer<CyNetMatchSlot>?) throws {
        try interface.netMatchSlot(engine: raw, index: index, into: into)
    }

    @inlinable
    public func netMatchSetReady(ready: UInt32) throws {
        try interface.netMatchSetReady(engine: raw, ready: ready)
    }

    @inlinable
    public func netMatchStart() throws {
        try interface.netMatchStart(engine: raw)
    }

    @inlinable
    public func netMatchPause(paused: UInt32) throws {
        try interface.netMatchPause(engine: raw, paused: paused)
    }

    @inlinable
    public func netMatchDesync(into: UnsafeMutablePointer<CyNetDesyncReport>?) throws {
        try interface.netMatchDesync(engine: raw, into: into)
    }

    @inlinable
    public func netMatchUnitOwner(unit: UInt32, into: UnsafeMutablePointer<UInt32>?) throws {
        try interface.netMatchUnitOwner(engine: raw, unit: unit, into: into)
    }

    @inlinable
    public func netMatchLeave() throws {
        try interface.netMatchLeave(engine: raw)
    }

    @inlinable
    public func navGroupMoveTo(entities: UnsafePointer<CyEntity>?, count: UInt32, target: UnsafePointer<Float>?, spacing: Float) throws {
        try interface.navGroupMoveTo(engine: raw, entities: entities, count: count, target: target, spacing: spacing)
    }

    @inlinable
    public func spawnPrefabOf(entity: CyEntity, into: UnsafeMutablePointer<CyPrefab>?) throws {
        try interface.spawnPrefabOf(engine: raw, entity: entity, into: into)
    }

    @inlinable
    public func combatArm(entity: CyEntity, spec: UnsafePointer<CyCombatSpec>?) throws {
        try interface.combatArm(engine: raw, entity: entity, spec: spec)
    }

    @inlinable
    public func combatOrder(entities: UnsafePointer<CyEntity>?, count: UInt32, order: UnsafePointer<CyCombatOrder>?) throws {
        try interface.combatOrder(engine: raw, entities: entities, count: count, order: order)
    }

    @inlinable
    public func combatState(entity: CyEntity, into: UnsafeMutablePointer<CyCombatState>?) throws {
        try interface.combatState(engine: raw, entity: entity, into: into)
    }

    @inlinable
    public func combatSetHealth(entity: CyEntity, health: UInt32) throws {
        try interface.combatSetHealth(engine: raw, entity: entity, health: health)
    }

    @inlinable
    public func combatShowSide(side: UInt32, colour: UInt32) throws {
        try interface.combatShowSide(engine: raw, side: side, colour: colour)
    }

    @inlinable
    public func fogShow(team: UInt32) throws {
        try interface.fogShow(engine: raw, team: team)
    }

    @inlinable
    public func playRequest(request: UInt32) throws {
        try interface.playRequest(engine: raw, request: request)
    }

    @inlinable
    public func playStateSave(buffer: UnsafeMutableRawPointer?, capacity: UInt64, out_size: UnsafeMutablePointer<UInt64>?) throws {
        try interface.playStateSave(engine: raw, buffer: buffer, capacity: capacity, out_size: out_size)
    }

    @inlinable
    public func playStateRestore(bytes: UnsafeRawPointer?, size: UInt64) throws {
        try interface.playStateRestore(engine: raw, bytes: bytes, size: size)
    }
}

public struct World: @unchecked Sendable {
    public let raw: CyWorld
    public let interface: Interface

    @inlinable
    public init(_ raw: CyWorld, _ interface: Interface) {
        self.raw = raw
        self.interface = interface
    }

    @inlinable
    public func createEntity() -> CyEntity {
        interface.worldCreateEntity(world: raw)
    }

    @inlinable
    public func destroyEntity(entity: CyEntity) throws {
        try interface.worldDestroyEntity(world: raw, entity: entity)
    }

    @inlinable
    public func entityAlive(entity: CyEntity) -> Bool {
        interface.worldEntityAlive(world: raw, entity: entity)
    }

    @inlinable
    public func epoch() -> UInt64 {
        interface.worldEpoch(world: raw)
    }

    @inlinable
    public func registerComponent(desc: UnsafePointer<CyComponentTypeDesc>?) -> CyComponentTypeId {
        interface.worldRegisterComponent(world: raw, desc: desc)
    }

    @inlinable
    public func findComponent(name: UnsafePointer<CChar>?) -> CyComponentTypeId {
        interface.worldFindComponent(world: raw, name: name)
    }

    @inlinable
    public func addComponent(entity: CyEntity, component: CyComponentTypeId, initial: UnsafeRawPointer?) throws {
        try interface.worldAddComponent(world: raw, entity: entity, component: component, initial: initial)
    }

    @inlinable
    public func removeComponent(entity: CyEntity, component: CyComponentTypeId) throws {
        try interface.worldRemoveComponent(world: raw, entity: entity, component: component)
    }

    @inlinable
    public func hasComponent(entity: CyEntity, component: CyComponentTypeId) -> Bool {
        interface.worldHasComponent(world: raw, entity: entity, component: component)
    }

    @inlinable
    public func borrowComponent(entity: CyEntity, component: CyComponentTypeId) -> CyBorrow {
        interface.worldBorrowComponent(world: raw, entity: entity, component: component)
    }

    @inlinable
    public func borrowValid(borrow: CyBorrow) -> Bool {
        interface.borrowValid(world: raw, borrow: borrow)
    }

    @inlinable
    public func componentGetVar(entity: CyEntity, component: CyComponentTypeId, field: UInt32, into: UnsafeMutablePointer<CyVar>?) throws {
        try interface.componentGetVar(world: raw, entity: entity, component: component, field: field, into: into)
    }

    @inlinable
    public func componentSetVar(entity: CyEntity, component: CyComponentTypeId, field: UInt32, value: UnsafePointer<CyVar>?) throws {
        try interface.componentSetVar(world: raw, entity: entity, component: component, field: field, value: value)
    }

    @inlinable
    public func componentGetF32(entity: CyEntity, component: CyComponentTypeId, field: UInt32, into: UnsafeMutablePointer<Float>?) throws {
        try interface.componentGetF32(world: raw, entity: entity, component: component, field: field, into: into)
    }

    @inlinable
    public func componentSetF32(entity: CyEntity, component: CyComponentTypeId, field: UInt32, value: Float) throws {
        try interface.componentSetF32(world: raw, entity: entity, component: component, field: field, value: value)
    }

    @inlinable
    public func componentGetVec3(entity: CyEntity, component: CyComponentTypeId, field: UInt32, into: UnsafeMutablePointer<Float>?) throws {
        try interface.componentGetVec3(world: raw, entity: entity, component: component, field: field, into: into)
    }

    @inlinable
    public func componentSetVec3(entity: CyEntity, component: CyComponentTypeId, field: UInt32, xyz: UnsafePointer<Float>?) throws {
        try interface.componentSetVec3(world: raw, entity: entity, component: component, field: field, xyz: xyz)
    }

    @inlinable
    public func componentCount() -> UInt32 {
        interface.worldComponentCount(world: raw)
    }

    @inlinable
    public func componentInfo(component: CyComponentTypeId, into: UnsafeMutablePointer<CyComponentInfo>?) throws {
        try interface.worldComponentInfo(world: raw, component: component, into: into)
    }

    @inlinable
    public func componentField(component: CyComponentTypeId, field: UInt32, into: UnsafeMutablePointer<CyFieldDesc>?) throws {
        try interface.worldComponentField(world: raw, component: component, field: field, into: into)
    }

    @inlinable
    public func parent(entity: CyEntity) -> CyEntity {
        interface.worldParent(world: raw, entity: entity)
    }

    @inlinable
    public func setParent(child: CyEntity, parent: CyEntity) throws {
        try interface.worldSetParent(world: raw, child: child, parent: parent)
    }

    @inlinable
    public func childCount(entity: CyEntity) -> UInt32 {
        interface.worldChildCount(world: raw, entity: entity)
    }

    @inlinable
    public func child(entity: CyEntity, index: UInt32) -> CyEntity {
        interface.worldChild(world: raw, entity: entity, index: index)
    }

    @inlinable
    public func chunks(component: CyComponentTypeId, into: UnsafeMutablePointer<CyChunk>?, capacity: UInt32, count: UnsafeMutablePointer<UInt32>?) throws {
        try interface.worldChunks(world: raw, component: component, into: into, capacity: capacity, count: count)
    }

    @inlinable
    public func componentGetFixed(entity: CyEntity, component: CyComponentTypeId, field: UInt32, into: UnsafeMutablePointer<CyFixed>?) throws {
        try interface.componentGetFixed(world: raw, entity: entity, component: component, field: field, into: into)
    }

    @inlinable
    public func componentSetFixed(entity: CyEntity, component: CyComponentTypeId, field: UInt32, value: CyFixed) throws {
        try interface.componentSetFixed(world: raw, entity: entity, component: component, field: field, value: value)
    }
}

/// An entity, as the ABI carries it. `native-abi` fixes the encoding: the 32-bit index low and the
/// 32-bit generation high, with zero reserved for the null entity because a generation of zero is
/// never issued.
@frozen
public struct Entity: Hashable, Sendable {
    public var bits: CyEntity

    @inlinable
    public init(bits: CyEntity) {
        self.bits = bits
    }

    /// `CY_ENTITY_NULL`, read from the C header rather than written as a literal here.
    public static let null = Entity(bits: CY_ENTITY_NULL)

    @inlinable public var isNull: Bool { bits == CY_ENTITY_NULL }
}

/// A component type's id within one world. Registration order is id order, so an id is meaningful
/// only against the world that issued it.
@frozen
public struct ComponentType: Hashable, Sendable {
    public var id: CyComponentTypeId

    @inlinable
    public init(id: CyComponentTypeId) {
        self.id = id
    }

    public static let invalid = ComponentType(id: CY_COMPONENT_TYPE_INVALID)

    @inlinable public var isValid: Bool { id != CY_COMPONENT_TYPE_INVALID }
}
