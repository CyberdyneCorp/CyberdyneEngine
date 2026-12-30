// GENERATED FILE — DO NOT EDIT.
//
// Written by tools/gen/rust/sdk_gen.py from src/abi/include/cy/abi/cy_abi.h, through the
// description tools/abi/abi_describe.py produces and tools/abi/abi_gate.py diffs against
// src/abi/abi_baseline.json. Edit the C header or the generator; regenerate with
// `just build-editor --generate`, and `cargo test -p cy-editor-sdk` fails when this file is stale.

//! The C ABI as Rust sees it: `#[repr(C)]` mirrors, opaque handle tags, and the interface table.
//!
//! Nothing here is safe to use directly and nothing here is meant to be. The crate's `interface`
//! module wraps every entry, and the crate root wraps that in an API with no raw pointers in it.
//!
//! WHY THE MIRRORS ARE GENERATED HERE RATHER THAN BOUND BY bindgen. bindgen would need libclang on
//! every machine that builds the editor, would produce a different file for each host it ran on,
//! and would put a second reader of `cy_abi.h` in the repository. There is exactly one reader —
//! `tools/abi/abi_describe.py` — and the ABI gate, the committed baseline, the Swift overlay and
//! this file all come from its single parse. The layout it computes is asserted against the C
//! compiler by `src/abi/tests/test_layout.cpp` and against `rustc` by this crate's `layout` module.

#![allow(non_camel_case_types)]

/// The opaque type behind `CyEngine`.
///
/// A zero-sized member and no constructor: this type exists to give the pointer a name the compiler
/// can distinguish from every other handle's, so that passing a `CyWorld` where a `CyEngine` is
/// wanted does not compile. Nothing in Rust ever holds one of these by value.
#[repr(C)]
pub struct CyEngine_T {
    _private: [u8; 0],
}

/// `CyEngine` — an opaque handle. Null is the ABI's "no such thing".
pub type CyEngine = *mut CyEngine_T;

/// The opaque type behind `CyWorld`.
///
/// A zero-sized member and no constructor: this type exists to give the pointer a name the compiler
/// can distinguish from every other handle's, so that passing a `CyWorld` where a `CyEngine` is
/// wanted does not compile. Nothing in Rust ever holds one of these by value.
#[repr(C)]
pub struct CyWorld_T {
    _private: [u8; 0],
}

/// `CyWorld` — an opaque handle. Null is the ABI's "no such thing".
pub type CyWorld = *mut CyWorld_T;

/// The opaque type behind `CyBehaviourType`.
///
/// A zero-sized member and no constructor: this type exists to give the pointer a name the compiler
/// can distinguish from every other handle's, so that passing a `CyWorld` where a `CyEngine` is
/// wanted does not compile. Nothing in Rust ever holds one of these by value.
#[repr(C)]
pub struct CyBehaviourType_T {
    _private: [u8; 0],
}

/// `CyBehaviourType` — an opaque handle. Null is the ABI's "no such thing".
pub type CyBehaviourType = *mut CyBehaviourType_T;

/// The opaque type behind `CyServiceSession`.
///
/// A zero-sized member and no constructor: this type exists to give the pointer a name the compiler
/// can distinguish from every other handle's, so that passing a `CyWorld` where a `CyEngine` is
/// wanted does not compile. Nothing in Rust ever holds one of these by value.
#[repr(C)]
pub struct CyServiceSession_T {
    _private: [u8; 0],
}

/// `CyServiceSession` — an opaque handle. Null is the ABI's "no such thing".
pub type CyServiceSession = *mut CyServiceSession_T;

/// `CyInstance`, the ABI's alias for `void*`.
pub type CyInstance = *mut ::std::ffi::c_void;

/// `CyEntity`, the ABI's alias for `uint64_t`.
pub type CyEntity = u64;

/// `CyComponentTypeId`, the ABI's alias for `uint32_t`.
pub type CyComponentTypeId = u32;

/// `CyVarPayload` — 16 bytes, 8-byte aligned.
#[derive(Clone, Copy)]
#[repr(C)]
pub union CyVarPayload {
    /// `bool` at byte 0.
    pub as_bool: bool,
    /// `int64_t` at byte 0.
    pub as_i64: i64,
    /// `double` at byte 0.
    pub as_f64: f64,
    /// `float` at byte 0.
    pub as_f32: f32,
    /// `float[4]` at byte 0.
    pub as_f32x4: [f32; 4],
    /// `CyEntity` at byte 0.
    pub as_entity: CyEntity,
    /// `const void*` at byte 0.
    pub as_bytes: *const ::std::ffi::c_void,
}

/// `CyVar` — 32 bytes, 8-byte aligned.
#[derive(Clone, Copy)]
#[repr(C)]
pub struct CyVar {
    /// `uint32_t` at byte 0.
    pub r#type: u32,
    /// `uint32_t` at byte 4.
    pub flags: u32,
    /// `uint64_t` at byte 8.
    pub length: u64,
    /// `CyVarPayload` at byte 16.
    pub payload: CyVarPayload,
}

/// `CyFieldDesc` — 24 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyFieldDesc {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub r#type: u32,
    /// `uint32_t` at byte 8.
    pub offset: u32,
    /// `uint32_t` at byte 12.
    pub size: u32,
    /// `const char*` at byte 16.
    pub name: *const ::std::ffi::c_char,
}

/// `CyComponentTypeDesc` — 32 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyComponentTypeDesc {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub size: u32,
    /// `uint32_t` at byte 8.
    pub alignment: u32,
    /// `uint32_t` at byte 12.
    pub field_count: u32,
    /// `const char*` at byte 16.
    pub name: *const ::std::ffi::c_char,
    /// `const CyFieldDesc*` at byte 24.
    pub fields: *const CyFieldDesc,
}

/// `CyComponentInfo` — 24 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyComponentInfo {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub size: u32,
    /// `uint32_t` at byte 8.
    pub alignment: u32,
    /// `uint32_t` at byte 12.
    pub field_count: u32,
    /// `const char*` at byte 16.
    pub name: *const ::std::ffi::c_char,
}

/// `CyChunk` — 40 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyChunk {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub entity_count: u32,
    /// `const CyEntity*` at byte 8.
    pub entities: *const CyEntity,
    /// `void*` at byte 16.
    pub data: *mut ::std::ffi::c_void,
    /// `uint32_t` at byte 24.
    pub stride: u32,
    /// `uint32_t` at byte 28.
    pub archetype: u32,
    /// `uint64_t` at byte 32.
    pub epoch: u64,
}

/// `CyServiceRequest` — 40 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyServiceRequest {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub schema_version: u32,
    /// `uint64_t` at byte 8.
    pub request_id: u64,
    /// `const char*` at byte 16.
    pub operation: *const ::std::ffi::c_char,
    /// `const uint8_t*` at byte 24.
    pub payload: *const u8,
    /// `uint64_t` at byte 32.
    pub payload_size: u64,
}

/// `CyServiceEvent` — 40 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyServiceEvent {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub kind: u32,
    /// `uint64_t` at byte 8.
    pub request_id: u64,
    /// `uint32_t` at byte 16.
    pub schema_version: u32,
    /// `uint32_t` at byte 20.
    pub reserved: u32,
    /// `const uint8_t*` at byte 24.
    pub payload: *const u8,
    /// `uint64_t` at byte 32.
    pub payload_size: u64,
}

/// `CyUiElement`, the ABI's alias for `uint64_t`.
pub type CyUiElement = u64;

/// `CyUiEvent` — 40 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyUiEvent {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub kind: u32,
    /// `CyUiElement` at byte 8.
    pub element: CyUiElement,
    /// `CyEntity` at byte 16.
    pub owner: CyEntity,
    /// `float[2]` at byte 24.
    pub position: [f32; 2],
    /// `uint32_t` at byte 32.
    pub button: u32,
    /// `uint32_t` at byte 36.
    pub reserved: u32,
}

/// `CyCollisionEvent` — 64 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyCollisionEvent {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub phase: u32,
    /// `CyEntity` at byte 8.
    pub entity: CyEntity,
    /// `CyEntity` at byte 16.
    pub other: CyEntity,
    /// `uint32_t` at byte 24.
    pub trigger: u32,
    /// `uint32_t` at byte 28.
    pub point_count: u32,
    /// `float[3]` at byte 32.
    pub point: [f32; 3],
    /// `float[3]` at byte 44.
    pub normal: [f32; 3],
    /// `float` at byte 56.
    pub impulse: f32,
    /// `uint32_t` at byte 60.
    pub reserved: u32,
}

/// `CyExportDesc` — 40 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyExportDesc {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub r#type: u32,
    /// `uint32_t` at byte 8.
    pub flags: u32,
    /// `uint32_t` at byte 12.
    pub reserved: u32,
    /// `double` at byte 16.
    pub range_min: f64,
    /// `double` at byte 24.
    pub range_max: f64,
    /// `const char*` at byte 32.
    pub name: *const ::std::ffi::c_char,
}

/// `CyBehaviourVTable` — 152 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyBehaviourVTable {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub schema_version: u32,
    /// `CyInstance(*)(CyEngine, CyEntity, void*)` at byte 8.
    pub create:
        Option<unsafe extern "C" fn(CyEngine, CyEntity, *mut ::std::ffi::c_void) -> CyInstance>,
    /// `void(*)(CyInstance, void*)` at byte 16.
    pub destroy: Option<unsafe extern "C" fn(CyInstance, *mut ::std::ffi::c_void)>,
    /// `void(*)(CyInstance, float, void*)` at byte 24.
    pub fixed_update: Option<unsafe extern "C" fn(CyInstance, f32, *mut ::std::ffi::c_void)>,
    /// `uint32_t(*)(CyInstance, uint8_t*, uint32_t, void*)` at byte 32.
    pub serialize:
        Option<unsafe extern "C" fn(CyInstance, *mut u8, u32, *mut ::std::ffi::c_void) -> u32>,
    /// `int32_t(*)(CyInstance, const uint8_t*, uint32_t, uint32_t, void*)` at byte 40.
    pub deserialize: Option<
        unsafe extern "C" fn(CyInstance, *const u8, u32, u32, *mut ::std::ffi::c_void) -> i32,
    >,
    /// `void*` at byte 48.
    pub user_data: *mut ::std::ffi::c_void,
    /// `void(*)(CyInstance, float, void*)` at byte 56.
    pub frame_update: Option<unsafe extern "C" fn(CyInstance, f32, *mut ::std::ffi::c_void)>,
    /// `void(*)(CyInstance, void*)` at byte 64.
    pub enter_tree: Option<unsafe extern "C" fn(CyInstance, *mut ::std::ffi::c_void)>,
    /// `void(*)(CyInstance, void*)` at byte 72.
    pub ready: Option<unsafe extern "C" fn(CyInstance, *mut ::std::ffi::c_void)>,
    /// `void(*)(CyInstance, void*)` at byte 80.
    pub enable: Option<unsafe extern "C" fn(CyInstance, *mut ::std::ffi::c_void)>,
    /// `void(*)(CyInstance, void*)` at byte 88.
    pub disable: Option<unsafe extern "C" fn(CyInstance, *mut ::std::ffi::c_void)>,
    /// `void(*)(CyInstance, void*)` at byte 96.
    pub exit_tree: Option<unsafe extern "C" fn(CyInstance, *mut ::std::ffi::c_void)>,
    /// `void(*)(CyInstance, const CyUiEvent*, void*)` at byte 104.
    pub ui_event:
        Option<unsafe extern "C" fn(CyInstance, *const CyUiEvent, *mut ::std::ffi::c_void)>,
    /// `void(*)(CyInstance, const CyCollisionEvent*, void*)` at byte 112.
    pub collision:
        Option<unsafe extern "C" fn(CyInstance, *const CyCollisionEvent, *mut ::std::ffi::c_void)>,
    /// `uint32_t` at byte 120.
    pub export_count: u32,
    /// `uint32_t` at byte 124.
    pub reserved_exports: u32,
    /// `const CyExportDesc*` at byte 128.
    pub exports: *const CyExportDesc,
    /// `int32_t(*)(CyInstance, uint32_t, CyVar*, void*)` at byte 136.
    pub get_export:
        Option<unsafe extern "C" fn(CyInstance, u32, *mut CyVar, *mut ::std::ffi::c_void) -> i32>,
    /// `int32_t(*)(CyInstance, uint32_t, const CyVar*, void*)` at byte 144.
    pub set_export:
        Option<unsafe extern "C" fn(CyInstance, u32, *const CyVar, *mut ::std::ffi::c_void) -> i32>,
}

/// `CyBorrow` — 16 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyBorrow {
    /// `void*` at byte 0.
    pub data: *mut ::std::ffi::c_void,
    /// `uint64_t` at byte 8.
    pub epoch: u64,
}

/// `CyPose` — 28 bytes, 4-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyPose {
    /// `float[3]` at byte 0.
    pub position: [f32; 3],
    /// `float[4]` at byte 12.
    pub rotation: [f32; 4],
}

/// `CyRay` — 28 bytes, 4-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyRay {
    /// `float[3]` at byte 0.
    pub origin: [f32; 3],
    /// `float[3]` at byte 12.
    pub direction: [f32; 3],
    /// `float` at byte 24.
    pub max_distance: f32,
}

/// `CyTime` — 48 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyTime {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub phase: u32,
    /// `uint64_t` at byte 8.
    pub tick: u64,
    /// `double` at byte 16.
    pub fixed_delta: f64,
    /// `double` at byte 24.
    pub frame_delta: f64,
    /// `double` at byte 32.
    pub interpolation: f64,
    /// `uint32_t` at byte 40.
    pub flags: u32,
    /// `uint32_t` at byte 44.
    pub reserved: u32,
}

/// `CyInputAction`, the ABI's alias for `uint32_t`.
pub type CyInputAction = u32;

/// `CyInputContext`, the ABI's alias for `uint64_t`.
pub type CyInputContext = u64;

/// `CyInputActionState` — 32 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyInputActionState {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub flags: u32,
    /// `float[3]` at byte 8.
    pub value: [f32; 3],
    /// `uint16_t` at byte 20.
    pub press_count: u16,
    /// `uint16_t` at byte 22.
    pub release_count: u16,
    /// `uint64_t` at byte 24.
    pub tick: u64,
}

/// `CyInputPointer` — 48 bytes, 4-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyInputPointer {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub flags: u32,
    /// `uint32_t` at byte 8.
    pub buttons: u32,
    /// `uint32_t` at byte 12.
    pub buttons_pressed: u32,
    /// `uint32_t` at byte 16.
    pub buttons_released: u32,
    /// `float[2]` at byte 20.
    pub position: [f32; 2],
    /// `float[2]` at byte 28.
    pub delta: [f32; 2],
    /// `float[2]` at byte 36.
    pub wheel: [f32; 2],
    /// `uint32_t` at byte 44.
    pub reserved: u32,
}

/// `CyCamera`, the ABI's alias for `uint64_t`.
pub type CyCamera = u64;

/// `CyCameraView` — 68 bytes, 4-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyCameraView {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub flags: u32,
    /// `CyPose` at byte 8.
    pub pose: CyPose,
    /// `float` at byte 36.
    pub vertical_fov: f32,
    /// `float` at byte 40.
    pub ortho_height: f32,
    /// `float` at byte 44.
    pub near_plane: f32,
    /// `float` at byte 48.
    pub far_plane: f32,
    /// `float[4]` at byte 52.
    pub viewport: [f32; 4],
}

/// `CyScreenPoint` — 16 bytes, 4-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyScreenPoint {
    /// `float[2]` at byte 0.
    pub position: [f32; 2],
    /// `float` at byte 8.
    pub depth: f32,
    /// `uint32_t` at byte 12.
    pub flags: u32,
}

/// `CyCameraTarget` — 48 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyCameraTarget {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub flags: u32,
    /// `CyEntity` at byte 8.
    pub entity: CyEntity,
    /// `float[3]` at byte 16.
    pub position: [f32; 3],
    /// `float` at byte 28.
    pub yaw: f32,
    /// `float` at byte 32.
    pub pitch: f32,
    /// `float` at byte 36.
    pub distance: f32,
    /// `float` at byte 40.
    pub blend_seconds: f32,
    /// `uint32_t` at byte 44.
    pub reserved: u32,
}

