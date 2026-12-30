// GENERATED FILE — DO NOT EDIT.
//
// Written by tools/gen/swift/overlay_gen.py from src/abi/include/cy/abi/cy_abi.h, through the
// description tools/abi/abi_describe.py produces and tools/abi/abi_gate.py diffs against
// src/abi/abi_baseline.json. Edit the C header or the generator; regenerate with
// `just generate-swift`, and `just generate-swift --check` fails when this file is stale.

import CyberdyneABI
import XCTest

@testable import CyberdyneCore

/// Every ABI struct's size, alignment and member offsets, as Swift's C importer sees them.
///
/// The expected numbers come from the ABI description, which computes them from the declaration
/// rather than measuring them on this machine — see tools/abi/abi_describe.py for why. So a failure
/// here means one of two things, and both are worth stopping for: Swift's importer disagrees with
/// the layout model on this platform, or the header changed and the overlay was not regenerated.
final class GeneratedLayoutTests: XCTestCase {
    func testVarPayloadLayout() {
        XCTAssertEqual(MemoryLayout<CyVarPayload>.size, 16, "CyVarPayload size")
        XCTAssertEqual(MemoryLayout<CyVarPayload>.alignment, 8, "CyVarPayload alignment")
    }

    func testVarLayout() {
        XCTAssertEqual(MemoryLayout<CyVar>.size, 32, "CyVar size")
        XCTAssertEqual(MemoryLayout<CyVar>.alignment, 8, "CyVar alignment")
        XCTAssertEqual(MemoryLayout<CyVar>.offset(of: \CyVar.type), 0, "CyVar.type offset")
        XCTAssertEqual(MemoryLayout<CyVar>.offset(of: \CyVar.flags), 4, "CyVar.flags offset")
        XCTAssertEqual(MemoryLayout<CyVar>.offset(of: \CyVar.length), 8, "CyVar.length offset")
        XCTAssertEqual(MemoryLayout<CyVar>.offset(of: \CyVar.payload), 16, "CyVar.payload offset")
    }