/// `CyShape` — 24 bytes, 4-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyShape {
    /// `uint32_t` at byte 0.
    pub kind: u32,
    /// `float` at byte 4.
    pub radius: f32,
    /// `float` at byte 8.
    pub half_height: f32,
    /// `float[3]` at byte 12.
    pub half_extents: [f32; 3],
}

/// `CyQueryFilter` — 32 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyQueryFilter {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub layer: u32,
    /// `uint32_t` at byte 8.
    pub mask: u32,
    /// `uint32_t` at byte 12.
    pub flags: u32,
    /// `const CyEntity*` at byte 16.
    pub ignore: *const CyEntity,
    /// `uint32_t` at byte 24.
    pub ignore_count: u32,
    /// `uint32_t` at byte 28.
    pub reserved: u32,
}

/// `CyPhysicsHit` — 48 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyPhysicsHit {
    /// `uint32_t` at byte 0.
    pub flags: u32,
    /// `uint32_t` at byte 4.
    pub reserved: u32,
    /// `CyEntity` at byte 8.
    pub entity: CyEntity,
    /// `float[3]` at byte 16.
    pub point: [f32; 3],
    /// `float[3]` at byte 28.
    pub normal: [f32; 3],
    /// `float` at byte 40.
    pub distance: f32,
    /// `float` at byte 44.
    pub fraction: f32,
}

/// `CyNavQuery`, the ABI's alias for `uint64_t`.
pub type CyNavQuery = u64;

/// `CyNavPathRequest` — 64 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyNavPathRequest {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub world: u32,
    /// `float[3]` at byte 8.
    pub start: [f32; 3],
    /// `float[3]` at byte 20.
    pub end: [f32; 3],
    /// `float[3]` at byte 32.
    pub extents: [f32; 3],
    /// `uint32_t` at byte 44.
    pub node_budget: u32,
    /// `uint64_t` at byte 48.
    pub area_mask: u64,
    /// `uint64_t` at byte 56.
    pub capabilities: u64,
}

/// `CyNavPathResult` — 24 bytes, 4-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyNavPathResult {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub flags: u32,
    /// `uint32_t` at byte 8.
    pub point_count: u32,
    /// `uint32_t` at byte 12.
    pub state: u32,
    /// `float` at byte 16.
    pub cost: f32,
    /// `float` at byte 20.
    pub length: f32,
}

/// `CyNavAgentParams` — 48 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyNavAgentParams {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub world: u32,
    /// `float` at byte 8.
    pub radius: f32,
    /// `float` at byte 12.
    pub height: f32,
    /// `float` at byte 16.
    pub max_speed: f32,
    /// `float` at byte 20.
    pub max_acceleration: f32,
    /// `float` at byte 24.
    pub arrival_distance: f32,
    /// `uint32_t` at byte 28.
    pub priority: u32,
    /// `uint64_t` at byte 32.
    pub area_mask: u64,
    /// `uint64_t` at byte 40.
    pub capabilities: u64,
}

/// `CyNavAgentState` — 56 bytes, 4-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyNavAgentState {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub status: u32,
    /// `uint32_t` at byte 8.
    pub flags: u32,
    /// `uint32_t` at byte 12.
    pub reserved: u32,
    /// `float[3]` at byte 16.
    pub position: [f32; 3],
    /// `float[3]` at byte 28.
    pub velocity: [f32; 3],
    /// `float[3]` at byte 40.
    pub target: [f32; 3],
    /// `float` at byte 52.
    pub remaining_distance: f32,
}

/// `CyCombatSpec` — 72 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyCombatSpec {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub flags: u32,
    /// `uint32_t` at byte 8.
    pub side: u32,
    /// `uint32_t` at byte 12.
    pub health: u32,
    /// `uint32_t` at byte 16.
    pub armour: u32,
    /// `uint32_t` at byte 20.
    pub damage: u32,
    /// `float` at byte 24.
    pub cooldown: f32,
    /// `float` at byte 28.
    pub range: f32,
    /// `float` at byte 32.
    pub sight: f32,
    /// `float[2]` at byte 36.
    pub half_extents: [f32; 2],
    /// `uint32_t` at byte 44.
    pub reserved: u32,
    /// `float` at byte 48.
    pub height: f32,
    /// `float` at byte 52.
    pub projectile_speed: f32,
    /// `float` at byte 56.
    pub projectile_arc: f32,
    /// `float` at byte 60.
    pub projectile_rise: f32,
    /// `CyEntity` at byte 64.
    pub projectile: CyEntity,
}

/// `CyCombatOrder` — 32 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyCombatOrder {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub kind: u32,
    /// `CyEntity` at byte 8.
    pub target: CyEntity,
    /// `float[3]` at byte 16.
    pub point: [f32; 3],
    /// `float` at byte 28.
    pub spacing: f32,
}

/// `CyCombatState` — 40 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyCombatState {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub flags: u32,
    /// `uint32_t` at byte 8.
    pub side: u32,
    /// `uint32_t` at byte 12.
    pub stance: u32,
    /// `uint32_t` at byte 16.
    pub health: u32,
    /// `uint32_t` at byte 20.
    pub max_health: u32,
    /// `uint32_t` at byte 24.
    pub cooldown: u32,
    /// `uint32_t` at byte 28.
    pub kills: u32,
    /// `CyEntity` at byte 32.
    pub target: CyEntity,
}

/// `CyAudioCue`, the ABI's alias for `uint64_t`.
pub type CyAudioCue = u64;

/// `CyAudioBus`, the ABI's alias for `uint64_t`.
pub type CyAudioBus = u64;

/// `CyAudioVoice`, the ABI's alias for `uint64_t`.
pub type CyAudioVoice = u64;

/// `CyAudioPlay` — 56 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyAudioPlay {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub flags: u32,
    /// `CyAudioCue` at byte 8.
    pub cue: CyAudioCue,
    /// `CyEntity` at byte 16.
    pub attach_to: CyEntity,
    /// `CyAudioBus` at byte 24.
    pub bus: CyAudioBus,
    /// `float[3]` at byte 32.
    pub position: [f32; 3],
    /// `float` at byte 44.
    pub volume: f32,
    /// `float` at byte 48.
    pub pitch: f32,
    /// `float` at byte 52.
    pub fade_in_seconds: f32,
}

/// `CyPrefab`, the ABI's alias for `uint64_t`.
pub type CyPrefab = u64;

/// `CySpawnParams` — 56 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CySpawnParams {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub flags: u32,
    /// `CyEntity` at byte 8.
    pub parent: CyEntity,
    /// `CyPose` at byte 16.
    pub pose: CyPose,
    /// `float[3]` at byte 44.
    pub scale: [f32; 3],
}

/// `CySystemAccess` — 8 bytes, 4-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CySystemAccess {
    /// `CyComponentTypeId` at byte 0.
    pub component: CyComponentTypeId,
    /// `uint32_t` at byte 4.
    pub mode: u32,
}

/// `CySystemDesc` — 48 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CySystemDesc {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub stage: u32,
    /// `const char*` at byte 8.
    pub name: *const ::std::ffi::c_char,
    /// `const CySystemAccess*` at byte 16.
    pub access: *const CySystemAccess,
    /// `uint32_t` at byte 24.
    pub access_count: u32,
    /// `uint32_t` at byte 28.
    pub reserved: u32,
    /// `void(*)(CyEngine, CyWorld, void*)` at byte 32.
    pub run: Option<unsafe extern "C" fn(CyEngine, CyWorld, *mut ::std::ffi::c_void)>,
    /// `void*` at byte 40.
    pub user_data: *mut ::std::ffi::c_void,
}

/// `CyCharacterDesc` — 76 bytes, 4-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyCharacterDesc {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub flags: u32,
    /// `float` at byte 8.
    pub radius: f32,
    /// `float` at byte 12.
    pub height: f32,
    /// `float` at byte 16.
    pub max_slope_radians: f32,
    /// `float` at byte 20.
    pub step_offset: f32,
    /// `float` at byte 24.
    pub skin_width: f32,
    /// `float` at byte 28.
    pub gravity_scale: f32,
    /// `float` at byte 32.
    pub mass: f32,
    /// `float` at byte 36.
    pub push_force: f32,
    /// `uint32_t` at byte 40.
    pub layer: u32,
    /// `uint32_t` at byte 44.
    pub mask: u32,
    /// `CyPose` at byte 48.
    pub start: CyPose,
}

/// `CyCharacterInput` — 24 bytes, 4-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyCharacterInput {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub flags: u32,
    /// `float[3]` at byte 8.
    pub desired_velocity: [f32; 3],
    /// `float` at byte 20.
    pub jump_speed: f32,
}

/// `CyCharacterState` — 72 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyCharacterState {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub ground: u32,
    /// `uint32_t` at byte 8.
    pub flags: u32,
    /// `uint32_t` at byte 12.
    pub reserved: u32,
    /// `CyEntity` at byte 16.
    pub ground_entity: CyEntity,
    /// `float[3]` at byte 24.
    pub position: [f32; 3],
    /// `float[3]` at byte 36.
    pub velocity: [f32; 3],
    /// `float[3]` at byte 48.
    pub ground_normal: [f32; 3],
    /// `float[3]` at byte 60.
    pub platform_velocity: [f32; 3],
}

/// `CyUiElementDesc` — 24 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyUiElementDesc {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub kind: u32,
    /// `const char*` at byte 8.
    pub name: *const ::std::ffi::c_char,
    /// `CyEntity` at byte 16.
    pub owner: CyEntity,
}

/// `CyUiLayout` — 144 bytes, 4-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyUiLayout {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub model: u32,
    /// `uint32_t` at byte 8.
    pub direction: u32,
    /// `uint32_t` at byte 12.
    pub justify: u32,
    /// `uint32_t` at byte 16.
    pub align: u32,
    /// `uint32_t` at byte 20.
    pub self_align: u32,
    /// `uint32_t` at byte 24.
    pub flags: u32,
    /// `float` at byte 28.
    pub gap: f32,
    /// `float[2]` at byte 32.
    pub preferred: [f32; 2],
    /// `float[2]` at byte 40.
    pub minimum: [f32; 2],
    /// `float[2]` at byte 48.
    pub maximum: [f32; 2],
    /// `float[4]` at byte 56.
    pub margin: [f32; 4],
    /// `float[4]` at byte 72.
    pub padding: [f32; 4],
    /// `float` at byte 88.
    pub flex_grow: f32,
    /// `float` at byte 92.
    pub flex_shrink: f32,
    /// `float` at byte 96.
    pub aspect_ratio: f32,
    /// `float[2]` at byte 100.
    pub anchor_min: [f32; 2],
    /// `float[2]` at byte 108.
    pub anchor_max: [f32; 2],
    /// `float[2]` at byte 116.
    pub offset_min: [f32; 2],
    /// `float[2]` at byte 124.
    pub offset_max: [f32; 2],
    /// `uint16_t` at byte 132.
    pub grid_column: u16,
    /// `uint16_t` at byte 134.
    pub grid_row: u16,
    /// `uint16_t` at byte 136.
    pub grid_column_span: u16,
    /// `uint16_t` at byte 138.
    pub grid_row_span: u16,
    /// `uint16_t` at byte 140.
    pub grid_columns: u16,
    /// `uint16_t` at byte 142.
    pub reserved: u16,
}

/// `CyUiStyle` — 32 bytes, 4-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyUiStyle {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub flags: u32,
    /// `uint32_t` at byte 8.
    pub background: u32,
    /// `uint32_t` at byte 12.
    pub border_colour: u32,
    /// `uint32_t` at byte 16.
    pub accent: u32,
    /// `float` at byte 20.
    pub border_width: f32,
    /// `float` at byte 24.
    pub corner_radius: f32,
    /// `uint32_t` at byte 28.
    pub reserved: u32,
}

/// `CyAnimatorDesc` — 32 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyAnimatorDesc {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub flags: u32,
    /// `const char*` at byte 8.
    pub rig: *const ::std::ffi::c_char,
    /// `uint32_t` at byte 16.
    pub tier: u32,
    /// `uint32_t` at byte 20.
    pub root_motion: u32,
    /// `float` at byte 24.
    pub play_rate: f32,
    /// `uint32_t` at byte 28.
    pub reserved: u32,
}

/// `CyAnimatorState` — 32 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyAnimatorState {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub flags: u32,
    /// `uint64_t` at byte 8.
    pub state: u64,
    /// `uint64_t` at byte 16.
    pub target: u64,
    /// `float` at byte 24.
    pub blend_weight: f32,
    /// `float` at byte 28.
    pub state_time: f32,
}

/// `CyAnimationEvent` — 24 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyAnimationEvent {
    /// `CyEntity` at byte 0.
    pub entity: CyEntity,
    /// `uint64_t` at byte 8.
    pub name: u64,
    /// `float` at byte 16.
    pub normalised_time: f32,
    /// `float` at byte 20.
    pub parameter: f32,
}

/// `CyRootMotion` — 52 bytes, 4-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyRootMotion {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub contacts: u32,
    /// `float[3]` at byte 8.
    pub translation: [f32; 3],
    /// `float[4]` at byte 20.
    pub rotation: [f32; 4],
    /// `float` at byte 36.
    pub distance: f32,
    /// `float[3]` at byte 40.
    pub travelled: [f32; 3],
}

/// `CyFixed`, the ABI's alias for `int64_t`.
pub type CyFixed = i64;

/// `CyAngle`, the ABI's alias for `uint32_t`.
pub type CyAngle = u32;

/// `CyFixedVec2` — 16 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyFixedVec2 {
    /// `CyFixed` at byte 0.
    pub x: CyFixed,
    /// `CyFixed` at byte 8.
    pub y: CyFixed,
}

/// `CyFixedVec3` — 24 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyFixedVec3 {
    /// `CyFixed` at byte 0.
    pub x: CyFixed,
    /// `CyFixed` at byte 8.
    pub y: CyFixed,
    /// `CyFixed` at byte 16.
    pub z: CyFixed,
}

/// `CyFixedQuat` — 32 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyFixedQuat {
    /// `CyFixed` at byte 0.
    pub x: CyFixed,
    /// `CyFixed` at byte 8.
    pub y: CyFixed,
    /// `CyFixed` at byte 16.
    pub z: CyFixed,
    /// `CyFixed` at byte 24.
    pub w: CyFixed,
}

/// `CyLockstepUnitDesc` — 48 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyLockstepUnitDesc {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub group: u32,
    /// `CyEntity` at byte 8.
    pub entity: CyEntity,
    /// `CyFixedVec2` at byte 16.
    pub position: CyFixedVec2,
    /// `CyFixed` at byte 32.
    pub radius: CyFixed,
    /// `CyFixed` at byte 40.
    pub max_speed: CyFixed,
}

/// `CyLockstepOrder` — 32 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyLockstepOrder {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub kind: u32,
    /// `uint32_t` at byte 8.
    pub group: u32,
    /// `uint32_t` at byte 12.
    pub reserved: u32,
    /// `CyFixedVec2` at byte 16.
    pub target: CyFixedVec2,
}

/// `CyLockstepUnit` — 64 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyLockstepUnit {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub group: u32,
    /// `CyEntity` at byte 8.
    pub entity: CyEntity,
    /// `CyFixedVec2` at byte 16.
    pub position: CyFixedVec2,
    /// `CyFixedVec2` at byte 32.
    pub velocity: CyFixedVec2,
    /// `CyFixed` at byte 48.
    pub height: CyFixed,
    /// `CyAngle` at byte 56.
    pub heading: CyAngle,
    /// `uint32_t` at byte 60.
    pub flags: u32,
}

/// `CyLockstepStatus` — 48 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyLockstepStatus {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub units: u32,
    /// `uint64_t` at byte 8.
    pub tick: u64,
    /// `uint64_t` at byte 16.
    pub commands: u64,
    /// `uint64_t` at byte 24.
    pub state_hash: u64,
    /// `uint64_t` at byte 32.
    pub digest: u64,
    /// `uint32_t` at byte 40.
    pub kernel_version: u32,
    /// `uint32_t` at byte 44.
    pub disagreements: u32,
}

/// `CyGiSettings` — 24 bytes, 4-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyGiSettings {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub mode: u32,
    /// `uint32_t` at byte 8.
    pub quality: u32,
    /// `uint32_t` at byte 12.
    pub tier: u32,
    /// `uint32_t` at byte 16.
    pub flags: u32,
    /// `float` at byte 20.
    pub budget_ms: f32,
}

/// `CyGiVolumeDesc` — 72 bytes, 4-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyGiVolumeDesc {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub sets: u32,
    /// `float[3]` at byte 8.
    pub bounds_min: [f32; 3],
    /// `float[3]` at byte 20.
    pub bounds_max: [f32; 3],
    /// `int32_t` at byte 32.
    pub priority: i32,
    /// `float` at byte 36.
    pub blend_distance: f32,
    /// `float` at byte 40.
    pub weight: f32,
    /// `uint32_t` at byte 44.
    pub quality: u32,
    /// `float` at byte 48.
    pub probe_density: f32,
    /// `float` at byte 52.
    pub update_rate: f32,
    /// `float` at byte 56.
    pub diffuse_intensity: f32,
    /// `float` at byte 60.
    pub specular_intensity: f32,
    /// `uint32_t` at byte 64.
    pub tier: u32,
    /// `float` at byte 68.
    pub far_field_metres: f32,
}

/// `CyGiVolume`, the ABI's alias for `uint64_t`.
pub type CyGiVolume = u64;

/// `CyGiIrradiance` — 32 bytes, 4-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyGiIrradiance {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub flags: u32,
    /// `float[3]` at byte 8.
    pub radiance: [f32; 3],
    /// `float` at byte 20.
    pub luminance: f32,
    /// `float` at byte 24.
    pub confidence: f32,
    /// `uint32_t` at byte 28.
    pub source: u32,
}

/// `CyGiStatus` — 48 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyGiStatus {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub world_tier: u32,
    /// `float` at byte 8.
    pub convergence: f32,
    /// `float` at byte 12.
    pub measured_ms: f32,
    /// `float` at byte 16.
    pub allocation_ms: f32,
    /// `uint32_t` at byte 20.
    pub volumes: u32,
    /// `uint32_t` at byte 24.
    pub objects: u32,
    /// `uint32_t` at byte 28.
    pub promoted_lights: u32,
    /// `uint32_t` at byte 32.
    pub emitters: u32,
    /// `uint32_t` at byte 36.
    pub disabled_emitters: u32,
    /// `uint64_t` at byte 40.
    pub frame: u64,
}

/// `CyFogVision` — 24 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyFogVision {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub team: u32,
    /// `CyFixed` at byte 8.
    pub reveal_radius: CyFixed,
    /// `uint32_t` at byte 16.
    pub flags: u32,
    /// `uint32_t` at byte 20.
    pub reserved: u32,
}

/// `CyFogStatus` — 40 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyFogStatus {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub width: u32,
    /// `uint32_t` at byte 8.
    pub height: u32,
    /// `uint32_t` at byte 12.
    pub units: u32,
    /// `uint64_t` at byte 16.
    pub tick: u64,
    /// `uint32_t` at byte 24.
    pub visible_cells: u32,
    /// `uint32_t` at byte 28.
    pub ghosts: u32,
    /// `uint64_t` at byte 32.
    pub digest: u64,
}

/// `CyLightDesc` — 96 bytes, 4-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyLightDesc {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub kind: u32,
    /// `CyPose` at byte 8.
    pub pose: CyPose,
    /// `float[3]` at byte 36.
    pub color: [f32; 3],
    /// `float` at byte 48.
    pub intensity: f32,
    /// `float` at byte 52.
    pub range: f32,
    /// `float` at byte 56.
    pub inner_cone: f32,
    /// `float` at byte 60.
    pub outer_cone: f32,
    /// `float[2]` at byte 64.
    pub size: [f32; 2],
    /// `float` at byte 72.
    pub lifetime: f32,
    /// `uint32_t` at byte 76.
    pub fade: u32,
    /// `uint32_t` at byte 80.
    pub flags: u32,
    /// `uint32_t` at byte 84.
    pub layer_mask: u32,
    /// `uint32_t[2]` at byte 88.
    pub reserved: [u32; 2],
}

/// `CyLight`, the ABI's alias for `uint64_t`.
pub type CyLight = u64;

/// `CyLightStatus` — 40 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyLightStatus {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub live: u32,
    /// `uint32_t` at byte 8.
    pub capacity: u32,
    /// `uint32_t` at byte 12.
    pub reserved: u32,
    /// `uint64_t` at byte 16.
    pub spawned: u64,
    /// `uint64_t` at byte 24.
    pub expired: u64,
    /// `uint64_t` at byte 32.
    pub refused: u64,
}

/// `CyUiWidgetDesc` — 96 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyUiWidgetDesc {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub kind: u32,
    /// `const char*` at byte 8.
    pub id: *const ::std::ffi::c_char,
    /// `const char*` at byte 16.
    pub classes: *const ::std::ffi::c_char,
    /// `const char*` at byte 24.
    pub text: *const ::std::ffi::c_char,
    /// `const char*` at byte 32.
    pub placeholder: *const ::std::ffi::c_char,
    /// `const char*` at byte 40.
    pub title: *const ::std::ffi::c_char,
    /// `const char* const*` at byte 48.
    pub items: *const *const ::std::ffi::c_char,
    /// `uint32_t` at byte 56.
    pub item_count: u32,
    /// `uint32_t` at byte 60.
    pub flags: u32,
    /// `float` at byte 64.
    pub value: f32,
    /// `float` at byte 68.
    pub minimum: f32,
    /// `float` at byte 72.
    pub maximum: f32,
    /// `float` at byte 76.
    pub step: f32,
    /// `uint32_t` at byte 80.
    pub columns: u32,
    /// `float` at byte 84.
    pub row_height: f32,
    /// `CyEntity` at byte 88.
    pub owner: CyEntity,
}

/// `CyUiDocumentDesc` — 40 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyUiDocumentDesc {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub reserved: u32,
    /// `const char*` at byte 8.
    pub text: *const ::std::ffi::c_char,
    /// `uint64_t` at byte 16.
    pub text_size: u64,
    /// `const char*` at byte 24.
    pub path: *const ::std::ffi::c_char,
    /// `CyEntity` at byte 32.
    pub owner: CyEntity,
}

/// `CyUiAnimation` — 40 bytes, 4-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyUiAnimation {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub property: u32,
    /// `float` at byte 8.
    pub from: f32,
    /// `float` at byte 12.
    pub to: f32,
    /// `uint32_t` at byte 16.
    pub from_colour: u32,
    /// `uint32_t` at byte 20.
    pub to_colour: u32,
    /// `float` at byte 24.
    pub duration: f32,
    /// `float` at byte 28.
    pub delay: f32,
    /// `uint32_t` at byte 32.
    pub easing: u32,
    /// `uint32_t` at byte 36.
    pub flags: u32,
}

/// `CyFirstPersonDesc` — 96 bytes, 4-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyFirstPersonDesc {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub flags: u32,
    /// `float` at byte 8.
    pub look_sensitivity: f32,
    /// `float` at byte 12.
    pub aim_sensitivity: f32,
    /// `float` at byte 16.
    pub pitch_limit: f32,
    /// `float` at byte 20.
    pub hip_fov: f32,
    /// `float` at byte 24.
    pub aim_fov: f32,
    /// `float` at byte 28.
    pub hip_viewmodel_fov: f32,
    /// `float` at byte 32.
    pub aim_viewmodel_fov: f32,
    /// `float` at byte 36.
    pub aim_half_life: f32,
    /// `float` at byte 40.
    pub bob_stride: f32,
    /// `float` at byte 44.
    pub bob_vertical: f32,
    /// `float` at byte 48.
    pub bob_lateral: f32,
    /// `float` at byte 52.
    pub bob_reference_speed: f32,
    /// `float` at byte 56.
    pub recoil_frequency: f32,
    /// `float` at byte 60.
    pub recoil_damping: f32,
    /// `float` at byte 64.
    pub recoil_camera_share: f32,
    /// `float` at byte 68.
    pub motion_reduction: f32,
    /// `float[3]` at byte 72.
    pub hip_offset: [f32; 3],
    /// `float[3]` at byte 84.
    pub aim_offset: [f32; 3],
}

/// `CyFirstPersonInput` — 24 bytes, 4-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyFirstPersonInput {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub flags: u32,
    /// `float[2]` at byte 8.
    pub look: [f32; 2],
    /// `float` at byte 16.
    pub move_speed: f32,
    /// `uint32_t` at byte 20.
    pub reserved: u32,
}

/// `CyFirstPersonState` — 96 bytes, 4-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyFirstPersonState {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `float` at byte 4.
    pub yaw: f32,
    /// `float` at byte 8.
    pub pitch: f32,
    /// `float[2]` at byte 12.
    pub recoil: [f32; 2],
    /// `float` at byte 20.
    pub aim: f32,
    /// `float` at byte 24.
    pub fov: f32,
    /// `float` at byte 28.
    pub viewmodel_fov: f32,
    /// `float[3]` at byte 32.
    pub eye_offset: [f32; 3],
    /// `CyPose` at byte 44.
    pub weapon: CyPose,
    /// `float[3]` at byte 72.
    pub view_aim: [f32; 3],
    /// `float[3]` at byte 84.
    pub weapon_aim: [f32; 3],
}

/// `CyViewmodelDesc` — 32 bytes, 4-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyViewmodelDesc {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub layers: u32,
    /// `float` at byte 8.
    pub fov: f32,
    /// `float` at byte 12.
    pub near_plane: f32,
    /// `float` at byte 16.
    pub far_plane: f32,
    /// `float` at byte 20.
    pub depth_fraction: f32,
    /// `uint32_t` at byte 24.
    pub flags: u32,
    /// `uint32_t` at byte 28.
    pub reserved: u32,
}

/// `CyFootPlacement` — 68 bytes, 4-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyFootPlacement {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub flags: u32,
    /// `float` at byte 8.
    pub pelvis: f32,
    /// `float[2]` at byte 12.
    pub offset: [f32; 2],
    /// `float[6]` at byte 20.
    pub ground: [f32; 6],
    /// `float[6]` at byte 44.
    pub normal: [f32; 6],
}

/// `CyEffect`, the ABI's alias for `uint64_t`.
pub type CyEffect = u64;

/// `CyEffectPlay` — 64 bytes, 4-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyEffectPlay {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub parameter_count: u32,
    /// `float[3]` at byte 8.
    pub position: [f32; 3],
    /// `float` at byte 20.
    pub scale: f32,
    /// `float[8]` at byte 24.
    pub parameters: [f32; 8],
    /// `uint32_t[2]` at byte 56.
    pub reserved: [u32; 2],
}

/// `CyDecalMaterial`, the ABI's alias for `uint64_t`.
pub type CyDecalMaterial = u64;

/// `CyDecalDesc` — 88 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyDecalDesc {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub reserved0: u32,
    /// `CyDecalMaterial` at byte 8.
    pub material: CyDecalMaterial,
    /// `CyPose` at byte 16.
    pub pose: CyPose,
    /// `float[3]` at byte 44.
    pub half_extent: [f32; 3],
    /// `float` at byte 56.
    pub importance: f32,
    /// `int32_t` at byte 60.
    pub sort_order: i32,
    /// `float` at byte 64.
    pub fade_angle: f32,
    /// `float` at byte 68.
    pub fade_start: f32,
    /// `float` at byte 72.
    pub fade_end: f32,
    /// `uint32_t[2]` at byte 76.
    pub reserved: [u32; 2],
}

/// `CyDecal`, the ABI's alias for `uint64_t`.
pub type CyDecal = u64;

/// `CyDecalStatus` — 32 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyDecalStatus {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub live: u32,
    /// `uint32_t` at byte 8.
    pub capacity: u32,
    /// `uint32_t` at byte 12.
    pub reserved: u32,
    /// `uint64_t` at byte 16.
    pub spawned: u64,
    /// `uint64_t` at byte 24.
    pub evicted: u64,
}

/// `CyLockstepCombatDesc` — 64 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyLockstepCombatDesc {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub team: u32,
    /// `uint32_t` at byte 8.
    pub health: u32,
    /// `uint32_t` at byte 12.
    pub armour: u32,
    /// `uint32_t` at byte 16.
    pub weapon: u32,
    /// `uint32_t` at byte 20.
    pub damage: u32,
    /// `uint32_t` at byte 24.
    pub cooldown: u32,
    /// `uint32_t` at byte 28.
    pub reserved: u32,
    /// `CyFixed` at byte 32.
    pub range: CyFixed,
    /// `CyFixed` at byte 40.
    pub sight: CyFixed,
    /// `CyFixed` at byte 48.
    pub projectile_speed: CyFixed,
    /// `CyFixed` at byte 56.
    pub splash: CyFixed,
}

/// `CyLockstepStructureDesc` — 48 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyLockstepStructureDesc {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub team: u32,
    /// `CyEntity` at byte 8.
    pub entity: CyEntity,
    /// `CyFixedVec2` at byte 16.
    pub position: CyFixedVec2,
    /// `CyFixed` at byte 32.
    pub radius: CyFixed,
    /// `uint32_t` at byte 40.
    pub health: u32,
    /// `uint32_t` at byte 44.
    pub armour: u32,
}

/// `CyLockstepCombatant` — 48 bytes, 4-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyLockstepCombatant {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub flags: u32,
    /// `uint32_t` at byte 8.
    pub team: u32,
    /// `uint32_t` at byte 12.
    pub health: u32,
    /// `uint32_t` at byte 16.
    pub max_health: u32,
    /// `uint32_t` at byte 20.
    pub armour: u32,
    /// `uint32_t` at byte 24.
    pub cooldown: u32,
    /// `uint32_t` at byte 28.
    pub kills: u32,
    /// `uint32_t` at byte 32.
    pub stance: u32,
    /// `uint32_t` at byte 36.
    pub target_kind: u32,
    /// `uint32_t` at byte 40.
    pub target: u32,
    /// `uint32_t` at byte 44.
    pub reserved: u32,
}

/// `CyLockstepStructure` — 48 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyLockstepStructure {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub team: u32,
    /// `CyEntity` at byte 8.
    pub entity: CyEntity,
    /// `CyFixedVec2` at byte 16.
    pub position: CyFixedVec2,
    /// `CyFixed` at byte 32.
    pub radius: CyFixed,
    /// `uint32_t` at byte 40.
    pub health: u32,
    /// `uint32_t` at byte 44.
    pub max_health: u32,
}

/// `CyLockstepEvent` — 80 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyLockstepEvent {
    /// `uint64_t` at byte 0.
    pub sequence: u64,
    /// `uint64_t` at byte 8.
    pub tick: u64,
    /// `uint32_t` at byte 16.
    pub kind: u32,
    /// `uint32_t` at byte 20.
    pub unit: u32,
    /// `uint32_t` at byte 24.
    pub target_kind: u32,
    /// `uint32_t` at byte 28.
    pub target: u32,
    /// `uint32_t` at byte 32.
    pub amount: u32,
    /// `uint32_t` at byte 36.
    pub health: u32,
    /// `uint32_t` at byte 40.
    pub projectile: u32,
    /// `uint32_t` at byte 44.
    pub team: u32,
    /// `CyFixedVec2` at byte 48.
    pub position: CyFixedVec2,
    /// `CyFixedVec2` at byte 64.
    pub toward: CyFixedVec2,
}

/// `CyLockstepProjectile` — 80 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyLockstepProjectile {
    /// `uint32_t` at byte 0.
    pub id: u32,
    /// `uint32_t` at byte 4.
    pub shooter: u32,
    /// `uint32_t` at byte 8.
    pub team: u32,
    /// `uint32_t` at byte 12.
    pub target_kind: u32,
    /// `uint32_t` at byte 16.
    pub target: u32,
    /// `uint32_t` at byte 20.
    pub reserved: u32,
    /// `uint64_t` at byte 24.
    pub launched: u64,
    /// `CyFixedVec2` at byte 32.
    pub origin: CyFixedVec2,
    /// `CyFixedVec2` at byte 48.
    pub position: CyFixedVec2,
    /// `CyFixedVec2` at byte 64.
    pub aim: CyFixedVec2,
}