    func testFieldDescLayout() {
        XCTAssertEqual(MemoryLayout<CyFieldDesc>.size, 24, "CyFieldDesc size")
        XCTAssertEqual(MemoryLayout<CyFieldDesc>.alignment, 8, "CyFieldDesc alignment")
        XCTAssertEqual(MemoryLayout<CyFieldDesc>.offset(of: \CyFieldDesc.struct_size), 0, "CyFieldDesc.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyFieldDesc>.offset(of: \CyFieldDesc.type), 4, "CyFieldDesc.type offset")
        XCTAssertEqual(MemoryLayout<CyFieldDesc>.offset(of: \CyFieldDesc.offset), 8, "CyFieldDesc.offset offset")
        XCTAssertEqual(MemoryLayout<CyFieldDesc>.offset(of: \CyFieldDesc.size), 12, "CyFieldDesc.size offset")
        XCTAssertEqual(MemoryLayout<CyFieldDesc>.offset(of: \CyFieldDesc.name), 16, "CyFieldDesc.name offset")
    }

    func testComponentTypeDescLayout() {
        XCTAssertEqual(MemoryLayout<CyComponentTypeDesc>.size, 32, "CyComponentTypeDesc size")
        XCTAssertEqual(MemoryLayout<CyComponentTypeDesc>.alignment, 8, "CyComponentTypeDesc alignment")
        XCTAssertEqual(MemoryLayout<CyComponentTypeDesc>.offset(of: \CyComponentTypeDesc.struct_size), 0, "CyComponentTypeDesc.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyComponentTypeDesc>.offset(of: \CyComponentTypeDesc.size), 4, "CyComponentTypeDesc.size offset")
        XCTAssertEqual(MemoryLayout<CyComponentTypeDesc>.offset(of: \CyComponentTypeDesc.alignment), 8, "CyComponentTypeDesc.alignment offset")
        XCTAssertEqual(MemoryLayout<CyComponentTypeDesc>.offset(of: \CyComponentTypeDesc.field_count), 12, "CyComponentTypeDesc.field_count offset")
        XCTAssertEqual(MemoryLayout<CyComponentTypeDesc>.offset(of: \CyComponentTypeDesc.name), 16, "CyComponentTypeDesc.name offset")
        XCTAssertEqual(MemoryLayout<CyComponentTypeDesc>.offset(of: \CyComponentTypeDesc.fields), 24, "CyComponentTypeDesc.fields offset")
    }

    func testComponentInfoLayout() {
        XCTAssertEqual(MemoryLayout<CyComponentInfo>.size, 24, "CyComponentInfo size")
        XCTAssertEqual(MemoryLayout<CyComponentInfo>.alignment, 8, "CyComponentInfo alignment")
        XCTAssertEqual(MemoryLayout<CyComponentInfo>.offset(of: \CyComponentInfo.struct_size), 0, "CyComponentInfo.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyComponentInfo>.offset(of: \CyComponentInfo.size), 4, "CyComponentInfo.size offset")
        XCTAssertEqual(MemoryLayout<CyComponentInfo>.offset(of: \CyComponentInfo.alignment), 8, "CyComponentInfo.alignment offset")
        XCTAssertEqual(MemoryLayout<CyComponentInfo>.offset(of: \CyComponentInfo.field_count), 12, "CyComponentInfo.field_count offset")
        XCTAssertEqual(MemoryLayout<CyComponentInfo>.offset(of: \CyComponentInfo.name), 16, "CyComponentInfo.name offset")
    }

    func testChunkLayout() {
        XCTAssertEqual(MemoryLayout<CyChunk>.size, 40, "CyChunk size")
        XCTAssertEqual(MemoryLayout<CyChunk>.alignment, 8, "CyChunk alignment")
        XCTAssertEqual(MemoryLayout<CyChunk>.offset(of: \CyChunk.struct_size), 0, "CyChunk.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyChunk>.offset(of: \CyChunk.entity_count), 4, "CyChunk.entity_count offset")
        XCTAssertEqual(MemoryLayout<CyChunk>.offset(of: \CyChunk.entities), 8, "CyChunk.entities offset")
        XCTAssertEqual(MemoryLayout<CyChunk>.offset(of: \CyChunk.data), 16, "CyChunk.data offset")
        XCTAssertEqual(MemoryLayout<CyChunk>.offset(of: \CyChunk.stride), 24, "CyChunk.stride offset")
        XCTAssertEqual(MemoryLayout<CyChunk>.offset(of: \CyChunk.archetype), 28, "CyChunk.archetype offset")
        XCTAssertEqual(MemoryLayout<CyChunk>.offset(of: \CyChunk.epoch), 32, "CyChunk.epoch offset")
    }

    func testServiceRequestLayout() {
        XCTAssertEqual(MemoryLayout<CyServiceRequest>.size, 40, "CyServiceRequest size")
        XCTAssertEqual(MemoryLayout<CyServiceRequest>.alignment, 8, "CyServiceRequest alignment")
        XCTAssertEqual(MemoryLayout<CyServiceRequest>.offset(of: \CyServiceRequest.struct_size), 0, "CyServiceRequest.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyServiceRequest>.offset(of: \CyServiceRequest.schema_version), 4, "CyServiceRequest.schema_version offset")
        XCTAssertEqual(MemoryLayout<CyServiceRequest>.offset(of: \CyServiceRequest.request_id), 8, "CyServiceRequest.request_id offset")
        XCTAssertEqual(MemoryLayout<CyServiceRequest>.offset(of: \CyServiceRequest.operation), 16, "CyServiceRequest.operation offset")
        XCTAssertEqual(MemoryLayout<CyServiceRequest>.offset(of: \CyServiceRequest.payload), 24, "CyServiceRequest.payload offset")
        XCTAssertEqual(MemoryLayout<CyServiceRequest>.offset(of: \CyServiceRequest.payload_size), 32, "CyServiceRequest.payload_size offset")
    }

    func testServiceEventLayout() {
        XCTAssertEqual(MemoryLayout<CyServiceEvent>.size, 40, "CyServiceEvent size")
        XCTAssertEqual(MemoryLayout<CyServiceEvent>.alignment, 8, "CyServiceEvent alignment")
        XCTAssertEqual(MemoryLayout<CyServiceEvent>.offset(of: \CyServiceEvent.struct_size), 0, "CyServiceEvent.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyServiceEvent>.offset(of: \CyServiceEvent.kind), 4, "CyServiceEvent.kind offset")
        XCTAssertEqual(MemoryLayout<CyServiceEvent>.offset(of: \CyServiceEvent.request_id), 8, "CyServiceEvent.request_id offset")
        XCTAssertEqual(MemoryLayout<CyServiceEvent>.offset(of: \CyServiceEvent.schema_version), 16, "CyServiceEvent.schema_version offset")
        XCTAssertEqual(MemoryLayout<CyServiceEvent>.offset(of: \CyServiceEvent.reserved), 20, "CyServiceEvent.reserved offset")
        XCTAssertEqual(MemoryLayout<CyServiceEvent>.offset(of: \CyServiceEvent.payload), 24, "CyServiceEvent.payload offset")
        XCTAssertEqual(MemoryLayout<CyServiceEvent>.offset(of: \CyServiceEvent.payload_size), 32, "CyServiceEvent.payload_size offset")
    }

    func testUiEventLayout() {
        XCTAssertEqual(MemoryLayout<CyUiEvent>.size, 40, "CyUiEvent size")
        XCTAssertEqual(MemoryLayout<CyUiEvent>.alignment, 8, "CyUiEvent alignment")
        XCTAssertEqual(MemoryLayout<CyUiEvent>.offset(of: \CyUiEvent.struct_size), 0, "CyUiEvent.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyUiEvent>.offset(of: \CyUiEvent.kind), 4, "CyUiEvent.kind offset")
        XCTAssertEqual(MemoryLayout<CyUiEvent>.offset(of: \CyUiEvent.element), 8, "CyUiEvent.element offset")
        XCTAssertEqual(MemoryLayout<CyUiEvent>.offset(of: \CyUiEvent.owner), 16, "CyUiEvent.owner offset")
        XCTAssertEqual(MemoryLayout<CyUiEvent>.offset(of: \CyUiEvent.position), 24, "CyUiEvent.position offset")
        XCTAssertEqual(MemoryLayout<CyUiEvent>.offset(of: \CyUiEvent.button), 32, "CyUiEvent.button offset")
        XCTAssertEqual(MemoryLayout<CyUiEvent>.offset(of: \CyUiEvent.reserved), 36, "CyUiEvent.reserved offset")
    }

    func testCollisionEventLayout() {
        XCTAssertEqual(MemoryLayout<CyCollisionEvent>.size, 64, "CyCollisionEvent size")
        XCTAssertEqual(MemoryLayout<CyCollisionEvent>.alignment, 8, "CyCollisionEvent alignment")
        XCTAssertEqual(MemoryLayout<CyCollisionEvent>.offset(of: \CyCollisionEvent.struct_size), 0, "CyCollisionEvent.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyCollisionEvent>.offset(of: \CyCollisionEvent.phase), 4, "CyCollisionEvent.phase offset")
        XCTAssertEqual(MemoryLayout<CyCollisionEvent>.offset(of: \CyCollisionEvent.entity), 8, "CyCollisionEvent.entity offset")
        XCTAssertEqual(MemoryLayout<CyCollisionEvent>.offset(of: \CyCollisionEvent.other), 16, "CyCollisionEvent.other offset")
        XCTAssertEqual(MemoryLayout<CyCollisionEvent>.offset(of: \CyCollisionEvent.trigger), 24, "CyCollisionEvent.trigger offset")
        XCTAssertEqual(MemoryLayout<CyCollisionEvent>.offset(of: \CyCollisionEvent.point_count), 28, "CyCollisionEvent.point_count offset")
        XCTAssertEqual(MemoryLayout<CyCollisionEvent>.offset(of: \CyCollisionEvent.point), 32, "CyCollisionEvent.point offset")
        XCTAssertEqual(MemoryLayout<CyCollisionEvent>.offset(of: \CyCollisionEvent.normal), 44, "CyCollisionEvent.normal offset")
        XCTAssertEqual(MemoryLayout<CyCollisionEvent>.offset(of: \CyCollisionEvent.impulse), 56, "CyCollisionEvent.impulse offset")
        XCTAssertEqual(MemoryLayout<CyCollisionEvent>.offset(of: \CyCollisionEvent.reserved), 60, "CyCollisionEvent.reserved offset")
    }

    func testExportDescLayout() {
        XCTAssertEqual(MemoryLayout<CyExportDesc>.size, 40, "CyExportDesc size")
        XCTAssertEqual(MemoryLayout<CyExportDesc>.alignment, 8, "CyExportDesc alignment")
        XCTAssertEqual(MemoryLayout<CyExportDesc>.offset(of: \CyExportDesc.struct_size), 0, "CyExportDesc.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyExportDesc>.offset(of: \CyExportDesc.type), 4, "CyExportDesc.type offset")
        XCTAssertEqual(MemoryLayout<CyExportDesc>.offset(of: \CyExportDesc.flags), 8, "CyExportDesc.flags offset")
        XCTAssertEqual(MemoryLayout<CyExportDesc>.offset(of: \CyExportDesc.reserved), 12, "CyExportDesc.reserved offset")
        XCTAssertEqual(MemoryLayout<CyExportDesc>.offset(of: \CyExportDesc.range_min), 16, "CyExportDesc.range_min offset")
        XCTAssertEqual(MemoryLayout<CyExportDesc>.offset(of: \CyExportDesc.range_max), 24, "CyExportDesc.range_max offset")
        XCTAssertEqual(MemoryLayout<CyExportDesc>.offset(of: \CyExportDesc.name), 32, "CyExportDesc.name offset")
    }

    func testBehaviourVTableLayout() {
        XCTAssertEqual(MemoryLayout<CyBehaviourVTable>.size, 152, "CyBehaviourVTable size")
        XCTAssertEqual(MemoryLayout<CyBehaviourVTable>.alignment, 8, "CyBehaviourVTable alignment")
        XCTAssertEqual(MemoryLayout<CyBehaviourVTable>.offset(of: \CyBehaviourVTable.struct_size), 0, "CyBehaviourVTable.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyBehaviourVTable>.offset(of: \CyBehaviourVTable.schema_version), 4, "CyBehaviourVTable.schema_version offset")
        XCTAssertEqual(MemoryLayout<CyBehaviourVTable>.offset(of: \CyBehaviourVTable.create), 8, "CyBehaviourVTable.create offset")
        XCTAssertEqual(MemoryLayout<CyBehaviourVTable>.offset(of: \CyBehaviourVTable.destroy), 16, "CyBehaviourVTable.destroy offset")
        XCTAssertEqual(MemoryLayout<CyBehaviourVTable>.offset(of: \CyBehaviourVTable.fixed_update), 24, "CyBehaviourVTable.fixed_update offset")
        XCTAssertEqual(MemoryLayout<CyBehaviourVTable>.offset(of: \CyBehaviourVTable.serialize), 32, "CyBehaviourVTable.serialize offset")
        XCTAssertEqual(MemoryLayout<CyBehaviourVTable>.offset(of: \CyBehaviourVTable.deserialize), 40, "CyBehaviourVTable.deserialize offset")
        XCTAssertEqual(MemoryLayout<CyBehaviourVTable>.offset(of: \CyBehaviourVTable.user_data), 48, "CyBehaviourVTable.user_data offset")
        XCTAssertEqual(MemoryLayout<CyBehaviourVTable>.offset(of: \CyBehaviourVTable.frame_update), 56, "CyBehaviourVTable.frame_update offset")
        XCTAssertEqual(MemoryLayout<CyBehaviourVTable>.offset(of: \CyBehaviourVTable.enter_tree), 64, "CyBehaviourVTable.enter_tree offset")
        XCTAssertEqual(MemoryLayout<CyBehaviourVTable>.offset(of: \CyBehaviourVTable.ready), 72, "CyBehaviourVTable.ready offset")
        XCTAssertEqual(MemoryLayout<CyBehaviourVTable>.offset(of: \CyBehaviourVTable.enable), 80, "CyBehaviourVTable.enable offset")
        XCTAssertEqual(MemoryLayout<CyBehaviourVTable>.offset(of: \CyBehaviourVTable.disable), 88, "CyBehaviourVTable.disable offset")
        XCTAssertEqual(MemoryLayout<CyBehaviourVTable>.offset(of: \CyBehaviourVTable.exit_tree), 96, "CyBehaviourVTable.exit_tree offset")
        XCTAssertEqual(MemoryLayout<CyBehaviourVTable>.offset(of: \CyBehaviourVTable.ui_event), 104, "CyBehaviourVTable.ui_event offset")
        XCTAssertEqual(MemoryLayout<CyBehaviourVTable>.offset(of: \CyBehaviourVTable.collision), 112, "CyBehaviourVTable.collision offset")
        XCTAssertEqual(MemoryLayout<CyBehaviourVTable>.offset(of: \CyBehaviourVTable.export_count), 120, "CyBehaviourVTable.export_count offset")
        XCTAssertEqual(MemoryLayout<CyBehaviourVTable>.offset(of: \CyBehaviourVTable.reserved_exports), 124, "CyBehaviourVTable.reserved_exports offset")
        XCTAssertEqual(MemoryLayout<CyBehaviourVTable>.offset(of: \CyBehaviourVTable.exports), 128, "CyBehaviourVTable.exports offset")
        XCTAssertEqual(MemoryLayout<CyBehaviourVTable>.offset(of: \CyBehaviourVTable.get_export), 136, "CyBehaviourVTable.get_export offset")
        XCTAssertEqual(MemoryLayout<CyBehaviourVTable>.offset(of: \CyBehaviourVTable.set_export), 144, "CyBehaviourVTable.set_export offset")
    }

    func testBorrowLayout() {
        XCTAssertEqual(MemoryLayout<CyBorrow>.size, 16, "CyBorrow size")
        XCTAssertEqual(MemoryLayout<CyBorrow>.alignment, 8, "CyBorrow alignment")
        XCTAssertEqual(MemoryLayout<CyBorrow>.offset(of: \CyBorrow.data), 0, "CyBorrow.data offset")
        XCTAssertEqual(MemoryLayout<CyBorrow>.offset(of: \CyBorrow.epoch), 8, "CyBorrow.epoch offset")
    }

    func testPoseLayout() {
        XCTAssertEqual(MemoryLayout<CyPose>.size, 28, "CyPose size")
        XCTAssertEqual(MemoryLayout<CyPose>.alignment, 4, "CyPose alignment")
        XCTAssertEqual(MemoryLayout<CyPose>.offset(of: \CyPose.position), 0, "CyPose.position offset")
        XCTAssertEqual(MemoryLayout<CyPose>.offset(of: \CyPose.rotation), 12, "CyPose.rotation offset")
    }

    func testRayLayout() {
        XCTAssertEqual(MemoryLayout<CyRay>.size, 28, "CyRay size")
        XCTAssertEqual(MemoryLayout<CyRay>.alignment, 4, "CyRay alignment")
        XCTAssertEqual(MemoryLayout<CyRay>.offset(of: \CyRay.origin), 0, "CyRay.origin offset")
        XCTAssertEqual(MemoryLayout<CyRay>.offset(of: \CyRay.direction), 12, "CyRay.direction offset")
        XCTAssertEqual(MemoryLayout<CyRay>.offset(of: \CyRay.max_distance), 24, "CyRay.max_distance offset")
    }

    func testTimeLayout() {
        XCTAssertEqual(MemoryLayout<CyTime>.size, 48, "CyTime size")
        XCTAssertEqual(MemoryLayout<CyTime>.alignment, 8, "CyTime alignment")
        XCTAssertEqual(MemoryLayout<CyTime>.offset(of: \CyTime.struct_size), 0, "CyTime.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyTime>.offset(of: \CyTime.phase), 4, "CyTime.phase offset")
        XCTAssertEqual(MemoryLayout<CyTime>.offset(of: \CyTime.tick), 8, "CyTime.tick offset")
        XCTAssertEqual(MemoryLayout<CyTime>.offset(of: \CyTime.fixed_delta), 16, "CyTime.fixed_delta offset")
        XCTAssertEqual(MemoryLayout<CyTime>.offset(of: \CyTime.frame_delta), 24, "CyTime.frame_delta offset")
        XCTAssertEqual(MemoryLayout<CyTime>.offset(of: \CyTime.interpolation), 32, "CyTime.interpolation offset")
        XCTAssertEqual(MemoryLayout<CyTime>.offset(of: \CyTime.flags), 40, "CyTime.flags offset")
        XCTAssertEqual(MemoryLayout<CyTime>.offset(of: \CyTime.reserved), 44, "CyTime.reserved offset")
    }

    func testInputActionStateLayout() {
        XCTAssertEqual(MemoryLayout<CyInputActionState>.size, 32, "CyInputActionState size")
        XCTAssertEqual(MemoryLayout<CyInputActionState>.alignment, 8, "CyInputActionState alignment")
        XCTAssertEqual(MemoryLayout<CyInputActionState>.offset(of: \CyInputActionState.struct_size), 0, "CyInputActionState.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyInputActionState>.offset(of: \CyInputActionState.flags), 4, "CyInputActionState.flags offset")
        XCTAssertEqual(MemoryLayout<CyInputActionState>.offset(of: \CyInputActionState.value), 8, "CyInputActionState.value offset")
        XCTAssertEqual(MemoryLayout<CyInputActionState>.offset(of: \CyInputActionState.press_count), 20, "CyInputActionState.press_count offset")
        XCTAssertEqual(MemoryLayout<CyInputActionState>.offset(of: \CyInputActionState.release_count), 22, "CyInputActionState.release_count offset")
        XCTAssertEqual(MemoryLayout<CyInputActionState>.offset(of: \CyInputActionState.tick), 24, "CyInputActionState.tick offset")
    }

    func testInputPointerLayout() {
        XCTAssertEqual(MemoryLayout<CyInputPointer>.size, 48, "CyInputPointer size")
        XCTAssertEqual(MemoryLayout<CyInputPointer>.alignment, 4, "CyInputPointer alignment")
        XCTAssertEqual(MemoryLayout<CyInputPointer>.offset(of: \CyInputPointer.struct_size), 0, "CyInputPointer.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyInputPointer>.offset(of: \CyInputPointer.flags), 4, "CyInputPointer.flags offset")
        XCTAssertEqual(MemoryLayout<CyInputPointer>.offset(of: \CyInputPointer.buttons), 8, "CyInputPointer.buttons offset")
        XCTAssertEqual(MemoryLayout<CyInputPointer>.offset(of: \CyInputPointer.buttons_pressed), 12, "CyInputPointer.buttons_pressed offset")
        XCTAssertEqual(MemoryLayout<CyInputPointer>.offset(of: \CyInputPointer.buttons_released), 16, "CyInputPointer.buttons_released offset")
        XCTAssertEqual(MemoryLayout<CyInputPointer>.offset(of: \CyInputPointer.position), 20, "CyInputPointer.position offset")
        XCTAssertEqual(MemoryLayout<CyInputPointer>.offset(of: \CyInputPointer.delta), 28, "CyInputPointer.delta offset")
        XCTAssertEqual(MemoryLayout<CyInputPointer>.offset(of: \CyInputPointer.wheel), 36, "CyInputPointer.wheel offset")
        XCTAssertEqual(MemoryLayout<CyInputPointer>.offset(of: \CyInputPointer.reserved), 44, "CyInputPointer.reserved offset")
    }

    func testCameraViewLayout() {
        XCTAssertEqual(MemoryLayout<CyCameraView>.size, 68, "CyCameraView size")
        XCTAssertEqual(MemoryLayout<CyCameraView>.alignment, 4, "CyCameraView alignment")
        XCTAssertEqual(MemoryLayout<CyCameraView>.offset(of: \CyCameraView.struct_size), 0, "CyCameraView.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyCameraView>.offset(of: \CyCameraView.flags), 4, "CyCameraView.flags offset")
        XCTAssertEqual(MemoryLayout<CyCameraView>.offset(of: \CyCameraView.pose), 8, "CyCameraView.pose offset")
        XCTAssertEqual(MemoryLayout<CyCameraView>.offset(of: \CyCameraView.vertical_fov), 36, "CyCameraView.vertical_fov offset")
        XCTAssertEqual(MemoryLayout<CyCameraView>.offset(of: \CyCameraView.ortho_height), 40, "CyCameraView.ortho_height offset")
        XCTAssertEqual(MemoryLayout<CyCameraView>.offset(of: \CyCameraView.near_plane), 44, "CyCameraView.near_plane offset")
        XCTAssertEqual(MemoryLayout<CyCameraView>.offset(of: \CyCameraView.far_plane), 48, "CyCameraView.far_plane offset")
        XCTAssertEqual(MemoryLayout<CyCameraView>.offset(of: \CyCameraView.viewport), 52, "CyCameraView.viewport offset")
    }

    func testScreenPointLayout() {
        XCTAssertEqual(MemoryLayout<CyScreenPoint>.size, 16, "CyScreenPoint size")
        XCTAssertEqual(MemoryLayout<CyScreenPoint>.alignment, 4, "CyScreenPoint alignment")
        XCTAssertEqual(MemoryLayout<CyScreenPoint>.offset(of: \CyScreenPoint.position), 0, "CyScreenPoint.position offset")
        XCTAssertEqual(MemoryLayout<CyScreenPoint>.offset(of: \CyScreenPoint.depth), 8, "CyScreenPoint.depth offset")
        XCTAssertEqual(MemoryLayout<CyScreenPoint>.offset(of: \CyScreenPoint.flags), 12, "CyScreenPoint.flags offset")
    }

    func testCameraTargetLayout() {
        XCTAssertEqual(MemoryLayout<CyCameraTarget>.size, 48, "CyCameraTarget size")
        XCTAssertEqual(MemoryLayout<CyCameraTarget>.alignment, 8, "CyCameraTarget alignment")
        XCTAssertEqual(MemoryLayout<CyCameraTarget>.offset(of: \CyCameraTarget.struct_size), 0, "CyCameraTarget.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyCameraTarget>.offset(of: \CyCameraTarget.flags), 4, "CyCameraTarget.flags offset")
        XCTAssertEqual(MemoryLayout<CyCameraTarget>.offset(of: \CyCameraTarget.entity), 8, "CyCameraTarget.entity offset")
        XCTAssertEqual(MemoryLayout<CyCameraTarget>.offset(of: \CyCameraTarget.position), 16, "CyCameraTarget.position offset")
        XCTAssertEqual(MemoryLayout<CyCameraTarget>.offset(of: \CyCameraTarget.yaw), 28, "CyCameraTarget.yaw offset")
        XCTAssertEqual(MemoryLayout<CyCameraTarget>.offset(of: \CyCameraTarget.pitch), 32, "CyCameraTarget.pitch offset")
        XCTAssertEqual(MemoryLayout<CyCameraTarget>.offset(of: \CyCameraTarget.distance), 36, "CyCameraTarget.distance offset")
        XCTAssertEqual(MemoryLayout<CyCameraTarget>.offset(of: \CyCameraTarget.blend_seconds), 40, "CyCameraTarget.blend_seconds offset")
        XCTAssertEqual(MemoryLayout<CyCameraTarget>.offset(of: \CyCameraTarget.reserved), 44, "CyCameraTarget.reserved offset")
    }

    func testShapeLayout() {
        XCTAssertEqual(MemoryLayout<CyShape>.size, 24, "CyShape size")
        XCTAssertEqual(MemoryLayout<CyShape>.alignment, 4, "CyShape alignment")
        XCTAssertEqual(MemoryLayout<CyShape>.offset(of: \CyShape.kind), 0, "CyShape.kind offset")
        XCTAssertEqual(MemoryLayout<CyShape>.offset(of: \CyShape.radius), 4, "CyShape.radius offset")
        XCTAssertEqual(MemoryLayout<CyShape>.offset(of: \CyShape.half_height), 8, "CyShape.half_height offset")
        XCTAssertEqual(MemoryLayout<CyShape>.offset(of: \CyShape.half_extents), 12, "CyShape.half_extents offset")
    }

    func testQueryFilterLayout() {
        XCTAssertEqual(MemoryLayout<CyQueryFilter>.size, 32, "CyQueryFilter size")
        XCTAssertEqual(MemoryLayout<CyQueryFilter>.alignment, 8, "CyQueryFilter alignment")
        XCTAssertEqual(MemoryLayout<CyQueryFilter>.offset(of: \CyQueryFilter.struct_size), 0, "CyQueryFilter.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyQueryFilter>.offset(of: \CyQueryFilter.layer), 4, "CyQueryFilter.layer offset")
        XCTAssertEqual(MemoryLayout<CyQueryFilter>.offset(of: \CyQueryFilter.mask), 8, "CyQueryFilter.mask offset")
        XCTAssertEqual(MemoryLayout<CyQueryFilter>.offset(of: \CyQueryFilter.flags), 12, "CyQueryFilter.flags offset")
        XCTAssertEqual(MemoryLayout<CyQueryFilter>.offset(of: \CyQueryFilter.ignore), 16, "CyQueryFilter.ignore offset")
        XCTAssertEqual(MemoryLayout<CyQueryFilter>.offset(of: \CyQueryFilter.ignore_count), 24, "CyQueryFilter.ignore_count offset")
        XCTAssertEqual(MemoryLayout<CyQueryFilter>.offset(of: \CyQueryFilter.reserved), 28, "CyQueryFilter.reserved offset")
    }

    func testPhysicsHitLayout() {
        XCTAssertEqual(MemoryLayout<CyPhysicsHit>.size, 48, "CyPhysicsHit size")
        XCTAssertEqual(MemoryLayout<CyPhysicsHit>.alignment, 8, "CyPhysicsHit alignment")
        XCTAssertEqual(MemoryLayout<CyPhysicsHit>.offset(of: \CyPhysicsHit.flags), 0, "CyPhysicsHit.flags offset")
        XCTAssertEqual(MemoryLayout<CyPhysicsHit>.offset(of: \CyPhysicsHit.reserved), 4, "CyPhysicsHit.reserved offset")
        XCTAssertEqual(MemoryLayout<CyPhysicsHit>.offset(of: \CyPhysicsHit.entity), 8, "CyPhysicsHit.entity offset")
        XCTAssertEqual(MemoryLayout<CyPhysicsHit>.offset(of: \CyPhysicsHit.point), 16, "CyPhysicsHit.point offset")
        XCTAssertEqual(MemoryLayout<CyPhysicsHit>.offset(of: \CyPhysicsHit.normal), 28, "CyPhysicsHit.normal offset")
        XCTAssertEqual(MemoryLayout<CyPhysicsHit>.offset(of: \CyPhysicsHit.distance), 40, "CyPhysicsHit.distance offset")
        XCTAssertEqual(MemoryLayout<CyPhysicsHit>.offset(of: \CyPhysicsHit.fraction), 44, "CyPhysicsHit.fraction offset")
    }

    func testNavPathRequestLayout() {
        XCTAssertEqual(MemoryLayout<CyNavPathRequest>.size, 64, "CyNavPathRequest size")
        XCTAssertEqual(MemoryLayout<CyNavPathRequest>.alignment, 8, "CyNavPathRequest alignment")
        XCTAssertEqual(MemoryLayout<CyNavPathRequest>.offset(of: \CyNavPathRequest.struct_size), 0, "CyNavPathRequest.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyNavPathRequest>.offset(of: \CyNavPathRequest.world), 4, "CyNavPathRequest.world offset")
        XCTAssertEqual(MemoryLayout<CyNavPathRequest>.offset(of: \CyNavPathRequest.start), 8, "CyNavPathRequest.start offset")
        XCTAssertEqual(MemoryLayout<CyNavPathRequest>.offset(of: \CyNavPathRequest.end), 20, "CyNavPathRequest.end offset")
        XCTAssertEqual(MemoryLayout<CyNavPathRequest>.offset(of: \CyNavPathRequest.extents), 32, "CyNavPathRequest.extents offset")
        XCTAssertEqual(MemoryLayout<CyNavPathRequest>.offset(of: \CyNavPathRequest.node_budget), 44, "CyNavPathRequest.node_budget offset")
        XCTAssertEqual(MemoryLayout<CyNavPathRequest>.offset(of: \CyNavPathRequest.area_mask), 48, "CyNavPathRequest.area_mask offset")
        XCTAssertEqual(MemoryLayout<CyNavPathRequest>.offset(of: \CyNavPathRequest.capabilities), 56, "CyNavPathRequest.capabilities offset")
    }

    func testNavPathResultLayout() {
        XCTAssertEqual(MemoryLayout<CyNavPathResult>.size, 24, "CyNavPathResult size")
        XCTAssertEqual(MemoryLayout<CyNavPathResult>.alignment, 4, "CyNavPathResult alignment")
        XCTAssertEqual(MemoryLayout<CyNavPathResult>.offset(of: \CyNavPathResult.struct_size), 0, "CyNavPathResult.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyNavPathResult>.offset(of: \CyNavPathResult.flags), 4, "CyNavPathResult.flags offset")
        XCTAssertEqual(MemoryLayout<CyNavPathResult>.offset(of: \CyNavPathResult.point_count), 8, "CyNavPathResult.point_count offset")
        XCTAssertEqual(MemoryLayout<CyNavPathResult>.offset(of: \CyNavPathResult.state), 12, "CyNavPathResult.state offset")
        XCTAssertEqual(MemoryLayout<CyNavPathResult>.offset(of: \CyNavPathResult.cost), 16, "CyNavPathResult.cost offset")
        XCTAssertEqual(MemoryLayout<CyNavPathResult>.offset(of: \CyNavPathResult.length), 20, "CyNavPathResult.length offset")
    }

    func testNavAgentParamsLayout() {
        XCTAssertEqual(MemoryLayout<CyNavAgentParams>.size, 48, "CyNavAgentParams size")
        XCTAssertEqual(MemoryLayout<CyNavAgentParams>.alignment, 8, "CyNavAgentParams alignment")
        XCTAssertEqual(MemoryLayout<CyNavAgentParams>.offset(of: \CyNavAgentParams.struct_size), 0, "CyNavAgentParams.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyNavAgentParams>.offset(of: \CyNavAgentParams.world), 4, "CyNavAgentParams.world offset")
        XCTAssertEqual(MemoryLayout<CyNavAgentParams>.offset(of: \CyNavAgentParams.radius), 8, "CyNavAgentParams.radius offset")
        XCTAssertEqual(MemoryLayout<CyNavAgentParams>.offset(of: \CyNavAgentParams.height), 12, "CyNavAgentParams.height offset")
        XCTAssertEqual(MemoryLayout<CyNavAgentParams>.offset(of: \CyNavAgentParams.max_speed), 16, "CyNavAgentParams.max_speed offset")
        XCTAssertEqual(MemoryLayout<CyNavAgentParams>.offset(of: \CyNavAgentParams.max_acceleration), 20, "CyNavAgentParams.max_acceleration offset")
        XCTAssertEqual(MemoryLayout<CyNavAgentParams>.offset(of: \CyNavAgentParams.arrival_distance), 24, "CyNavAgentParams.arrival_distance offset")
        XCTAssertEqual(MemoryLayout<CyNavAgentParams>.offset(of: \CyNavAgentParams.priority), 28, "CyNavAgentParams.priority offset")
        XCTAssertEqual(MemoryLayout<CyNavAgentParams>.offset(of: \CyNavAgentParams.area_mask), 32, "CyNavAgentParams.area_mask offset")
        XCTAssertEqual(MemoryLayout<CyNavAgentParams>.offset(of: \CyNavAgentParams.capabilities), 40, "CyNavAgentParams.capabilities offset")
    }

    func testNavAgentStateLayout() {
        XCTAssertEqual(MemoryLayout<CyNavAgentState>.size, 56, "CyNavAgentState size")
        XCTAssertEqual(MemoryLayout<CyNavAgentState>.alignment, 4, "CyNavAgentState alignment")
        XCTAssertEqual(MemoryLayout<CyNavAgentState>.offset(of: \CyNavAgentState.struct_size), 0, "CyNavAgentState.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyNavAgentState>.offset(of: \CyNavAgentState.status), 4, "CyNavAgentState.status offset")
        XCTAssertEqual(MemoryLayout<CyNavAgentState>.offset(of: \CyNavAgentState.flags), 8, "CyNavAgentState.flags offset")
        XCTAssertEqual(MemoryLayout<CyNavAgentState>.offset(of: \CyNavAgentState.reserved), 12, "CyNavAgentState.reserved offset")
        XCTAssertEqual(MemoryLayout<CyNavAgentState>.offset(of: \CyNavAgentState.position), 16, "CyNavAgentState.position offset")
        XCTAssertEqual(MemoryLayout<CyNavAgentState>.offset(of: \CyNavAgentState.velocity), 28, "CyNavAgentState.velocity offset")
        XCTAssertEqual(MemoryLayout<CyNavAgentState>.offset(of: \CyNavAgentState.target), 40, "CyNavAgentState.target offset")
        XCTAssertEqual(MemoryLayout<CyNavAgentState>.offset(of: \CyNavAgentState.remaining_distance), 52, "CyNavAgentState.remaining_distance offset")
    }

    func testCombatSpecLayout() {
        XCTAssertEqual(MemoryLayout<CyCombatSpec>.size, 72, "CyCombatSpec size")
        XCTAssertEqual(MemoryLayout<CyCombatSpec>.alignment, 8, "CyCombatSpec alignment")
        XCTAssertEqual(MemoryLayout<CyCombatSpec>.offset(of: \CyCombatSpec.struct_size), 0, "CyCombatSpec.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyCombatSpec>.offset(of: \CyCombatSpec.flags), 4, "CyCombatSpec.flags offset")
        XCTAssertEqual(MemoryLayout<CyCombatSpec>.offset(of: \CyCombatSpec.side), 8, "CyCombatSpec.side offset")
        XCTAssertEqual(MemoryLayout<CyCombatSpec>.offset(of: \CyCombatSpec.health), 12, "CyCombatSpec.health offset")
        XCTAssertEqual(MemoryLayout<CyCombatSpec>.offset(of: \CyCombatSpec.armour), 16, "CyCombatSpec.armour offset")
        XCTAssertEqual(MemoryLayout<CyCombatSpec>.offset(of: \CyCombatSpec.damage), 20, "CyCombatSpec.damage offset")
        XCTAssertEqual(MemoryLayout<CyCombatSpec>.offset(of: \CyCombatSpec.cooldown), 24, "CyCombatSpec.cooldown offset")
        XCTAssertEqual(MemoryLayout<CyCombatSpec>.offset(of: \CyCombatSpec.range), 28, "CyCombatSpec.range offset")
        XCTAssertEqual(MemoryLayout<CyCombatSpec>.offset(of: \CyCombatSpec.sight), 32, "CyCombatSpec.sight offset")
        XCTAssertEqual(MemoryLayout<CyCombatSpec>.offset(of: \CyCombatSpec.half_extents), 36, "CyCombatSpec.half_extents offset")
        XCTAssertEqual(MemoryLayout<CyCombatSpec>.offset(of: \CyCombatSpec.reserved), 44, "CyCombatSpec.reserved offset")
        XCTAssertEqual(MemoryLayout<CyCombatSpec>.offset(of: \CyCombatSpec.height), 48, "CyCombatSpec.height offset")
        XCTAssertEqual(MemoryLayout<CyCombatSpec>.offset(of: \CyCombatSpec.projectile_speed), 52, "CyCombatSpec.projectile_speed offset")
        XCTAssertEqual(MemoryLayout<CyCombatSpec>.offset(of: \CyCombatSpec.projectile_arc), 56, "CyCombatSpec.projectile_arc offset")
        XCTAssertEqual(MemoryLayout<CyCombatSpec>.offset(of: \CyCombatSpec.projectile_rise), 60, "CyCombatSpec.projectile_rise offset")
        XCTAssertEqual(MemoryLayout<CyCombatSpec>.offset(of: \CyCombatSpec.projectile), 64, "CyCombatSpec.projectile offset")
    }

    func testCombatOrderLayout() {
        XCTAssertEqual(MemoryLayout<CyCombatOrder>.size, 32, "CyCombatOrder size")
        XCTAssertEqual(MemoryLayout<CyCombatOrder>.alignment, 8, "CyCombatOrder alignment")
        XCTAssertEqual(MemoryLayout<CyCombatOrder>.offset(of: \CyCombatOrder.struct_size), 0, "CyCombatOrder.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyCombatOrder>.offset(of: \CyCombatOrder.kind), 4, "CyCombatOrder.kind offset")
        XCTAssertEqual(MemoryLayout<CyCombatOrder>.offset(of: \CyCombatOrder.target), 8, "CyCombatOrder.target offset")
        XCTAssertEqual(MemoryLayout<CyCombatOrder>.offset(of: \CyCombatOrder.point), 16, "CyCombatOrder.point offset")
        XCTAssertEqual(MemoryLayout<CyCombatOrder>.offset(of: \CyCombatOrder.spacing), 28, "CyCombatOrder.spacing offset")
    }

    func testCombatStateLayout() {
        XCTAssertEqual(MemoryLayout<CyCombatState>.size, 40, "CyCombatState size")
        XCTAssertEqual(MemoryLayout<CyCombatState>.alignment, 8, "CyCombatState alignment")
        XCTAssertEqual(MemoryLayout<CyCombatState>.offset(of: \CyCombatState.struct_size), 0, "CyCombatState.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyCombatState>.offset(of: \CyCombatState.flags), 4, "CyCombatState.flags offset")
        XCTAssertEqual(MemoryLayout<CyCombatState>.offset(of: \CyCombatState.side), 8, "CyCombatState.side offset")
        XCTAssertEqual(MemoryLayout<CyCombatState>.offset(of: \CyCombatState.stance), 12, "CyCombatState.stance offset")
        XCTAssertEqual(MemoryLayout<CyCombatState>.offset(of: \CyCombatState.health), 16, "CyCombatState.health offset")
        XCTAssertEqual(MemoryLayout<CyCombatState>.offset(of: \CyCombatState.max_health), 20, "CyCombatState.max_health offset")
        XCTAssertEqual(MemoryLayout<CyCombatState>.offset(of: \CyCombatState.cooldown), 24, "CyCombatState.cooldown offset")
        XCTAssertEqual(MemoryLayout<CyCombatState>.offset(of: \CyCombatState.kills), 28, "CyCombatState.kills offset")
        XCTAssertEqual(MemoryLayout<CyCombatState>.offset(of: \CyCombatState.target), 32, "CyCombatState.target offset")
    }

    func testAudioPlayLayout() {
        XCTAssertEqual(MemoryLayout<CyAudioPlay>.size, 56, "CyAudioPlay size")
        XCTAssertEqual(MemoryLayout<CyAudioPlay>.alignment, 8, "CyAudioPlay alignment")
        XCTAssertEqual(MemoryLayout<CyAudioPlay>.offset(of: \CyAudioPlay.struct_size), 0, "CyAudioPlay.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyAudioPlay>.offset(of: \CyAudioPlay.flags), 4, "CyAudioPlay.flags offset")
        XCTAssertEqual(MemoryLayout<CyAudioPlay>.offset(of: \CyAudioPlay.cue), 8, "CyAudioPlay.cue offset")
        XCTAssertEqual(MemoryLayout<CyAudioPlay>.offset(of: \CyAudioPlay.attach_to), 16, "CyAudioPlay.attach_to offset")
        XCTAssertEqual(MemoryLayout<CyAudioPlay>.offset(of: \CyAudioPlay.bus), 24, "CyAudioPlay.bus offset")
        XCTAssertEqual(MemoryLayout<CyAudioPlay>.offset(of: \CyAudioPlay.position), 32, "CyAudioPlay.position offset")
        XCTAssertEqual(MemoryLayout<CyAudioPlay>.offset(of: \CyAudioPlay.volume), 44, "CyAudioPlay.volume offset")
        XCTAssertEqual(MemoryLayout<CyAudioPlay>.offset(of: \CyAudioPlay.pitch), 48, "CyAudioPlay.pitch offset")
        XCTAssertEqual(MemoryLayout<CyAudioPlay>.offset(of: \CyAudioPlay.fade_in_seconds), 52, "CyAudioPlay.fade_in_seconds offset")
    }

    func testSpawnParamsLayout() {
        XCTAssertEqual(MemoryLayout<CySpawnParams>.size, 56, "CySpawnParams size")
        XCTAssertEqual(MemoryLayout<CySpawnParams>.alignment, 8, "CySpawnParams alignment")
        XCTAssertEqual(MemoryLayout<CySpawnParams>.offset(of: \CySpawnParams.struct_size), 0, "CySpawnParams.struct_size offset")
        XCTAssertEqual(MemoryLayout<CySpawnParams>.offset(of: \CySpawnParams.flags), 4, "CySpawnParams.flags offset")
        XCTAssertEqual(MemoryLayout<CySpawnParams>.offset(of: \CySpawnParams.parent), 8, "CySpawnParams.parent offset")
        XCTAssertEqual(MemoryLayout<CySpawnParams>.offset(of: \CySpawnParams.pose), 16, "CySpawnParams.pose offset")
        XCTAssertEqual(MemoryLayout<CySpawnParams>.offset(of: \CySpawnParams.scale), 44, "CySpawnParams.scale offset")
    }

    func testSystemAccessLayout() {
        XCTAssertEqual(MemoryLayout<CySystemAccess>.size, 8, "CySystemAccess size")
        XCTAssertEqual(MemoryLayout<CySystemAccess>.alignment, 4, "CySystemAccess alignment")
        XCTAssertEqual(MemoryLayout<CySystemAccess>.offset(of: \CySystemAccess.component), 0, "CySystemAccess.component offset")
        XCTAssertEqual(MemoryLayout<CySystemAccess>.offset(of: \CySystemAccess.mode), 4, "CySystemAccess.mode offset")
    }

    func testSystemDescLayout() {
        XCTAssertEqual(MemoryLayout<CySystemDesc>.size, 48, "CySystemDesc size")
        XCTAssertEqual(MemoryLayout<CySystemDesc>.alignment, 8, "CySystemDesc alignment")
        XCTAssertEqual(MemoryLayout<CySystemDesc>.offset(of: \CySystemDesc.struct_size), 0, "CySystemDesc.struct_size offset")
        XCTAssertEqual(MemoryLayout<CySystemDesc>.offset(of: \CySystemDesc.stage), 4, "CySystemDesc.stage offset")
        XCTAssertEqual(MemoryLayout<CySystemDesc>.offset(of: \CySystemDesc.name), 8, "CySystemDesc.name offset")
        XCTAssertEqual(MemoryLayout<CySystemDesc>.offset(of: \CySystemDesc.access), 16, "CySystemDesc.access offset")
        XCTAssertEqual(MemoryLayout<CySystemDesc>.offset(of: \CySystemDesc.access_count), 24, "CySystemDesc.access_count offset")
        XCTAssertEqual(MemoryLayout<CySystemDesc>.offset(of: \CySystemDesc.reserved), 28, "CySystemDesc.reserved offset")
        XCTAssertEqual(MemoryLayout<CySystemDesc>.offset(of: \CySystemDesc.run), 32, "CySystemDesc.run offset")
        XCTAssertEqual(MemoryLayout<CySystemDesc>.offset(of: \CySystemDesc.user_data), 40, "CySystemDesc.user_data offset")
    }

    func testCharacterDescLayout() {
        XCTAssertEqual(MemoryLayout<CyCharacterDesc>.size, 76, "CyCharacterDesc size")
        XCTAssertEqual(MemoryLayout<CyCharacterDesc>.alignment, 4, "CyCharacterDesc alignment")
        XCTAssertEqual(MemoryLayout<CyCharacterDesc>.offset(of: \CyCharacterDesc.struct_size), 0, "CyCharacterDesc.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyCharacterDesc>.offset(of: \CyCharacterDesc.flags), 4, "CyCharacterDesc.flags offset")
        XCTAssertEqual(MemoryLayout<CyCharacterDesc>.offset(of: \CyCharacterDesc.radius), 8, "CyCharacterDesc.radius offset")
        XCTAssertEqual(MemoryLayout<CyCharacterDesc>.offset(of: \CyCharacterDesc.height), 12, "CyCharacterDesc.height offset")
        XCTAssertEqual(MemoryLayout<CyCharacterDesc>.offset(of: \CyCharacterDesc.max_slope_radians), 16, "CyCharacterDesc.max_slope_radians offset")
        XCTAssertEqual(MemoryLayout<CyCharacterDesc>.offset(of: \CyCharacterDesc.step_offset), 20, "CyCharacterDesc.step_offset offset")
        XCTAssertEqual(MemoryLayout<CyCharacterDesc>.offset(of: \CyCharacterDesc.skin_width), 24, "CyCharacterDesc.skin_width offset")
        XCTAssertEqual(MemoryLayout<CyCharacterDesc>.offset(of: \CyCharacterDesc.gravity_scale), 28, "CyCharacterDesc.gravity_scale offset")
        XCTAssertEqual(MemoryLayout<CyCharacterDesc>.offset(of: \CyCharacterDesc.mass), 32, "CyCharacterDesc.mass offset")
        XCTAssertEqual(MemoryLayout<CyCharacterDesc>.offset(of: \CyCharacterDesc.push_force), 36, "CyCharacterDesc.push_force offset")
        XCTAssertEqual(MemoryLayout<CyCharacterDesc>.offset(of: \CyCharacterDesc.layer), 40, "CyCharacterDesc.layer offset")
        XCTAssertEqual(MemoryLayout<CyCharacterDesc>.offset(of: \CyCharacterDesc.mask), 44, "CyCharacterDesc.mask offset")
        XCTAssertEqual(MemoryLayout<CyCharacterDesc>.offset(of: \CyCharacterDesc.start), 48, "CyCharacterDesc.start offset")
    }

    func testCharacterInputLayout() {
        XCTAssertEqual(MemoryLayout<CyCharacterInput>.size, 24, "CyCharacterInput size")
        XCTAssertEqual(MemoryLayout<CyCharacterInput>.alignment, 4, "CyCharacterInput alignment")
        XCTAssertEqual(MemoryLayout<CyCharacterInput>.offset(of: \CyCharacterInput.struct_size), 0, "CyCharacterInput.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyCharacterInput>.offset(of: \CyCharacterInput.flags), 4, "CyCharacterInput.flags offset")
        XCTAssertEqual(MemoryLayout<CyCharacterInput>.offset(of: \CyCharacterInput.desired_velocity), 8, "CyCharacterInput.desired_velocity offset")
        XCTAssertEqual(MemoryLayout<CyCharacterInput>.offset(of: \CyCharacterInput.jump_speed), 20, "CyCharacterInput.jump_speed offset")
    }

    func testCharacterStateLayout() {
        XCTAssertEqual(MemoryLayout<CyCharacterState>.size, 72, "CyCharacterState size")
        XCTAssertEqual(MemoryLayout<CyCharacterState>.alignment, 8, "CyCharacterState alignment")
        XCTAssertEqual(MemoryLayout<CyCharacterState>.offset(of: \CyCharacterState.struct_size), 0, "CyCharacterState.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyCharacterState>.offset(of: \CyCharacterState.ground), 4, "CyCharacterState.ground offset")
        XCTAssertEqual(MemoryLayout<CyCharacterState>.offset(of: \CyCharacterState.flags), 8, "CyCharacterState.flags offset")
        XCTAssertEqual(MemoryLayout<CyCharacterState>.offset(of: \CyCharacterState.reserved), 12, "CyCharacterState.reserved offset")
        XCTAssertEqual(MemoryLayout<CyCharacterState>.offset(of: \CyCharacterState.ground_entity), 16, "CyCharacterState.ground_entity offset")
        XCTAssertEqual(MemoryLayout<CyCharacterState>.offset(of: \CyCharacterState.position), 24, "CyCharacterState.position offset")
        XCTAssertEqual(MemoryLayout<CyCharacterState>.offset(of: \CyCharacterState.velocity), 36, "CyCharacterState.velocity offset")
        XCTAssertEqual(MemoryLayout<CyCharacterState>.offset(of: \CyCharacterState.ground_normal), 48, "CyCharacterState.ground_normal offset")
        XCTAssertEqual(MemoryLayout<CyCharacterState>.offset(of: \CyCharacterState.platform_velocity), 60, "CyCharacterState.platform_velocity offset")
    }

    func testUiElementDescLayout() {
        XCTAssertEqual(MemoryLayout<CyUiElementDesc>.size, 24, "CyUiElementDesc size")
        XCTAssertEqual(MemoryLayout<CyUiElementDesc>.alignment, 8, "CyUiElementDesc alignment")
        XCTAssertEqual(MemoryLayout<CyUiElementDesc>.offset(of: \CyUiElementDesc.struct_size), 0, "CyUiElementDesc.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyUiElementDesc>.offset(of: \CyUiElementDesc.kind), 4, "CyUiElementDesc.kind offset")
        XCTAssertEqual(MemoryLayout<CyUiElementDesc>.offset(of: \CyUiElementDesc.name), 8, "CyUiElementDesc.name offset")
        XCTAssertEqual(MemoryLayout<CyUiElementDesc>.offset(of: \CyUiElementDesc.owner), 16, "CyUiElementDesc.owner offset")
    }

    func testUiLayoutLayout() {
        XCTAssertEqual(MemoryLayout<CyUiLayout>.size, 144, "CyUiLayout size")
        XCTAssertEqual(MemoryLayout<CyUiLayout>.alignment, 4, "CyUiLayout alignment")
        XCTAssertEqual(MemoryLayout<CyUiLayout>.offset(of: \CyUiLayout.struct_size), 0, "CyUiLayout.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyUiLayout>.offset(of: \CyUiLayout.model), 4, "CyUiLayout.model offset")
        XCTAssertEqual(MemoryLayout<CyUiLayout>.offset(of: \CyUiLayout.direction), 8, "CyUiLayout.direction offset")
        XCTAssertEqual(MemoryLayout<CyUiLayout>.offset(of: \CyUiLayout.justify), 12, "CyUiLayout.justify offset")
        XCTAssertEqual(MemoryLayout<CyUiLayout>.offset(of: \CyUiLayout.align), 16, "CyUiLayout.align offset")
        XCTAssertEqual(MemoryLayout<CyUiLayout>.offset(of: \CyUiLayout.self_align), 20, "CyUiLayout.self_align offset")
        XCTAssertEqual(MemoryLayout<CyUiLayout>.offset(of: \CyUiLayout.flags), 24, "CyUiLayout.flags offset")
        XCTAssertEqual(MemoryLayout<CyUiLayout>.offset(of: \CyUiLayout.gap), 28, "CyUiLayout.gap offset")
        XCTAssertEqual(MemoryLayout<CyUiLayout>.offset(of: \CyUiLayout.preferred), 32, "CyUiLayout.preferred offset")
        XCTAssertEqual(MemoryLayout<CyUiLayout>.offset(of: \CyUiLayout.minimum), 40, "CyUiLayout.minimum offset")
        XCTAssertEqual(MemoryLayout<CyUiLayout>.offset(of: \CyUiLayout.maximum), 48, "CyUiLayout.maximum offset")
        XCTAssertEqual(MemoryLayout<CyUiLayout>.offset(of: \CyUiLayout.margin), 56, "CyUiLayout.margin offset")
        XCTAssertEqual(MemoryLayout<CyUiLayout>.offset(of: \CyUiLayout.padding), 72, "CyUiLayout.padding offset")
        XCTAssertEqual(MemoryLayout<CyUiLayout>.offset(of: \CyUiLayout.flex_grow), 88, "CyUiLayout.flex_grow offset")
        XCTAssertEqual(MemoryLayout<CyUiLayout>.offset(of: \CyUiLayout.flex_shrink), 92, "CyUiLayout.flex_shrink offset")
        XCTAssertEqual(MemoryLayout<CyUiLayout>.offset(of: \CyUiLayout.aspect_ratio), 96, "CyUiLayout.aspect_ratio offset")
        XCTAssertEqual(MemoryLayout<CyUiLayout>.offset(of: \CyUiLayout.anchor_min), 100, "CyUiLayout.anchor_min offset")
        XCTAssertEqual(MemoryLayout<CyUiLayout>.offset(of: \CyUiLayout.anchor_max), 108, "CyUiLayout.anchor_max offset")
        XCTAssertEqual(MemoryLayout<CyUiLayout>.offset(of: \CyUiLayout.offset_min), 116, "CyUiLayout.offset_min offset")
        XCTAssertEqual(MemoryLayout<CyUiLayout>.offset(of: \CyUiLayout.offset_max), 124, "CyUiLayout.offset_max offset")
        XCTAssertEqual(MemoryLayout<CyUiLayout>.offset(of: \CyUiLayout.grid_column), 132, "CyUiLayout.grid_column offset")
        XCTAssertEqual(MemoryLayout<CyUiLayout>.offset(of: \CyUiLayout.grid_row), 134, "CyUiLayout.grid_row offset")
        XCTAssertEqual(MemoryLayout<CyUiLayout>.offset(of: \CyUiLayout.grid_column_span), 136, "CyUiLayout.grid_column_span offset")
        XCTAssertEqual(MemoryLayout<CyUiLayout>.offset(of: \CyUiLayout.grid_row_span), 138, "CyUiLayout.grid_row_span offset")
        XCTAssertEqual(MemoryLayout<CyUiLayout>.offset(of: \CyUiLayout.grid_columns), 140, "CyUiLayout.grid_columns offset")
        XCTAssertEqual(MemoryLayout<CyUiLayout>.offset(of: \CyUiLayout.reserved), 142, "CyUiLayout.reserved offset")
    }

    func testUiStyleLayout() {
        XCTAssertEqual(MemoryLayout<CyUiStyle>.size, 32, "CyUiStyle size")
        XCTAssertEqual(MemoryLayout<CyUiStyle>.alignment, 4, "CyUiStyle alignment")
        XCTAssertEqual(MemoryLayout<CyUiStyle>.offset(of: \CyUiStyle.struct_size), 0, "CyUiStyle.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyUiStyle>.offset(of: \CyUiStyle.flags), 4, "CyUiStyle.flags offset")
        XCTAssertEqual(MemoryLayout<CyUiStyle>.offset(of: \CyUiStyle.background), 8, "CyUiStyle.background offset")
        XCTAssertEqual(MemoryLayout<CyUiStyle>.offset(of: \CyUiStyle.border_colour), 12, "CyUiStyle.border_colour offset")
        XCTAssertEqual(MemoryLayout<CyUiStyle>.offset(of: \CyUiStyle.accent), 16, "CyUiStyle.accent offset")
        XCTAssertEqual(MemoryLayout<CyUiStyle>.offset(of: \CyUiStyle.border_width), 20, "CyUiStyle.border_width offset")
        XCTAssertEqual(MemoryLayout<CyUiStyle>.offset(of: \CyUiStyle.corner_radius), 24, "CyUiStyle.corner_radius offset")
        XCTAssertEqual(MemoryLayout<CyUiStyle>.offset(of: \CyUiStyle.reserved), 28, "CyUiStyle.reserved offset")
    }

    func testAnimatorDescLayout() {
        XCTAssertEqual(MemoryLayout<CyAnimatorDesc>.size, 32, "CyAnimatorDesc size")
        XCTAssertEqual(MemoryLayout<CyAnimatorDesc>.alignment, 8, "CyAnimatorDesc alignment")
        XCTAssertEqual(MemoryLayout<CyAnimatorDesc>.offset(of: \CyAnimatorDesc.struct_size), 0, "CyAnimatorDesc.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyAnimatorDesc>.offset(of: \CyAnimatorDesc.flags), 4, "CyAnimatorDesc.flags offset")
        XCTAssertEqual(MemoryLayout<CyAnimatorDesc>.offset(of: \CyAnimatorDesc.rig), 8, "CyAnimatorDesc.rig offset")
        XCTAssertEqual(MemoryLayout<CyAnimatorDesc>.offset(of: \CyAnimatorDesc.tier), 16, "CyAnimatorDesc.tier offset")
        XCTAssertEqual(MemoryLayout<CyAnimatorDesc>.offset(of: \CyAnimatorDesc.root_motion), 20, "CyAnimatorDesc.root_motion offset")
        XCTAssertEqual(MemoryLayout<CyAnimatorDesc>.offset(of: \CyAnimatorDesc.play_rate), 24, "CyAnimatorDesc.play_rate offset")
        XCTAssertEqual(MemoryLayout<CyAnimatorDesc>.offset(of: \CyAnimatorDesc.reserved), 28, "CyAnimatorDesc.reserved offset")
    }

    func testAnimatorStateLayout() {
        XCTAssertEqual(MemoryLayout<CyAnimatorState>.size, 32, "CyAnimatorState size")
        XCTAssertEqual(MemoryLayout<CyAnimatorState>.alignment, 8, "CyAnimatorState alignment")
        XCTAssertEqual(MemoryLayout<CyAnimatorState>.offset(of: \CyAnimatorState.struct_size), 0, "CyAnimatorState.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyAnimatorState>.offset(of: \CyAnimatorState.flags), 4, "CyAnimatorState.flags offset")
        XCTAssertEqual(MemoryLayout<CyAnimatorState>.offset(of: \CyAnimatorState.state), 8, "CyAnimatorState.state offset")
        XCTAssertEqual(MemoryLayout<CyAnimatorState>.offset(of: \CyAnimatorState.target), 16, "CyAnimatorState.target offset")
        XCTAssertEqual(MemoryLayout<CyAnimatorState>.offset(of: \CyAnimatorState.blend_weight), 24, "CyAnimatorState.blend_weight offset")
        XCTAssertEqual(MemoryLayout<CyAnimatorState>.offset(of: \CyAnimatorState.state_time), 28, "CyAnimatorState.state_time offset")
    }

    func testAnimationEventLayout() {
        XCTAssertEqual(MemoryLayout<CyAnimationEvent>.size, 24, "CyAnimationEvent size")
        XCTAssertEqual(MemoryLayout<CyAnimationEvent>.alignment, 8, "CyAnimationEvent alignment")
        XCTAssertEqual(MemoryLayout<CyAnimationEvent>.offset(of: \CyAnimationEvent.entity), 0, "CyAnimationEvent.entity offset")
        XCTAssertEqual(MemoryLayout<CyAnimationEvent>.offset(of: \CyAnimationEvent.name), 8, "CyAnimationEvent.name offset")
        XCTAssertEqual(MemoryLayout<CyAnimationEvent>.offset(of: \CyAnimationEvent.normalised_time), 16, "CyAnimationEvent.normalised_time offset")
        XCTAssertEqual(MemoryLayout<CyAnimationEvent>.offset(of: \CyAnimationEvent.parameter), 20, "CyAnimationEvent.parameter offset")
    }

    func testRootMotionLayout() {
        XCTAssertEqual(MemoryLayout<CyRootMotion>.size, 52, "CyRootMotion size")
        XCTAssertEqual(MemoryLayout<CyRootMotion>.alignment, 4, "CyRootMotion alignment")
        XCTAssertEqual(MemoryLayout<CyRootMotion>.offset(of: \CyRootMotion.struct_size), 0, "CyRootMotion.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyRootMotion>.offset(of: \CyRootMotion.contacts), 4, "CyRootMotion.contacts offset")
        XCTAssertEqual(MemoryLayout<CyRootMotion>.offset(of: \CyRootMotion.translation), 8, "CyRootMotion.translation offset")
        XCTAssertEqual(MemoryLayout<CyRootMotion>.offset(of: \CyRootMotion.rotation), 20, "CyRootMotion.rotation offset")
        XCTAssertEqual(MemoryLayout<CyRootMotion>.offset(of: \CyRootMotion.distance), 36, "CyRootMotion.distance offset")
        XCTAssertEqual(MemoryLayout<CyRootMotion>.offset(of: \CyRootMotion.travelled), 40, "CyRootMotion.travelled offset")
    }

    func testFixedVec2Layout() {
        XCTAssertEqual(MemoryLayout<CyFixedVec2>.size, 16, "CyFixedVec2 size")
        XCTAssertEqual(MemoryLayout<CyFixedVec2>.alignment, 8, "CyFixedVec2 alignment")
        XCTAssertEqual(MemoryLayout<CyFixedVec2>.offset(of: \CyFixedVec2.x), 0, "CyFixedVec2.x offset")
        XCTAssertEqual(MemoryLayout<CyFixedVec2>.offset(of: \CyFixedVec2.y), 8, "CyFixedVec2.y offset")
    }

    func testFixedVec3Layout() {
        XCTAssertEqual(MemoryLayout<CyFixedVec3>.size, 24, "CyFixedVec3 size")
        XCTAssertEqual(MemoryLayout<CyFixedVec3>.alignment, 8, "CyFixedVec3 alignment")
        XCTAssertEqual(MemoryLayout<CyFixedVec3>.offset(of: \CyFixedVec3.x), 0, "CyFixedVec3.x offset")
        XCTAssertEqual(MemoryLayout<CyFixedVec3>.offset(of: \CyFixedVec3.y), 8, "CyFixedVec3.y offset")
        XCTAssertEqual(MemoryLayout<CyFixedVec3>.offset(of: \CyFixedVec3.z), 16, "CyFixedVec3.z offset")
    }

    func testFixedQuatLayout() {
        XCTAssertEqual(MemoryLayout<CyFixedQuat>.size, 32, "CyFixedQuat size")
        XCTAssertEqual(MemoryLayout<CyFixedQuat>.alignment, 8, "CyFixedQuat alignment")
        XCTAssertEqual(MemoryLayout<CyFixedQuat>.offset(of: \CyFixedQuat.x), 0, "CyFixedQuat.x offset")
        XCTAssertEqual(MemoryLayout<CyFixedQuat>.offset(of: \CyFixedQuat.y), 8, "CyFixedQuat.y offset")
        XCTAssertEqual(MemoryLayout<CyFixedQuat>.offset(of: \CyFixedQuat.z), 16, "CyFixedQuat.z offset")
        XCTAssertEqual(MemoryLayout<CyFixedQuat>.offset(of: \CyFixedQuat.w), 24, "CyFixedQuat.w offset")
    }

    func testLockstepUnitDescLayout() {
        XCTAssertEqual(MemoryLayout<CyLockstepUnitDesc>.size, 48, "CyLockstepUnitDesc size")
        XCTAssertEqual(MemoryLayout<CyLockstepUnitDesc>.alignment, 8, "CyLockstepUnitDesc alignment")
        XCTAssertEqual(MemoryLayout<CyLockstepUnitDesc>.offset(of: \CyLockstepUnitDesc.struct_size), 0, "CyLockstepUnitDesc.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyLockstepUnitDesc>.offset(of: \CyLockstepUnitDesc.group), 4, "CyLockstepUnitDesc.group offset")
        XCTAssertEqual(MemoryLayout<CyLockstepUnitDesc>.offset(of: \CyLockstepUnitDesc.entity), 8, "CyLockstepUnitDesc.entity offset")
        XCTAssertEqual(MemoryLayout<CyLockstepUnitDesc>.offset(of: \CyLockstepUnitDesc.position), 16, "CyLockstepUnitDesc.position offset")
        XCTAssertEqual(MemoryLayout<CyLockstepUnitDesc>.offset(of: \CyLockstepUnitDesc.radius), 32, "CyLockstepUnitDesc.radius offset")
        XCTAssertEqual(MemoryLayout<CyLockstepUnitDesc>.offset(of: \CyLockstepUnitDesc.max_speed), 40, "CyLockstepUnitDesc.max_speed offset")
    }

    func testLockstepOrderLayout() {
        XCTAssertEqual(MemoryLayout<CyLockstepOrder>.size, 32, "CyLockstepOrder size")
        XCTAssertEqual(MemoryLayout<CyLockstepOrder>.alignment, 8, "CyLockstepOrder alignment")
        XCTAssertEqual(MemoryLayout<CyLockstepOrder>.offset(of: \CyLockstepOrder.struct_size), 0, "CyLockstepOrder.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyLockstepOrder>.offset(of: \CyLockstepOrder.kind), 4, "CyLockstepOrder.kind offset")
        XCTAssertEqual(MemoryLayout<CyLockstepOrder>.offset(of: \CyLockstepOrder.group), 8, "CyLockstepOrder.group offset")
        XCTAssertEqual(MemoryLayout<CyLockstepOrder>.offset(of: \CyLockstepOrder.reserved), 12, "CyLockstepOrder.reserved offset")
        XCTAssertEqual(MemoryLayout<CyLockstepOrder>.offset(of: \CyLockstepOrder.target), 16, "CyLockstepOrder.target offset")
    }

    func testLockstepUnitLayout() {
        XCTAssertEqual(MemoryLayout<CyLockstepUnit>.size, 64, "CyLockstepUnit size")
        XCTAssertEqual(MemoryLayout<CyLockstepUnit>.alignment, 8, "CyLockstepUnit alignment")
        XCTAssertEqual(MemoryLayout<CyLockstepUnit>.offset(of: \CyLockstepUnit.struct_size), 0, "CyLockstepUnit.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyLockstepUnit>.offset(of: \CyLockstepUnit.group), 4, "CyLockstepUnit.group offset")
        XCTAssertEqual(MemoryLayout<CyLockstepUnit>.offset(of: \CyLockstepUnit.entity), 8, "CyLockstepUnit.entity offset")
        XCTAssertEqual(MemoryLayout<CyLockstepUnit>.offset(of: \CyLockstepUnit.position), 16, "CyLockstepUnit.position offset")
        XCTAssertEqual(MemoryLayout<CyLockstepUnit>.offset(of: \CyLockstepUnit.velocity), 32, "CyLockstepUnit.velocity offset")
        XCTAssertEqual(MemoryLayout<CyLockstepUnit>.offset(of: \CyLockstepUnit.height), 48, "CyLockstepUnit.height offset")
        XCTAssertEqual(MemoryLayout<CyLockstepUnit>.offset(of: \CyLockstepUnit.heading), 56, "CyLockstepUnit.heading offset")
        XCTAssertEqual(MemoryLayout<CyLockstepUnit>.offset(of: \CyLockstepUnit.flags), 60, "CyLockstepUnit.flags offset")
    }

    func testLockstepStatusLayout() {
        XCTAssertEqual(MemoryLayout<CyLockstepStatus>.size, 48, "CyLockstepStatus size")
        XCTAssertEqual(MemoryLayout<CyLockstepStatus>.alignment, 8, "CyLockstepStatus alignment")
        XCTAssertEqual(MemoryLayout<CyLockstepStatus>.offset(of: \CyLockstepStatus.struct_size), 0, "CyLockstepStatus.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyLockstepStatus>.offset(of: \CyLockstepStatus.units), 4, "CyLockstepStatus.units offset")
        XCTAssertEqual(MemoryLayout<CyLockstepStatus>.offset(of: \CyLockstepStatus.tick), 8, "CyLockstepStatus.tick offset")
        XCTAssertEqual(MemoryLayout<CyLockstepStatus>.offset(of: \CyLockstepStatus.commands), 16, "CyLockstepStatus.commands offset")
        XCTAssertEqual(MemoryLayout<CyLockstepStatus>.offset(of: \CyLockstepStatus.state_hash), 24, "CyLockstepStatus.state_hash offset")
        XCTAssertEqual(MemoryLayout<CyLockstepStatus>.offset(of: \CyLockstepStatus.digest), 32, "CyLockstepStatus.digest offset")
        XCTAssertEqual(MemoryLayout<CyLockstepStatus>.offset(of: \CyLockstepStatus.kernel_version), 40, "CyLockstepStatus.kernel_version offset")
        XCTAssertEqual(MemoryLayout<CyLockstepStatus>.offset(of: \CyLockstepStatus.disagreements), 44, "CyLockstepStatus.disagreements offset")
    }

    func testGiSettingsLayout() {
        XCTAssertEqual(MemoryLayout<CyGiSettings>.size, 24, "CyGiSettings size")
        XCTAssertEqual(MemoryLayout<CyGiSettings>.alignment, 4, "CyGiSettings alignment")
        XCTAssertEqual(MemoryLayout<CyGiSettings>.offset(of: \CyGiSettings.struct_size), 0, "CyGiSettings.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyGiSettings>.offset(of: \CyGiSettings.mode), 4, "CyGiSettings.mode offset")
        XCTAssertEqual(MemoryLayout<CyGiSettings>.offset(of: \CyGiSettings.quality), 8, "CyGiSettings.quality offset")
        XCTAssertEqual(MemoryLayout<CyGiSettings>.offset(of: \CyGiSettings.tier), 12, "CyGiSettings.tier offset")
        XCTAssertEqual(MemoryLayout<CyGiSettings>.offset(of: \CyGiSettings.flags), 16, "CyGiSettings.flags offset")
        XCTAssertEqual(MemoryLayout<CyGiSettings>.offset(of: \CyGiSettings.budget_ms), 20, "CyGiSettings.budget_ms offset")
    }

    func testGiVolumeDescLayout() {
        XCTAssertEqual(MemoryLayout<CyGiVolumeDesc>.size, 72, "CyGiVolumeDesc size")
        XCTAssertEqual(MemoryLayout<CyGiVolumeDesc>.alignment, 4, "CyGiVolumeDesc alignment")
        XCTAssertEqual(MemoryLayout<CyGiVolumeDesc>.offset(of: \CyGiVolumeDesc.struct_size), 0, "CyGiVolumeDesc.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyGiVolumeDesc>.offset(of: \CyGiVolumeDesc.sets), 4, "CyGiVolumeDesc.sets offset")
        XCTAssertEqual(MemoryLayout<CyGiVolumeDesc>.offset(of: \CyGiVolumeDesc.bounds_min), 8, "CyGiVolumeDesc.bounds_min offset")
        XCTAssertEqual(MemoryLayout<CyGiVolumeDesc>.offset(of: \CyGiVolumeDesc.bounds_max), 20, "CyGiVolumeDesc.bounds_max offset")
        XCTAssertEqual(MemoryLayout<CyGiVolumeDesc>.offset(of: \CyGiVolumeDesc.priority), 32, "CyGiVolumeDesc.priority offset")
        XCTAssertEqual(MemoryLayout<CyGiVolumeDesc>.offset(of: \CyGiVolumeDesc.blend_distance), 36, "CyGiVolumeDesc.blend_distance offset")
        XCTAssertEqual(MemoryLayout<CyGiVolumeDesc>.offset(of: \CyGiVolumeDesc.weight), 40, "CyGiVolumeDesc.weight offset")
        XCTAssertEqual(MemoryLayout<CyGiVolumeDesc>.offset(of: \CyGiVolumeDesc.quality), 44, "CyGiVolumeDesc.quality offset")
        XCTAssertEqual(MemoryLayout<CyGiVolumeDesc>.offset(of: \CyGiVolumeDesc.probe_density), 48, "CyGiVolumeDesc.probe_density offset")
        XCTAssertEqual(MemoryLayout<CyGiVolumeDesc>.offset(of: \CyGiVolumeDesc.update_rate), 52, "CyGiVolumeDesc.update_rate offset")
        XCTAssertEqual(MemoryLayout<CyGiVolumeDesc>.offset(of: \CyGiVolumeDesc.diffuse_intensity), 56, "CyGiVolumeDesc.diffuse_intensity offset")
        XCTAssertEqual(MemoryLayout<CyGiVolumeDesc>.offset(of: \CyGiVolumeDesc.specular_intensity), 60, "CyGiVolumeDesc.specular_intensity offset")
        XCTAssertEqual(MemoryLayout<CyGiVolumeDesc>.offset(of: \CyGiVolumeDesc.tier), 64, "CyGiVolumeDesc.tier offset")
        XCTAssertEqual(MemoryLayout<CyGiVolumeDesc>.offset(of: \CyGiVolumeDesc.far_field_metres), 68, "CyGiVolumeDesc.far_field_metres offset")
    }

    func testGiIrradianceLayout() {
        XCTAssertEqual(MemoryLayout<CyGiIrradiance>.size, 32, "CyGiIrradiance size")
        XCTAssertEqual(MemoryLayout<CyGiIrradiance>.alignment, 4, "CyGiIrradiance alignment")
        XCTAssertEqual(MemoryLayout<CyGiIrradiance>.offset(of: \CyGiIrradiance.struct_size), 0, "CyGiIrradiance.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyGiIrradiance>.offset(of: \CyGiIrradiance.flags), 4, "CyGiIrradiance.flags offset")
        XCTAssertEqual(MemoryLayout<CyGiIrradiance>.offset(of: \CyGiIrradiance.radiance), 8, "CyGiIrradiance.radiance offset")
        XCTAssertEqual(MemoryLayout<CyGiIrradiance>.offset(of: \CyGiIrradiance.luminance), 20, "CyGiIrradiance.luminance offset")
        XCTAssertEqual(MemoryLayout<CyGiIrradiance>.offset(of: \CyGiIrradiance.confidence), 24, "CyGiIrradiance.confidence offset")
        XCTAssertEqual(MemoryLayout<CyGiIrradiance>.offset(of: \CyGiIrradiance.source), 28, "CyGiIrradiance.source offset")
    }

    func testGiStatusLayout() {
        XCTAssertEqual(MemoryLayout<CyGiStatus>.size, 48, "CyGiStatus size")
        XCTAssertEqual(MemoryLayout<CyGiStatus>.alignment, 8, "CyGiStatus alignment")
        XCTAssertEqual(MemoryLayout<CyGiStatus>.offset(of: \CyGiStatus.struct_size), 0, "CyGiStatus.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyGiStatus>.offset(of: \CyGiStatus.world_tier), 4, "CyGiStatus.world_tier offset")
        XCTAssertEqual(MemoryLayout<CyGiStatus>.offset(of: \CyGiStatus.convergence), 8, "CyGiStatus.convergence offset")
        XCTAssertEqual(MemoryLayout<CyGiStatus>.offset(of: \CyGiStatus.measured_ms), 12, "CyGiStatus.measured_ms offset")
        XCTAssertEqual(MemoryLayout<CyGiStatus>.offset(of: \CyGiStatus.allocation_ms), 16, "CyGiStatus.allocation_ms offset")
        XCTAssertEqual(MemoryLayout<CyGiStatus>.offset(of: \CyGiStatus.volumes), 20, "CyGiStatus.volumes offset")
        XCTAssertEqual(MemoryLayout<CyGiStatus>.offset(of: \CyGiStatus.objects), 24, "CyGiStatus.objects offset")
        XCTAssertEqual(MemoryLayout<CyGiStatus>.offset(of: \CyGiStatus.promoted_lights), 28, "CyGiStatus.promoted_lights offset")
        XCTAssertEqual(MemoryLayout<CyGiStatus>.offset(of: \CyGiStatus.emitters), 32, "CyGiStatus.emitters offset")
        XCTAssertEqual(MemoryLayout<CyGiStatus>.offset(of: \CyGiStatus.disabled_emitters), 36, "CyGiStatus.disabled_emitters offset")
        XCTAssertEqual(MemoryLayout<CyGiStatus>.offset(of: \CyGiStatus.frame), 40, "CyGiStatus.frame offset")
    }

    func testFogVisionLayout() {
        XCTAssertEqual(MemoryLayout<CyFogVision>.size, 24, "CyFogVision size")
        XCTAssertEqual(MemoryLayout<CyFogVision>.alignment, 8, "CyFogVision alignment")
        XCTAssertEqual(MemoryLayout<CyFogVision>.offset(of: \CyFogVision.struct_size), 0, "CyFogVision.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyFogVision>.offset(of: \CyFogVision.team), 4, "CyFogVision.team offset")
        XCTAssertEqual(MemoryLayout<CyFogVision>.offset(of: \CyFogVision.reveal_radius), 8, "CyFogVision.reveal_radius offset")
        XCTAssertEqual(MemoryLayout<CyFogVision>.offset(of: \CyFogVision.flags), 16, "CyFogVision.flags offset")
        XCTAssertEqual(MemoryLayout<CyFogVision>.offset(of: \CyFogVision.reserved), 20, "CyFogVision.reserved offset")
    }

    func testFogStatusLayout() {
        XCTAssertEqual(MemoryLayout<CyFogStatus>.size, 40, "CyFogStatus size")
        XCTAssertEqual(MemoryLayout<CyFogStatus>.alignment, 8, "CyFogStatus alignment")
        XCTAssertEqual(MemoryLayout<CyFogStatus>.offset(of: \CyFogStatus.struct_size), 0, "CyFogStatus.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyFogStatus>.offset(of: \CyFogStatus.width), 4, "CyFogStatus.width offset")
        XCTAssertEqual(MemoryLayout<CyFogStatus>.offset(of: \CyFogStatus.height), 8, "CyFogStatus.height offset")
        XCTAssertEqual(MemoryLayout<CyFogStatus>.offset(of: \CyFogStatus.units), 12, "CyFogStatus.units offset")
        XCTAssertEqual(MemoryLayout<CyFogStatus>.offset(of: \CyFogStatus.tick), 16, "CyFogStatus.tick offset")
        XCTAssertEqual(MemoryLayout<CyFogStatus>.offset(of: \CyFogStatus.visible_cells), 24, "CyFogStatus.visible_cells offset")
        XCTAssertEqual(MemoryLayout<CyFogStatus>.offset(of: \CyFogStatus.ghosts), 28, "CyFogStatus.ghosts offset")
        XCTAssertEqual(MemoryLayout<CyFogStatus>.offset(of: \CyFogStatus.digest), 32, "CyFogStatus.digest offset")
    }

    func testLightDescLayout() {
        XCTAssertEqual(MemoryLayout<CyLightDesc>.size, 96, "CyLightDesc size")
        XCTAssertEqual(MemoryLayout<CyLightDesc>.alignment, 4, "CyLightDesc alignment")
        XCTAssertEqual(MemoryLayout<CyLightDesc>.offset(of: \CyLightDesc.struct_size), 0, "CyLightDesc.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyLightDesc>.offset(of: \CyLightDesc.kind), 4, "CyLightDesc.kind offset")
        XCTAssertEqual(MemoryLayout<CyLightDesc>.offset(of: \CyLightDesc.pose), 8, "CyLightDesc.pose offset")
        XCTAssertEqual(MemoryLayout<CyLightDesc>.offset(of: \CyLightDesc.color), 36, "CyLightDesc.color offset")
        XCTAssertEqual(MemoryLayout<CyLightDesc>.offset(of: \CyLightDesc.intensity), 48, "CyLightDesc.intensity offset")
        XCTAssertEqual(MemoryLayout<CyLightDesc>.offset(of: \CyLightDesc.range), 52, "CyLightDesc.range offset")
        XCTAssertEqual(MemoryLayout<CyLightDesc>.offset(of: \CyLightDesc.inner_cone), 56, "CyLightDesc.inner_cone offset")
        XCTAssertEqual(MemoryLayout<CyLightDesc>.offset(of: \CyLightDesc.outer_cone), 60, "CyLightDesc.outer_cone offset")
        XCTAssertEqual(MemoryLayout<CyLightDesc>.offset(of: \CyLightDesc.size), 64, "CyLightDesc.size offset")
        XCTAssertEqual(MemoryLayout<CyLightDesc>.offset(of: \CyLightDesc.lifetime), 72, "CyLightDesc.lifetime offset")
        XCTAssertEqual(MemoryLayout<CyLightDesc>.offset(of: \CyLightDesc.fade), 76, "CyLightDesc.fade offset")
        XCTAssertEqual(MemoryLayout<CyLightDesc>.offset(of: \CyLightDesc.flags), 80, "CyLightDesc.flags offset")
        XCTAssertEqual(MemoryLayout<CyLightDesc>.offset(of: \CyLightDesc.layer_mask), 84, "CyLightDesc.layer_mask offset")
        XCTAssertEqual(MemoryLayout<CyLightDesc>.offset(of: \CyLightDesc.reserved), 88, "CyLightDesc.reserved offset")
    }

    func testLightStatusLayout() {
        XCTAssertEqual(MemoryLayout<CyLightStatus>.size, 40, "CyLightStatus size")
        XCTAssertEqual(MemoryLayout<CyLightStatus>.alignment, 8, "CyLightStatus alignment")
        XCTAssertEqual(MemoryLayout<CyLightStatus>.offset(of: \CyLightStatus.struct_size), 0, "CyLightStatus.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyLightStatus>.offset(of: \CyLightStatus.live), 4, "CyLightStatus.live offset")
        XCTAssertEqual(MemoryLayout<CyLightStatus>.offset(of: \CyLightStatus.capacity), 8, "CyLightStatus.capacity offset")
        XCTAssertEqual(MemoryLayout<CyLightStatus>.offset(of: \CyLightStatus.reserved), 12, "CyLightStatus.reserved offset")
        XCTAssertEqual(MemoryLayout<CyLightStatus>.offset(of: \CyLightStatus.spawned), 16, "CyLightStatus.spawned offset")
        XCTAssertEqual(MemoryLayout<CyLightStatus>.offset(of: \CyLightStatus.expired), 24, "CyLightStatus.expired offset")
        XCTAssertEqual(MemoryLayout<CyLightStatus>.offset(of: \CyLightStatus.refused), 32, "CyLightStatus.refused offset")
    }

    func testUiWidgetDescLayout() {
        XCTAssertEqual(MemoryLayout<CyUiWidgetDesc>.size, 96, "CyUiWidgetDesc size")
        XCTAssertEqual(MemoryLayout<CyUiWidgetDesc>.alignment, 8, "CyUiWidgetDesc alignment")
        XCTAssertEqual(MemoryLayout<CyUiWidgetDesc>.offset(of: \CyUiWidgetDesc.struct_size), 0, "CyUiWidgetDesc.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyUiWidgetDesc>.offset(of: \CyUiWidgetDesc.kind), 4, "CyUiWidgetDesc.kind offset")
        XCTAssertEqual(MemoryLayout<CyUiWidgetDesc>.offset(of: \CyUiWidgetDesc.id), 8, "CyUiWidgetDesc.id offset")
        XCTAssertEqual(MemoryLayout<CyUiWidgetDesc>.offset(of: \CyUiWidgetDesc.classes), 16, "CyUiWidgetDesc.classes offset")
        XCTAssertEqual(MemoryLayout<CyUiWidgetDesc>.offset(of: \CyUiWidgetDesc.text), 24, "CyUiWidgetDesc.text offset")
        XCTAssertEqual(MemoryLayout<CyUiWidgetDesc>.offset(of: \CyUiWidgetDesc.placeholder), 32, "CyUiWidgetDesc.placeholder offset")
        XCTAssertEqual(MemoryLayout<CyUiWidgetDesc>.offset(of: \CyUiWidgetDesc.title), 40, "CyUiWidgetDesc.title offset")
        XCTAssertEqual(MemoryLayout<CyUiWidgetDesc>.offset(of: \CyUiWidgetDesc.items), 48, "CyUiWidgetDesc.items offset")
        XCTAssertEqual(MemoryLayout<CyUiWidgetDesc>.offset(of: \CyUiWidgetDesc.item_count), 56, "CyUiWidgetDesc.item_count offset")
        XCTAssertEqual(MemoryLayout<CyUiWidgetDesc>.offset(of: \CyUiWidgetDesc.flags), 60, "CyUiWidgetDesc.flags offset")
        XCTAssertEqual(MemoryLayout<CyUiWidgetDesc>.offset(of: \CyUiWidgetDesc.value), 64, "CyUiWidgetDesc.value offset")
        XCTAssertEqual(MemoryLayout<CyUiWidgetDesc>.offset(of: \CyUiWidgetDesc.minimum), 68, "CyUiWidgetDesc.minimum offset")
        XCTAssertEqual(MemoryLayout<CyUiWidgetDesc>.offset(of: \CyUiWidgetDesc.maximum), 72, "CyUiWidgetDesc.maximum offset")
        XCTAssertEqual(MemoryLayout<CyUiWidgetDesc>.offset(of: \CyUiWidgetDesc.step), 76, "CyUiWidgetDesc.step offset")
        XCTAssertEqual(MemoryLayout<CyUiWidgetDesc>.offset(of: \CyUiWidgetDesc.columns), 80, "CyUiWidgetDesc.columns offset")
        XCTAssertEqual(MemoryLayout<CyUiWidgetDesc>.offset(of: \CyUiWidgetDesc.row_height), 84, "CyUiWidgetDesc.row_height offset")
        XCTAssertEqual(MemoryLayout<CyUiWidgetDesc>.offset(of: \CyUiWidgetDesc.owner), 88, "CyUiWidgetDesc.owner offset")
    }

    func testUiDocumentDescLayout() {
        XCTAssertEqual(MemoryLayout<CyUiDocumentDesc>.size, 40, "CyUiDocumentDesc size")
        XCTAssertEqual(MemoryLayout<CyUiDocumentDesc>.alignment, 8, "CyUiDocumentDesc alignment")
        XCTAssertEqual(MemoryLayout<CyUiDocumentDesc>.offset(of: \CyUiDocumentDesc.struct_size), 0, "CyUiDocumentDesc.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyUiDocumentDesc>.offset(of: \CyUiDocumentDesc.reserved), 4, "CyUiDocumentDesc.reserved offset")
        XCTAssertEqual(MemoryLayout<CyUiDocumentDesc>.offset(of: \CyUiDocumentDesc.text), 8, "CyUiDocumentDesc.text offset")
        XCTAssertEqual(MemoryLayout<CyUiDocumentDesc>.offset(of: \CyUiDocumentDesc.text_size), 16, "CyUiDocumentDesc.text_size offset")
        XCTAssertEqual(MemoryLayout<CyUiDocumentDesc>.offset(of: \CyUiDocumentDesc.path), 24, "CyUiDocumentDesc.path offset")
        XCTAssertEqual(MemoryLayout<CyUiDocumentDesc>.offset(of: \CyUiDocumentDesc.owner), 32, "CyUiDocumentDesc.owner offset")
    }

    func testUiAnimationLayout() {
        XCTAssertEqual(MemoryLayout<CyUiAnimation>.size, 40, "CyUiAnimation size")
        XCTAssertEqual(MemoryLayout<CyUiAnimation>.alignment, 4, "CyUiAnimation alignment")
        XCTAssertEqual(MemoryLayout<CyUiAnimation>.offset(of: \CyUiAnimation.struct_size), 0, "CyUiAnimation.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyUiAnimation>.offset(of: \CyUiAnimation.property), 4, "CyUiAnimation.property offset")
        XCTAssertEqual(MemoryLayout<CyUiAnimation>.offset(of: \CyUiAnimation.from), 8, "CyUiAnimation.from offset")
        XCTAssertEqual(MemoryLayout<CyUiAnimation>.offset(of: \CyUiAnimation.to), 12, "CyUiAnimation.to offset")
        XCTAssertEqual(MemoryLayout<CyUiAnimation>.offset(of: \CyUiAnimation.from_colour), 16, "CyUiAnimation.from_colour offset")
        XCTAssertEqual(MemoryLayout<CyUiAnimation>.offset(of: \CyUiAnimation.to_colour), 20, "CyUiAnimation.to_colour offset")
        XCTAssertEqual(MemoryLayout<CyUiAnimation>.offset(of: \CyUiAnimation.duration), 24, "CyUiAnimation.duration offset")
        XCTAssertEqual(MemoryLayout<CyUiAnimation>.offset(of: \CyUiAnimation.delay), 28, "CyUiAnimation.delay offset")
        XCTAssertEqual(MemoryLayout<CyUiAnimation>.offset(of: \CyUiAnimation.easing), 32, "CyUiAnimation.easing offset")
        XCTAssertEqual(MemoryLayout<CyUiAnimation>.offset(of: \CyUiAnimation.flags), 36, "CyUiAnimation.flags offset")
    }

    func testFirstPersonDescLayout() {
        XCTAssertEqual(MemoryLayout<CyFirstPersonDesc>.size, 96, "CyFirstPersonDesc size")
        XCTAssertEqual(MemoryLayout<CyFirstPersonDesc>.alignment, 4, "CyFirstPersonDesc alignment")
        XCTAssertEqual(MemoryLayout<CyFirstPersonDesc>.offset(of: \CyFirstPersonDesc.struct_size), 0, "CyFirstPersonDesc.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyFirstPersonDesc>.offset(of: \CyFirstPersonDesc.flags), 4, "CyFirstPersonDesc.flags offset")
        XCTAssertEqual(MemoryLayout<CyFirstPersonDesc>.offset(of: \CyFirstPersonDesc.look_sensitivity), 8, "CyFirstPersonDesc.look_sensitivity offset")
        XCTAssertEqual(MemoryLayout<CyFirstPersonDesc>.offset(of: \CyFirstPersonDesc.aim_sensitivity), 12, "CyFirstPersonDesc.aim_sensitivity offset")
        XCTAssertEqual(MemoryLayout<CyFirstPersonDesc>.offset(of: \CyFirstPersonDesc.pitch_limit), 16, "CyFirstPersonDesc.pitch_limit offset")
        XCTAssertEqual(MemoryLayout<CyFirstPersonDesc>.offset(of: \CyFirstPersonDesc.hip_fov), 20, "CyFirstPersonDesc.hip_fov offset")
        XCTAssertEqual(MemoryLayout<CyFirstPersonDesc>.offset(of: \CyFirstPersonDesc.aim_fov), 24, "CyFirstPersonDesc.aim_fov offset")
        XCTAssertEqual(MemoryLayout<CyFirstPersonDesc>.offset(of: \CyFirstPersonDesc.hip_viewmodel_fov), 28, "CyFirstPersonDesc.hip_viewmodel_fov offset")
        XCTAssertEqual(MemoryLayout<CyFirstPersonDesc>.offset(of: \CyFirstPersonDesc.aim_viewmodel_fov), 32, "CyFirstPersonDesc.aim_viewmodel_fov offset")
        XCTAssertEqual(MemoryLayout<CyFirstPersonDesc>.offset(of: \CyFirstPersonDesc.aim_half_life), 36, "CyFirstPersonDesc.aim_half_life offset")
        XCTAssertEqual(MemoryLayout<CyFirstPersonDesc>.offset(of: \CyFirstPersonDesc.bob_stride), 40, "CyFirstPersonDesc.bob_stride offset")
        XCTAssertEqual(MemoryLayout<CyFirstPersonDesc>.offset(of: \CyFirstPersonDesc.bob_vertical), 44, "CyFirstPersonDesc.bob_vertical offset")
        XCTAssertEqual(MemoryLayout<CyFirstPersonDesc>.offset(of: \CyFirstPersonDesc.bob_lateral), 48, "CyFirstPersonDesc.bob_lateral offset")
        XCTAssertEqual(MemoryLayout<CyFirstPersonDesc>.offset(of: \CyFirstPersonDesc.bob_reference_speed), 52, "CyFirstPersonDesc.bob_reference_speed offset")
        XCTAssertEqual(MemoryLayout<CyFirstPersonDesc>.offset(of: \CyFirstPersonDesc.recoil_frequency), 56, "CyFirstPersonDesc.recoil_frequency offset")
        XCTAssertEqual(MemoryLayout<CyFirstPersonDesc>.offset(of: \CyFirstPersonDesc.recoil_damping), 60, "CyFirstPersonDesc.recoil_damping offset")
        XCTAssertEqual(MemoryLayout<CyFirstPersonDesc>.offset(of: \CyFirstPersonDesc.recoil_camera_share), 64, "CyFirstPersonDesc.recoil_camera_share offset")
        XCTAssertEqual(MemoryLayout<CyFirstPersonDesc>.offset(of: \CyFirstPersonDesc.motion_reduction), 68, "CyFirstPersonDesc.motion_reduction offset")
        XCTAssertEqual(MemoryLayout<CyFirstPersonDesc>.offset(of: \CyFirstPersonDesc.hip_offset), 72, "CyFirstPersonDesc.hip_offset offset")
        XCTAssertEqual(MemoryLayout<CyFirstPersonDesc>.offset(of: \CyFirstPersonDesc.aim_offset), 84, "CyFirstPersonDesc.aim_offset offset")
    }

    func testFirstPersonInputLayout() {
        XCTAssertEqual(MemoryLayout<CyFirstPersonInput>.size, 24, "CyFirstPersonInput size")
        XCTAssertEqual(MemoryLayout<CyFirstPersonInput>.alignment, 4, "CyFirstPersonInput alignment")
        XCTAssertEqual(MemoryLayout<CyFirstPersonInput>.offset(of: \CyFirstPersonInput.struct_size), 0, "CyFirstPersonInput.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyFirstPersonInput>.offset(of: \CyFirstPersonInput.flags), 4, "CyFirstPersonInput.flags offset")
        XCTAssertEqual(MemoryLayout<CyFirstPersonInput>.offset(of: \CyFirstPersonInput.look), 8, "CyFirstPersonInput.look offset")
        XCTAssertEqual(MemoryLayout<CyFirstPersonInput>.offset(of: \CyFirstPersonInput.move_speed), 16, "CyFirstPersonInput.move_speed offset")
        XCTAssertEqual(MemoryLayout<CyFirstPersonInput>.offset(of: \CyFirstPersonInput.reserved), 20, "CyFirstPersonInput.reserved offset")
    }

    func testFirstPersonStateLayout() {
        XCTAssertEqual(MemoryLayout<CyFirstPersonState>.size, 96, "CyFirstPersonState size")
        XCTAssertEqual(MemoryLayout<CyFirstPersonState>.alignment, 4, "CyFirstPersonState alignment")
        XCTAssertEqual(MemoryLayout<CyFirstPersonState>.offset(of: \CyFirstPersonState.struct_size), 0, "CyFirstPersonState.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyFirstPersonState>.offset(of: \CyFirstPersonState.yaw), 4, "CyFirstPersonState.yaw offset")
        XCTAssertEqual(MemoryLayout<CyFirstPersonState>.offset(of: \CyFirstPersonState.pitch), 8, "CyFirstPersonState.pitch offset")
        XCTAssertEqual(MemoryLayout<CyFirstPersonState>.offset(of: \CyFirstPersonState.recoil), 12, "CyFirstPersonState.recoil offset")
        XCTAssertEqual(MemoryLayout<CyFirstPersonState>.offset(of: \CyFirstPersonState.aim), 20, "CyFirstPersonState.aim offset")
        XCTAssertEqual(MemoryLayout<CyFirstPersonState>.offset(of: \CyFirstPersonState.fov), 24, "CyFirstPersonState.fov offset")
        XCTAssertEqual(MemoryLayout<CyFirstPersonState>.offset(of: \CyFirstPersonState.viewmodel_fov), 28, "CyFirstPersonState.viewmodel_fov offset")
        XCTAssertEqual(MemoryLayout<CyFirstPersonState>.offset(of: \CyFirstPersonState.eye_offset), 32, "CyFirstPersonState.eye_offset offset")
        XCTAssertEqual(MemoryLayout<CyFirstPersonState>.offset(of: \CyFirstPersonState.weapon), 44, "CyFirstPersonState.weapon offset")
        XCTAssertEqual(MemoryLayout<CyFirstPersonState>.offset(of: \CyFirstPersonState.view_aim), 72, "CyFirstPersonState.view_aim offset")
        XCTAssertEqual(MemoryLayout<CyFirstPersonState>.offset(of: \CyFirstPersonState.weapon_aim), 84, "CyFirstPersonState.weapon_aim offset")
    }

    func testViewmodelDescLayout() {
        XCTAssertEqual(MemoryLayout<CyViewmodelDesc>.size, 32, "CyViewmodelDesc size")
        XCTAssertEqual(MemoryLayout<CyViewmodelDesc>.alignment, 4, "CyViewmodelDesc alignment")
        XCTAssertEqual(MemoryLayout<CyViewmodelDesc>.offset(of: \CyViewmodelDesc.struct_size), 0, "CyViewmodelDesc.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyViewmodelDesc>.offset(of: \CyViewmodelDesc.layers), 4, "CyViewmodelDesc.layers offset")
        XCTAssertEqual(MemoryLayout<CyViewmodelDesc>.offset(of: \CyViewmodelDesc.fov), 8, "CyViewmodelDesc.fov offset")
        XCTAssertEqual(MemoryLayout<CyViewmodelDesc>.offset(of: \CyViewmodelDesc.near_plane), 12, "CyViewmodelDesc.near_plane offset")
        XCTAssertEqual(MemoryLayout<CyViewmodelDesc>.offset(of: \CyViewmodelDesc.far_plane), 16, "CyViewmodelDesc.far_plane offset")
        XCTAssertEqual(MemoryLayout<CyViewmodelDesc>.offset(of: \CyViewmodelDesc.depth_fraction), 20, "CyViewmodelDesc.depth_fraction offset")
        XCTAssertEqual(MemoryLayout<CyViewmodelDesc>.offset(of: \CyViewmodelDesc.flags), 24, "CyViewmodelDesc.flags offset")
        XCTAssertEqual(MemoryLayout<CyViewmodelDesc>.offset(of: \CyViewmodelDesc.reserved), 28, "CyViewmodelDesc.reserved offset")
    }

    func testFootPlacementLayout() {
        XCTAssertEqual(MemoryLayout<CyFootPlacement>.size, 68, "CyFootPlacement size")
        XCTAssertEqual(MemoryLayout<CyFootPlacement>.alignment, 4, "CyFootPlacement alignment")
        XCTAssertEqual(MemoryLayout<CyFootPlacement>.offset(of: \CyFootPlacement.struct_size), 0, "CyFootPlacement.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyFootPlacement>.offset(of: \CyFootPlacement.flags), 4, "CyFootPlacement.flags offset")
        XCTAssertEqual(MemoryLayout<CyFootPlacement>.offset(of: \CyFootPlacement.pelvis), 8, "CyFootPlacement.pelvis offset")
        XCTAssertEqual(MemoryLayout<CyFootPlacement>.offset(of: \CyFootPlacement.offset), 12, "CyFootPlacement.offset offset")
        XCTAssertEqual(MemoryLayout<CyFootPlacement>.offset(of: \CyFootPlacement.ground), 20, "CyFootPlacement.ground offset")
        XCTAssertEqual(MemoryLayout<CyFootPlacement>.offset(of: \CyFootPlacement.normal), 44, "CyFootPlacement.normal offset")
    }

    func testEffectPlayLayout() {
        XCTAssertEqual(MemoryLayout<CyEffectPlay>.size, 64, "CyEffectPlay size")
        XCTAssertEqual(MemoryLayout<CyEffectPlay>.alignment, 4, "CyEffectPlay alignment")
        XCTAssertEqual(MemoryLayout<CyEffectPlay>.offset(of: \CyEffectPlay.struct_size), 0, "CyEffectPlay.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyEffectPlay>.offset(of: \CyEffectPlay.parameter_count), 4, "CyEffectPlay.parameter_count offset")
        XCTAssertEqual(MemoryLayout<CyEffectPlay>.offset(of: \CyEffectPlay.position), 8, "CyEffectPlay.position offset")
        XCTAssertEqual(MemoryLayout<CyEffectPlay>.offset(of: \CyEffectPlay.scale), 20, "CyEffectPlay.scale offset")
        XCTAssertEqual(MemoryLayout<CyEffectPlay>.offset(of: \CyEffectPlay.parameters), 24, "CyEffectPlay.parameters offset")
        XCTAssertEqual(MemoryLayout<CyEffectPlay>.offset(of: \CyEffectPlay.reserved), 56, "CyEffectPlay.reserved offset")
    }

    func testDecalDescLayout() {
        XCTAssertEqual(MemoryLayout<CyDecalDesc>.size, 88, "CyDecalDesc size")
        XCTAssertEqual(MemoryLayout<CyDecalDesc>.alignment, 8, "CyDecalDesc alignment")
        XCTAssertEqual(MemoryLayout<CyDecalDesc>.offset(of: \CyDecalDesc.struct_size), 0, "CyDecalDesc.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyDecalDesc>.offset(of: \CyDecalDesc.reserved0), 4, "CyDecalDesc.reserved0 offset")
        XCTAssertEqual(MemoryLayout<CyDecalDesc>.offset(of: \CyDecalDesc.material), 8, "CyDecalDesc.material offset")
        XCTAssertEqual(MemoryLayout<CyDecalDesc>.offset(of: \CyDecalDesc.pose), 16, "CyDecalDesc.pose offset")
        XCTAssertEqual(MemoryLayout<CyDecalDesc>.offset(of: \CyDecalDesc.half_extent), 44, "CyDecalDesc.half_extent offset")
        XCTAssertEqual(MemoryLayout<CyDecalDesc>.offset(of: \CyDecalDesc.importance), 56, "CyDecalDesc.importance offset")
        XCTAssertEqual(MemoryLayout<CyDecalDesc>.offset(of: \CyDecalDesc.sort_order), 60, "CyDecalDesc.sort_order offset")
        XCTAssertEqual(MemoryLayout<CyDecalDesc>.offset(of: \CyDecalDesc.fade_angle), 64, "CyDecalDesc.fade_angle offset")
        XCTAssertEqual(MemoryLayout<CyDecalDesc>.offset(of: \CyDecalDesc.fade_start), 68, "CyDecalDesc.fade_start offset")
        XCTAssertEqual(MemoryLayout<CyDecalDesc>.offset(of: \CyDecalDesc.fade_end), 72, "CyDecalDesc.fade_end offset")
        XCTAssertEqual(MemoryLayout<CyDecalDesc>.offset(of: \CyDecalDesc.reserved), 76, "CyDecalDesc.reserved offset")
    }

    func testDecalStatusLayout() {
        XCTAssertEqual(MemoryLayout<CyDecalStatus>.size, 32, "CyDecalStatus size")
        XCTAssertEqual(MemoryLayout<CyDecalStatus>.alignment, 8, "CyDecalStatus alignment")
        XCTAssertEqual(MemoryLayout<CyDecalStatus>.offset(of: \CyDecalStatus.struct_size), 0, "CyDecalStatus.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyDecalStatus>.offset(of: \CyDecalStatus.live), 4, "CyDecalStatus.live offset")
        XCTAssertEqual(MemoryLayout<CyDecalStatus>.offset(of: \CyDecalStatus.capacity), 8, "CyDecalStatus.capacity offset")
        XCTAssertEqual(MemoryLayout<CyDecalStatus>.offset(of: \CyDecalStatus.reserved), 12, "CyDecalStatus.reserved offset")
        XCTAssertEqual(MemoryLayout<CyDecalStatus>.offset(of: \CyDecalStatus.spawned), 16, "CyDecalStatus.spawned offset")
        XCTAssertEqual(MemoryLayout<CyDecalStatus>.offset(of: \CyDecalStatus.evicted), 24, "CyDecalStatus.evicted offset")
    }

    func testLockstepCombatDescLayout() {
        XCTAssertEqual(MemoryLayout<CyLockstepCombatDesc>.size, 64, "CyLockstepCombatDesc size")
        XCTAssertEqual(MemoryLayout<CyLockstepCombatDesc>.alignment, 8, "CyLockstepCombatDesc alignment")
        XCTAssertEqual(MemoryLayout<CyLockstepCombatDesc>.offset(of: \CyLockstepCombatDesc.struct_size), 0, "CyLockstepCombatDesc.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyLockstepCombatDesc>.offset(of: \CyLockstepCombatDesc.team), 4, "CyLockstepCombatDesc.team offset")
        XCTAssertEqual(MemoryLayout<CyLockstepCombatDesc>.offset(of: \CyLockstepCombatDesc.health), 8, "CyLockstepCombatDesc.health offset")
        XCTAssertEqual(MemoryLayout<CyLockstepCombatDesc>.offset(of: \CyLockstepCombatDesc.armour), 12, "CyLockstepCombatDesc.armour offset")
        XCTAssertEqual(MemoryLayout<CyLockstepCombatDesc>.offset(of: \CyLockstepCombatDesc.weapon), 16, "CyLockstepCombatDesc.weapon offset")
        XCTAssertEqual(MemoryLayout<CyLockstepCombatDesc>.offset(of: \CyLockstepCombatDesc.damage), 20, "CyLockstepCombatDesc.damage offset")
        XCTAssertEqual(MemoryLayout<CyLockstepCombatDesc>.offset(of: \CyLockstepCombatDesc.cooldown), 24, "CyLockstepCombatDesc.cooldown offset")
        XCTAssertEqual(MemoryLayout<CyLockstepCombatDesc>.offset(of: \CyLockstepCombatDesc.reserved), 28, "CyLockstepCombatDesc.reserved offset")
        XCTAssertEqual(MemoryLayout<CyLockstepCombatDesc>.offset(of: \CyLockstepCombatDesc.range), 32, "CyLockstepCombatDesc.range offset")
        XCTAssertEqual(MemoryLayout<CyLockstepCombatDesc>.offset(of: \CyLockstepCombatDesc.sight), 40, "CyLockstepCombatDesc.sight offset")
        XCTAssertEqual(MemoryLayout<CyLockstepCombatDesc>.offset(of: \CyLockstepCombatDesc.projectile_speed), 48, "CyLockstepCombatDesc.projectile_speed offset")
        XCTAssertEqual(MemoryLayout<CyLockstepCombatDesc>.offset(of: \CyLockstepCombatDesc.splash), 56, "CyLockstepCombatDesc.splash offset")
    }

    func testLockstepStructureDescLayout() {
        XCTAssertEqual(MemoryLayout<CyLockstepStructureDesc>.size, 48, "CyLockstepStructureDesc size")
        XCTAssertEqual(MemoryLayout<CyLockstepStructureDesc>.alignment, 8, "CyLockstepStructureDesc alignment")
        XCTAssertEqual(MemoryLayout<CyLockstepStructureDesc>.offset(of: \CyLockstepStructureDesc.struct_size), 0, "CyLockstepStructureDesc.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyLockstepStructureDesc>.offset(of: \CyLockstepStructureDesc.team), 4, "CyLockstepStructureDesc.team offset")
        XCTAssertEqual(MemoryLayout<CyLockstepStructureDesc>.offset(of: \CyLockstepStructureDesc.entity), 8, "CyLockstepStructureDesc.entity offset")
        XCTAssertEqual(MemoryLayout<CyLockstepStructureDesc>.offset(of: \CyLockstepStructureDesc.position), 16, "CyLockstepStructureDesc.position offset")
        XCTAssertEqual(MemoryLayout<CyLockstepStructureDesc>.offset(of: \CyLockstepStructureDesc.radius), 32, "CyLockstepStructureDesc.radius offset")
        XCTAssertEqual(MemoryLayout<CyLockstepStructureDesc>.offset(of: \CyLockstepStructureDesc.health), 40, "CyLockstepStructureDesc.health offset")
        XCTAssertEqual(MemoryLayout<CyLockstepStructureDesc>.offset(of: \CyLockstepStructureDesc.armour), 44, "CyLockstepStructureDesc.armour offset")
    }

    func testLockstepCombatantLayout() {
        XCTAssertEqual(MemoryLayout<CyLockstepCombatant>.size, 48, "CyLockstepCombatant size")
        XCTAssertEqual(MemoryLayout<CyLockstepCombatant>.alignment, 4, "CyLockstepCombatant alignment")
        XCTAssertEqual(MemoryLayout<CyLockstepCombatant>.offset(of: \CyLockstepCombatant.struct_size), 0, "CyLockstepCombatant.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyLockstepCombatant>.offset(of: \CyLockstepCombatant.flags), 4, "CyLockstepCombatant.flags offset")
        XCTAssertEqual(MemoryLayout<CyLockstepCombatant>.offset(of: \CyLockstepCombatant.team), 8, "CyLockstepCombatant.team offset")
        XCTAssertEqual(MemoryLayout<CyLockstepCombatant>.offset(of: \CyLockstepCombatant.health), 12, "CyLockstepCombatant.health offset")
        XCTAssertEqual(MemoryLayout<CyLockstepCombatant>.offset(of: \CyLockstepCombatant.max_health), 16, "CyLockstepCombatant.max_health offset")
        XCTAssertEqual(MemoryLayout<CyLockstepCombatant>.offset(of: \CyLockstepCombatant.armour), 20, "CyLockstepCombatant.armour offset")
        XCTAssertEqual(MemoryLayout<CyLockstepCombatant>.offset(of: \CyLockstepCombatant.cooldown), 24, "CyLockstepCombatant.cooldown offset")
        XCTAssertEqual(MemoryLayout<CyLockstepCombatant>.offset(of: \CyLockstepCombatant.kills), 28, "CyLockstepCombatant.kills offset")
        XCTAssertEqual(MemoryLayout<CyLockstepCombatant>.offset(of: \CyLockstepCombatant.stance), 32, "CyLockstepCombatant.stance offset")
        XCTAssertEqual(MemoryLayout<CyLockstepCombatant>.offset(of: \CyLockstepCombatant.target_kind), 36, "CyLockstepCombatant.target_kind offset")
        XCTAssertEqual(MemoryLayout<CyLockstepCombatant>.offset(of: \CyLockstepCombatant.target), 40, "CyLockstepCombatant.target offset")
        XCTAssertEqual(MemoryLayout<CyLockstepCombatant>.offset(of: \CyLockstepCombatant.reserved), 44, "CyLockstepCombatant.reserved offset")
    }

    func testLockstepStructureLayout() {
        XCTAssertEqual(MemoryLayout<CyLockstepStructure>.size, 48, "CyLockstepStructure size")
        XCTAssertEqual(MemoryLayout<CyLockstepStructure>.alignment, 8, "CyLockstepStructure alignment")
        XCTAssertEqual(MemoryLayout<CyLockstepStructure>.offset(of: \CyLockstepStructure.struct_size), 0, "CyLockstepStructure.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyLockstepStructure>.offset(of: \CyLockstepStructure.team), 4, "CyLockstepStructure.team offset")
        XCTAssertEqual(MemoryLayout<CyLockstepStructure>.offset(of: \CyLockstepStructure.entity), 8, "CyLockstepStructure.entity offset")
        XCTAssertEqual(MemoryLayout<CyLockstepStructure>.offset(of: \CyLockstepStructure.position), 16, "CyLockstepStructure.position offset")
        XCTAssertEqual(MemoryLayout<CyLockstepStructure>.offset(of: \CyLockstepStructure.radius), 32, "CyLockstepStructure.radius offset")
        XCTAssertEqual(MemoryLayout<CyLockstepStructure>.offset(of: \CyLockstepStructure.health), 40, "CyLockstepStructure.health offset")
        XCTAssertEqual(MemoryLayout<CyLockstepStructure>.offset(of: \CyLockstepStructure.max_health), 44, "CyLockstepStructure.max_health offset")
    }

    func testLockstepEventLayout() {
        XCTAssertEqual(MemoryLayout<CyLockstepEvent>.size, 80, "CyLockstepEvent size")
        XCTAssertEqual(MemoryLayout<CyLockstepEvent>.alignment, 8, "CyLockstepEvent alignment")
        XCTAssertEqual(MemoryLayout<CyLockstepEvent>.offset(of: \CyLockstepEvent.sequence), 0, "CyLockstepEvent.sequence offset")
        XCTAssertEqual(MemoryLayout<CyLockstepEvent>.offset(of: \CyLockstepEvent.tick), 8, "CyLockstepEvent.tick offset")
        XCTAssertEqual(MemoryLayout<CyLockstepEvent>.offset(of: \CyLockstepEvent.kind), 16, "CyLockstepEvent.kind offset")
        XCTAssertEqual(MemoryLayout<CyLockstepEvent>.offset(of: \CyLockstepEvent.unit), 20, "CyLockstepEvent.unit offset")
        XCTAssertEqual(MemoryLayout<CyLockstepEvent>.offset(of: \CyLockstepEvent.target_kind), 24, "CyLockstepEvent.target_kind offset")
        XCTAssertEqual(MemoryLayout<CyLockstepEvent>.offset(of: \CyLockstepEvent.target), 28, "CyLockstepEvent.target offset")
        XCTAssertEqual(MemoryLayout<CyLockstepEvent>.offset(of: \CyLockstepEvent.amount), 32, "CyLockstepEvent.amount offset")
        XCTAssertEqual(MemoryLayout<CyLockstepEvent>.offset(of: \CyLockstepEvent.health), 36, "CyLockstepEvent.health offset")
        XCTAssertEqual(MemoryLayout<CyLockstepEvent>.offset(of: \CyLockstepEvent.projectile), 40, "CyLockstepEvent.projectile offset")
        XCTAssertEqual(MemoryLayout<CyLockstepEvent>.offset(of: \CyLockstepEvent.team), 44, "CyLockstepEvent.team offset")
        XCTAssertEqual(MemoryLayout<CyLockstepEvent>.offset(of: \CyLockstepEvent.position), 48, "CyLockstepEvent.position offset")
        XCTAssertEqual(MemoryLayout<CyLockstepEvent>.offset(of: \CyLockstepEvent.toward), 64, "CyLockstepEvent.toward offset")
    }

    func testLockstepProjectileLayout() {
        XCTAssertEqual(MemoryLayout<CyLockstepProjectile>.size, 80, "CyLockstepProjectile size")
        XCTAssertEqual(MemoryLayout<CyLockstepProjectile>.alignment, 8, "CyLockstepProjectile alignment")
        XCTAssertEqual(MemoryLayout<CyLockstepProjectile>.offset(of: \CyLockstepProjectile.id), 0, "CyLockstepProjectile.id offset")
        XCTAssertEqual(MemoryLayout<CyLockstepProjectile>.offset(of: \CyLockstepProjectile.shooter), 4, "CyLockstepProjectile.shooter offset")
        XCTAssertEqual(MemoryLayout<CyLockstepProjectile>.offset(of: \CyLockstepProjectile.team), 8, "CyLockstepProjectile.team offset")
        XCTAssertEqual(MemoryLayout<CyLockstepProjectile>.offset(of: \CyLockstepProjectile.target_kind), 12, "CyLockstepProjectile.target_kind offset")
        XCTAssertEqual(MemoryLayout<CyLockstepProjectile>.offset(of: \CyLockstepProjectile.target), 16, "CyLockstepProjectile.target offset")
        XCTAssertEqual(MemoryLayout<CyLockstepProjectile>.offset(of: \CyLockstepProjectile.reserved), 20, "CyLockstepProjectile.reserved offset")
        XCTAssertEqual(MemoryLayout<CyLockstepProjectile>.offset(of: \CyLockstepProjectile.launched), 24, "CyLockstepProjectile.launched offset")
        XCTAssertEqual(MemoryLayout<CyLockstepProjectile>.offset(of: \CyLockstepProjectile.origin), 32, "CyLockstepProjectile.origin offset")
        XCTAssertEqual(MemoryLayout<CyLockstepProjectile>.offset(of: \CyLockstepProjectile.position), 48, "CyLockstepProjectile.position offset")
        XCTAssertEqual(MemoryLayout<CyLockstepProjectile>.offset(of: \CyLockstepProjectile.aim), 64, "CyLockstepProjectile.aim offset")
    }

    func testInputRebindLayout() {
        XCTAssertEqual(MemoryLayout<CyInputRebind>.size, 116, "CyInputRebind size")
        XCTAssertEqual(MemoryLayout<CyInputRebind>.alignment, 4, "CyInputRebind alignment")
        XCTAssertEqual(MemoryLayout<CyInputRebind>.offset(of: \CyInputRebind.struct_size), 0, "CyInputRebind.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyInputRebind>.offset(of: \CyInputRebind.status), 4, "CyInputRebind.status offset")
        XCTAssertEqual(MemoryLayout<CyInputRebind>.offset(of: \CyInputRebind.action), 8, "CyInputRebind.action offset")
        XCTAssertEqual(MemoryLayout<CyInputRebind>.offset(of: \CyInputRebind.scheme), 12, "CyInputRebind.scheme offset")
        XCTAssertEqual(MemoryLayout<CyInputRebind>.offset(of: \CyInputRebind.slot), 16, "CyInputRebind.slot offset")
        XCTAssertEqual(MemoryLayout<CyInputRebind>.offset(of: \CyInputRebind.control), 20, "CyInputRebind.control offset")
        XCTAssertEqual(MemoryLayout<CyInputRebind>.offset(of: \CyInputRebind.conflict), 52, "CyInputRebind.conflict offset")
    }

    func testVideoSettingsLayout() {
        XCTAssertEqual(MemoryLayout<CyVideoSettings>.size, 24, "CyVideoSettings size")
        XCTAssertEqual(MemoryLayout<CyVideoSettings>.alignment, 4, "CyVideoSettings alignment")
        XCTAssertEqual(MemoryLayout<CyVideoSettings>.offset(of: \CyVideoSettings.struct_size), 0, "CyVideoSettings.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyVideoSettings>.offset(of: \CyVideoSettings.width), 4, "CyVideoSettings.width offset")
        XCTAssertEqual(MemoryLayout<CyVideoSettings>.offset(of: \CyVideoSettings.height), 8, "CyVideoSettings.height offset")
        XCTAssertEqual(MemoryLayout<CyVideoSettings>.offset(of: \CyVideoSettings.quality), 12, "CyVideoSettings.quality offset")
        XCTAssertEqual(MemoryLayout<CyVideoSettings>.offset(of: \CyVideoSettings.upscale), 16, "CyVideoSettings.upscale offset")
        XCTAssertEqual(MemoryLayout<CyVideoSettings>.offset(of: \CyVideoSettings.flags), 20, "CyVideoSettings.flags offset")
    }

    func testVideoModeLayout() {
        XCTAssertEqual(MemoryLayout<CyVideoMode>.size, 8, "CyVideoMode size")
        XCTAssertEqual(MemoryLayout<CyVideoMode>.alignment, 4, "CyVideoMode alignment")
        XCTAssertEqual(MemoryLayout<CyVideoMode>.offset(of: \CyVideoMode.width), 0, "CyVideoMode.width offset")
        XCTAssertEqual(MemoryLayout<CyVideoMode>.offset(of: \CyVideoMode.height), 4, "CyVideoMode.height offset")
    }

    func testAudioStreamPlayLayout() {
        XCTAssertEqual(MemoryLayout<CyAudioStreamPlay>.size, 48, "CyAudioStreamPlay size")
        XCTAssertEqual(MemoryLayout<CyAudioStreamPlay>.alignment, 8, "CyAudioStreamPlay alignment")
        XCTAssertEqual(MemoryLayout<CyAudioStreamPlay>.offset(of: \CyAudioStreamPlay.struct_size), 0, "CyAudioStreamPlay.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyAudioStreamPlay>.offset(of: \CyAudioStreamPlay.flags), 4, "CyAudioStreamPlay.flags offset")
        XCTAssertEqual(MemoryLayout<CyAudioStreamPlay>.offset(of: \CyAudioStreamPlay.track), 8, "CyAudioStreamPlay.track offset")
        XCTAssertEqual(MemoryLayout<CyAudioStreamPlay>.offset(of: \CyAudioStreamPlay.bus), 16, "CyAudioStreamPlay.bus offset")
        XCTAssertEqual(MemoryLayout<CyAudioStreamPlay>.offset(of: \CyAudioStreamPlay.crossfade_from), 24, "CyAudioStreamPlay.crossfade_from offset")
        XCTAssertEqual(MemoryLayout<CyAudioStreamPlay>.offset(of: \CyAudioStreamPlay.volume), 32, "CyAudioStreamPlay.volume offset")
        XCTAssertEqual(MemoryLayout<CyAudioStreamPlay>.offset(of: \CyAudioStreamPlay.fade_seconds), 36, "CyAudioStreamPlay.fade_seconds offset")
        XCTAssertEqual(MemoryLayout<CyAudioStreamPlay>.offset(of: \CyAudioStreamPlay.start_seconds), 40, "CyAudioStreamPlay.start_seconds offset")
    }

    func testAudioStreamStateLayout() {
        XCTAssertEqual(MemoryLayout<CyAudioStreamState>.size, 32, "CyAudioStreamState size")
        XCTAssertEqual(MemoryLayout<CyAudioStreamState>.alignment, 8, "CyAudioStreamState alignment")
        XCTAssertEqual(MemoryLayout<CyAudioStreamState>.offset(of: \CyAudioStreamState.struct_size), 0, "CyAudioStreamState.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyAudioStreamState>.offset(of: \CyAudioStreamState.flags), 4, "CyAudioStreamState.flags offset")
        XCTAssertEqual(MemoryLayout<CyAudioStreamState>.offset(of: \CyAudioStreamState.position_seconds), 8, "CyAudioStreamState.position_seconds offset")
        XCTAssertEqual(MemoryLayout<CyAudioStreamState>.offset(of: \CyAudioStreamState.duration_seconds), 16, "CyAudioStreamState.duration_seconds offset")
        XCTAssertEqual(MemoryLayout<CyAudioStreamState>.offset(of: \CyAudioStreamState.gain), 24, "CyAudioStreamState.gain offset")
        XCTAssertEqual(MemoryLayout<CyAudioStreamState>.offset(of: \CyAudioStreamState.underruns), 28, "CyAudioStreamState.underruns offset")
    }

    func testNetLaunchLayout() {
        XCTAssertEqual(MemoryLayout<CyNetLaunch>.size, 112, "CyNetLaunch size")
        XCTAssertEqual(MemoryLayout<CyNetLaunch>.alignment, 4, "CyNetLaunch alignment")
        XCTAssertEqual(MemoryLayout<CyNetLaunch>.offset(of: \CyNetLaunch.struct_size), 0, "CyNetLaunch.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyNetLaunch>.offset(of: \CyNetLaunch.request), 4, "CyNetLaunch.request offset")
        XCTAssertEqual(MemoryLayout<CyNetLaunch>.offset(of: \CyNetLaunch.max_players), 8, "CyNetLaunch.max_players offset")
        XCTAssertEqual(MemoryLayout<CyNetLaunch>.offset(of: \CyNetLaunch.port), 12, "CyNetLaunch.port offset")
        XCTAssertEqual(MemoryLayout<CyNetLaunch>.offset(of: \CyNetLaunch.reserved), 14, "CyNetLaunch.reserved offset")
        XCTAssertEqual(MemoryLayout<CyNetLaunch>.offset(of: \CyNetLaunch.address), 16, "CyNetLaunch.address offset")
        XCTAssertEqual(MemoryLayout<CyNetLaunch>.offset(of: \CyNetLaunch.server_key), 80, "CyNetLaunch.server_key offset")
    }

    func testNetFieldLayout() {
        XCTAssertEqual(MemoryLayout<CyNetField>.size, 16, "CyNetField size")
        XCTAssertEqual(MemoryLayout<CyNetField>.alignment, 8, "CyNetField alignment")
        XCTAssertEqual(MemoryLayout<CyNetField>.offset(of: \CyNetField.struct_size), 0, "CyNetField.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyNetField>.offset(of: \CyNetField.audience), 4, "CyNetField.audience offset")
        XCTAssertEqual(MemoryLayout<CyNetField>.offset(of: \CyNetField.name), 8, "CyNetField.name offset")
    }

    func testNetSessionDescLayout() {
        XCTAssertEqual(MemoryLayout<CyNetSessionDesc>.size, 104, "CyNetSessionDesc size")
        XCTAssertEqual(MemoryLayout<CyNetSessionDesc>.alignment, 8, "CyNetSessionDesc alignment")
        XCTAssertEqual(MemoryLayout<CyNetSessionDesc>.offset(of: \CyNetSessionDesc.struct_size), 0, "CyNetSessionDesc.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyNetSessionDesc>.offset(of: \CyNetSessionDesc.max_players), 4, "CyNetSessionDesc.max_players offset")
        XCTAssertEqual(MemoryLayout<CyNetSessionDesc>.offset(of: \CyNetSessionDesc.avatar), 8, "CyNetSessionDesc.avatar offset")
        XCTAssertEqual(MemoryLayout<CyNetSessionDesc>.offset(of: \CyNetSessionDesc.radius), 16, "CyNetSessionDesc.radius offset")
        XCTAssertEqual(MemoryLayout<CyNetSessionDesc>.offset(of: \CyNetSessionDesc.height), 20, "CyNetSessionDesc.height offset")
        XCTAssertEqual(MemoryLayout<CyNetSessionDesc>.offset(of: \CyNetSessionDesc.min_height), 24, "CyNetSessionDesc.min_height offset")
        XCTAssertEqual(MemoryLayout<CyNetSessionDesc>.offset(of: \CyNetSessionDesc.eye_below_top), 28, "CyNetSessionDesc.eye_below_top offset")
        XCTAssertEqual(MemoryLayout<CyNetSessionDesc>.offset(of: \CyNetSessionDesc.layer), 32, "CyNetSessionDesc.layer offset")
        XCTAssertEqual(MemoryLayout<CyNetSessionDesc>.offset(of: \CyNetSessionDesc.mask), 36, "CyNetSessionDesc.mask offset")
        XCTAssertEqual(MemoryLayout<CyNetSessionDesc>.offset(of: \CyNetSessionDesc.interpolation_delay), 40, "CyNetSessionDesc.interpolation_delay offset")
        XCTAssertEqual(MemoryLayout<CyNetSessionDesc>.offset(of: \CyNetSessionDesc.rewind_window), 44, "CyNetSessionDesc.rewind_window offset")
        XCTAssertEqual(MemoryLayout<CyNetSessionDesc>.offset(of: \CyNetSessionDesc.spawns), 48, "CyNetSessionDesc.spawns offset")
        XCTAssertEqual(MemoryLayout<CyNetSessionDesc>.offset(of: \CyNetSessionDesc.spawn_count), 56, "CyNetSessionDesc.spawn_count offset")
        XCTAssertEqual(MemoryLayout<CyNetSessionDesc>.offset(of: \CyNetSessionDesc.port), 60, "CyNetSessionDesc.port offset")
        XCTAssertEqual(MemoryLayout<CyNetSessionDesc>.offset(of: \CyNetSessionDesc.reserved), 62, "CyNetSessionDesc.reserved offset")
        XCTAssertEqual(MemoryLayout<CyNetSessionDesc>.offset(of: \CyNetSessionDesc.address), 64, "CyNetSessionDesc.address offset")
        XCTAssertEqual(MemoryLayout<CyNetSessionDesc>.offset(of: \CyNetSessionDesc.server_key), 72, "CyNetSessionDesc.server_key offset")
    }

    func testNetStatusLayout() {
        XCTAssertEqual(MemoryLayout<CyNetStatus>.size, 120, "CyNetStatus size")
        XCTAssertEqual(MemoryLayout<CyNetStatus>.alignment, 8, "CyNetStatus alignment")
        XCTAssertEqual(MemoryLayout<CyNetStatus>.offset(of: \CyNetStatus.struct_size), 0, "CyNetStatus.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyNetStatus>.offset(of: \CyNetStatus.role), 4, "CyNetStatus.role offset")
        XCTAssertEqual(MemoryLayout<CyNetStatus>.offset(of: \CyNetStatus.phase), 8, "CyNetStatus.phase offset")
        XCTAssertEqual(MemoryLayout<CyNetStatus>.offset(of: \CyNetStatus.local_player), 12, "CyNetStatus.local_player offset")
        XCTAssertEqual(MemoryLayout<CyNetStatus>.offset(of: \CyNetStatus.players), 16, "CyNetStatus.players offset")
        XCTAssertEqual(MemoryLayout<CyNetStatus>.offset(of: \CyNetStatus.round_trip_ms), 20, "CyNetStatus.round_trip_ms offset")
        XCTAssertEqual(MemoryLayout<CyNetStatus>.offset(of: \CyNetStatus.loss_per_mille), 24, "CyNetStatus.loss_per_mille offset")
        XCTAssertEqual(MemoryLayout<CyNetStatus>.offset(of: \CyNetStatus.refusal), 28, "CyNetStatus.refusal offset")
        XCTAssertEqual(MemoryLayout<CyNetStatus>.offset(of: \CyNetStatus.tick), 32, "CyNetStatus.tick offset")
        XCTAssertEqual(MemoryLayout<CyNetStatus>.offset(of: \CyNetStatus.bytes_in), 40, "CyNetStatus.bytes_in offset")
        XCTAssertEqual(MemoryLayout<CyNetStatus>.offset(of: \CyNetStatus.bytes_out), 48, "CyNetStatus.bytes_out offset")
        XCTAssertEqual(MemoryLayout<CyNetStatus>.offset(of: \CyNetStatus.predicted), 56, "CyNetStatus.predicted offset")
        XCTAssertEqual(MemoryLayout<CyNetStatus>.offset(of: \CyNetStatus.corrected), 64, "CyNetStatus.corrected offset")
        XCTAssertEqual(MemoryLayout<CyNetStatus>.offset(of: \CyNetStatus.replayed), 72, "CyNetStatus.replayed offset")
        XCTAssertEqual(MemoryLayout<CyNetStatus>.offset(of: \CyNetStatus.shots_refused), 80, "CyNetStatus.shots_refused offset")
        XCTAssertEqual(MemoryLayout<CyNetStatus>.offset(of: \CyNetStatus.server_key), 88, "CyNetStatus.server_key offset")
    }

    func testNetPlayerInfoLayout() {
        XCTAssertEqual(MemoryLayout<CyNetPlayerInfo>.size, 48, "CyNetPlayerInfo size")
        XCTAssertEqual(MemoryLayout<CyNetPlayerInfo>.alignment, 8, "CyNetPlayerInfo alignment")
        XCTAssertEqual(MemoryLayout<CyNetPlayerInfo>.offset(of: \CyNetPlayerInfo.struct_size), 0, "CyNetPlayerInfo.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyNetPlayerInfo>.offset(of: \CyNetPlayerInfo.player), 4, "CyNetPlayerInfo.player offset")
        XCTAssertEqual(MemoryLayout<CyNetPlayerInfo>.offset(of: \CyNetPlayerInfo.flags), 8, "CyNetPlayerInfo.flags offset")
        XCTAssertEqual(MemoryLayout<CyNetPlayerInfo>.offset(of: \CyNetPlayerInfo.reserved), 12, "CyNetPlayerInfo.reserved offset")
        XCTAssertEqual(MemoryLayout<CyNetPlayerInfo>.offset(of: \CyNetPlayerInfo.entity), 16, "CyNetPlayerInfo.entity offset")
        XCTAssertEqual(MemoryLayout<CyNetPlayerInfo>.offset(of: \CyNetPlayerInfo.position), 24, "CyNetPlayerInfo.position offset")
        XCTAssertEqual(MemoryLayout<CyNetPlayerInfo>.offset(of: \CyNetPlayerInfo.yaw), 36, "CyNetPlayerInfo.yaw offset")
        XCTAssertEqual(MemoryLayout<CyNetPlayerInfo>.offset(of: \CyNetPlayerInfo.pitch), 40, "CyNetPlayerInfo.pitch offset")
        XCTAssertEqual(MemoryLayout<CyNetPlayerInfo>.offset(of: \CyNetPlayerInfo.height), 44, "CyNetPlayerInfo.height offset")
    }

    func testNetInputLayout() {
        XCTAssertEqual(MemoryLayout<CyNetInput>.size, 64, "CyNetInput size")
        XCTAssertEqual(MemoryLayout<CyNetInput>.alignment, 8, "CyNetInput alignment")
        XCTAssertEqual(MemoryLayout<CyNetInput>.offset(of: \CyNetInput.struct_size), 0, "CyNetInput.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyNetInput>.offset(of: \CyNetInput.buttons), 4, "CyNetInput.buttons offset")
        XCTAssertEqual(MemoryLayout<CyNetInput>.offset(of: \CyNetInput.velocity), 8, "CyNetInput.velocity offset")
        XCTAssertEqual(MemoryLayout<CyNetInput>.offset(of: \CyNetInput.jump_speed), 16, "CyNetInput.jump_speed offset")
        XCTAssertEqual(MemoryLayout<CyNetInput>.offset(of: \CyNetInput.height), 20, "CyNetInput.height offset")
        XCTAssertEqual(MemoryLayout<CyNetInput>.offset(of: \CyNetInput.aim_origin), 24, "CyNetInput.aim_origin offset")
        XCTAssertEqual(MemoryLayout<CyNetInput>.offset(of: \CyNetInput.aim_direction), 36, "CyNetInput.aim_direction offset")
        XCTAssertEqual(MemoryLayout<CyNetInput>.offset(of: \CyNetInput.sequence), 48, "CyNetInput.sequence offset")
        XCTAssertEqual(MemoryLayout<CyNetInput>.offset(of: \CyNetInput.reserved), 52, "CyNetInput.reserved offset")
        XCTAssertEqual(MemoryLayout<CyNetInput>.offset(of: \CyNetInput.tick), 56, "CyNetInput.tick offset")
    }

    func testNetShotLayout() {
        XCTAssertEqual(MemoryLayout<CyNetShot>.size, 24, "CyNetShot size")
        XCTAssertEqual(MemoryLayout<CyNetShot>.alignment, 4, "CyNetShot alignment")
        XCTAssertEqual(MemoryLayout<CyNetShot>.offset(of: \CyNetShot.struct_size), 0, "CyNetShot.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyNetShot>.offset(of: \CyNetShot.player), 4, "CyNetShot.player offset")
        XCTAssertEqual(MemoryLayout<CyNetShot>.offset(of: \CyNetShot.range), 8, "CyNetShot.range offset")
        XCTAssertEqual(MemoryLayout<CyNetShot>.offset(of: \CyNetShot.layer), 12, "CyNetShot.layer offset")
        XCTAssertEqual(MemoryLayout<CyNetShot>.offset(of: \CyNetShot.mask), 16, "CyNetShot.mask offset")
        XCTAssertEqual(MemoryLayout<CyNetShot>.offset(of: \CyNetShot.reserved), 20, "CyNetShot.reserved offset")
    }

    func testNetHitLayout() {
        XCTAssertEqual(MemoryLayout<CyNetHit>.size, 56, "CyNetHit size")
        XCTAssertEqual(MemoryLayout<CyNetHit>.alignment, 8, "CyNetHit alignment")
        XCTAssertEqual(MemoryLayout<CyNetHit>.offset(of: \CyNetHit.struct_size), 0, "CyNetHit.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyNetHit>.offset(of: \CyNetHit.kind), 4, "CyNetHit.kind offset")
        XCTAssertEqual(MemoryLayout<CyNetHit>.offset(of: \CyNetHit.player), 8, "CyNetHit.player offset")
        XCTAssertEqual(MemoryLayout<CyNetHit>.offset(of: \CyNetHit.flags), 12, "CyNetHit.flags offset")
        XCTAssertEqual(MemoryLayout<CyNetHit>.offset(of: \CyNetHit.entity), 16, "CyNetHit.entity offset")
        XCTAssertEqual(MemoryLayout<CyNetHit>.offset(of: \CyNetHit.point), 24, "CyNetHit.point offset")
        XCTAssertEqual(MemoryLayout<CyNetHit>.offset(of: \CyNetHit.normal), 36, "CyNetHit.normal offset")
        XCTAssertEqual(MemoryLayout<CyNetHit>.offset(of: \CyNetHit.distance), 48, "CyNetHit.distance offset")
        XCTAssertEqual(MemoryLayout<CyNetHit>.offset(of: \CyNetHit.reserved), 52, "CyNetHit.reserved offset")
    }

    func testNetEventLayout() {
        XCTAssertEqual(MemoryLayout<CyNetEvent>.size, 64, "CyNetEvent size")
        XCTAssertEqual(MemoryLayout<CyNetEvent>.alignment, 8, "CyNetEvent alignment")
        XCTAssertEqual(MemoryLayout<CyNetEvent>.offset(of: \CyNetEvent.struct_size), 0, "CyNetEvent.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyNetEvent>.offset(of: \CyNetEvent.type), 4, "CyNetEvent.type offset")
        XCTAssertEqual(MemoryLayout<CyNetEvent>.offset(of: \CyNetEvent.from), 8, "CyNetEvent.from offset")
        XCTAssertEqual(MemoryLayout<CyNetEvent>.offset(of: \CyNetEvent.to), 12, "CyNetEvent.to offset")
        XCTAssertEqual(MemoryLayout<CyNetEvent>.offset(of: \CyNetEvent.values), 16, "CyNetEvent.values offset")
        XCTAssertEqual(MemoryLayout<CyNetEvent>.offset(of: \CyNetEvent.number), 48, "CyNetEvent.number offset")
        XCTAssertEqual(MemoryLayout<CyNetEvent>.offset(of: \CyNetEvent.tick), 56, "CyNetEvent.tick offset")
    }

    func testNetControlLayout() {
        XCTAssertEqual(MemoryLayout<CyNetControl>.size, 24, "CyNetControl size")
        XCTAssertEqual(MemoryLayout<CyNetControl>.alignment, 4, "CyNetControl alignment")
        XCTAssertEqual(MemoryLayout<CyNetControl>.offset(of: \CyNetControl.struct_size), 0, "CyNetControl.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyNetControl>.offset(of: \CyNetControl.flags), 4, "CyNetControl.flags offset")
        XCTAssertEqual(MemoryLayout<CyNetControl>.offset(of: \CyNetControl.feet), 8, "CyNetControl.feet offset")
        XCTAssertEqual(MemoryLayout<CyNetControl>.offset(of: \CyNetControl.reserved), 20, "CyNetControl.reserved offset")
    }

    func testNetMatchStatusLayout() {
        XCTAssertEqual(MemoryLayout<CyNetMatchStatus>.size, 96, "CyNetMatchStatus size")
        XCTAssertEqual(MemoryLayout<CyNetMatchStatus>.alignment, 8, "CyNetMatchStatus alignment")
        XCTAssertEqual(MemoryLayout<CyNetMatchStatus>.offset(of: \CyNetMatchStatus.struct_size), 0, "CyNetMatchStatus.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyNetMatchStatus>.offset(of: \CyNetMatchStatus.role), 4, "CyNetMatchStatus.role offset")
        XCTAssertEqual(MemoryLayout<CyNetMatchStatus>.offset(of: \CyNetMatchStatus.phase), 8, "CyNetMatchStatus.phase offset")
        XCTAssertEqual(MemoryLayout<CyNetMatchStatus>.offset(of: \CyNetMatchStatus.end), 12, "CyNetMatchStatus.end offset")
        XCTAssertEqual(MemoryLayout<CyNetMatchStatus>.offset(of: \CyNetMatchStatus.flags), 16, "CyNetMatchStatus.flags offset")
        XCTAssertEqual(MemoryLayout<CyNetMatchStatus>.offset(of: \CyNetMatchStatus.local_slot), 20, "CyNetMatchStatus.local_slot offset")
        XCTAssertEqual(MemoryLayout<CyNetMatchStatus>.offset(of: \CyNetMatchStatus.local_team), 24, "CyNetMatchStatus.local_team offset")
        XCTAssertEqual(MemoryLayout<CyNetMatchStatus>.offset(of: \CyNetMatchStatus.slot_count), 28, "CyNetMatchStatus.slot_count offset")
        XCTAssertEqual(MemoryLayout<CyNetMatchStatus>.offset(of: \CyNetMatchStatus.input_delay_ticks), 32, "CyNetMatchStatus.input_delay_ticks offset")
        XCTAssertEqual(MemoryLayout<CyNetMatchStatus>.offset(of: \CyNetMatchStatus.round_trip_ms), 36, "CyNetMatchStatus.round_trip_ms offset")
        XCTAssertEqual(MemoryLayout<CyNetMatchStatus>.offset(of: \CyNetMatchStatus.paused_by), 40, "CyNetMatchStatus.paused_by offset")
        XCTAssertEqual(MemoryLayout<CyNetMatchStatus>.offset(of: \CyNetMatchStatus.tick_rate), 44, "CyNetMatchStatus.tick_rate offset")
        XCTAssertEqual(MemoryLayout<CyNetMatchStatus>.offset(of: \CyNetMatchStatus.tick), 48, "CyNetMatchStatus.tick offset")
        XCTAssertEqual(MemoryLayout<CyNetMatchStatus>.offset(of: \CyNetMatchStatus.frontier), 56, "CyNetMatchStatus.frontier offset")
        XCTAssertEqual(MemoryLayout<CyNetMatchStatus>.offset(of: \CyNetMatchStatus.seed), 64, "CyNetMatchStatus.seed offset")
        XCTAssertEqual(MemoryLayout<CyNetMatchStatus>.offset(of: \CyNetMatchStatus.bytes_in), 72, "CyNetMatchStatus.bytes_in offset")
        XCTAssertEqual(MemoryLayout<CyNetMatchStatus>.offset(of: \CyNetMatchStatus.bytes_out), 80, "CyNetMatchStatus.bytes_out offset")
        XCTAssertEqual(MemoryLayout<CyNetMatchStatus>.offset(of: \CyNetMatchStatus.mean_latency_ms), 88, "CyNetMatchStatus.mean_latency_ms offset")
        XCTAssertEqual(MemoryLayout<CyNetMatchStatus>.offset(of: \CyNetMatchStatus.worst_latency_ms), 92, "CyNetMatchStatus.worst_latency_ms offset")
    }

    func testNetMatchSlotLayout() {
        XCTAssertEqual(MemoryLayout<CyNetMatchSlot>.size, 44, "CyNetMatchSlot size")
        XCTAssertEqual(MemoryLayout<CyNetMatchSlot>.alignment, 4, "CyNetMatchSlot alignment")
        XCTAssertEqual(MemoryLayout<CyNetMatchSlot>.offset(of: \CyNetMatchSlot.struct_size), 0, "CyNetMatchSlot.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyNetMatchSlot>.offset(of: \CyNetMatchSlot.kind), 4, "CyNetMatchSlot.kind offset")
        XCTAssertEqual(MemoryLayout<CyNetMatchSlot>.offset(of: \CyNetMatchSlot.team), 8, "CyNetMatchSlot.team offset")
        XCTAssertEqual(MemoryLayout<CyNetMatchSlot>.offset(of: \CyNetMatchSlot.flags), 12, "CyNetMatchSlot.flags offset")
        XCTAssertEqual(MemoryLayout<CyNetMatchSlot>.offset(of: \CyNetMatchSlot.round_trip_ms), 16, "CyNetMatchSlot.round_trip_ms offset")
        XCTAssertEqual(MemoryLayout<CyNetMatchSlot>.offset(of: \CyNetMatchSlot.name), 20, "CyNetMatchSlot.name offset")
    }

    func testNetDesyncReportLayout() {
        XCTAssertEqual(MemoryLayout<CyNetDesyncReport>.size, 136, "CyNetDesyncReport size")
        XCTAssertEqual(MemoryLayout<CyNetDesyncReport>.alignment, 8, "CyNetDesyncReport alignment")
        XCTAssertEqual(MemoryLayout<CyNetDesyncReport>.offset(of: \CyNetDesyncReport.struct_size), 0, "CyNetDesyncReport.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyNetDesyncReport>.offset(of: \CyNetDesyncReport.flags), 4, "CyNetDesyncReport.flags offset")
        XCTAssertEqual(MemoryLayout<CyNetDesyncReport>.offset(of: \CyNetDesyncReport.slot), 8, "CyNetDesyncReport.slot offset")
        XCTAssertEqual(MemoryLayout<CyNetDesyncReport>.offset(of: \CyNetDesyncReport.against), 12, "CyNetDesyncReport.against offset")
        XCTAssertEqual(MemoryLayout<CyNetDesyncReport>.offset(of: \CyNetDesyncReport.tick), 16, "CyNetDesyncReport.tick offset")
        XCTAssertEqual(MemoryLayout<CyNetDesyncReport>.offset(of: \CyNetDesyncReport.entity), 24, "CyNetDesyncReport.entity offset")
        XCTAssertEqual(MemoryLayout<CyNetDesyncReport>.offset(of: \CyNetDesyncReport.component), 32, "CyNetDesyncReport.component offset")
        XCTAssertEqual(MemoryLayout<CyNetDesyncReport>.offset(of: \CyNetDesyncReport.field), 40, "CyNetDesyncReport.field offset")
        XCTAssertEqual(MemoryLayout<CyNetDesyncReport>.offset(of: \CyNetDesyncReport.diverged_value), 48, "CyNetDesyncReport.diverged_value offset")
        XCTAssertEqual(MemoryLayout<CyNetDesyncReport>.offset(of: \CyNetDesyncReport.agreed_value), 56, "CyNetDesyncReport.agreed_value offset")
        XCTAssertEqual(MemoryLayout<CyNetDesyncReport>.offset(of: \CyNetDesyncReport.diverged_hash), 64, "CyNetDesyncReport.diverged_hash offset")
        XCTAssertEqual(MemoryLayout<CyNetDesyncReport>.offset(of: \CyNetDesyncReport.agreed_hash), 72, "CyNetDesyncReport.agreed_hash offset")
        XCTAssertEqual(MemoryLayout<CyNetDesyncReport>.offset(of: \CyNetDesyncReport.probes), 80, "CyNetDesyncReport.probes offset")
        XCTAssertEqual(MemoryLayout<CyNetDesyncReport>.offset(of: \CyNetDesyncReport.reserved), 84, "CyNetDesyncReport.reserved offset")
        XCTAssertEqual(MemoryLayout<CyNetDesyncReport>.offset(of: \CyNetDesyncReport.component_name), 88, "CyNetDesyncReport.component_name offset")
        XCTAssertEqual(MemoryLayout<CyNetDesyncReport>.offset(of: \CyNetDesyncReport.field_name), 112, "CyNetDesyncReport.field_name offset")
    }

    func testInterfaceHeaderLayout() {
        XCTAssertEqual(MemoryLayout<CyInterfaceHeader>.size, 16, "CyInterfaceHeader size")
        XCTAssertEqual(MemoryLayout<CyInterfaceHeader>.alignment, 4, "CyInterfaceHeader alignment")
        XCTAssertEqual(MemoryLayout<CyInterfaceHeader>.offset(of: \CyInterfaceHeader.abi_major), 0, "CyInterfaceHeader.abi_major offset")
        XCTAssertEqual(MemoryLayout<CyInterfaceHeader>.offset(of: \CyInterfaceHeader.abi_minor), 4, "CyInterfaceHeader.abi_minor offset")
        XCTAssertEqual(MemoryLayout<CyInterfaceHeader>.offset(of: \CyInterfaceHeader.abi_patch), 8, "CyInterfaceHeader.abi_patch offset")
        XCTAssertEqual(MemoryLayout<CyInterfaceHeader>.offset(of: \CyInterfaceHeader.table_size), 12, "CyInterfaceHeader.table_size offset")
    }

    func testInterfaceLayout() {
        XCTAssertEqual(MemoryLayout<CyInterface>.size, 2040, "CyInterface size")
        XCTAssertEqual(MemoryLayout<CyInterface>.alignment, 8, "CyInterface alignment")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.header), 0, "CyInterface.header offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.log), 16, "CyInterface.log offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.get_last_error), 24, "CyInterface.get_last_error offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.get_last_error_code), 32, "CyInterface.get_last_error_code offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.set_last_error), 40, "CyInterface.set_last_error offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.var_make_string), 48, "CyInterface.var_make_string offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.var_make_bytes), 56, "CyInterface.var_make_bytes offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.var_clone), 64, "CyInterface.var_clone offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.var_release), 72, "CyInterface.var_release offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.var_live_count), 80, "CyInterface.var_live_count offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.engine_world), 88, "CyInterface.engine_world offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.world_create_entity), 96, "CyInterface.world_create_entity offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.world_destroy_entity), 104, "CyInterface.world_destroy_entity offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.world_entity_alive), 112, "CyInterface.world_entity_alive offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.world_epoch), 120, "CyInterface.world_epoch offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.world_register_component), 128, "CyInterface.world_register_component offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.world_find_component), 136, "CyInterface.world_find_component offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.world_add_component), 144, "CyInterface.world_add_component offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.world_remove_component), 152, "CyInterface.world_remove_component offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.world_has_component), 160, "CyInterface.world_has_component offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.world_borrow_component), 168, "CyInterface.world_borrow_component offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.borrow_valid), 176, "CyInterface.borrow_valid offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.component_get_var), 184, "CyInterface.component_get_var offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.component_set_var), 192, "CyInterface.component_set_var offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.component_get_f32), 200, "CyInterface.component_get_f32 offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.component_set_f32), 208, "CyInterface.component_set_f32 offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.component_get_vec3), 216, "CyInterface.component_get_vec3 offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.component_set_vec3), 224, "CyInterface.component_set_vec3 offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.register_behaviour), 232, "CyInterface.register_behaviour offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.find_behaviour), 240, "CyInterface.find_behaviour offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.behaviour_generation), 248, "CyInterface.behaviour_generation offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.world_component_count), 256, "CyInterface.world_component_count offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.world_component_info), 264, "CyInterface.world_component_info offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.world_component_field), 272, "CyInterface.world_component_field offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.world_parent), 280, "CyInterface.world_parent offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.world_set_parent), 288, "CyInterface.world_set_parent offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.world_child_count), 296, "CyInterface.world_child_count offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.world_child), 304, "CyInterface.world_child offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.world_chunks), 312, "CyInterface.world_chunks offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.service_open), 320, "CyInterface.service_open offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.service_close), 328, "CyInterface.service_close offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.service_submit), 336, "CyInterface.service_submit offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.service_cancel), 344, "CyInterface.service_cancel offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.service_poll), 352, "CyInterface.service_poll offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.time_get), 360, "CyInterface.time_get offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.input_find_action), 368, "CyInterface.input_find_action offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.input_action_state), 376, "CyInterface.input_action_state offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.input_action_state_by_name), 384, "CyInterface.input_action_state_by_name offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.input_pointer), 392, "CyInterface.input_pointer offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.input_modifiers), 400, "CyInterface.input_modifiers offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.input_find_context), 408, "CyInterface.input_find_context offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.input_push_context), 416, "CyInterface.input_push_context offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.input_pop_context), 424, "CyInterface.input_pop_context offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.camera_active), 432, "CyInterface.camera_active offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.camera_view), 440, "CyInterface.camera_view offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.camera_screen_to_ray), 448, "CyInterface.camera_screen_to_ray offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.camera_world_to_screen), 456, "CyInterface.camera_world_to_screen offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.camera_set_target), 464, "CyInterface.camera_set_target offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.camera_set_pose), 472, "CyInterface.camera_set_pose offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.camera_clear_pose), 480, "CyInterface.camera_clear_pose offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.physics_raycast), 488, "CyInterface.physics_raycast offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.physics_raycast_all), 496, "CyInterface.physics_raycast_all offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.physics_shape_cast), 504, "CyInterface.physics_shape_cast offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.physics_overlap), 512, "CyInterface.physics_overlap offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.nav_find_path), 520, "CyInterface.nav_find_path offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.nav_request_path), 528, "CyInterface.nav_request_path offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.nav_poll_path), 536, "CyInterface.nav_poll_path offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.nav_cancel_path), 544, "CyInterface.nav_cancel_path offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.nav_agent_configure), 552, "CyInterface.nav_agent_configure offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.nav_agent_move_to), 560, "CyInterface.nav_agent_move_to offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.nav_agent_stop), 568, "CyInterface.nav_agent_stop offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.nav_agent_state), 576, "CyInterface.nav_agent_state offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.audio_find_cue), 584, "CyInterface.audio_find_cue offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.audio_play), 592, "CyInterface.audio_play offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.audio_stop), 600, "CyInterface.audio_stop offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.audio_voice_playing), 608, "CyInterface.audio_voice_playing offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.audio_find_bus), 616, "CyInterface.audio_find_bus offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.audio_set_bus_volume), 624, "CyInterface.audio_set_bus_volume offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.spawn_resolve), 632, "CyInterface.spawn_resolve offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.spawn_instantiate), 640, "CyInterface.spawn_instantiate offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.spawn_instantiate_many), 648, "CyInterface.spawn_instantiate_many offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.spawn_destroy), 656, "CyInterface.spawn_destroy offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.vfx_effect_parameter_set), 664, "CyInterface.vfx_effect_parameter_set offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.vfx_effect_parameter_get), 672, "CyInterface.vfx_effect_parameter_get offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.register_system), 680, "CyInterface.register_system offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.node_find), 688, "CyInterface.node_find offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.physics_apply_force), 696, "CyInterface.physics_apply_force offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.physics_apply_impulse), 704, "CyInterface.physics_apply_impulse offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.physics_apply_torque), 712, "CyInterface.physics_apply_torque offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.physics_set_velocity), 720, "CyInterface.physics_set_velocity offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.physics_get_velocity), 728, "CyInterface.physics_get_velocity offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.character_create), 736, "CyInterface.character_create offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.character_destroy), 744, "CyInterface.character_destroy offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.character_move), 752, "CyInterface.character_move offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.character_state), 760, "CyInterface.character_state offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.ui_root), 768, "CyInterface.ui_root offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.ui_create), 776, "CyInterface.ui_create offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.ui_destroy), 784, "CyInterface.ui_destroy offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.ui_set_layout), 792, "CyInterface.ui_set_layout offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.ui_set_style), 800, "CyInterface.ui_set_style offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.ui_set_text), 808, "CyInterface.ui_set_text offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.ui_set_image), 816, "CyInterface.ui_set_image offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.ui_set_progress), 824, "CyInterface.ui_set_progress offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.ui_set_visibility), 832, "CyInterface.ui_set_visibility offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.ui_set_opacity), 840, "CyInterface.ui_set_opacity offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.ui_element_rect), 848, "CyInterface.ui_element_rect offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.ui_hit_test), 856, "CyInterface.ui_hit_test offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.ui_focus), 864, "CyInterface.ui_focus offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.ui_set_focus), 872, "CyInterface.ui_set_focus offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.animation_attach), 880, "CyInterface.animation_attach offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.animation_detach), 888, "CyInterface.animation_detach offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.animation_play), 896, "CyInterface.animation_play offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.animation_stop), 904, "CyInterface.animation_stop offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.animation_set_float), 912, "CyInterface.animation_set_float offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.animation_set_bool), 920, "CyInterface.animation_set_bool offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.animation_fire_trigger), 928, "CyInterface.animation_fire_trigger offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.animation_get_float), 936, "CyInterface.animation_get_float offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.animation_state), 944, "CyInterface.animation_state offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.animation_events), 952, "CyInterface.animation_events offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.animation_root_motion), 960, "CyInterface.animation_root_motion offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.animation_take_root_motion), 968, "CyInterface.animation_take_root_motion offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.animation_set_root_motion), 976, "CyInterface.animation_set_root_motion offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.animation_joint_pose), 984, "CyInterface.animation_joint_pose offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.component_get_fixed), 992, "CyInterface.component_get_fixed offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.component_set_fixed), 1000, "CyInterface.component_set_fixed offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.detmath_kernel_version), 1008, "CyInterface.detmath_kernel_version offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.detmath_sqrt), 1016, "CyInterface.detmath_sqrt offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.detmath_sin), 1024, "CyInterface.detmath_sin offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.detmath_cos), 1032, "CyInterface.detmath_cos offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.detmath_tan), 1040, "CyInterface.detmath_tan offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.detmath_atan), 1048, "CyInterface.detmath_atan offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.detmath_atan2), 1056, "CyInterface.detmath_atan2 offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.detmath_asin), 1064, "CyInterface.detmath_asin offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.detmath_acos), 1072, "CyInterface.detmath_acos offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.detmath_exp2), 1080, "CyInterface.detmath_exp2 offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.detmath_log2), 1088, "CyInterface.detmath_log2 offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.detmath_exp), 1096, "CyInterface.detmath_exp offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.detmath_log), 1104, "CyInterface.detmath_log offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.detmath_pow), 1112, "CyInterface.detmath_pow offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.detmath_evaluate), 1120, "CyInterface.detmath_evaluate offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.lockstep_enlist), 1128, "CyInterface.lockstep_enlist offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.lockstep_order), 1136, "CyInterface.lockstep_order offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.lockstep_unit), 1144, "CyInterface.lockstep_unit offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.lockstep_status), 1152, "CyInterface.lockstep_status offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.gi_get_settings), 1160, "CyInterface.gi_get_settings offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.gi_set_settings), 1168, "CyInterface.gi_set_settings offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.gi_volume_create), 1176, "CyInterface.gi_volume_create offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.gi_volume_update), 1184, "CyInterface.gi_volume_update offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.gi_volume_destroy), 1192, "CyInterface.gi_volume_destroy offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.gi_object_set_class), 1200, "CyInterface.gi_object_set_class offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.gi_object_class), 1208, "CyInterface.gi_object_class offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.gi_emission_set), 1216, "CyInterface.gi_emission_set offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.gi_sample_irradiance), 1224, "CyInterface.gi_sample_irradiance offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.gi_status), 1232, "CyInterface.gi_status offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.fog_set_vision), 1240, "CyInterface.fog_set_vision offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.fog_get_vision), 1248, "CyInterface.fog_get_vision offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.fog_cell), 1256, "CyInterface.fog_cell offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.fog_sight), 1264, "CyInterface.fog_sight offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.fog_status), 1272, "CyInterface.fog_status offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.light_spawn), 1280, "CyInterface.light_spawn offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.light_update), 1288, "CyInterface.light_update offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.light_destroy), 1296, "CyInterface.light_destroy offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.light_alive), 1304, "CyInterface.light_alive offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.light_status), 1312, "CyInterface.light_status offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.ui_load_document), 1320, "CyInterface.ui_load_document offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.ui_load_stylesheet), 1328, "CyInterface.ui_load_stylesheet offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.ui_find), 1336, "CyInterface.ui_find offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.ui_create_widget), 1344, "CyInterface.ui_create_widget offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.ui_widget_set_text), 1352, "CyInterface.ui_widget_set_text offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.ui_widget_text), 1360, "CyInterface.ui_widget_text offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.ui_widget_set_value), 1368, "CyInterface.ui_widget_set_value offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.ui_widget_value), 1376, "CyInterface.ui_widget_value offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.ui_widget_set_selected), 1384, "CyInterface.ui_widget_set_selected offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.ui_widget_selected), 1392, "CyInterface.ui_widget_selected offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.ui_widget_set_items), 1400, "CyInterface.ui_widget_set_items offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.ui_widget_set_enabled), 1408, "CyInterface.ui_widget_set_enabled offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.ui_widget_set_classes), 1416, "CyInterface.ui_widget_set_classes offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.ui_widget_open), 1424, "CyInterface.ui_widget_open offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.ui_widget_animate), 1432, "CyInterface.ui_widget_animate offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.ui_navigate), 1440, "CyInterface.ui_navigate offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.first_person_configure), 1448, "CyInterface.first_person_configure offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.first_person_input), 1456, "CyInterface.first_person_input offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.first_person_kick), 1464, "CyInterface.first_person_kick offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.first_person_reset), 1472, "CyInterface.first_person_reset offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.first_person_state), 1480, "CyInterface.first_person_state offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.first_person_release), 1488, "CyInterface.first_person_release offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.viewmodel_configure), 1496, "CyInterface.viewmodel_configure offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.viewmodel_get), 1504, "CyInterface.viewmodel_get offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.animation_aim_at), 1512, "CyInterface.animation_aim_at offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.animation_foot_placement), 1520, "CyInterface.animation_foot_placement offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.effect_find), 1528, "CyInterface.effect_find offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.effect_play), 1536, "CyInterface.effect_play offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.decal_find_material), 1544, "CyInterface.decal_find_material offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.decal_spawn), 1552, "CyInterface.decal_spawn offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.decal_status), 1560, "CyInterface.decal_status offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.lockstep_arm), 1568, "CyInterface.lockstep_arm offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.lockstep_fortify), 1576, "CyInterface.lockstep_fortify offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.lockstep_combatant), 1584, "CyInterface.lockstep_combatant offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.lockstep_structure), 1592, "CyInterface.lockstep_structure offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.lockstep_events), 1600, "CyInterface.lockstep_events offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.lockstep_projectiles), 1608, "CyInterface.lockstep_projectiles offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.input_rebind_begin), 1616, "CyInterface.input_rebind_begin offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.input_rebind_poll), 1624, "CyInterface.input_rebind_poll offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.input_rebind_cancel), 1632, "CyInterface.input_rebind_cancel offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.input_binding), 1640, "CyInterface.input_binding offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.input_profile_save), 1648, "CyInterface.input_profile_save offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.input_profile_load), 1656, "CyInterface.input_profile_load offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.input_profile_reset), 1664, "CyInterface.input_profile_reset offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.video_get_settings), 1672, "CyInterface.video_get_settings offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.video_set_settings), 1680, "CyInterface.video_set_settings offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.video_modes), 1688, "CyInterface.video_modes offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.user_data_write), 1696, "CyInterface.user_data_write offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.user_data_read), 1704, "CyInterface.user_data_read offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.ui_widget_set_tooltip), 1712, "CyInterface.ui_widget_set_tooltip offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.audio_find_track), 1720, "CyInterface.audio_find_track offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.audio_stream_play), 1728, "CyInterface.audio_stream_play offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.audio_stream_stop), 1736, "CyInterface.audio_stream_stop offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.audio_stream_seek), 1744, "CyInterface.audio_stream_seek offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.audio_stream_set_volume), 1752, "CyInterface.audio_stream_set_volume offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.audio_stream_state), 1760, "CyInterface.audio_stream_state offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.net_launch), 1768, "CyInterface.net_launch offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.net_replicate), 1776, "CyInterface.net_replicate offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.net_host), 1784, "CyInterface.net_host offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.net_join), 1792, "CyInterface.net_join offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.net_leave), 1800, "CyInterface.net_leave offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.net_status), 1808, "CyInterface.net_status offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.net_players), 1816, "CyInterface.net_players offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.net_submit), 1824, "CyInterface.net_submit offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.net_input), 1832, "CyInterface.net_input offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.net_hitscan), 1840, "CyInterface.net_hitscan offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.net_send), 1848, "CyInterface.net_send offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.net_events), 1856, "CyInterface.net_events offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.net_control), 1864, "CyInterface.net_control offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.net_match_status), 1872, "CyInterface.net_match_status offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.net_match_slot), 1880, "CyInterface.net_match_slot offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.net_match_set_ready), 1888, "CyInterface.net_match_set_ready offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.net_match_start), 1896, "CyInterface.net_match_start offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.net_match_pause), 1904, "CyInterface.net_match_pause offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.net_match_desync), 1912, "CyInterface.net_match_desync offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.net_match_unit_owner), 1920, "CyInterface.net_match_unit_owner offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.net_match_leave), 1928, "CyInterface.net_match_leave offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.behaviour_export_count), 1936, "CyInterface.behaviour_export_count offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.behaviour_export), 1944, "CyInterface.behaviour_export offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.nav_group_move_to), 1952, "CyInterface.nav_group_move_to offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.spawn_prefab_of), 1960, "CyInterface.spawn_prefab_of offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.combat_arm), 1968, "CyInterface.combat_arm offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.combat_order), 1976, "CyInterface.combat_order offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.combat_state), 1984, "CyInterface.combat_state offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.combat_set_health), 1992, "CyInterface.combat_set_health offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.combat_show_side), 2000, "CyInterface.combat_show_side offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.fog_show), 2008, "CyInterface.fog_show offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.play_request), 2016, "CyInterface.play_request offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.play_state_save), 2024, "CyInterface.play_state_save offset")
        XCTAssertEqual(MemoryLayout<CyInterface>.offset(of: \CyInterface.play_state_restore), 2032, "CyInterface.play_state_restore offset")
    }

    func testModuleInitLayout() {
        XCTAssertEqual(MemoryLayout<CyModuleInit>.size, 40, "CyModuleInit size")
        XCTAssertEqual(MemoryLayout<CyModuleInit>.alignment, 8, "CyModuleInit alignment")
        XCTAssertEqual(MemoryLayout<CyModuleInit>.offset(of: \CyModuleInit.struct_size), 0, "CyModuleInit.struct_size offset")
        XCTAssertEqual(MemoryLayout<CyModuleInit>.offset(of: \CyModuleInit.abi_major), 4, "CyModuleInit.abi_major offset")
        XCTAssertEqual(MemoryLayout<CyModuleInit>.offset(of: \CyModuleInit.abi_minor), 8, "CyModuleInit.abi_minor offset")
        XCTAssertEqual(MemoryLayout<CyModuleInit>.offset(of: \CyModuleInit.reserved), 12, "CyModuleInit.reserved offset")
        XCTAssertEqual(MemoryLayout<CyModuleInit>.offset(of: \CyModuleInit.initialize), 16, "CyModuleInit.initialize offset")
        XCTAssertEqual(MemoryLayout<CyModuleInit>.offset(of: \CyModuleInit.shutdown), 24, "CyModuleInit.shutdown offset")
        XCTAssertEqual(MemoryLayout<CyModuleInit>.offset(of: \CyModuleInit.user_data), 32, "CyModuleInit.user_data offset")
    }

    /// The table itself. `Interface` reads entries by name through the imported struct, so if Swift
    /// laid `CyInterface` out differently from the engine, every call would go to the wrong entry.
    func testInterfaceTableSize() {
        XCTAssertEqual(MemoryLayout<CyInterface>.size, 2040,
                       "CyInterface size")
        XCTAssertEqual(Int(ABI.interfaceTableSize), MemoryLayout<CyInterface>.size,
                       "the generated table size and the imported one")
    }

    /// The math types, which have no C struct to mirror: the ABI carries them as the leading lanes
    /// of `CyVarPayload.as_f32x4`, so each must be exactly its lane count of contiguous floats.
    func testVectorLayout() {
        XCTAssertEqual(MemoryLayout<Quat>.size, 16, "Quat size")
        XCTAssertEqual(MemoryLayout<Quat>.alignment, 4, "Quat alignment")
        XCTAssertEqual(MemoryLayout<Quat>.offset(of: \Quat.x), 0, "Quat.x offset")
        XCTAssertEqual(MemoryLayout<Quat>.offset(of: \Quat.y), 4, "Quat.y offset")
        XCTAssertEqual(MemoryLayout<Quat>.offset(of: \Quat.z), 8, "Quat.z offset")
        XCTAssertEqual(MemoryLayout<Quat>.offset(of: \Quat.w), 12, "Quat.w offset")
        XCTAssertEqual(MemoryLayout<Vec2>.size, 8, "Vec2 size")
        XCTAssertEqual(MemoryLayout<Vec2>.alignment, 4, "Vec2 alignment")
        XCTAssertEqual(MemoryLayout<Vec2>.offset(of: \Vec2.x), 0, "Vec2.x offset")
        XCTAssertEqual(MemoryLayout<Vec2>.offset(of: \Vec2.y), 4, "Vec2.y offset")
        XCTAssertEqual(MemoryLayout<Vec3>.size, 12, "Vec3 size")
        XCTAssertEqual(MemoryLayout<Vec3>.alignment, 4, "Vec3 alignment")
        XCTAssertEqual(MemoryLayout<Vec3>.offset(of: \Vec3.x), 0, "Vec3.x offset")
        XCTAssertEqual(MemoryLayout<Vec3>.offset(of: \Vec3.y), 4, "Vec3.y offset")
        XCTAssertEqual(MemoryLayout<Vec3>.offset(of: \Vec3.z), 8, "Vec3.z offset")
        XCTAssertEqual(MemoryLayout<Vec4>.size, 16, "Vec4 size")
        XCTAssertEqual(MemoryLayout<Vec4>.alignment, 4, "Vec4 alignment")
        XCTAssertEqual(MemoryLayout<Vec4>.offset(of: \Vec4.x), 0, "Vec4.x offset")
        XCTAssertEqual(MemoryLayout<Vec4>.offset(of: \Vec4.y), 4, "Vec4.y offset")
        XCTAssertEqual(MemoryLayout<Vec4>.offset(of: \Vec4.z), 8, "Vec4.z offset")
        XCTAssertEqual(MemoryLayout<Vec4>.offset(of: \Vec4.w), 12, "Vec4.w offset")
        XCTAssertEqual(MemoryLayout<CyVarPayload>.size, 16, "the payload the vectors live in")
    }

    /// The overlay's version constants against the header's own macros, which the C importer brings
    /// across independently of the description. Two routes to the same three numbers; if they ever
    /// disagree, the overlay was generated from a different header than the one being compiled.
    func testVersionConstantsAgreeWithTheHeader() {
        XCTAssertEqual(ABI.major, CY_ABI_MAJOR)
        XCTAssertEqual(ABI.minor, CY_ABI_MINOR)
        XCTAssertEqual(ABI.patch, CY_ABI_PATCH)
    }

    /// The entry names, in order. A reorder in `CyInterface` is what `just quality-abi` refuses;
    /// this is the same claim from Swift's side, and it is what makes `ABI.entryNames` — which a
    /// diagnostic uses to say *which* entry a short table stops at — worth trusting.
    func testEntryNameCount() {
        XCTAssertEqual(ABI.entryNames.count, 253)
        XCTAssertEqual(ABI.entryNames.first, "log")
        XCTAssertEqual(ABI.entryNames.last, "play_state_restore")
    }
}