/// `CyInputRebind` — 116 bytes, 4-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyInputRebind {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub status: u32,
    /// `CyInputAction` at byte 8.
    pub action: CyInputAction,
    /// `uint32_t` at byte 12.
    pub scheme: u32,
    /// `uint32_t` at byte 16.
    pub slot: u32,
    /// `char[32]` at byte 20.
    pub control: [::std::ffi::c_char; 32],
    /// `char[64]` at byte 52.
    pub conflict: [::std::ffi::c_char; 64],
}

/// `CyVideoSettings` — 24 bytes, 4-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyVideoSettings {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub width: u32,
    /// `uint32_t` at byte 8.
    pub height: u32,
    /// `uint32_t` at byte 12.
    pub quality: u32,
    /// `uint32_t` at byte 16.
    pub upscale: u32,
    /// `uint32_t` at byte 20.
    pub flags: u32,
}

/// `CyVideoMode` — 8 bytes, 4-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyVideoMode {
    /// `uint32_t` at byte 0.
    pub width: u32,
    /// `uint32_t` at byte 4.
    pub height: u32,
}

/// `CyAudioTrack`, the ABI's alias for `uint64_t`.
pub type CyAudioTrack = u64;

/// `CyAudioStream`, the ABI's alias for `uint64_t`.
pub type CyAudioStream = u64;

/// `CyAudioStreamPlay` — 48 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyAudioStreamPlay {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub flags: u32,
    /// `CyAudioTrack` at byte 8.
    pub track: CyAudioTrack,
    /// `CyAudioBus` at byte 16.
    pub bus: CyAudioBus,
    /// `CyAudioStream` at byte 24.
    pub crossfade_from: CyAudioStream,
    /// `float` at byte 32.
    pub volume: f32,
    /// `float` at byte 36.
    pub fade_seconds: f32,
    /// `double` at byte 40.
    pub start_seconds: f64,
}

/// `CyAudioStreamState` — 32 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyAudioStreamState {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub flags: u32,
    /// `double` at byte 8.
    pub position_seconds: f64,
    /// `double` at byte 16.
    pub duration_seconds: f64,
    /// `float` at byte 24.
    pub gain: f32,
    /// `uint32_t` at byte 28.
    pub underruns: u32,
}

/// `CyNetPlayer`, the ABI's alias for `uint32_t`.
pub type CyNetPlayer = u32;

/// `CyNetLaunch` — 112 bytes, 4-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyNetLaunch {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub request: u32,
    /// `uint32_t` at byte 8.
    pub max_players: u32,
    /// `uint16_t` at byte 12.
    pub port: u16,
    /// `uint16_t` at byte 14.
    pub reserved: u16,
    /// `char[64]` at byte 16.
    pub address: [::std::ffi::c_char; 64],
    /// `uint8_t[32]` at byte 80.
    pub server_key: [u8; 32],
}

/// `CyNetField` — 16 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyNetField {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub audience: u32,
    /// `const char*` at byte 8.
    pub name: *const ::std::ffi::c_char,
}

/// `CyNetSessionDesc` — 104 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyNetSessionDesc {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub max_players: u32,
    /// `CyEntity` at byte 8.
    pub avatar: CyEntity,
    /// `float` at byte 16.
    pub radius: f32,
    /// `float` at byte 20.
    pub height: f32,
    /// `float` at byte 24.
    pub min_height: f32,
    /// `float` at byte 28.
    pub eye_below_top: f32,
    /// `uint32_t` at byte 32.
    pub layer: u32,
    /// `uint32_t` at byte 36.
    pub mask: u32,
    /// `float` at byte 40.
    pub interpolation_delay: f32,
    /// `float` at byte 44.
    pub rewind_window: f32,
    /// `const float*` at byte 48.
    pub spawns: *const f32,
    /// `uint32_t` at byte 56.
    pub spawn_count: u32,
    /// `uint16_t` at byte 60.
    pub port: u16,
    /// `uint16_t` at byte 62.
    pub reserved: u16,
    /// `const char*` at byte 64.
    pub address: *const ::std::ffi::c_char,
    /// `uint8_t[32]` at byte 72.
    pub server_key: [u8; 32],
}

/// `CyNetStatus` — 120 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyNetStatus {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub role: u32,
    /// `uint32_t` at byte 8.
    pub phase: u32,
    /// `CyNetPlayer` at byte 12.
    pub local_player: CyNetPlayer,
    /// `uint32_t` at byte 16.
    pub players: u32,
    /// `uint32_t` at byte 20.
    pub round_trip_ms: u32,
    /// `uint32_t` at byte 24.
    pub loss_per_mille: u32,
    /// `uint32_t` at byte 28.
    pub refusal: u32,
    /// `uint64_t` at byte 32.
    pub tick: u64,
    /// `uint64_t` at byte 40.
    pub bytes_in: u64,
    /// `uint64_t` at byte 48.
    pub bytes_out: u64,
    /// `uint64_t` at byte 56.
    pub predicted: u64,
    /// `uint64_t` at byte 64.
    pub corrected: u64,
    /// `uint64_t` at byte 72.
    pub replayed: u64,
    /// `uint64_t` at byte 80.
    pub shots_refused: u64,
    /// `uint8_t[32]` at byte 88.
    pub server_key: [u8; 32],
}

/// `CyNetPlayerInfo` — 48 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyNetPlayerInfo {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `CyNetPlayer` at byte 4.
    pub player: CyNetPlayer,
    /// `uint32_t` at byte 8.
    pub flags: u32,
    /// `uint32_t` at byte 12.
    pub reserved: u32,
    /// `CyEntity` at byte 16.
    pub entity: CyEntity,
    /// `float[3]` at byte 24.
    pub position: [f32; 3],
    /// `float` at byte 36.
    pub yaw: f32,
    /// `float` at byte 40.
    pub pitch: f32,
    /// `float` at byte 44.
    pub height: f32,
}

/// `CyNetInput` — 64 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyNetInput {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub buttons: u32,
    /// `float[2]` at byte 8.
    pub velocity: [f32; 2],
    /// `float` at byte 16.
    pub jump_speed: f32,
    /// `float` at byte 20.
    pub height: f32,
    /// `float[3]` at byte 24.
    pub aim_origin: [f32; 3],
    /// `float[3]` at byte 36.
    pub aim_direction: [f32; 3],
    /// `uint32_t` at byte 48.
    pub sequence: u32,
    /// `uint32_t` at byte 52.
    pub reserved: u32,
    /// `uint64_t` at byte 56.
    pub tick: u64,
}

/// `CyNetShot` — 24 bytes, 4-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyNetShot {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `CyNetPlayer` at byte 4.
    pub player: CyNetPlayer,
    /// `float` at byte 8.
    pub range: f32,
    /// `uint32_t` at byte 12.
    pub layer: u32,
    /// `uint32_t` at byte 16.
    pub mask: u32,
    /// `uint32_t` at byte 20.
    pub reserved: u32,
}

/// `CyNetHit` — 56 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyNetHit {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub kind: u32,
    /// `CyNetPlayer` at byte 8.
    pub player: CyNetPlayer,
    /// `uint32_t` at byte 12.
    pub flags: u32,
    /// `CyEntity` at byte 16.
    pub entity: CyEntity,
    /// `float[3]` at byte 24.
    pub point: [f32; 3],
    /// `float[3]` at byte 36.
    pub normal: [f32; 3],
    /// `float` at byte 48.
    pub distance: f32,
    /// `uint32_t` at byte 52.
    pub reserved: u32,
}

/// `CyNetEvent` — 64 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyNetEvent {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub r#type: u32,
    /// `CyNetPlayer` at byte 8.
    pub from: CyNetPlayer,
    /// `CyNetPlayer` at byte 12.
    pub to: CyNetPlayer,
    /// `float[8]` at byte 16.
    pub values: [f32; 8],
    /// `uint64_t` at byte 48.
    pub number: u64,
    /// `uint64_t` at byte 56.
    pub tick: u64,
}

/// `CyNetControl` — 24 bytes, 4-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyNetControl {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub flags: u32,
    /// `float[3]` at byte 8.
    pub feet: [f32; 3],
    /// `uint32_t` at byte 20.
    pub reserved: u32,
}

/// `CyNetMatchStatus` — 96 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyNetMatchStatus {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub role: u32,
    /// `uint32_t` at byte 8.
    pub phase: u32,
    /// `uint32_t` at byte 12.
    pub end: u32,
    /// `uint32_t` at byte 16.
    pub flags: u32,
    /// `uint32_t` at byte 20.
    pub local_slot: u32,
    /// `uint32_t` at byte 24.
    pub local_team: u32,
    /// `uint32_t` at byte 28.
    pub slot_count: u32,
    /// `uint32_t` at byte 32.
    pub input_delay_ticks: u32,
    /// `uint32_t` at byte 36.
    pub round_trip_ms: u32,
    /// `uint32_t` at byte 40.
    pub paused_by: u32,
    /// `uint32_t` at byte 44.
    pub tick_rate: u32,
    /// `uint64_t` at byte 48.
    pub tick: u64,
    /// `uint64_t` at byte 56.
    pub frontier: u64,
    /// `uint64_t` at byte 64.
    pub seed: u64,
    /// `uint64_t` at byte 72.
    pub bytes_in: u64,
    /// `uint64_t` at byte 80.
    pub bytes_out: u64,
    /// `float` at byte 88.
    pub mean_latency_ms: f32,
    /// `float` at byte 92.
    pub worst_latency_ms: f32,
}

/// `CyNetMatchSlot` — 44 bytes, 4-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyNetMatchSlot {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub kind: u32,
    /// `uint32_t` at byte 8.
    pub team: u32,
    /// `uint32_t` at byte 12.
    pub flags: u32,
    /// `uint32_t` at byte 16.
    pub round_trip_ms: u32,
    /// `char[24]` at byte 20.
    pub name: [::std::ffi::c_char; 24],
}

/// `CyNetDesyncReport` — 136 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyNetDesyncReport {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub flags: u32,
    /// `uint32_t` at byte 8.
    pub slot: u32,
    /// `uint32_t` at byte 12.
    pub against: u32,
    /// `uint64_t` at byte 16.
    pub tick: u64,
    /// `uint64_t` at byte 24.
    pub entity: u64,
    /// `uint64_t` at byte 32.
    pub component: u64,
    /// `uint64_t` at byte 40.
    pub field: u64,
    /// `int64_t` at byte 48.
    pub diverged_value: i64,
    /// `int64_t` at byte 56.
    pub agreed_value: i64,
    /// `uint64_t` at byte 64.
    pub diverged_hash: u64,
    /// `uint64_t` at byte 72.
    pub agreed_hash: u64,
    /// `uint32_t` at byte 80.
    pub probes: u32,
    /// `uint32_t` at byte 84.
    pub reserved: u32,
    /// `char[24]` at byte 88.
    pub component_name: [::std::ffi::c_char; 24],
    /// `char[24]` at byte 112.
    pub field_name: [::std::ffi::c_char; 24],
}

/// `CyInterfaceHeader` — 16 bytes, 4-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyInterfaceHeader {
    /// `uint32_t` at byte 0.
    pub abi_major: u32,
    /// `uint32_t` at byte 4.
    pub abi_minor: u32,
    /// `uint32_t` at byte 8.
    pub abi_patch: u32,
    /// `uint32_t` at byte 12.
    pub table_size: u32,
}

/// `CyInterface` — 2040 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyInterface {
    /// `CyInterfaceHeader` at byte 0.
    pub header: CyInterfaceHeader,
    /// `void(*)(CyEngine, uint32_t, const char*)` at byte 16.
    pub log: Option<unsafe extern "C" fn(CyEngine, u32, *const ::std::ffi::c_char)>,
    /// `const char*(*)()` at byte 24.
    pub get_last_error: Option<unsafe extern "C" fn() -> *const ::std::ffi::c_char>,
    /// `CyResult(*)()` at byte 32.
    pub get_last_error_code: Option<unsafe extern "C" fn() -> i32>,
    /// `void(*)(CyResult, const char*)` at byte 40.
    pub set_last_error: Option<unsafe extern "C" fn(i32, *const ::std::ffi::c_char)>,
    /// `CyVar(*)(CyEngine, const char*, uint64_t)` at byte 48.
    pub var_make_string:
        Option<unsafe extern "C" fn(CyEngine, *const ::std::ffi::c_char, u64) -> CyVar>,
    /// `CyVar(*)(CyEngine, const void*, uint64_t)` at byte 56.
    pub var_make_bytes:
        Option<unsafe extern "C" fn(CyEngine, *const ::std::ffi::c_void, u64) -> CyVar>,
    /// `CyVar(*)(const CyVar*)` at byte 64.
    pub var_clone: Option<unsafe extern "C" fn(*const CyVar) -> CyVar>,
    /// `void(*)(CyVar*)` at byte 72.
    pub var_release: Option<unsafe extern "C" fn(*mut CyVar)>,
    /// `uint64_t(*)(CyEngine)` at byte 80.
    pub var_live_count: Option<unsafe extern "C" fn(CyEngine) -> u64>,
    /// `CyWorld(*)(CyEngine)` at byte 88.
    pub engine_world: Option<unsafe extern "C" fn(CyEngine) -> CyWorld>,
    /// `CyEntity(*)(CyWorld)` at byte 96.
    pub world_create_entity: Option<unsafe extern "C" fn(CyWorld) -> CyEntity>,
    /// `CyResult(*)(CyWorld, CyEntity)` at byte 104.
    pub world_destroy_entity: Option<unsafe extern "C" fn(CyWorld, CyEntity) -> i32>,
    /// `bool(*)(CyWorld, CyEntity)` at byte 112.
    pub world_entity_alive: Option<unsafe extern "C" fn(CyWorld, CyEntity) -> bool>,
    /// `uint64_t(*)(CyWorld)` at byte 120.
    pub world_epoch: Option<unsafe extern "C" fn(CyWorld) -> u64>,
    /// `CyComponentTypeId(*)(CyWorld, const CyComponentTypeDesc*)` at byte 128.
    pub world_register_component:
        Option<unsafe extern "C" fn(CyWorld, *const CyComponentTypeDesc) -> CyComponentTypeId>,
    /// `CyComponentTypeId(*)(CyWorld, const char*)` at byte 136.
    pub world_find_component:
        Option<unsafe extern "C" fn(CyWorld, *const ::std::ffi::c_char) -> CyComponentTypeId>,
    /// `CyResult(*)(CyWorld, CyEntity, CyComponentTypeId, const void*)` at byte 144.
    pub world_add_component: Option<
        unsafe extern "C" fn(
            CyWorld,
            CyEntity,
            CyComponentTypeId,
            *const ::std::ffi::c_void,
        ) -> i32,
    >,
    /// `CyResult(*)(CyWorld, CyEntity, CyComponentTypeId)` at byte 152.
    pub world_remove_component:
        Option<unsafe extern "C" fn(CyWorld, CyEntity, CyComponentTypeId) -> i32>,
    /// `bool(*)(CyWorld, CyEntity, CyComponentTypeId)` at byte 160.
    pub world_has_component:
        Option<unsafe extern "C" fn(CyWorld, CyEntity, CyComponentTypeId) -> bool>,
    /// `CyBorrow(*)(CyWorld, CyEntity, CyComponentTypeId)` at byte 168.
    pub world_borrow_component:
        Option<unsafe extern "C" fn(CyWorld, CyEntity, CyComponentTypeId) -> CyBorrow>,
    /// `bool(*)(CyWorld, CyBorrow)` at byte 176.
    pub borrow_valid: Option<unsafe extern "C" fn(CyWorld, CyBorrow) -> bool>,
    /// `CyResult(*)(CyWorld, CyEntity, CyComponentTypeId, uint32_t, CyVar*)` at byte 184.
    pub component_get_var:
        Option<unsafe extern "C" fn(CyWorld, CyEntity, CyComponentTypeId, u32, *mut CyVar) -> i32>,
    /// `CyResult(*)(CyWorld, CyEntity, CyComponentTypeId, uint32_t, const CyVar*)` at byte 192.
    pub component_set_var: Option<
        unsafe extern "C" fn(CyWorld, CyEntity, CyComponentTypeId, u32, *const CyVar) -> i32,
    >,
    /// `CyResult(*)(CyWorld, CyEntity, CyComponentTypeId, uint32_t, float*)` at byte 200.
    pub component_get_f32:
        Option<unsafe extern "C" fn(CyWorld, CyEntity, CyComponentTypeId, u32, *mut f32) -> i32>,
    /// `CyResult(*)(CyWorld, CyEntity, CyComponentTypeId, uint32_t, float)` at byte 208.
    pub component_set_f32:
        Option<unsafe extern "C" fn(CyWorld, CyEntity, CyComponentTypeId, u32, f32) -> i32>,
    /// `CyResult(*)(CyWorld, CyEntity, CyComponentTypeId, uint32_t, float*)` at byte 216.
    pub component_get_vec3:
        Option<unsafe extern "C" fn(CyWorld, CyEntity, CyComponentTypeId, u32, *mut f32) -> i32>,
    /// `CyResult(*)(CyWorld, CyEntity, CyComponentTypeId, uint32_t, const float*)` at byte 224.
    pub component_set_vec3:
        Option<unsafe extern "C" fn(CyWorld, CyEntity, CyComponentTypeId, u32, *const f32) -> i32>,
    /// `CyBehaviourType(*)(CyEngine, const char*, const CyBehaviourVTable*)` at byte 232.
    pub register_behaviour: Option<
        unsafe extern "C" fn(
            CyEngine,
            *const ::std::ffi::c_char,
            *const CyBehaviourVTable,
        ) -> CyBehaviourType,
    >,
    /// `CyBehaviourType(*)(CyEngine, const char*)` at byte 240.
    pub find_behaviour:
        Option<unsafe extern "C" fn(CyEngine, *const ::std::ffi::c_char) -> CyBehaviourType>,
    /// `uint32_t(*)(CyBehaviourType)` at byte 248.
    pub behaviour_generation: Option<unsafe extern "C" fn(CyBehaviourType) -> u32>,
    /// `uint32_t(*)(CyWorld)` at byte 256.
    pub world_component_count: Option<unsafe extern "C" fn(CyWorld) -> u32>,
    /// `CyResult(*)(CyWorld, CyComponentTypeId, CyComponentInfo*)` at byte 264.
    pub world_component_info:
        Option<unsafe extern "C" fn(CyWorld, CyComponentTypeId, *mut CyComponentInfo) -> i32>,
    /// `CyResult(*)(CyWorld, CyComponentTypeId, uint32_t, CyFieldDesc*)` at byte 272.
    pub world_component_field:
        Option<unsafe extern "C" fn(CyWorld, CyComponentTypeId, u32, *mut CyFieldDesc) -> i32>,
    /// `CyEntity(*)(CyWorld, CyEntity)` at byte 280.
    pub world_parent: Option<unsafe extern "C" fn(CyWorld, CyEntity) -> CyEntity>,
    /// `CyResult(*)(CyWorld, CyEntity, CyEntity)` at byte 288.
    pub world_set_parent: Option<unsafe extern "C" fn(CyWorld, CyEntity, CyEntity) -> i32>,
    /// `uint32_t(*)(CyWorld, CyEntity)` at byte 296.
    pub world_child_count: Option<unsafe extern "C" fn(CyWorld, CyEntity) -> u32>,
    /// `CyEntity(*)(CyWorld, CyEntity, uint32_t)` at byte 304.
    pub world_child: Option<unsafe extern "C" fn(CyWorld, CyEntity, u32) -> CyEntity>,
    /// `CyResult(*)(CyWorld, CyComponentTypeId, CyChunk*, uint32_t, uint32_t*)` at byte 312.
    pub world_chunks: Option<
        unsafe extern "C" fn(CyWorld, CyComponentTypeId, *mut CyChunk, u32, *mut u32) -> i32,
    >,
    /// `CyResult(*)(CyEngine, CyServiceSession*)` at byte 320.
    pub service_open: Option<unsafe extern "C" fn(CyEngine, *mut CyServiceSession) -> i32>,
    /// `void(*)(CyEngine, CyServiceSession)` at byte 328.
    pub service_close: Option<unsafe extern "C" fn(CyEngine, CyServiceSession)>,
    /// `CyResult(*)(CyEngine, CyServiceSession, const CyServiceRequest*)` at byte 336.
    pub service_submit:
        Option<unsafe extern "C" fn(CyEngine, CyServiceSession, *const CyServiceRequest) -> i32>,
    /// `CyResult(*)(CyEngine, CyServiceSession, uint64_t)` at byte 344.
    pub service_cancel: Option<unsafe extern "C" fn(CyEngine, CyServiceSession, u64) -> i32>,
    /// `CyResult(*)(CyEngine, CyServiceSession, CyServiceEvent*, bool*)` at byte 352.
    pub service_poll: Option<
        unsafe extern "C" fn(CyEngine, CyServiceSession, *mut CyServiceEvent, *mut bool) -> i32,
    >,
    /// `CyResult(*)(CyEngine, CyTime*)` at byte 360.
    pub time_get: Option<unsafe extern "C" fn(CyEngine, *mut CyTime) -> i32>,
    /// `CyResult(*)(CyEngine, const char*, CyInputAction*)` at byte 368.
    pub input_find_action: Option<
        unsafe extern "C" fn(CyEngine, *const ::std::ffi::c_char, *mut CyInputAction) -> i32,
    >,
    /// `CyResult(*)(CyEngine, uint32_t, CyInputAction, CyInputActionState*)` at byte 376.
    pub input_action_state:
        Option<unsafe extern "C" fn(CyEngine, u32, CyInputAction, *mut CyInputActionState) -> i32>,
    /// `CyResult(*)(CyEngine, uint32_t, const char*, CyInputActionState*)` at byte 384.
    pub input_action_state_by_name: Option<
        unsafe extern "C" fn(
            CyEngine,
            u32,
            *const ::std::ffi::c_char,
            *mut CyInputActionState,
        ) -> i32,
    >,
    /// `CyResult(*)(CyEngine, uint32_t, CyInputPointer*)` at byte 392.
    pub input_pointer: Option<unsafe extern "C" fn(CyEngine, u32, *mut CyInputPointer) -> i32>,
    /// `CyResult(*)(CyEngine, uint32_t, uint32_t*)` at byte 400.
    pub input_modifiers: Option<unsafe extern "C" fn(CyEngine, u32, *mut u32) -> i32>,
    /// `CyResult(*)(CyEngine, const char*, CyInputContext*)` at byte 408.
    pub input_find_context: Option<
        unsafe extern "C" fn(CyEngine, *const ::std::ffi::c_char, *mut CyInputContext) -> i32,
    >,
    /// `CyResult(*)(CyEngine, uint32_t, CyInputContext, int32_t)` at byte 416.
    pub input_push_context: Option<unsafe extern "C" fn(CyEngine, u32, CyInputContext, i32) -> i32>,
    /// `CyResult(*)(CyEngine, uint32_t, CyInputContext)` at byte 424.
    pub input_pop_context: Option<unsafe extern "C" fn(CyEngine, u32, CyInputContext) -> i32>,
    /// `CyResult(*)(CyEngine, CyCamera*)` at byte 432.
    pub camera_active: Option<unsafe extern "C" fn(CyEngine, *mut CyCamera) -> i32>,
    /// `CyResult(*)(CyEngine, CyCamera, CyCameraView*)` at byte 440.
    pub camera_view: Option<unsafe extern "C" fn(CyEngine, CyCamera, *mut CyCameraView) -> i32>,
    /// `CyResult(*)(CyEngine, CyCamera, const float*, CyRay*)` at byte 448.
    pub camera_screen_to_ray:
        Option<unsafe extern "C" fn(CyEngine, CyCamera, *const f32, *mut CyRay) -> i32>,
    /// `CyResult(*)(CyEngine, CyCamera, const float*, uint32_t, CyScreenPoint*)` at byte 456.
    pub camera_world_to_screen: Option<
        unsafe extern "C" fn(CyEngine, CyCamera, *const f32, u32, *mut CyScreenPoint) -> i32,
    >,
    /// `CyResult(*)(CyEngine, CyCamera, const CyCameraTarget*)` at byte 464.
    pub camera_set_target:
        Option<unsafe extern "C" fn(CyEngine, CyCamera, *const CyCameraTarget) -> i32>,
    /// `CyResult(*)(CyEngine, CyCamera, const CyPose*)` at byte 472.
    pub camera_set_pose: Option<unsafe extern "C" fn(CyEngine, CyCamera, *const CyPose) -> i32>,
    /// `CyResult(*)(CyEngine, CyCamera)` at byte 480.
    pub camera_clear_pose: Option<unsafe extern "C" fn(CyEngine, CyCamera) -> i32>,
    /// `CyResult(*)(CyEngine, const CyRay*, const CyQueryFilter*, CyPhysicsHit*, bool*)` at byte 488.
    pub physics_raycast: Option<
        unsafe extern "C" fn(
            CyEngine,
            *const CyRay,
            *const CyQueryFilter,
            *mut CyPhysicsHit,
            *mut bool,
        ) -> i32,
    >,
    /// `CyResult(*)(CyEngine, const CyRay*, const CyQueryFilter*, CyPhysicsHit*, uint32_t, uint32_t*)` at byte 496.
    pub physics_raycast_all: Option<
        unsafe extern "C" fn(
            CyEngine,
            *const CyRay,
            *const CyQueryFilter,
            *mut CyPhysicsHit,
            u32,
            *mut u32,
        ) -> i32,
    >,
    /// `CyResult(*)(CyEngine, const CyShape*, const CyPose*, const float*, float, const CyQueryFilter*, CyPhysicsHit*, bool*)` at byte 504.
    pub physics_shape_cast: Option<
        unsafe extern "C" fn(
            CyEngine,
            *const CyShape,
            *const CyPose,
            *const f32,
            f32,
            *const CyQueryFilter,
            *mut CyPhysicsHit,
            *mut bool,
        ) -> i32,
    >,
    /// `CyResult(*)(CyEngine, const CyShape*, const CyPose*, const CyQueryFilter*, CyEntity*, uint32_t, uint32_t*)` at byte 512.
    pub physics_overlap: Option<
        unsafe extern "C" fn(
            CyEngine,
            *const CyShape,
            *const CyPose,
            *const CyQueryFilter,
            *mut CyEntity,
            u32,
            *mut u32,
        ) -> i32,
    >,
    /// `CyResult(*)(CyEngine, const CyNavPathRequest*, float*, uint32_t, CyNavPathResult*)` at byte 520.
    pub nav_find_path: Option<
        unsafe extern "C" fn(
            CyEngine,
            *const CyNavPathRequest,
            *mut f32,
            u32,
            *mut CyNavPathResult,
        ) -> i32,
    >,
    /// `CyResult(*)(CyEngine, const CyNavPathRequest*, CyNavQuery*)` at byte 528.
    pub nav_request_path:
        Option<unsafe extern "C" fn(CyEngine, *const CyNavPathRequest, *mut CyNavQuery) -> i32>,
    /// `CyResult(*)(CyEngine, CyNavQuery, float*, uint32_t, CyNavPathResult*)` at byte 536.
    pub nav_poll_path: Option<
        unsafe extern "C" fn(CyEngine, CyNavQuery, *mut f32, u32, *mut CyNavPathResult) -> i32,
    >,
    /// `CyResult(*)(CyEngine, CyNavQuery)` at byte 544.
    pub nav_cancel_path: Option<unsafe extern "C" fn(CyEngine, CyNavQuery) -> i32>,
    /// `CyResult(*)(CyEngine, CyEntity, const CyNavAgentParams*)` at byte 552.
    pub nav_agent_configure:
        Option<unsafe extern "C" fn(CyEngine, CyEntity, *const CyNavAgentParams) -> i32>,
    /// `CyResult(*)(CyEngine, CyEntity, const float*)` at byte 560.
    pub nav_agent_move_to: Option<unsafe extern "C" fn(CyEngine, CyEntity, *const f32) -> i32>,
    /// `CyResult(*)(CyEngine, CyEntity)` at byte 568.
    pub nav_agent_stop: Option<unsafe extern "C" fn(CyEngine, CyEntity) -> i32>,
    /// `CyResult(*)(CyEngine, CyEntity, CyNavAgentState*)` at byte 576.
    pub nav_agent_state:
        Option<unsafe extern "C" fn(CyEngine, CyEntity, *mut CyNavAgentState) -> i32>,
    /// `CyResult(*)(CyEngine, const char*, CyAudioCue*)` at byte 584.
    pub audio_find_cue:
        Option<unsafe extern "C" fn(CyEngine, *const ::std::ffi::c_char, *mut CyAudioCue) -> i32>,
    /// `CyResult(*)(CyEngine, const CyAudioPlay*, CyAudioVoice*)` at byte 592.
    pub audio_play:
        Option<unsafe extern "C" fn(CyEngine, *const CyAudioPlay, *mut CyAudioVoice) -> i32>,
    /// `CyResult(*)(CyEngine, CyAudioVoice, float)` at byte 600.
    pub audio_stop: Option<unsafe extern "C" fn(CyEngine, CyAudioVoice, f32) -> i32>,
    /// `bool(*)(CyEngine, CyAudioVoice)` at byte 608.
    pub audio_voice_playing: Option<unsafe extern "C" fn(CyEngine, CyAudioVoice) -> bool>,
    /// `CyResult(*)(CyEngine, const char*, CyAudioBus*)` at byte 616.
    pub audio_find_bus:
        Option<unsafe extern "C" fn(CyEngine, *const ::std::ffi::c_char, *mut CyAudioBus) -> i32>,
    /// `CyResult(*)(CyEngine, CyAudioBus, float, float)` at byte 624.
    pub audio_set_bus_volume: Option<unsafe extern "C" fn(CyEngine, CyAudioBus, f32, f32) -> i32>,
    /// `CyResult(*)(CyEngine, const char*, CyPrefab*)` at byte 632.
    pub spawn_resolve:
        Option<unsafe extern "C" fn(CyEngine, *const ::std::ffi::c_char, *mut CyPrefab) -> i32>,
    /// `CyResult(*)(CyEngine, CyPrefab, const CySpawnParams*, CyEntity*)` at byte 640.
    pub spawn_instantiate: Option<
        unsafe extern "C" fn(CyEngine, CyPrefab, *const CySpawnParams, *mut CyEntity) -> i32,
    >,
    /// `CyResult(*)(CyEngine, CyPrefab, CyEntity, const CyPose*, uint32_t, CyEntity*)` at byte 648.
    pub spawn_instantiate_many: Option<
        unsafe extern "C" fn(
            CyEngine,
            CyPrefab,
            CyEntity,
            *const CyPose,
            u32,
            *mut CyEntity,
        ) -> i32,
    >,
    /// `CyResult(*)(CyEngine, CyEntity)` at byte 656.
    pub spawn_destroy: Option<unsafe extern "C" fn(CyEngine, CyEntity) -> i32>,
    /// `CyResult(*)(CyEngine, CyEntity, const char*, const char*, const CyVar*)` at byte 664.
    pub vfx_effect_parameter_set: Option<
        unsafe extern "C" fn(
            CyEngine,
            CyEntity,
            *const ::std::ffi::c_char,
            *const ::std::ffi::c_char,
            *const CyVar,
        ) -> i32,
    >,
    /// `CyResult(*)(CyEngine, CyEntity, const char*, const char*, CyVar*)` at byte 672.
    pub vfx_effect_parameter_get: Option<
        unsafe extern "C" fn(
            CyEngine,
            CyEntity,
            *const ::std::ffi::c_char,
            *const ::std::ffi::c_char,
            *mut CyVar,
        ) -> i32,
    >,
    /// `CyResult(*)(CyEngine, const CySystemDesc*)` at byte 680.
    pub register_system: Option<unsafe extern "C" fn(CyEngine, *const CySystemDesc) -> i32>,
    /// `CyResult(*)(CyEngine, CyEntity, const char*, CyEntity*)` at byte 688.
    pub node_find: Option<
        unsafe extern "C" fn(CyEngine, CyEntity, *const ::std::ffi::c_char, *mut CyEntity) -> i32,
    >,
    /// `CyResult(*)(CyEngine, CyEntity, const float*)` at byte 696.
    pub physics_apply_force: Option<unsafe extern "C" fn(CyEngine, CyEntity, *const f32) -> i32>,
    /// `CyResult(*)(CyEngine, CyEntity, const float*, const float*)` at byte 704.
    pub physics_apply_impulse:
        Option<unsafe extern "C" fn(CyEngine, CyEntity, *const f32, *const f32) -> i32>,
    /// `CyResult(*)(CyEngine, CyEntity, const float*)` at byte 712.
    pub physics_apply_torque: Option<unsafe extern "C" fn(CyEngine, CyEntity, *const f32) -> i32>,
    /// `CyResult(*)(CyEngine, CyEntity, const float*, const float*)` at byte 720.
    pub physics_set_velocity:
        Option<unsafe extern "C" fn(CyEngine, CyEntity, *const f32, *const f32) -> i32>,
    /// `CyResult(*)(CyEngine, CyEntity, float*, float*)` at byte 728.
    pub physics_get_velocity:
        Option<unsafe extern "C" fn(CyEngine, CyEntity, *mut f32, *mut f32) -> i32>,
    /// `CyResult(*)(CyEngine, CyEntity, const CyCharacterDesc*)` at byte 736.
    pub character_create:
        Option<unsafe extern "C" fn(CyEngine, CyEntity, *const CyCharacterDesc) -> i32>,
    /// `CyResult(*)(CyEngine, CyEntity)` at byte 744.
    pub character_destroy: Option<unsafe extern "C" fn(CyEngine, CyEntity) -> i32>,
    /// `CyResult(*)(CyEngine, CyEntity, const CyCharacterInput*)` at byte 752.
    pub character_move:
        Option<unsafe extern "C" fn(CyEngine, CyEntity, *const CyCharacterInput) -> i32>,
    /// `CyResult(*)(CyEngine, CyEntity, CyCharacterState*)` at byte 760.
    pub character_state:
        Option<unsafe extern "C" fn(CyEngine, CyEntity, *mut CyCharacterState) -> i32>,
    /// `CyResult(*)(CyEngine, CyUiElement*)` at byte 768.
    pub ui_root: Option<unsafe extern "C" fn(CyEngine, *mut CyUiElement) -> i32>,
    /// `CyResult(*)(CyEngine, CyUiElement, const CyUiElementDesc*, CyUiElement*)` at byte 776.
    pub ui_create: Option<
        unsafe extern "C" fn(
            CyEngine,
            CyUiElement,
            *const CyUiElementDesc,
            *mut CyUiElement,
        ) -> i32,
    >,
    /// `CyResult(*)(CyEngine, CyUiElement)` at byte 784.
    pub ui_destroy: Option<unsafe extern "C" fn(CyEngine, CyUiElement) -> i32>,
    /// `CyResult(*)(CyEngine, CyUiElement, const CyUiLayout*)` at byte 792.
    pub ui_set_layout:
        Option<unsafe extern "C" fn(CyEngine, CyUiElement, *const CyUiLayout) -> i32>,
    /// `CyResult(*)(CyEngine, CyUiElement, const CyUiStyle*)` at byte 800.
    pub ui_set_style: Option<unsafe extern "C" fn(CyEngine, CyUiElement, *const CyUiStyle) -> i32>,
    /// `CyResult(*)(CyEngine, CyUiElement, const char*, uint32_t, uint32_t)` at byte 808.
    pub ui_set_text: Option<
        unsafe extern "C" fn(CyEngine, CyUiElement, *const ::std::ffi::c_char, u32, u32) -> i32,
    >,
    /// `CyResult(*)(CyEngine, CyUiElement, uint32_t, const float*)` at byte 816.
    pub ui_set_image: Option<unsafe extern "C" fn(CyEngine, CyUiElement, u32, *const f32) -> i32>,
    /// `CyResult(*)(CyEngine, CyUiElement, float)` at byte 824.
    pub ui_set_progress: Option<unsafe extern "C" fn(CyEngine, CyUiElement, f32) -> i32>,
    /// `CyResult(*)(CyEngine, CyUiElement, uint32_t)` at byte 832.
    pub ui_set_visibility: Option<unsafe extern "C" fn(CyEngine, CyUiElement, u32) -> i32>,
    /// `CyResult(*)(CyEngine, CyUiElement, float)` at byte 840.
    pub ui_set_opacity: Option<unsafe extern "C" fn(CyEngine, CyUiElement, f32) -> i32>,
    /// `CyResult(*)(CyEngine, CyUiElement, float*)` at byte 848.
    pub ui_element_rect: Option<unsafe extern "C" fn(CyEngine, CyUiElement, *mut f32) -> i32>,
    /// `CyResult(*)(CyEngine, const float*, CyUiElement*)` at byte 856.
    pub ui_hit_test: Option<unsafe extern "C" fn(CyEngine, *const f32, *mut CyUiElement) -> i32>,
    /// `CyResult(*)(CyEngine, CyUiElement*)` at byte 864.
    pub ui_focus: Option<unsafe extern "C" fn(CyEngine, *mut CyUiElement) -> i32>,
    /// `CyResult(*)(CyEngine, CyUiElement)` at byte 872.
    pub ui_set_focus: Option<unsafe extern "C" fn(CyEngine, CyUiElement) -> i32>,
    /// `CyResult(*)(CyEngine, CyEntity, const CyAnimatorDesc*)` at byte 880.
    pub animation_attach:
        Option<unsafe extern "C" fn(CyEngine, CyEntity, *const CyAnimatorDesc) -> i32>,
    /// `CyResult(*)(CyEngine, CyEntity)` at byte 888.
    pub animation_detach: Option<unsafe extern "C" fn(CyEngine, CyEntity) -> i32>,
    /// `CyResult(*)(CyEngine, CyEntity, const char*, float)` at byte 896.
    pub animation_play:
        Option<unsafe extern "C" fn(CyEngine, CyEntity, *const ::std::ffi::c_char, f32) -> i32>,
    /// `CyResult(*)(CyEngine, CyEntity, float)` at byte 904.
    pub animation_stop: Option<unsafe extern "C" fn(CyEngine, CyEntity, f32) -> i32>,
    /// `CyResult(*)(CyEngine, CyEntity, const char*, float)` at byte 912.
    pub animation_set_float:
        Option<unsafe extern "C" fn(CyEngine, CyEntity, *const ::std::ffi::c_char, f32) -> i32>,
    /// `CyResult(*)(CyEngine, CyEntity, const char*, bool)` at byte 920.
    pub animation_set_bool:
        Option<unsafe extern "C" fn(CyEngine, CyEntity, *const ::std::ffi::c_char, bool) -> i32>,
    /// `CyResult(*)(CyEngine, CyEntity, const char*)` at byte 928.
    pub animation_fire_trigger:
        Option<unsafe extern "C" fn(CyEngine, CyEntity, *const ::std::ffi::c_char) -> i32>,
    /// `CyResult(*)(CyEngine, CyEntity, const char*, float*)` at byte 936.
    pub animation_get_float: Option<
        unsafe extern "C" fn(CyEngine, CyEntity, *const ::std::ffi::c_char, *mut f32) -> i32,
    >,
    /// `CyResult(*)(CyEngine, CyEntity, CyAnimatorState*)` at byte 944.
    pub animation_state:
        Option<unsafe extern "C" fn(CyEngine, CyEntity, *mut CyAnimatorState) -> i32>,
    /// `CyResult(*)(CyEngine, CyAnimationEvent*, uint32_t, uint32_t*)` at byte 952.
    pub animation_events:
        Option<unsafe extern "C" fn(CyEngine, *mut CyAnimationEvent, u32, *mut u32) -> i32>,
    /// `CyResult(*)(CyEngine, CyEntity, CyRootMotion*)` at byte 960.
    pub animation_root_motion:
        Option<unsafe extern "C" fn(CyEngine, CyEntity, *mut CyRootMotion) -> i32>,
    /// `CyResult(*)(CyEngine, CyEntity, CyRootMotion*)` at byte 968.
    pub animation_take_root_motion:
        Option<unsafe extern "C" fn(CyEngine, CyEntity, *mut CyRootMotion) -> i32>,
    /// `CyResult(*)(CyEngine, CyEntity, uint32_t)` at byte 976.
    pub animation_set_root_motion: Option<unsafe extern "C" fn(CyEngine, CyEntity, u32) -> i32>,
    /// `CyResult(*)(CyEngine, CyEntity, const char*, CyPose*)` at byte 984.
    pub animation_joint_pose: Option<
        unsafe extern "C" fn(CyEngine, CyEntity, *const ::std::ffi::c_char, *mut CyPose) -> i32,
    >,
    /// `CyResult(*)(CyWorld, CyEntity, CyComponentTypeId, uint32_t, CyFixed*)` at byte 992.
    pub component_get_fixed: Option<
        unsafe extern "C" fn(CyWorld, CyEntity, CyComponentTypeId, u32, *mut CyFixed) -> i32,
    >,
    /// `CyResult(*)(CyWorld, CyEntity, CyComponentTypeId, uint32_t, CyFixed)` at byte 1000.
    pub component_set_fixed:
        Option<unsafe extern "C" fn(CyWorld, CyEntity, CyComponentTypeId, u32, CyFixed) -> i32>,
    /// `uint32_t(*)()` at byte 1008.
    pub detmath_kernel_version: Option<unsafe extern "C" fn() -> u32>,
    /// `CyFixed(*)(CyFixed)` at byte 1016.
    pub detmath_sqrt: Option<unsafe extern "C" fn(CyFixed) -> CyFixed>,
    /// `CyFixed(*)(CyAngle)` at byte 1024.
    pub detmath_sin: Option<unsafe extern "C" fn(CyAngle) -> CyFixed>,
    /// `CyFixed(*)(CyAngle)` at byte 1032.
    pub detmath_cos: Option<unsafe extern "C" fn(CyAngle) -> CyFixed>,
    /// `CyFixed(*)(CyAngle)` at byte 1040.
    pub detmath_tan: Option<unsafe extern "C" fn(CyAngle) -> CyFixed>,
    /// `CyAngle(*)(CyFixed)` at byte 1048.
    pub detmath_atan: Option<unsafe extern "C" fn(CyFixed) -> CyAngle>,
    /// `CyAngle(*)(CyFixed, CyFixed)` at byte 1056.
    pub detmath_atan2: Option<unsafe extern "C" fn(CyFixed, CyFixed) -> CyAngle>,
    /// `CyAngle(*)(CyFixed)` at byte 1064.
    pub detmath_asin: Option<unsafe extern "C" fn(CyFixed) -> CyAngle>,
    /// `CyAngle(*)(CyFixed)` at byte 1072.
    pub detmath_acos: Option<unsafe extern "C" fn(CyFixed) -> CyAngle>,
    /// `CyFixed(*)(CyFixed)` at byte 1080.
    pub detmath_exp2: Option<unsafe extern "C" fn(CyFixed) -> CyFixed>,
    /// `CyFixed(*)(CyFixed)` at byte 1088.
    pub detmath_log2: Option<unsafe extern "C" fn(CyFixed) -> CyFixed>,
    /// `CyFixed(*)(CyFixed)` at byte 1096.
    pub detmath_exp: Option<unsafe extern "C" fn(CyFixed) -> CyFixed>,
    /// `CyFixed(*)(CyFixed)` at byte 1104.
    pub detmath_log: Option<unsafe extern "C" fn(CyFixed) -> CyFixed>,
    /// `CyFixed(*)(CyFixed, CyFixed)` at byte 1112.
    pub detmath_pow: Option<unsafe extern "C" fn(CyFixed, CyFixed) -> CyFixed>,
    /// `CyResult(*)(uint32_t, const CyFixed*, const CyFixed*, CyFixed*, uint64_t)` at byte 1120.
    pub detmath_evaluate:
        Option<unsafe extern "C" fn(u32, *const CyFixed, *const CyFixed, *mut CyFixed, u64) -> i32>,
    /// `CyResult(*)(CyEngine, const CyLockstepUnitDesc*, uint32_t*)` at byte 1128.
    pub lockstep_enlist:
        Option<unsafe extern "C" fn(CyEngine, *const CyLockstepUnitDesc, *mut u32) -> i32>,
    /// `CyResult(*)(CyEngine, const CyLockstepOrder*)` at byte 1136.
    pub lockstep_order: Option<unsafe extern "C" fn(CyEngine, *const CyLockstepOrder) -> i32>,
    /// `CyResult(*)(CyEngine, uint32_t, CyLockstepUnit*)` at byte 1144.
    pub lockstep_unit: Option<unsafe extern "C" fn(CyEngine, u32, *mut CyLockstepUnit) -> i32>,
    /// `CyResult(*)(CyEngine, CyLockstepStatus*)` at byte 1152.
    pub lockstep_status: Option<unsafe extern "C" fn(CyEngine, *mut CyLockstepStatus) -> i32>,
    /// `CyResult(*)(CyEngine, CyGiSettings*)` at byte 1160.
    pub gi_get_settings: Option<unsafe extern "C" fn(CyEngine, *mut CyGiSettings) -> i32>,
    /// `CyResult(*)(CyEngine, const CyGiSettings*)` at byte 1168.
    pub gi_set_settings: Option<unsafe extern "C" fn(CyEngine, *const CyGiSettings) -> i32>,
    /// `CyResult(*)(CyEngine, const CyGiVolumeDesc*, CyGiVolume*)` at byte 1176.
    pub gi_volume_create:
        Option<unsafe extern "C" fn(CyEngine, *const CyGiVolumeDesc, *mut CyGiVolume) -> i32>,
    /// `CyResult(*)(CyEngine, CyGiVolume, const CyGiVolumeDesc*)` at byte 1184.
    pub gi_volume_update:
        Option<unsafe extern "C" fn(CyEngine, CyGiVolume, *const CyGiVolumeDesc) -> i32>,
    /// `CyResult(*)(CyEngine, CyGiVolume)` at byte 1192.
    pub gi_volume_destroy: Option<unsafe extern "C" fn(CyEngine, CyGiVolume) -> i32>,
    /// `CyResult(*)(CyEngine, CyEntity, uint32_t)` at byte 1200.
    pub gi_object_set_class: Option<unsafe extern "C" fn(CyEngine, CyEntity, u32) -> i32>,
    /// `CyResult(*)(CyEngine, CyEntity, uint32_t*)` at byte 1208.
    pub gi_object_class: Option<unsafe extern "C" fn(CyEngine, CyEntity, *mut u32) -> i32>,
    /// `CyResult(*)(CyEngine, CyEntity, uint64_t, uint32_t)` at byte 1216.
    pub gi_emission_set: Option<unsafe extern "C" fn(CyEngine, CyEntity, u64, u32) -> i32>,
    /// `CyResult(*)(CyEngine, const float*, const float*, CyGiIrradiance*)` at byte 1224.
    pub gi_sample_irradiance:
        Option<unsafe extern "C" fn(CyEngine, *const f32, *const f32, *mut CyGiIrradiance) -> i32>,
    /// `CyResult(*)(CyEngine, CyGiStatus*)` at byte 1232.
    pub gi_status: Option<unsafe extern "C" fn(CyEngine, *mut CyGiStatus) -> i32>,
    /// `CyResult(*)(CyEngine, CyEntity, const CyFogVision*)` at byte 1240.
    pub fog_set_vision: Option<unsafe extern "C" fn(CyEngine, CyEntity, *const CyFogVision) -> i32>,
    /// `CyResult(*)(CyEngine, CyEntity, CyFogVision*)` at byte 1248.
    pub fog_get_vision: Option<unsafe extern "C" fn(CyEngine, CyEntity, *mut CyFogVision) -> i32>,
    /// `CyResult(*)(CyEngine, uint32_t, const CyFixedVec2*, uint32_t*)` at byte 1256.
    pub fog_cell: Option<unsafe extern "C" fn(CyEngine, u32, *const CyFixedVec2, *mut u32) -> i32>,
    /// `CyResult(*)(CyEngine, uint32_t, CyEntity, uint32_t*)` at byte 1264.
    pub fog_sight: Option<unsafe extern "C" fn(CyEngine, u32, CyEntity, *mut u32) -> i32>,
    /// `CyResult(*)(CyEngine, CyFogStatus*)` at byte 1272.
    pub fog_status: Option<unsafe extern "C" fn(CyEngine, *mut CyFogStatus) -> i32>,
    /// `CyResult(*)(CyEngine, const CyLightDesc*, CyLight*)` at byte 1280.
    pub light_spawn:
        Option<unsafe extern "C" fn(CyEngine, *const CyLightDesc, *mut CyLight) -> i32>,
    /// `CyResult(*)(CyEngine, CyLight, const CyLightDesc*)` at byte 1288.
    pub light_update: Option<unsafe extern "C" fn(CyEngine, CyLight, *const CyLightDesc) -> i32>,
    /// `CyResult(*)(CyEngine, CyLight)` at byte 1296.
    pub light_destroy: Option<unsafe extern "C" fn(CyEngine, CyLight) -> i32>,
    /// `CyResult(*)(CyEngine, CyLight, uint32_t*)` at byte 1304.
    pub light_alive: Option<unsafe extern "C" fn(CyEngine, CyLight, *mut u32) -> i32>,
    /// `CyResult(*)(CyEngine, CyLightStatus*)` at byte 1312.
    pub light_status: Option<unsafe extern "C" fn(CyEngine, *mut CyLightStatus) -> i32>,
    /// `CyResult(*)(CyEngine, CyUiElement, const CyUiDocumentDesc*, CyUiElement*)` at byte 1320.
    pub ui_load_document: Option<
        unsafe extern "C" fn(
            CyEngine,
            CyUiElement,
            *const CyUiDocumentDesc,
            *mut CyUiElement,
        ) -> i32,
    >,
    /// `CyResult(*)(CyEngine, const char*, uint64_t)` at byte 1328.
    pub ui_load_stylesheet:
        Option<unsafe extern "C" fn(CyEngine, *const ::std::ffi::c_char, u64) -> i32>,
    /// `CyResult(*)(CyEngine, CyUiElement, const char*, CyUiElement*)` at byte 1336.
    pub ui_find: Option<
        unsafe extern "C" fn(
            CyEngine,
            CyUiElement,
            *const ::std::ffi::c_char,
            *mut CyUiElement,
        ) -> i32,
    >,
    /// `CyResult(*)(CyEngine, CyUiElement, const CyUiWidgetDesc*, CyUiElement*)` at byte 1344.
    pub ui_create_widget: Option<
        unsafe extern "C" fn(CyEngine, CyUiElement, *const CyUiWidgetDesc, *mut CyUiElement) -> i32,
    >,
    /// `CyResult(*)(CyEngine, CyUiElement, const char*)` at byte 1352.
    pub ui_widget_set_text:
        Option<unsafe extern "C" fn(CyEngine, CyUiElement, *const ::std::ffi::c_char) -> i32>,
    /// `CyResult(*)(CyEngine, CyUiElement, char*, uint32_t, uint32_t*)` at byte 1360.
    pub ui_widget_text: Option<
        unsafe extern "C" fn(CyEngine, CyUiElement, *mut ::std::ffi::c_char, u32, *mut u32) -> i32,
    >,
    /// `CyResult(*)(CyEngine, CyUiElement, float)` at byte 1368.
    pub ui_widget_set_value: Option<unsafe extern "C" fn(CyEngine, CyUiElement, f32) -> i32>,
    /// `CyResult(*)(CyEngine, CyUiElement, float*)` at byte 1376.
    pub ui_widget_value: Option<unsafe extern "C" fn(CyEngine, CyUiElement, *mut f32) -> i32>,
    /// `CyResult(*)(CyEngine, CyUiElement, uint32_t)` at byte 1384.
    pub ui_widget_set_selected: Option<unsafe extern "C" fn(CyEngine, CyUiElement, u32) -> i32>,
    /// `CyResult(*)(CyEngine, CyUiElement, uint32_t*)` at byte 1392.
    pub ui_widget_selected: Option<unsafe extern "C" fn(CyEngine, CyUiElement, *mut u32) -> i32>,
    /// `CyResult(*)(CyEngine, CyUiElement, const char* const*, uint32_t)` at byte 1400.
    pub ui_widget_set_items: Option<
        unsafe extern "C" fn(CyEngine, CyUiElement, *const *const ::std::ffi::c_char, u32) -> i32,
    >,
    /// `CyResult(*)(CyEngine, CyUiElement, uint32_t)` at byte 1408.
    pub ui_widget_set_enabled: Option<unsafe extern "C" fn(CyEngine, CyUiElement, u32) -> i32>,
    /// `CyResult(*)(CyEngine, CyUiElement, const char*)` at byte 1416.
    pub ui_widget_set_classes:
        Option<unsafe extern "C" fn(CyEngine, CyUiElement, *const ::std::ffi::c_char) -> i32>,
    /// `CyResult(*)(CyEngine, CyUiElement, uint32_t)` at byte 1424.
    pub ui_widget_open: Option<unsafe extern "C" fn(CyEngine, CyUiElement, u32) -> i32>,
    /// `CyResult(*)(CyEngine, CyUiElement, const CyUiAnimation*)` at byte 1432.
    pub ui_widget_animate:
        Option<unsafe extern "C" fn(CyEngine, CyUiElement, *const CyUiAnimation) -> i32>,
    /// `CyResult(*)(CyEngine, uint32_t, uint32_t*)` at byte 1440.
    pub ui_navigate: Option<unsafe extern "C" fn(CyEngine, u32, *mut u32) -> i32>,
    /// `CyResult(*)(CyEngine, CyCamera, const CyFirstPersonDesc*)` at byte 1448.
    pub first_person_configure:
        Option<unsafe extern "C" fn(CyEngine, CyCamera, *const CyFirstPersonDesc) -> i32>,
    /// `CyResult(*)(CyEngine, CyCamera, const CyFirstPersonInput*)` at byte 1456.
    pub first_person_input:
        Option<unsafe extern "C" fn(CyEngine, CyCamera, *const CyFirstPersonInput) -> i32>,
    /// `CyResult(*)(CyEngine, CyCamera, float, float)` at byte 1464.
    pub first_person_kick: Option<unsafe extern "C" fn(CyEngine, CyCamera, f32, f32) -> i32>,
    /// `CyResult(*)(CyEngine, CyCamera, float, float)` at byte 1472.
    pub first_person_reset: Option<unsafe extern "C" fn(CyEngine, CyCamera, f32, f32) -> i32>,
    /// `CyResult(*)(CyEngine, CyCamera, CyFirstPersonState*)` at byte 1480.
    pub first_person_state:
        Option<unsafe extern "C" fn(CyEngine, CyCamera, *mut CyFirstPersonState) -> i32>,
    /// `CyResult(*)(CyEngine, CyCamera)` at byte 1488.
    pub first_person_release: Option<unsafe extern "C" fn(CyEngine, CyCamera) -> i32>,
    /// `CyResult(*)(CyEngine, CyCamera, const CyViewmodelDesc*)` at byte 1496.
    pub viewmodel_configure:
        Option<unsafe extern "C" fn(CyEngine, CyCamera, *const CyViewmodelDesc) -> i32>,
    /// `CyResult(*)(CyEngine, CyCamera, CyViewmodelDesc*)` at byte 1504.
    pub viewmodel_get:
        Option<unsafe extern "C" fn(CyEngine, CyCamera, *mut CyViewmodelDesc) -> i32>,
    /// `CyResult(*)(CyEngine, CyEntity, const char*, const float*)` at byte 1512.
    pub animation_aim_at: Option<
        unsafe extern "C" fn(CyEngine, CyEntity, *const ::std::ffi::c_char, *const f32) -> i32,
    >,
    /// `CyResult(*)(CyEngine, CyEntity, uint32_t, CyFootPlacement*)` at byte 1520.
    pub animation_foot_placement:
        Option<unsafe extern "C" fn(CyEngine, CyEntity, u32, *mut CyFootPlacement) -> i32>,
    /// `CyResult(*)(CyEngine, const char*, CyEffect*)` at byte 1528.
    pub effect_find:
        Option<unsafe extern "C" fn(CyEngine, *const ::std::ffi::c_char, *mut CyEffect) -> i32>,
    /// `CyResult(*)(CyEngine, CyEffect, const CyEffectPlay*)` at byte 1536.
    pub effect_play: Option<unsafe extern "C" fn(CyEngine, CyEffect, *const CyEffectPlay) -> i32>,
    /// `CyResult(*)(CyEngine, const char*, CyDecalMaterial*)` at byte 1544.
    pub decal_find_material: Option<
        unsafe extern "C" fn(CyEngine, *const ::std::ffi::c_char, *mut CyDecalMaterial) -> i32,
    >,
    /// `CyResult(*)(CyEngine, const CyDecalDesc*, CyDecal*)` at byte 1552.
    pub decal_spawn:
        Option<unsafe extern "C" fn(CyEngine, *const CyDecalDesc, *mut CyDecal) -> i32>,
    /// `CyResult(*)(CyEngine, CyDecalStatus*)` at byte 1560.
    pub decal_status: Option<unsafe extern "C" fn(CyEngine, *mut CyDecalStatus) -> i32>,
    /// `CyResult(*)(CyEngine, uint32_t, const CyLockstepCombatDesc*)` at byte 1568.
    pub lockstep_arm:
        Option<unsafe extern "C" fn(CyEngine, u32, *const CyLockstepCombatDesc) -> i32>,
    /// `CyResult(*)(CyEngine, const CyLockstepStructureDesc*, uint32_t*)` at byte 1576.
    pub lockstep_fortify:
        Option<unsafe extern "C" fn(CyEngine, *const CyLockstepStructureDesc, *mut u32) -> i32>,
    /// `CyResult(*)(CyEngine, uint32_t, CyLockstepCombatant*)` at byte 1584.
    pub lockstep_combatant:
        Option<unsafe extern "C" fn(CyEngine, u32, *mut CyLockstepCombatant) -> i32>,
    /// `CyResult(*)(CyEngine, uint32_t, CyLockstepStructure*)` at byte 1592.
    pub lockstep_structure:
        Option<unsafe extern "C" fn(CyEngine, u32, *mut CyLockstepStructure) -> i32>,
    /// `CyResult(*)(CyEngine, uint64_t, CyLockstepEvent*, uint32_t, uint32_t*)` at byte 1600.
    pub lockstep_events:
        Option<unsafe extern "C" fn(CyEngine, u64, *mut CyLockstepEvent, u32, *mut u32) -> i32>,
    /// `CyResult(*)(CyEngine, CyLockstepProjectile*, uint32_t, uint32_t*)` at byte 1608.
    pub lockstep_projectiles:
        Option<unsafe extern "C" fn(CyEngine, *mut CyLockstepProjectile, u32, *mut u32) -> i32>,
    /// `CyResult(*)(CyEngine, uint32_t, CyInputAction, uint32_t, uint32_t, uint32_t)` at byte 1616.
    pub input_rebind_begin:
        Option<unsafe extern "C" fn(CyEngine, u32, CyInputAction, u32, u32, u32) -> i32>,
    /// `CyResult(*)(CyEngine, uint32_t, CyInputRebind*)` at byte 1624.
    pub input_rebind_poll: Option<unsafe extern "C" fn(CyEngine, u32, *mut CyInputRebind) -> i32>,
    /// `CyResult(*)(CyEngine, uint32_t)` at byte 1632.
    pub input_rebind_cancel: Option<unsafe extern "C" fn(CyEngine, u32) -> i32>,
    /// `CyResult(*)(CyEngine, uint32_t, CyInputAction, uint32_t, uint32_t, char*, uint32_t, uint32_t*)` at byte 1640.
    pub input_binding: Option<
        unsafe extern "C" fn(
            CyEngine,
            u32,
            CyInputAction,
            u32,
            u32,
            *mut ::std::ffi::c_char,
            u32,
            *mut u32,
        ) -> i32,
    >,
    /// `CyResult(*)(CyEngine, uint32_t, char*, uint32_t, uint32_t*)` at byte 1648.
    pub input_profile_save:
        Option<unsafe extern "C" fn(CyEngine, u32, *mut ::std::ffi::c_char, u32, *mut u32) -> i32>,
    /// `CyResult(*)(CyEngine, uint32_t, const char*, uint64_t)` at byte 1656.
    pub input_profile_load:
        Option<unsafe extern "C" fn(CyEngine, u32, *const ::std::ffi::c_char, u64) -> i32>,
    /// `CyResult(*)(CyEngine, uint32_t)` at byte 1664.
    pub input_profile_reset: Option<unsafe extern "C" fn(CyEngine, u32) -> i32>,
    /// `CyResult(*)(CyEngine, CyVideoSettings*)` at byte 1672.
    pub video_get_settings: Option<unsafe extern "C" fn(CyEngine, *mut CyVideoSettings) -> i32>,
    /// `CyResult(*)(CyEngine, const CyVideoSettings*)` at byte 1680.
    pub video_set_settings: Option<unsafe extern "C" fn(CyEngine, *const CyVideoSettings) -> i32>,
    /// `CyResult(*)(CyEngine, CyVideoMode*, uint32_t, uint32_t*)` at byte 1688.
    pub video_modes: Option<unsafe extern "C" fn(CyEngine, *mut CyVideoMode, u32, *mut u32) -> i32>,
    /// `CyResult(*)(CyEngine, const char*, const void*, uint64_t)` at byte 1696.
    pub user_data_write: Option<
        unsafe extern "C" fn(
            CyEngine,
            *const ::std::ffi::c_char,
            *const ::std::ffi::c_void,
            u64,
        ) -> i32,
    >,
    /// `CyResult(*)(CyEngine, const char*, void*, uint64_t, uint64_t*)` at byte 1704.
    pub user_data_read: Option<
        unsafe extern "C" fn(
            CyEngine,
            *const ::std::ffi::c_char,
            *mut ::std::ffi::c_void,
            u64,
            *mut u64,
        ) -> i32,
    >,
    /// `CyResult(*)(CyEngine, CyUiElement, const char*)` at byte 1712.
    pub ui_widget_set_tooltip:
        Option<unsafe extern "C" fn(CyEngine, CyUiElement, *const ::std::ffi::c_char) -> i32>,
    /// `CyResult(*)(CyEngine, const char*, CyAudioTrack*)` at byte 1720.
    pub audio_find_track:
        Option<unsafe extern "C" fn(CyEngine, *const ::std::ffi::c_char, *mut CyAudioTrack) -> i32>,
    /// `CyResult(*)(CyEngine, const CyAudioStreamPlay*, CyAudioStream*)` at byte 1728.
    pub audio_stream_play:
        Option<unsafe extern "C" fn(CyEngine, *const CyAudioStreamPlay, *mut CyAudioStream) -> i32>,
    /// `CyResult(*)(CyEngine, CyAudioStream, float)` at byte 1736.
    pub audio_stream_stop: Option<unsafe extern "C" fn(CyEngine, CyAudioStream, f32) -> i32>,
    /// `CyResult(*)(CyEngine, CyAudioStream, double)` at byte 1744.
    pub audio_stream_seek: Option<unsafe extern "C" fn(CyEngine, CyAudioStream, f64) -> i32>,
    /// `CyResult(*)(CyEngine, CyAudioStream, float, float)` at byte 1752.
    pub audio_stream_set_volume:
        Option<unsafe extern "C" fn(CyEngine, CyAudioStream, f32, f32) -> i32>,
    /// `CyResult(*)(CyEngine, CyAudioStream, CyAudioStreamState*)` at byte 1760.
    pub audio_stream_state:
        Option<unsafe extern "C" fn(CyEngine, CyAudioStream, *mut CyAudioStreamState) -> i32>,
    /// `CyResult(*)(CyEngine, CyNetLaunch*)` at byte 1768.
    pub net_launch: Option<unsafe extern "C" fn(CyEngine, *mut CyNetLaunch) -> i32>,
    /// `CyResult(*)(CyEngine, CyWorld, CyComponentTypeId, const CyNetField*, uint32_t)` at byte 1776.
    pub net_replicate: Option<
        unsafe extern "C" fn(CyEngine, CyWorld, CyComponentTypeId, *const CyNetField, u32) -> i32,
    >,
    /// `CyResult(*)(CyEngine, const CyNetSessionDesc*)` at byte 1784.
    pub net_host: Option<unsafe extern "C" fn(CyEngine, *const CyNetSessionDesc) -> i32>,
    /// `CyResult(*)(CyEngine, const CyNetSessionDesc*)` at byte 1792.
    pub net_join: Option<unsafe extern "C" fn(CyEngine, *const CyNetSessionDesc) -> i32>,
    /// `CyResult(*)(CyEngine)` at byte 1800.
    pub net_leave: Option<unsafe extern "C" fn(CyEngine) -> i32>,
    /// `CyResult(*)(CyEngine, CyNetStatus*)` at byte 1808.
    pub net_status: Option<unsafe extern "C" fn(CyEngine, *mut CyNetStatus) -> i32>,
    /// `CyResult(*)(CyEngine, CyNetPlayerInfo*, uint32_t, uint32_t*)` at byte 1816.
    pub net_players:
        Option<unsafe extern "C" fn(CyEngine, *mut CyNetPlayerInfo, u32, *mut u32) -> i32>,
    /// `CyResult(*)(CyEngine, const CyNetInput*)` at byte 1824.
    pub net_submit: Option<unsafe extern "C" fn(CyEngine, *const CyNetInput) -> i32>,
    /// `CyResult(*)(CyEngine, CyNetPlayer, CyNetInput*)` at byte 1832.
    pub net_input: Option<unsafe extern "C" fn(CyEngine, CyNetPlayer, *mut CyNetInput) -> i32>,
    /// `CyResult(*)(CyEngine, const CyNetShot*, CyNetHit*)` at byte 1840.
    pub net_hitscan: Option<unsafe extern "C" fn(CyEngine, *const CyNetShot, *mut CyNetHit) -> i32>,
    /// `CyResult(*)(CyEngine, const CyNetEvent*)` at byte 1848.
    pub net_send: Option<unsafe extern "C" fn(CyEngine, *const CyNetEvent) -> i32>,
    /// `CyResult(*)(CyEngine, uint64_t, CyNetEvent*, uint32_t, uint32_t*)` at byte 1856.
    pub net_events:
        Option<unsafe extern "C" fn(CyEngine, u64, *mut CyNetEvent, u32, *mut u32) -> i32>,
    /// `CyResult(*)(CyEngine, CyNetPlayer, const CyNetControl*)` at byte 1864.
    pub net_control:
        Option<unsafe extern "C" fn(CyEngine, CyNetPlayer, *const CyNetControl) -> i32>,
    /// `CyResult(*)(CyEngine, CyNetMatchStatus*)` at byte 1872.
    pub net_match_status: Option<unsafe extern "C" fn(CyEngine, *mut CyNetMatchStatus) -> i32>,
    /// `CyResult(*)(CyEngine, uint32_t, CyNetMatchSlot*)` at byte 1880.
    pub net_match_slot: Option<unsafe extern "C" fn(CyEngine, u32, *mut CyNetMatchSlot) -> i32>,
    /// `CyResult(*)(CyEngine, uint32_t)` at byte 1888.
    pub net_match_set_ready: Option<unsafe extern "C" fn(CyEngine, u32) -> i32>,
    /// `CyResult(*)(CyEngine)` at byte 1896.
    pub net_match_start: Option<unsafe extern "C" fn(CyEngine) -> i32>,
    /// `CyResult(*)(CyEngine, uint32_t)` at byte 1904.
    pub net_match_pause: Option<unsafe extern "C" fn(CyEngine, u32) -> i32>,
    /// `CyResult(*)(CyEngine, CyNetDesyncReport*)` at byte 1912.
    pub net_match_desync: Option<unsafe extern "C" fn(CyEngine, *mut CyNetDesyncReport) -> i32>,
    /// `CyResult(*)(CyEngine, uint32_t, uint32_t*)` at byte 1920.
    pub net_match_unit_owner: Option<unsafe extern "C" fn(CyEngine, u32, *mut u32) -> i32>,
    /// `CyResult(*)(CyEngine)` at byte 1928.
    pub net_match_leave: Option<unsafe extern "C" fn(CyEngine) -> i32>,
    /// `uint32_t(*)(CyBehaviourType)` at byte 1936.
    pub behaviour_export_count: Option<unsafe extern "C" fn(CyBehaviourType) -> u32>,
    /// `CyResult(*)(CyBehaviourType, uint32_t, CyExportDesc*)` at byte 1944.
    pub behaviour_export:
        Option<unsafe extern "C" fn(CyBehaviourType, u32, *mut CyExportDesc) -> i32>,
    /// `CyResult(*)(CyEngine, const CyEntity*, uint32_t, const float*, float)` at byte 1952.
    pub nav_group_move_to:
        Option<unsafe extern "C" fn(CyEngine, *const CyEntity, u32, *const f32, f32) -> i32>,
    /// `CyResult(*)(CyEngine, CyEntity, CyPrefab*)` at byte 1960.
    pub spawn_prefab_of: Option<unsafe extern "C" fn(CyEngine, CyEntity, *mut CyPrefab) -> i32>,
    /// `CyResult(*)(CyEngine, CyEntity, const CyCombatSpec*)` at byte 1968.
    pub combat_arm: Option<unsafe extern "C" fn(CyEngine, CyEntity, *const CyCombatSpec) -> i32>,
    /// `CyResult(*)(CyEngine, const CyEntity*, uint32_t, const CyCombatOrder*)` at byte 1976.
    pub combat_order:
        Option<unsafe extern "C" fn(CyEngine, *const CyEntity, u32, *const CyCombatOrder) -> i32>,
    /// `CyResult(*)(CyEngine, CyEntity, CyCombatState*)` at byte 1984.
    pub combat_state: Option<unsafe extern "C" fn(CyEngine, CyEntity, *mut CyCombatState) -> i32>,
    /// `CyResult(*)(CyEngine, CyEntity, uint32_t)` at byte 1992.
    pub combat_set_health: Option<unsafe extern "C" fn(CyEngine, CyEntity, u32) -> i32>,
    /// `CyResult(*)(CyEngine, uint32_t, uint32_t)` at byte 2000.
    pub combat_show_side: Option<unsafe extern "C" fn(CyEngine, u32, u32) -> i32>,
    /// `CyResult(*)(CyEngine, uint32_t)` at byte 2008.
    pub fog_show: Option<unsafe extern "C" fn(CyEngine, u32) -> i32>,
    /// `CyResult(*)(CyEngine, uint32_t)` at byte 2016.
    pub play_request: Option<unsafe extern "C" fn(CyEngine, u32) -> i32>,
    /// `CyResult(*)(CyEngine, void*, uint64_t, uint64_t*)` at byte 2024.
    pub play_state_save:
        Option<unsafe extern "C" fn(CyEngine, *mut ::std::ffi::c_void, u64, *mut u64) -> i32>,
    /// `CyResult(*)(CyEngine, const void*, uint64_t)` at byte 2032.
    pub play_state_restore:
        Option<unsafe extern "C" fn(CyEngine, *const ::std::ffi::c_void, u64) -> i32>,
}

/// `CyModuleInit` — 40 bytes, 8-byte aligned.
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct CyModuleInit {
    /// `uint32_t` at byte 0.
    pub struct_size: u32,
    /// `uint32_t` at byte 4.
    pub abi_major: u32,
    /// `uint32_t` at byte 8.
    pub abi_minor: u32,
    /// `uint32_t` at byte 12.
    pub reserved: u32,
    /// `void(*)(CyEngine, CyInitLevel, void*)` at byte 16.
    pub initialize: Option<unsafe extern "C" fn(CyEngine, i32, *mut ::std::ffi::c_void)>,
    /// `void(*)(CyEngine, CyInitLevel, void*)` at byte 24.
    pub shutdown: Option<unsafe extern "C" fn(CyEngine, i32, *mut ::std::ffi::c_void)>,
    /// `void*` at byte 32.
    pub user_data: *mut ::std::ffi::c_void,
}

/// `CyModuleEntryFn`, an entry point the engine looks up in a module image.
pub type CyModuleEntryFn =
    Option<unsafe extern "C" fn(*const CyInterface, CyEngine, *mut CyModuleInit) -> bool>;

/// `CyModuleShutdownFn`, an entry point the engine looks up in a module image.
pub type CyModuleShutdownFn = Option<unsafe extern "C" fn()>;

impl CyInterface {
    /// A table with a zeroed header and no entries at all.
    ///
    /// The starting point for a host that implements a subset — a test double, or a
    /// runtime older than this SDK. Every absent entry is a `None`, which the SDK
    /// reports by name rather than jumping to zero.
    pub const EMPTY: CyInterface = CyInterface {
        header: CyInterfaceHeader {
            abi_major: 0,
            abi_minor: 0,
            abi_patch: 0,
            table_size: 0,
        },
        log: None,
        get_last_error: None,
        get_last_error_code: None,
        set_last_error: None,
        var_make_string: None,
        var_make_bytes: None,
        var_clone: None,
        var_release: None,
        var_live_count: None,
        engine_world: None,
        world_create_entity: None,
        world_destroy_entity: None,
        world_entity_alive: None,
        world_epoch: None,
        world_register_component: None,
        world_find_component: None,
        world_add_component: None,
        world_remove_component: None,
        world_has_component: None,
        world_borrow_component: None,
        borrow_valid: None,
        component_get_var: None,
        component_set_var: None,
        component_get_f32: None,
        component_set_f32: None,
        component_get_vec3: None,
        component_set_vec3: None,
        register_behaviour: None,
        find_behaviour: None,
        behaviour_generation: None,
        world_component_count: None,
        world_component_info: None,
        world_component_field: None,
        world_parent: None,
        world_set_parent: None,
        world_child_count: None,
        world_child: None,
        world_chunks: None,
        service_open: None,
        service_close: None,
        service_submit: None,
        service_cancel: None,
        service_poll: None,
        time_get: None,
        input_find_action: None,
        input_action_state: None,
        input_action_state_by_name: None,
        input_pointer: None,
        input_modifiers: None,
        input_find_context: None,
        input_push_context: None,
        input_pop_context: None,
        camera_active: None,
        camera_view: None,
        camera_screen_to_ray: None,
        camera_world_to_screen: None,
        camera_set_target: None,
        camera_set_pose: None,
        camera_clear_pose: None,
        physics_raycast: None,
        physics_raycast_all: None,
        physics_shape_cast: None,
        physics_overlap: None,
        nav_find_path: None,
        nav_request_path: None,
        nav_poll_path: None,
        nav_cancel_path: None,
        nav_agent_configure: None,
        nav_agent_move_to: None,
        nav_agent_stop: None,
        nav_agent_state: None,
        audio_find_cue: None,
        audio_play: None,
        audio_stop: None,
        audio_voice_playing: None,
        audio_find_bus: None,
        audio_set_bus_volume: None,
        spawn_resolve: None,
        spawn_instantiate: None,
        spawn_instantiate_many: None,
        spawn_destroy: None,
        vfx_effect_parameter_set: None,
        vfx_effect_parameter_get: None,
        register_system: None,
        node_find: None,
        physics_apply_force: None,
        physics_apply_impulse: None,
        physics_apply_torque: None,
        physics_set_velocity: None,
        physics_get_velocity: None,
        character_create: None,
        character_destroy: None,
        character_move: None,
        character_state: None,
        ui_root: None,
        ui_create: None,
        ui_destroy: None,
        ui_set_layout: None,
        ui_set_style: None,
        ui_set_text: None,
        ui_set_image: None,
        ui_set_progress: None,
        ui_set_visibility: None,
        ui_set_opacity: None,
        ui_element_rect: None,
        ui_hit_test: None,
        ui_focus: None,
        ui_set_focus: None,
        animation_attach: None,
        animation_detach: None,
        animation_play: None,
        animation_stop: None,
        animation_set_float: None,
        animation_set_bool: None,
        animation_fire_trigger: None,
        animation_get_float: None,
        animation_state: None,
        animation_events: None,
        animation_root_motion: None,
        animation_take_root_motion: None,
        animation_set_root_motion: None,
        animation_joint_pose: None,
        component_get_fixed: None,
        component_set_fixed: None,
        detmath_kernel_version: None,
        detmath_sqrt: None,
        detmath_sin: None,
        detmath_cos: None,
        detmath_tan: None,
        detmath_atan: None,
        detmath_atan2: None,
        detmath_asin: None,
        detmath_acos: None,
        detmath_exp2: None,
        detmath_log2: None,
        detmath_exp: None,
        detmath_log: None,
        detmath_pow: None,
        detmath_evaluate: None,
        lockstep_enlist: None,
        lockstep_order: None,
        lockstep_unit: None,
        lockstep_status: None,
        gi_get_settings: None,
        gi_set_settings: None,
        gi_volume_create: None,
        gi_volume_update: None,
        gi_volume_destroy: None,
        gi_object_set_class: None,
        gi_object_class: None,
        gi_emission_set: None,
        gi_sample_irradiance: None,
        gi_status: None,
        fog_set_vision: None,
        fog_get_vision: None,
        fog_cell: None,
        fog_sight: None,
        fog_status: None,
        light_spawn: None,
        light_update: None,
        light_destroy: None,
        light_alive: None,
        light_status: None,
        ui_load_document: None,
        ui_load_stylesheet: None,
        ui_find: None,
        ui_create_widget: None,
        ui_widget_set_text: None,
        ui_widget_text: None,
        ui_widget_set_value: None,
        ui_widget_value: None,
        ui_widget_set_selected: None,
        ui_widget_selected: None,
        ui_widget_set_items: None,
        ui_widget_set_enabled: None,
        ui_widget_set_classes: None,
        ui_widget_open: None,
        ui_widget_animate: None,
        ui_navigate: None,
        first_person_configure: None,
        first_person_input: None,
        first_person_kick: None,
        first_person_reset: None,
        first_person_state: None,
        first_person_release: None,
        viewmodel_configure: None,
        viewmodel_get: None,
        animation_aim_at: None,
        animation_foot_placement: None,
        effect_find: None,
        effect_play: None,
        decal_find_material: None,
        decal_spawn: None,
        decal_status: None,
        lockstep_arm: None,
        lockstep_fortify: None,
        lockstep_combatant: None,
        lockstep_structure: None,
        lockstep_events: None,
        lockstep_projectiles: None,
        input_rebind_begin: None,
        input_rebind_poll: None,
        input_rebind_cancel: None,
        input_binding: None,
        input_profile_save: None,
        input_profile_load: None,
        input_profile_reset: None,
        video_get_settings: None,
        video_set_settings: None,
        video_modes: None,
        user_data_write: None,
        user_data_read: None,
        ui_widget_set_tooltip: None,
        audio_find_track: None,
        audio_stream_play: None,
        audio_stream_stop: None,
        audio_stream_seek: None,
        audio_stream_set_volume: None,
        audio_stream_state: None,
        net_launch: None,
        net_replicate: None,
        net_host: None,
        net_join: None,
        net_leave: None,
        net_status: None,
        net_players: None,
        net_submit: None,
        net_input: None,
        net_hitscan: None,
        net_send: None,
        net_events: None,
        net_control: None,
        net_match_status: None,
        net_match_slot: None,
        net_match_set_ready: None,
        net_match_start: None,
        net_match_pause: None,
        net_match_desync: None,
        net_match_unit_owner: None,
        net_match_leave: None,
        behaviour_export_count: None,
        behaviour_export: None,
        nav_group_move_to: None,
        spawn_prefab_of: None,
        combat_arm: None,
        combat_order: None,
        combat_state: None,
        combat_set_health: None,
        combat_show_side: None,
        fog_show: None,
        play_request: None,
        play_state_save: None,
        play_state_restore: None,
    };
}
