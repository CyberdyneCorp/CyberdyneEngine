// GENERATED FILE — DO NOT EDIT.
//
// Written by tools/gen/rust/sdk_gen.py from src/abi/include/cy/abi/cy_abi.h, through the
// description tools/abi/abi_describe.py produces and tools/abi/abi_gate.py diffs against
// src/abi/abi_baseline.json. Edit the C header or the generator; regenerate with
// `just build-editor --generate`, and `cargo test -p cy-editor-sdk` fails when this file is stale.

//! One method per `CyInterface` entry, generated so that the set cannot fall behind the table.
//!
//! Each method resolves its entry, reports a `Missing` when the runtime's table does not have it,
//! and converts a `CyResult` into a `Status`. That is all it does: no allocation, no string
//! conversion, no null checking of the caller's arguments. The safe API in the crate root is where
//! those decisions live, because they are decisions and this file contains none.

use super::enums::Status;
use super::ffi;

/// Why a call through the table did not produce a value.
///
/// Three cases, and the difference between them matters to a caller. `Missing` is a runtime older
/// than this SDK — the entry is not in its table at all, so nothing can be done but report which
/// one. `Failed` is the engine answering with a reason. `UnknownStatus` is an engine one minor
/// version AHEAD, returning a `CyResult` this build has no name for; it is kept distinct rather
/// than folded into `Failed(Unknown)` because the two call for different actions.
#[derive(Clone, Copy, PartialEq, Eq, Debug)]
pub enum CallError {
    /// The runtime's table has no entry of this name.
    Missing(&'static str),
    /// The engine reported a failure.
    Failed(Status),
    /// The engine returned a `CyResult` this build does not know.
    UnknownStatus(i32),
}

impl ::std::fmt::Display for CallError {
    fn fmt(&self, f: &mut ::std::fmt::Formatter<'_>) -> ::std::fmt::Result {
        match self {
            CallError::Missing(name) => {
                write!(f, "the runtime's interface table has no `{name}` entry")
            }
            CallError::Failed(status) => write!(f, "{status}"),
            CallError::UnknownStatus(raw) => {
                write!(
                    f,
                    "the engine returned CyResult {raw}, which this build has no name for"
                )
            }
        }
    }
}

impl ::std::error::Error for CallError {}

/// A validated pointer to a runtime's `CyInterface`.
///
/// Constructed only by the crate's `host` module, which is where the header is checked. Holding one
/// is the claim that the table is live and at least as large as `abi::TABLE_SIZE`; every method
/// below relies on that claim and on nothing else.
#[derive(Clone, Copy)]
pub struct Interface {
    table: *const ffi::CyInterface,
}

// SAFETY: the table is immutable for the lifetime of the runtime that published it — `cy_abi.h`
// requires `cy_get_interface` to return a table with static storage duration — so sharing the
// pointer across threads reads the same constant bytes from every one of them. The engine state the
// entries reach is a different question, and one the SDK's session types answer: they are what
// confine calls to the thread that owns the connection.
unsafe impl Send for Interface {}
unsafe impl Sync for Interface {}

impl Interface {
    /// Wrap a table pointer that has already been validated.
    ///
    /// # Safety
    ///
    /// `table` must be non-null, must point at a live `CyInterface` for as long as this value is
    /// used, and its `header.table_size` must be at least `abi::TABLE_SIZE`. `host::Runtime` is the
    /// only caller in this crate and it checks all three.
    #[must_use]
    pub const unsafe fn from_raw(table: *const ffi::CyInterface) -> Self {
        Self { table }
    }

    /// The table this interface wraps, for the crate's own layout and version checks.
    #[must_use]
    pub fn table(&self) -> &ffi::CyInterface {
        // SAFETY: the constructor's contract is that the pointer is non-null and outlives us.
        unsafe { &*self.table }
    }

    /// The header the runtime published: its ABI version and the size of its table.
    #[must_use]
    pub fn header(&self) -> ffi::CyInterfaceHeader {
        self.table().header
    }

    /// Emit a message through the engine's log.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn log(
        &self,
        engine: ffi::CyEngine,
        severity: u32,
        message: *const ::std::ffi::c_char,
    ) -> Result<(), CallError> {
        let entry = self.table().log.ok_or(CallError::Missing("log"))?;
        unsafe { entry(engine, severity, message) };
        Ok(())
    }

    /// The last error message on this thread, or null.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn get_last_error(&self) -> Result<*const ::std::ffi::c_char, CallError> {
        let entry = self
            .table()
            .get_last_error
            .ok_or(CallError::Missing("get_last_error"))?;
        Ok(unsafe { entry() })
    }

    /// The last error code on this thread. Never fails.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn get_last_error_code(&self) -> Result<i32, CallError> {
        let entry = self
            .table()
            .get_last_error_code
            .ok_or(CallError::Missing("get_last_error_code"))?;
        Ok(unsafe { entry() })
    }

    /// Set this thread's last error.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn set_last_error(
        &self,
        result: i32,
        message: *const ::std::ffi::c_char,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .set_last_error
            .ok_or(CallError::Missing("set_last_error"))?;
        unsafe { entry(result, message) };
        Ok(())
    }

    /// A heap-backed string `CyVar`.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn var_make_string(
        &self,
        engine: ffi::CyEngine,
        utf8: *const ::std::ffi::c_char,
        length: u64,
    ) -> Result<ffi::CyVar, CallError> {
        let entry = self
            .table()
            .var_make_string
            .ok_or(CallError::Missing("var_make_string"))?;
        Ok(unsafe { entry(engine, utf8, length) })
    }

    /// A heap-backed byte-buffer `CyVar`.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn var_make_bytes(
        &self,
        engine: ffi::CyEngine,
        data: *const ::std::ffi::c_void,
        size: u64,
    ) -> Result<ffi::CyVar, CallError> {
        let entry = self
            .table()
            .var_make_bytes
            .ok_or(CallError::Missing("var_make_bytes"))?;
        Ok(unsafe { entry(engine, data, size) })
    }

    /// A copy that owns its own heap allocation, if any.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn var_clone(&self, value: *const ffi::CyVar) -> Result<ffi::CyVar, CallError> {
        let entry = self
            .table()
            .var_clone
            .ok_or(CallError::Missing("var_clone"))?;
        Ok(unsafe { entry(value) })
    }

    /// Release a `CyVar`'s heap allocation, if any.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn var_release(&self, value: *mut ffi::CyVar) -> Result<(), CallError> {
        let entry = self
            .table()
            .var_release
            .ok_or(CallError::Missing("var_release"))?;
        unsafe { entry(value) };
        Ok(())
    }

    /// Live heap-backed `CyVar` count, for leak detection.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn var_live_count(&self, engine: ffi::CyEngine) -> Result<u64, CallError> {
        let entry = self
            .table()
            .var_live_count
            .ok_or(CallError::Missing("var_live_count"))?;
        Ok(unsafe { entry(engine) })
    }

    /// The world bound to this engine, or null.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn engine_world(&self, engine: ffi::CyEngine) -> Result<ffi::CyWorld, CallError> {
        let entry = self
            .table()
            .engine_world
            .ok_or(CallError::Missing("engine_world"))?;
        Ok(unsafe { entry(engine) })
    }

    /// Create an entity and return its identifier.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn world_create_entity(
        &self,
        world: ffi::CyWorld,
    ) -> Result<ffi::CyEntity, CallError> {
        let entry = self
            .table()
            .world_create_entity
            .ok_or(CallError::Missing("world_create_entity"))?;
        Ok(unsafe { entry(world) })
    }

    /// Destroy an entity.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn world_destroy_entity(
        &self,
        world: ffi::CyWorld,
        entity: ffi::CyEntity,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .world_destroy_entity
            .ok_or(CallError::Missing("world_destroy_entity"))?;
        let raw = unsafe { entry(world, entity) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Whether an entity identifier is live.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn world_entity_alive(
        &self,
        world: ffi::CyWorld,
        entity: ffi::CyEntity,
    ) -> Result<bool, CallError> {
        let entry = self
            .table()
            .world_entity_alive
            .ok_or(CallError::Missing("world_entity_alive"))?;
        Ok(unsafe { entry(world, entity) })
    }

    /// The world's structural-change counter.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn world_epoch(&self, world: ffi::CyWorld) -> Result<u64, CallError> {
        let entry = self
            .table()
            .world_epoch
            .ok_or(CallError::Missing("world_epoch"))?;
        Ok(unsafe { entry(world) })
    }

    /// Register a component type; 0 on failure.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn world_register_component(
        &self,
        world: ffi::CyWorld,
        descriptor: *const ffi::CyComponentTypeDesc,
    ) -> Result<ffi::CyComponentTypeId, CallError> {
        let entry = self
            .table()
            .world_register_component
            .ok_or(CallError::Missing("world_register_component"))?;
        Ok(unsafe { entry(world, descriptor) })
    }

    /// Look a component type up by name; 0 when absent.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn world_find_component(
        &self,
        world: ffi::CyWorld,
        name: *const ::std::ffi::c_char,
    ) -> Result<ffi::CyComponentTypeId, CallError> {
        let entry = self
            .table()
            .world_find_component
            .ok_or(CallError::Missing("world_find_component"))?;
        Ok(unsafe { entry(world, name) })
    }

    /// Add a component, optionally copying an initial value.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn world_add_component(
        &self,
        world: ffi::CyWorld,
        entity: ffi::CyEntity,
        component: ffi::CyComponentTypeId,
        initial: *const ::std::ffi::c_void,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .world_add_component
            .ok_or(CallError::Missing("world_add_component"))?;
        let raw = unsafe { entry(world, entity, component, initial) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Remove a component from an entity.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn world_remove_component(
        &self,
        world: ffi::CyWorld,
        entity: ffi::CyEntity,
        component: ffi::CyComponentTypeId,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .world_remove_component
            .ok_or(CallError::Missing("world_remove_component"))?;
        let raw = unsafe { entry(world, entity, component) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Whether an entity has a component.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn world_has_component(
        &self,
        world: ffi::CyWorld,
        entity: ffi::CyEntity,
        component: ffi::CyComponentTypeId,
    ) -> Result<bool, CallError> {
        let entry = self
            .table()
            .world_has_component
            .ok_or(CallError::Missing("world_has_component"))?;
        Ok(unsafe { entry(world, entity, component) })
    }

    /// Borrow a component's storage with the world's epoch.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn world_borrow_component(
        &self,
        world: ffi::CyWorld,
        entity: ffi::CyEntity,
        component: ffi::CyComponentTypeId,
    ) -> Result<ffi::CyBorrow, CallError> {
        let entry = self
            .table()
            .world_borrow_component
            .ok_or(CallError::Missing("world_borrow_component"))?;
        Ok(unsafe { entry(world, entity, component) })
    }

    /// Whether a borrow predates the world's current epoch.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn borrow_valid(
        &self,
        world: ffi::CyWorld,
        borrow: ffi::CyBorrow,
    ) -> Result<bool, CallError> {
        let entry = self
            .table()
            .borrow_valid
            .ok_or(CallError::Missing("borrow_valid"))?;
        Ok(unsafe { entry(world, borrow) })
    }

    /// Read one field as a `CyVar`.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn component_get_var(
        &self,
        world: ffi::CyWorld,
        entity: ffi::CyEntity,
        component: ffi::CyComponentTypeId,
        field: u32,
        into: *mut ffi::CyVar,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .component_get_var
            .ok_or(CallError::Missing("component_get_var"))?;
        let raw = unsafe { entry(world, entity, component, field, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Write one field from a `CyVar`.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn component_set_var(
        &self,
        world: ffi::CyWorld,
        entity: ffi::CyEntity,
        component: ffi::CyComponentTypeId,
        field: u32,
        value: *const ffi::CyVar,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .component_set_var
            .ok_or(CallError::Missing("component_set_var"))?;
        let raw = unsafe { entry(world, entity, component, field, value) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Read one `f32` field.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn component_get_f32(
        &self,
        world: ffi::CyWorld,
        entity: ffi::CyEntity,
        component: ffi::CyComponentTypeId,
        field: u32,
        into: *mut f32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .component_get_f32
            .ok_or(CallError::Missing("component_get_f32"))?;
        let raw = unsafe { entry(world, entity, component, field, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Write one `f32` field.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn component_set_f32(
        &self,
        world: ffi::CyWorld,
        entity: ffi::CyEntity,
        component: ffi::CyComponentTypeId,
        field: u32,
        value: f32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .component_set_f32
            .ok_or(CallError::Missing("component_set_f32"))?;
        let raw = unsafe { entry(world, entity, component, field, value) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Read one three-float field.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn component_get_vec3(
        &self,
        world: ffi::CyWorld,
        entity: ffi::CyEntity,
        component: ffi::CyComponentTypeId,
        field: u32,
        into: *mut f32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .component_get_vec3
            .ok_or(CallError::Missing("component_get_vec3"))?;
        let raw = unsafe { entry(world, entity, component, field, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Write one three-float field.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn component_set_vec3(
        &self,
        world: ffi::CyWorld,
        entity: ffi::CyEntity,
        component: ffi::CyComponentTypeId,
        field: u32,
        xyz: *const f32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .component_set_vec3
            .ok_or(CallError::Missing("component_set_vec3"))?;
        let raw = unsafe { entry(world, entity, component, field, xyz) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Register a behaviour type; null on failure.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn register_behaviour(
        &self,
        engine: ffi::CyEngine,
        name: *const ::std::ffi::c_char,
        vtable: *const ffi::CyBehaviourVTable,
    ) -> Result<ffi::CyBehaviourType, CallError> {
        let entry = self
            .table()
            .register_behaviour
            .ok_or(CallError::Missing("register_behaviour"))?;
        Ok(unsafe { entry(engine, name, vtable) })
    }

    /// Look a behaviour type up by name.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn find_behaviour(
        &self,
        engine: ffi::CyEngine,
        name: *const ::std::ffi::c_char,
    ) -> Result<ffi::CyBehaviourType, CallError> {
        let entry = self
            .table()
            .find_behaviour
            .ok_or(CallError::Missing("find_behaviour"))?;
        Ok(unsafe { entry(engine, name) })
    }

    /// The reload generation a behaviour is from.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn behaviour_generation(
        &self,
        behaviour: ffi::CyBehaviourType,
    ) -> Result<u32, CallError> {
        let entry = self
            .table()
            .behaviour_generation
            .ok_or(CallError::Missing("behaviour_generation"))?;
        Ok(unsafe { entry(behaviour) })
    }

    /// How many component types the world knows.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn world_component_count(&self, world: ffi::CyWorld) -> Result<u32, CallError> {
        let entry = self
            .table()
            .world_component_count
            .ok_or(CallError::Missing("world_component_count"))?;
        Ok(unsafe { entry(world) })
    }

    /// Describe a component type: size, alignment, field count.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn world_component_info(
        &self,
        world: ffi::CyWorld,
        component: ffi::CyComponentTypeId,
        into: *mut ffi::CyComponentInfo,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .world_component_info
            .ok_or(CallError::Missing("world_component_info"))?;
        let raw = unsafe { entry(world, component, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Describe one field of a component type.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn world_component_field(
        &self,
        world: ffi::CyWorld,
        component: ffi::CyComponentTypeId,
        field: u32,
        into: *mut ffi::CyFieldDesc,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .world_component_field
            .ok_or(CallError::Missing("world_component_field"))?;
        let raw = unsafe { entry(world, component, field, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// An entity's parent, or the null entity.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn world_parent(
        &self,
        world: ffi::CyWorld,
        entity: ffi::CyEntity,
    ) -> Result<ffi::CyEntity, CallError> {
        let entry = self
            .table()
            .world_parent
            .ok_or(CallError::Missing("world_parent"))?;
        Ok(unsafe { entry(world, entity) })
    }

    /// Reparent an entity.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn world_set_parent(
        &self,
        world: ffi::CyWorld,
        child: ffi::CyEntity,
        parent: ffi::CyEntity,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .world_set_parent
            .ok_or(CallError::Missing("world_set_parent"))?;
        let raw = unsafe { entry(world, child, parent) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// How many children an entity has.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn world_child_count(
        &self,
        world: ffi::CyWorld,
        entity: ffi::CyEntity,
    ) -> Result<u32, CallError> {
        let entry = self
            .table()
            .world_child_count
            .ok_or(CallError::Missing("world_child_count"))?;
        Ok(unsafe { entry(world, entity) })
    }

    /// One child, in the ECS's order rather than the authored order.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn world_child(
        &self,
        world: ffi::CyWorld,
        entity: ffi::CyEntity,
        index: u32,
    ) -> Result<ffi::CyEntity, CallError> {
        let entry = self
            .table()
            .world_child
            .ok_or(CallError::Missing("world_child"))?;
        Ok(unsafe { entry(world, entity, index) })
    }

    /// Enumerate a component's chunks; a null buffer asks for the count.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn world_chunks(
        &self,
        world: ffi::CyWorld,
        component: ffi::CyComponentTypeId,
        into: *mut ffi::CyChunk,
        capacity: u32,
        count: *mut u32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .world_chunks
            .ok_or(CallError::Missing("world_chunks"))?;
        let raw = unsafe { entry(world, component, into, capacity, count) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Open an isolated editor-service session.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn service_open(
        &self,
        engine: ffi::CyEngine,
        into: *mut ffi::CyServiceSession,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .service_open
            .ok_or(CallError::Missing("service_open"))?;
        let raw = unsafe { entry(engine, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Close an editor-service session.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn service_close(
        &self,
        engine: ffi::CyEngine,
        session: ffi::CyServiceSession,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .service_close
            .ok_or(CallError::Missing("service_close"))?;
        unsafe { entry(engine, session) };
        Ok(())
    }

    /// Submit one versioned asynchronous editor-service request.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn service_submit(
        &self,
        engine: ffi::CyEngine,
        session: ffi::CyServiceSession,
        request: *const ffi::CyServiceRequest,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .service_submit
            .ok_or(CallError::Missing("service_submit"))?;
        let raw = unsafe { entry(engine, session, request) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Cooperatively cancel an editor-service request.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn service_cancel(
        &self,
        engine: ffi::CyEngine,
        session: ffi::CyServiceSession,
        request_id: u64,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .service_cancel
            .ok_or(CallError::Missing("service_cancel"))?;
        let raw = unsafe { entry(engine, session, request_id) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Poll one editor-service event without blocking.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn service_poll(
        &self,
        engine: ffi::CyEngine,
        session: ffi::CyServiceSession,
        event: *mut ffi::CyServiceEvent,
        has_event: *mut bool,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .service_poll
            .ok_or(CallError::Missing("service_poll"))?;
        let raw = unsafe { entry(engine, session, event, has_event) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Read the engine clock and the current update phase.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn time_get(
        &self,
        engine: ffi::CyEngine,
        into: *mut ffi::CyTime,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .time_get
            .ok_or(CallError::Missing("time_get"))?;
        let raw = unsafe { entry(engine, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Resolve an input action by its declared name.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn input_find_action(
        &self,
        engine: ffi::CyEngine,
        name: *const ::std::ffi::c_char,
        into: *mut ffi::CyInputAction,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .input_find_action
            .ok_or(CallError::Missing("input_find_action"))?;
        let raw = unsafe { entry(engine, name, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Read one action's resolved state for an input user.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn input_action_state(
        &self,
        engine: ffi::CyEngine,
        user: u32,
        action: ffi::CyInputAction,
        into: *mut ffi::CyInputActionState,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .input_action_state
            .ok_or(CallError::Missing("input_action_state"))?;
        let raw = unsafe { entry(engine, user, action, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Read one action's resolved state by the action's name.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn input_action_state_by_name(
        &self,
        engine: ffi::CyEngine,
        user: u32,
        name: *const ::std::ffi::c_char,
        into: *mut ffi::CyInputActionState,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .input_action_state_by_name
            .ok_or(CallError::Missing("input_action_state_by_name"))?;
        let raw = unsafe { entry(engine, user, name, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Read an input user's pointer in window pixels (frame update only).
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn input_pointer(
        &self,
        engine: ffi::CyEngine,
        user: u32,
        into: *mut ffi::CyInputPointer,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .input_pointer
            .ok_or(CallError::Missing("input_pointer"))?;
        let raw = unsafe { entry(engine, user, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Read the modifier keys an input user holds (frame update only).
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn input_modifiers(
        &self,
        engine: ffi::CyEngine,
        user: u32,
        into: *mut u32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .input_modifiers
            .ok_or(CallError::Missing("input_modifiers"))?;
        let raw = unsafe { entry(engine, user, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Resolve a mapping context by its registered name.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn input_find_context(
        &self,
        engine: ffi::CyEngine,
        name: *const ::std::ffi::c_char,
        into: *mut ffi::CyInputContext,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .input_find_context
            .ok_or(CallError::Missing("input_find_context"))?;
        let raw = unsafe { entry(engine, name, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Push a mapping context onto an input user's stack.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn input_push_context(
        &self,
        engine: ffi::CyEngine,
        user: u32,
        context: ffi::CyInputContext,
        priority: i32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .input_push_context
            .ok_or(CallError::Missing("input_push_context"))?;
        let raw = unsafe { entry(engine, user, context, priority) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Remove a mapping context from an input user's stack.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn input_pop_context(
        &self,
        engine: ffi::CyEngine,
        user: u32,
        context: ffi::CyInputContext,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .input_pop_context
            .ok_or(CallError::Missing("input_pop_context"))?;
        let raw = unsafe { entry(engine, user, context) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// The camera of the primary view.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn camera_active(
        &self,
        engine: ffi::CyEngine,
        into: *mut ffi::CyCamera,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .camera_active
            .ok_or(CallError::Missing("camera_active"))?;
        let raw = unsafe { entry(engine, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// A camera's evaluated pose, projection and viewport.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn camera_view(
        &self,
        engine: ffi::CyEngine,
        camera: ffi::CyCamera,
        into: *mut ffi::CyCameraView,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .camera_view
            .ok_or(CallError::Missing("camera_view"))?;
        let raw = unsafe { entry(engine, camera, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// The world ray under a window-pixel point.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn camera_screen_to_ray(
        &self,
        engine: ffi::CyEngine,
        camera: ffi::CyCamera,
        screen: *const f32,
        into: *mut ffi::CyRay,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .camera_screen_to_ray
            .ok_or(CallError::Missing("camera_screen_to_ray"))?;
        let raw = unsafe { entry(engine, camera, screen, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Project world points to window pixels.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn camera_world_to_screen(
        &self,
        engine: ffi::CyEngine,
        camera: ffi::CyCamera,
        points: *const f32,
        count: u32,
        into: *mut ffi::CyScreenPoint,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .camera_world_to_screen
            .ok_or(CallError::Missing("camera_world_to_screen"))?;
        let raw = unsafe { entry(engine, camera, points, count, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Point a camera's rig at a focus.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn camera_set_target(
        &self,
        engine: ffi::CyEngine,
        camera: ffi::CyCamera,
        target: *const ffi::CyCameraTarget,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .camera_set_target
            .ok_or(CallError::Missing("camera_set_target"))?;
        let raw = unsafe { entry(engine, camera, target) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Override a camera's rig with an explicit pose.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn camera_set_pose(
        &self,
        engine: ffi::CyEngine,
        camera: ffi::CyCamera,
        pose: *const ffi::CyPose,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .camera_set_pose
            .ok_or(CallError::Missing("camera_set_pose"))?;
        let raw = unsafe { entry(engine, camera, pose) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Hand a camera back to its rig.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn camera_clear_pose(
        &self,
        engine: ffi::CyEngine,
        camera: ffi::CyCamera,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .camera_clear_pose
            .ok_or(CallError::Missing("camera_clear_pose"))?;
        let raw = unsafe { entry(engine, camera) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// The nearest physics hit along a ray.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn physics_raycast(
        &self,
        engine: ffi::CyEngine,
        ray: *const ffi::CyRay,
        filter: *const ffi::CyQueryFilter,
        into: *mut ffi::CyPhysicsHit,
        has_hit: *mut bool,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .physics_raycast
            .ok_or(CallError::Missing("physics_raycast"))?;
        let raw = unsafe { entry(engine, ray, filter, into, has_hit) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Every physics hit along a ray, nearest first.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn physics_raycast_all(
        &self,
        engine: ffi::CyEngine,
        ray: *const ffi::CyRay,
        filter: *const ffi::CyQueryFilter,
        into: *mut ffi::CyPhysicsHit,
        capacity: u32,
        count: *mut u32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .physics_raycast_all
            .ok_or(CallError::Missing("physics_raycast_all"))?;
        let raw = unsafe { entry(engine, ray, filter, into, capacity, count) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Sweep a shape and report its first hit.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    #[allow(clippy::too_many_arguments, reason = "mirrors the C ABI entry")]
    pub unsafe fn physics_shape_cast(
        &self,
        engine: ffi::CyEngine,
        shape: *const ffi::CyShape,
        start: *const ffi::CyPose,
        direction: *const f32,
        max_distance: f32,
        filter: *const ffi::CyQueryFilter,
        into: *mut ffi::CyPhysicsHit,
        has_hit: *mut bool,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .physics_shape_cast
            .ok_or(CallError::Missing("physics_shape_cast"))?;
        let raw = unsafe {
            entry(
                engine,
                shape,
                start,
                direction,
                max_distance,
                filter,
                into,
                has_hit,
            )
        };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Every entity whose body overlaps a shape.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    #[allow(clippy::too_many_arguments, reason = "mirrors the C ABI entry")]
    pub unsafe fn physics_overlap(
        &self,
        engine: ffi::CyEngine,
        shape: *const ffi::CyShape,
        pose: *const ffi::CyPose,
        filter: *const ffi::CyQueryFilter,
        into: *mut ffi::CyEntity,
        capacity: u32,
        count: *mut u32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .physics_overlap
            .ok_or(CallError::Missing("physics_overlap"))?;
        let raw = unsafe { entry(engine, shape, pose, filter, into, capacity, count) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Find a navigation path now.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn nav_find_path(
        &self,
        engine: ffi::CyEngine,
        request: *const ffi::CyNavPathRequest,
        into: *mut f32,
        capacity: u32,
        result: *mut ffi::CyNavPathResult,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .nav_find_path
            .ok_or(CallError::Missing("nav_find_path"))?;
        let raw = unsafe { entry(engine, request, into, capacity, result) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Queue a deterministic asynchronous path search.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn nav_request_path(
        &self,
        engine: ffi::CyEngine,
        request: *const ffi::CyNavPathRequest,
        into: *mut ffi::CyNavQuery,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .nav_request_path
            .ok_or(CallError::Missing("nav_request_path"))?;
        let raw = unsafe { entry(engine, request, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Poll a queued path search.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn nav_poll_path(
        &self,
        engine: ffi::CyEngine,
        query: ffi::CyNavQuery,
        into: *mut f32,
        capacity: u32,
        result: *mut ffi::CyNavPathResult,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .nav_poll_path
            .ok_or(CallError::Missing("nav_poll_path"))?;
        let raw = unsafe { entry(engine, query, into, capacity, result) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Cancel a queued path search.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn nav_cancel_path(
        &self,
        engine: ffi::CyEngine,
        query: ffi::CyNavQuery,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .nav_cancel_path
            .ok_or(CallError::Missing("nav_cancel_path"))?;
        let raw = unsafe { entry(engine, query) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Make an entity a crowd agent, or update its parameters.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn nav_agent_configure(
        &self,
        engine: ffi::CyEngine,
        entity: ffi::CyEntity,
        params: *const ffi::CyNavAgentParams,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .nav_agent_configure
            .ok_or(CallError::Missing("nav_agent_configure"))?;
        let raw = unsafe { entry(engine, entity, params) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Send a crowd agent to a target point.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn nav_agent_move_to(
        &self,
        engine: ffi::CyEngine,
        entity: ffi::CyEntity,
        target: *const f32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .nav_agent_move_to
            .ok_or(CallError::Missing("nav_agent_move_to"))?;
        let raw = unsafe { entry(engine, entity, target) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Stop a crowd agent where it is.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn nav_agent_stop(
        &self,
        engine: ffi::CyEngine,
        entity: ffi::CyEntity,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .nav_agent_stop
            .ok_or(CallError::Missing("nav_agent_stop"))?;
        let raw = unsafe { entry(engine, entity) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// A crowd agent's status, motion and target.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn nav_agent_state(
        &self,
        engine: ffi::CyEngine,
        entity: ffi::CyEntity,
        into: *mut ffi::CyNavAgentState,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .nav_agent_state
            .ok_or(CallError::Missing("nav_agent_state"))?;
        let raw = unsafe { entry(engine, entity, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Resolve an audio cue by its authored name.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn audio_find_cue(
        &self,
        engine: ffi::CyEngine,
        name: *const ::std::ffi::c_char,
        into: *mut ffi::CyAudioCue,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .audio_find_cue
            .ok_or(CallError::Missing("audio_find_cue"))?;
        let raw = unsafe { entry(engine, name, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Start an audio voice.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn audio_play(
        &self,
        engine: ffi::CyEngine,
        play: *const ffi::CyAudioPlay,
        voice: *mut ffi::CyAudioVoice,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .audio_play
            .ok_or(CallError::Missing("audio_play"))?;
        let raw = unsafe { entry(engine, play, voice) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Stop an audio voice, optionally fading out.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn audio_stop(
        &self,
        engine: ffi::CyEngine,
        voice: ffi::CyAudioVoice,
        fade_out: f32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .audio_stop
            .ok_or(CallError::Missing("audio_stop"))?;
        let raw = unsafe { entry(engine, voice, fade_out) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Whether an audio voice is still audible.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn audio_voice_playing(
        &self,
        engine: ffi::CyEngine,
        voice: ffi::CyAudioVoice,
    ) -> Result<bool, CallError> {
        let entry = self
            .table()
            .audio_voice_playing
            .ok_or(CallError::Missing("audio_voice_playing"))?;
        Ok(unsafe { entry(engine, voice) })
    }

    /// Resolve a mix bus by its authored name.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn audio_find_bus(
        &self,
        engine: ffi::CyEngine,
        name: *const ::std::ffi::c_char,
        into: *mut ffi::CyAudioBus,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .audio_find_bus
            .ok_or(CallError::Missing("audio_find_bus"))?;
        let raw = unsafe { entry(engine, name, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Set a mix bus's linear gain.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn audio_set_bus_volume(
        &self,
        engine: ffi::CyEngine,
        bus: ffi::CyAudioBus,
        volume: f32,
        fade: f32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .audio_set_bus_volume
            .ok_or(CallError::Missing("audio_set_bus_volume"))?;
        let raw = unsafe { entry(engine, bus, volume, fade) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Resolve a prefab or scene asset by its content path.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn spawn_resolve(
        &self,
        engine: ffi::CyEngine,
        asset: *const ::std::ffi::c_char,
        into: *mut ffi::CyPrefab,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .spawn_resolve
            .ok_or(CallError::Missing("spawn_resolve"))?;
        let raw = unsafe { entry(engine, asset, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Instantiate a prefab and return its root entity.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn spawn_instantiate(
        &self,
        engine: ffi::CyEngine,
        prefab: ffi::CyPrefab,
        params: *const ffi::CySpawnParams,
        root: *mut ffi::CyEntity,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .spawn_instantiate
            .ok_or(CallError::Missing("spawn_instantiate"))?;
        let raw = unsafe { entry(engine, prefab, params, root) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Instantiate a prefab once per pose, in one batch.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn spawn_instantiate_many(
        &self,
        engine: ffi::CyEngine,
        prefab: ffi::CyPrefab,
        parent: ffi::CyEntity,
        poses: *const ffi::CyPose,
        count: u32,
        roots: *mut ffi::CyEntity,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .spawn_instantiate_many
            .ok_or(CallError::Missing("spawn_instantiate_many"))?;
        let raw = unsafe { entry(engine, prefab, parent, poses, count, roots) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Destroy an entity and its whole subtree.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn spawn_destroy(
        &self,
        engine: ffi::CyEngine,
        root: ffi::CyEntity,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .spawn_destroy
            .ok_or(CallError::Missing("spawn_destroy"))?;
        let raw = unsafe { entry(engine, root) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Set one exposed parameter on a playing scene effect entity.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn vfx_effect_parameter_set(
        &self,
        engine: ffi::CyEngine,
        entity: ffi::CyEntity,
        emitter: *const ::std::ffi::c_char,
        parameter: *const ::std::ffi::c_char,
        value: *const ffi::CyVar,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .vfx_effect_parameter_set
            .ok_or(CallError::Missing("vfx_effect_parameter_set"))?;
        let raw = unsafe { entry(engine, entity, emitter, parameter, value) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Read one exposed parameter from a playing scene effect entity.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn vfx_effect_parameter_get(
        &self,
        engine: ffi::CyEngine,
        entity: ffi::CyEntity,
        emitter: *const ::std::ffi::c_char,
        parameter: *const ::std::ffi::c_char,
        into: *mut ffi::CyVar,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .vfx_effect_parameter_get
            .ok_or(CallError::Missing("vfx_effect_parameter_get"))?;
        let raw = unsafe { entry(engine, entity, emitter, parameter, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Schedule a module system into a stage by its access list.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn register_system(
        &self,
        engine: ffi::CyEngine,
        desc: *const ffi::CySystemDesc,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .register_system
            .ok_or(CallError::Missing("register_system"))?;
        let raw = unsafe { entry(engine, desc) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Resolve a node path, relative to a node or absolute.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn node_find(
        &self,
        engine: ffi::CyEngine,
        from: ffi::CyEntity,
        path: *const ::std::ffi::c_char,
        into: *mut ffi::CyEntity,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .node_find
            .ok_or(CallError::Missing("node_find"))?;
        let raw = unsafe { entry(engine, from, path, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Add a force at a body's centre of mass for the next step.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn physics_apply_force(
        &self,
        engine: ffi::CyEngine,
        entity: ffi::CyEntity,
        force: *const f32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .physics_apply_force
            .ok_or(CallError::Missing("physics_apply_force"))?;
        let raw = unsafe { entry(engine, entity, force) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Apply an impulse to a body, at a point or its centre.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn physics_apply_impulse(
        &self,
        engine: ffi::CyEngine,
        entity: ffi::CyEntity,
        impulse: *const f32,
        point: *const f32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .physics_apply_impulse
            .ok_or(CallError::Missing("physics_apply_impulse"))?;
        let raw = unsafe { entry(engine, entity, impulse, point) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Add a torque to a body for the next step.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn physics_apply_torque(
        &self,
        engine: ffi::CyEngine,
        entity: ffi::CyEntity,
        torque: *const f32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .physics_apply_torque
            .ok_or(CallError::Missing("physics_apply_torque"))?;
        let raw = unsafe { entry(engine, entity, torque) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Replace a body's linear and or angular velocity.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn physics_set_velocity(
        &self,
        engine: ffi::CyEngine,
        entity: ffi::CyEntity,
        linear: *const f32,
        angular: *const f32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .physics_set_velocity
            .ok_or(CallError::Missing("physics_set_velocity"))?;
        let raw = unsafe { entry(engine, entity, linear, angular) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Read a body's linear and angular velocity.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn physics_get_velocity(
        &self,
        engine: ffi::CyEngine,
        entity: ffi::CyEntity,
        linear: *mut f32,
        angular: *mut f32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .physics_get_velocity
            .ok_or(CallError::Missing("physics_get_velocity"))?;
        let raw = unsafe { entry(engine, entity, linear, angular) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Give an entity a capsule character controller.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn character_create(
        &self,
        engine: ffi::CyEngine,
        entity: ffi::CyEntity,
        desc: *const ffi::CyCharacterDesc,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .character_create
            .ok_or(CallError::Missing("character_create"))?;
        let raw = unsafe { entry(engine, entity, desc) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Remove an entity's character controller and its body.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn character_destroy(
        &self,
        engine: ffi::CyEngine,
        entity: ffi::CyEntity,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .character_destroy
            .ok_or(CallError::Missing("character_destroy"))?;
        let raw = unsafe { entry(engine, entity) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Move a character by one fixed step.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn character_move(
        &self,
        engine: ffi::CyEngine,
        entity: ffi::CyEntity,
        input: *const ffi::CyCharacterInput,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .character_move
            .ok_or(CallError::Missing("character_move"))?;
        let raw = unsafe { entry(engine, entity, input) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Read what a character's last move produced.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn character_state(
        &self,
        engine: ffi::CyEngine,
        entity: ffi::CyEntity,
        into: *mut ffi::CyCharacterState,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .character_state
            .ok_or(CallError::Missing("character_state"))?;
        let raw = unsafe { entry(engine, entity, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// The screen's root interface element.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn ui_root(
        &self,
        engine: ffi::CyEngine,
        into: *mut ffi::CyUiElement,
    ) -> Result<(), CallError> {
        let entry = self.table().ui_root.ok_or(CallError::Missing("ui_root"))?;
        let raw = unsafe { entry(engine, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Create an interface element as the last child of a parent.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn ui_create(
        &self,
        engine: ffi::CyEngine,
        parent: ffi::CyUiElement,
        desc: *const ffi::CyUiElementDesc,
        into: *mut ffi::CyUiElement,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .ui_create
            .ok_or(CallError::Missing("ui_create"))?;
        let raw = unsafe { entry(engine, parent, desc, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Destroy an interface element and its subtree.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn ui_destroy(
        &self,
        engine: ffi::CyEngine,
        element: ffi::CyUiElement,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .ui_destroy
            .ok_or(CallError::Missing("ui_destroy"))?;
        let raw = unsafe { entry(engine, element) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Replace an interface element's layout input.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn ui_set_layout(
        &self,
        engine: ffi::CyEngine,
        element: ffi::CyUiElement,
        layout: *const ffi::CyUiLayout,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .ui_set_layout
            .ok_or(CallError::Missing("ui_set_layout"))?;
        let raw = unsafe { entry(engine, element, layout) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Replace what an interface element draws.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn ui_set_style(
        &self,
        engine: ffi::CyEngine,
        element: ffi::CyUiElement,
        style: *const ffi::CyUiStyle,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .ui_set_style
            .ok_or(CallError::Missing("ui_set_style"))?;
        let raw = unsafe { entry(engine, element, style) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Set a label's or a button's text.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn ui_set_text(
        &self,
        engine: ffi::CyEngine,
        element: ffi::CyUiElement,
        text: *const ::std::ffi::c_char,
        colour: u32,
        pixel_scale: u32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .ui_set_text
            .ok_or(CallError::Missing("ui_set_text"))?;
        let raw = unsafe { entry(engine, element, text, colour, pixel_scale) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Set an image element's atlas page and rectangle.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn ui_set_image(
        &self,
        engine: ffi::CyEngine,
        element: ffi::CyUiElement,
        page: u32,
        uv: *const f32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .ui_set_image
            .ok_or(CallError::Missing("ui_set_image"))?;
        let raw = unsafe { entry(engine, element, page, uv) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Set a progress bar's fraction.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn ui_set_progress(
        &self,
        engine: ffi::CyEngine,
        element: ffi::CyUiElement,
        value: f32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .ui_set_progress
            .ok_or(CallError::Missing("ui_set_progress"))?;
        let raw = unsafe { entry(engine, element, value) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Show, hide or collapse an interface element.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn ui_set_visibility(
        &self,
        engine: ffi::CyEngine,
        element: ffi::CyUiElement,
        visibility: u32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .ui_set_visibility
            .ok_or(CallError::Missing("ui_set_visibility"))?;
        let raw = unsafe { entry(engine, element, visibility) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Set an interface element's opacity.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn ui_set_opacity(
        &self,
        engine: ffi::CyEngine,
        element: ffi::CyUiElement,
        opacity: f32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .ui_set_opacity
            .ok_or(CallError::Missing("ui_set_opacity"))?;
        let raw = unsafe { entry(engine, element, opacity) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Read where the last layout put an interface element.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn ui_element_rect(
        &self,
        engine: ffi::CyEngine,
        element: ffi::CyUiElement,
        into: *mut f32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .ui_element_rect
            .ok_or(CallError::Missing("ui_element_rect"))?;
        let raw = unsafe { entry(engine, element, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// The module's interface element under a window point.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn ui_hit_test(
        &self,
        engine: ffi::CyEngine,
        position: *const f32,
        into: *mut ffi::CyUiElement,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .ui_hit_test
            .ok_or(CallError::Missing("ui_hit_test"))?;
        let raw = unsafe { entry(engine, position, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// The module's interface element with keyboard focus.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn ui_focus(
        &self,
        engine: ffi::CyEngine,
        into: *mut ffi::CyUiElement,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .ui_focus
            .ok_or(CallError::Missing("ui_focus"))?;
        let raw = unsafe { entry(engine, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Move keyboard focus to a button, or clear it.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn ui_set_focus(
        &self,
        engine: ffi::CyEngine,
        element: ffi::CyUiElement,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .ui_set_focus
            .ok_or(CallError::Missing("ui_set_focus"))?;
        let raw = unsafe { entry(engine, element) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Give an entity an animator over a registered rig.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn animation_attach(
        &self,
        engine: ffi::CyEngine,
        entity: ffi::CyEntity,
        desc: *const ffi::CyAnimatorDesc,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .animation_attach
            .ok_or(CallError::Missing("animation_attach"))?;
        let raw = unsafe { entry(engine, entity, desc) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Remove an entity's animator.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn animation_detach(
        &self,
        engine: ffi::CyEngine,
        entity: ffi::CyEntity,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .animation_detach
            .ok_or(CallError::Missing("animation_detach"))?;
        let raw = unsafe { entry(engine, entity) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Crossfade an animator to a state, or cut with zero seconds.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn animation_play(
        &self,
        engine: ffi::CyEngine,
        entity: ffi::CyEntity,
        state: *const ::std::ffi::c_char,
        crossfade: f32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .animation_play
            .ok_or(CallError::Missing("animation_play"))?;
        let raw = unsafe { entry(engine, entity, state, crossfade) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Blend an animator back to its program's entry state.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn animation_stop(
        &self,
        engine: ffi::CyEngine,
        entity: ffi::CyEntity,
        blend: f32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .animation_stop
            .ok_or(CallError::Missing("animation_stop"))?;
        let raw = unsafe { entry(engine, entity, blend) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Set an animation program parameter.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn animation_set_float(
        &self,
        engine: ffi::CyEngine,
        entity: ffi::CyEntity,
        parameter: *const ::std::ffi::c_char,
        value: f32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .animation_set_float
            .ok_or(CallError::Missing("animation_set_float"))?;
        let raw = unsafe { entry(engine, entity, parameter, value) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Set an animation condition parameter to one or zero.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn animation_set_bool(
        &self,
        engine: ffi::CyEngine,
        entity: ffi::CyEntity,
        parameter: *const ::std::ffi::c_char,
        value: bool,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .animation_set_bool
            .ok_or(CallError::Missing("animation_set_bool"))?;
        let raw = unsafe { entry(engine, entity, parameter, value) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Raise an animation parameter for exactly one tick.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn animation_fire_trigger(
        &self,
        engine: ffi::CyEngine,
        entity: ffi::CyEntity,
        parameter: *const ::std::ffi::c_char,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .animation_fire_trigger
            .ok_or(CallError::Missing("animation_fire_trigger"))?;
        let raw = unsafe { entry(engine, entity, parameter) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Read an animation program parameter.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn animation_get_float(
        &self,
        engine: ffi::CyEngine,
        entity: ffi::CyEntity,
        parameter: *const ::std::ffi::c_char,
        into: *mut f32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .animation_get_float
            .ok_or(CallError::Missing("animation_get_float"))?;
        let raw = unsafe { entry(engine, entity, parameter, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Where an animator's state machine is.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn animation_state(
        &self,
        engine: ffi::CyEngine,
        entity: ffi::CyEntity,
        into: *mut ffi::CyAnimatorState,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .animation_state
            .ok_or(CallError::Missing("animation_state"))?;
        let raw = unsafe { entry(engine, entity, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// The animation events of the ticks since the previous frame.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn animation_events(
        &self,
        engine: ffi::CyEngine,
        into: *mut ffi::CyAnimationEvent,
        capacity: u32,
        count: *mut u32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .animation_events
            .ok_or(CallError::Missing("animation_events"))?;
        let raw = unsafe { entry(engine, into, capacity, count) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// An animator's last root motion delta and running total.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn animation_root_motion(
        &self,
        engine: ffi::CyEngine,
        entity: ffi::CyEntity,
        into: *mut ffi::CyRootMotion,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .animation_root_motion
            .ok_or(CallError::Missing("animation_root_motion"))?;
        let raw = unsafe { entry(engine, entity, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Take an accumulating animator's root motion.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn animation_take_root_motion(
        &self,
        engine: ffi::CyEngine,
        entity: ffi::CyEntity,
        into: *mut ffi::CyRootMotion,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .animation_take_root_motion
            .ok_or(CallError::Missing("animation_take_root_motion"))?;
        let raw = unsafe { entry(engine, entity, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Choose where an animator's root motion goes.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn animation_set_root_motion(
        &self,
        engine: ffi::CyEngine,
        entity: ffi::CyEntity,
        mode: u32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .animation_set_root_motion
            .ok_or(CallError::Missing("animation_set_root_motion"))?;
        let raw = unsafe { entry(engine, entity, mode) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// A skeleton joint's world pose from the evaluated pose.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn animation_joint_pose(
        &self,
        engine: ffi::CyEngine,
        entity: ffi::CyEntity,
        joint: *const ::std::ffi::c_char,
        into: *mut ffi::CyPose,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .animation_joint_pose
            .ok_or(CallError::Missing("animation_joint_pose"))?;
        let raw = unsafe { entry(engine, entity, joint, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Read a fixed-point field's raw value.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn component_get_fixed(
        &self,
        world: ffi::CyWorld,
        entity: ffi::CyEntity,
        component: ffi::CyComponentTypeId,
        field: u32,
        into: *mut ffi::CyFixed,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .component_get_fixed
            .ok_or(CallError::Missing("component_get_fixed"))?;
        let raw = unsafe { entry(world, entity, component, field, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Write a fixed-point field's raw value.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn component_set_fixed(
        &self,
        world: ffi::CyWorld,
        entity: ffi::CyEntity,
        component: ffi::CyComponentTypeId,
        field: u32,
        value: ffi::CyFixed,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .component_set_fixed
            .ok_or(CallError::Missing("component_set_fixed"))?;
        let raw = unsafe { entry(world, entity, component, field, value) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// The deterministic math kernel's version.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn detmath_kernel_version(&self) -> Result<u32, CallError> {
        let entry = self
            .table()
            .detmath_kernel_version
            .ok_or(CallError::Missing("detmath_kernel_version"))?;
        Ok(unsafe { entry() })
    }

    /// The fixed-point square root, correctly rounded.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn detmath_sqrt(&self, x: ffi::CyFixed) -> Result<ffi::CyFixed, CallError> {
        let entry = self
            .table()
            .detmath_sqrt
            .ok_or(CallError::Missing("detmath_sqrt"))?;
        Ok(unsafe { entry(x) })
    }

    /// The fixed-point sine of a binary angle.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn detmath_sin(&self, angle: ffi::CyAngle) -> Result<ffi::CyFixed, CallError> {
        let entry = self
            .table()
            .detmath_sin
            .ok_or(CallError::Missing("detmath_sin"))?;
        Ok(unsafe { entry(angle) })
    }

    /// The fixed-point cosine of a binary angle.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn detmath_cos(&self, angle: ffi::CyAngle) -> Result<ffi::CyFixed, CallError> {
        let entry = self
            .table()
            .detmath_cos
            .ok_or(CallError::Missing("detmath_cos"))?;
        Ok(unsafe { entry(angle) })
    }

    /// The fixed-point tangent of a binary angle.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn detmath_tan(&self, angle: ffi::CyAngle) -> Result<ffi::CyFixed, CallError> {
        let entry = self
            .table()
            .detmath_tan
            .ok_or(CallError::Missing("detmath_tan"))?;
        Ok(unsafe { entry(angle) })
    }

    /// The binary angle whose tangent is `x`.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn detmath_atan(&self, x: ffi::CyFixed) -> Result<ffi::CyAngle, CallError> {
        let entry = self
            .table()
            .detmath_atan
            .ok_or(CallError::Missing("detmath_atan"))?;
        Ok(unsafe { entry(x) })
    }

    /// The binary angle of the vector (x, y).
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn detmath_atan2(
        &self,
        y: ffi::CyFixed,
        x: ffi::CyFixed,
    ) -> Result<ffi::CyAngle, CallError> {
        let entry = self
            .table()
            .detmath_atan2
            .ok_or(CallError::Missing("detmath_atan2"))?;
        Ok(unsafe { entry(y, x) })
    }

    /// The binary angle whose sine is `x`.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn detmath_asin(&self, x: ffi::CyFixed) -> Result<ffi::CyAngle, CallError> {
        let entry = self
            .table()
            .detmath_asin
            .ok_or(CallError::Missing("detmath_asin"))?;
        Ok(unsafe { entry(x) })
    }

    /// The binary angle whose cosine is `x`.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn detmath_acos(&self, x: ffi::CyFixed) -> Result<ffi::CyAngle, CallError> {
        let entry = self
            .table()
            .detmath_acos
            .ok_or(CallError::Missing("detmath_acos"))?;
        Ok(unsafe { entry(x) })
    }

    /// Two to the fixed-point power `x`.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn detmath_exp2(&self, x: ffi::CyFixed) -> Result<ffi::CyFixed, CallError> {
        let entry = self
            .table()
            .detmath_exp2
            .ok_or(CallError::Missing("detmath_exp2"))?;
        Ok(unsafe { entry(x) })
    }

    /// The base-two logarithm of a fixed-point value.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn detmath_log2(&self, x: ffi::CyFixed) -> Result<ffi::CyFixed, CallError> {
        let entry = self
            .table()
            .detmath_log2
            .ok_or(CallError::Missing("detmath_log2"))?;
        Ok(unsafe { entry(x) })
    }

    /// e to the fixed-point power `x`.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn detmath_exp(&self, x: ffi::CyFixed) -> Result<ffi::CyFixed, CallError> {
        let entry = self
            .table()
            .detmath_exp
            .ok_or(CallError::Missing("detmath_exp"))?;
        Ok(unsafe { entry(x) })
    }

    /// The natural logarithm of a fixed-point value.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn detmath_log(&self, x: ffi::CyFixed) -> Result<ffi::CyFixed, CallError> {
        let entry = self
            .table()
            .detmath_log
            .ok_or(CallError::Missing("detmath_log"))?;
        Ok(unsafe { entry(x) })
    }

    /// `x` to the power `y`, for positive `x`.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn detmath_pow(
        &self,
        x: ffi::CyFixed,
        y: ffi::CyFixed,
    ) -> Result<ffi::CyFixed, CallError> {
        let entry = self
            .table()
            .detmath_pow
            .ok_or(CallError::Missing("detmath_pow"))?;
        Ok(unsafe { entry(x, y) })
    }

    /// A deterministic math function over a span of raw inputs.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn detmath_evaluate(
        &self,
        function: u32,
        x: *const ffi::CyFixed,
        y: *const ffi::CyFixed,
        into: *mut ffi::CyFixed,
        count: u64,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .detmath_evaluate
            .ok_or(CallError::Missing("detmath_evaluate"))?;
        let raw = unsafe { entry(function, x, y, into, count) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Enlist a unit in the lockstep session before its first tick.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn lockstep_enlist(
        &self,
        engine: ffi::CyEngine,
        desc: *const ffi::CyLockstepUnitDesc,
        into: *mut u32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .lockstep_enlist
            .ok_or(CallError::Missing("lockstep_enlist"))?;
        let raw = unsafe { entry(engine, desc, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Record an order for the lockstep session's next tick.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn lockstep_order(
        &self,
        engine: ffi::CyEngine,
        order: *const ffi::CyLockstepOrder,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .lockstep_order
            .ok_or(CallError::Missing("lockstep_order"))?;
        let raw = unsafe { entry(engine, order) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// A lockstep unit's authoritative state.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn lockstep_unit(
        &self,
        engine: ffi::CyEngine,
        unit: u32,
        into: *mut ffi::CyLockstepUnit,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .lockstep_unit
            .ok_or(CallError::Missing("lockstep_unit"))?;
        let raw = unsafe { entry(engine, unit, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// The lockstep session's tick, log, hash and digest.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn lockstep_status(
        &self,
        engine: ffi::CyEngine,
        into: *mut ffi::CyLockstepStatus,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .lockstep_status
            .ok_or(CallError::Missing("lockstep_status"))?;
        let raw = unsafe { entry(engine, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// The running world's global illumination settings.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn gi_get_settings(
        &self,
        engine: ffi::CyEngine,
        into: *mut ffi::CyGiSettings,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .gi_get_settings
            .ok_or(CallError::Missing("gi_get_settings"))?;
        let raw = unsafe { entry(engine, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Apply global illumination settings from the next frame.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn gi_set_settings(
        &self,
        engine: ffi::CyEngine,
        settings: *const ffi::CyGiSettings,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .gi_set_settings
            .ok_or(CallError::Missing("gi_set_settings"))?;
        let raw = unsafe { entry(engine, settings) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Place a GI volume.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn gi_volume_create(
        &self,
        engine: ffi::CyEngine,
        desc: *const ffi::CyGiVolumeDesc,
        into: *mut ffi::CyGiVolume,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .gi_volume_create
            .ok_or(CallError::Missing("gi_volume_create"))?;
        let raw = unsafe { entry(engine, desc, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Replace a GI volume's description.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn gi_volume_update(
        &self,
        engine: ffi::CyEngine,
        volume: ffi::CyGiVolume,
        desc: *const ffi::CyGiVolumeDesc,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .gi_volume_update
            .ok_or(CallError::Missing("gi_volume_update"))?;
        let raw = unsafe { entry(engine, volume, desc) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Remove a GI volume.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn gi_volume_destroy(
        &self,
        engine: ffi::CyEngine,
        volume: ffi::CyGiVolume,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .gi_volume_destroy
            .ok_or(CallError::Missing("gi_volume_destroy"))?;
        let raw = unsafe { entry(engine, volume) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Set an object's illumination class, or clear it.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn gi_object_set_class(
        &self,
        engine: ffi::CyEngine,
        entity: ffi::CyEntity,
        klass: u32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .gi_object_set_class
            .ok_or(CallError::Missing("gi_object_set_class"))?;
        let raw = unsafe { entry(engine, entity, klass) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// The illumination class an object has now.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn gi_object_class(
        &self,
        engine: ffi::CyEngine,
        entity: ffi::CyEntity,
        into: *mut u32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .gi_object_class
            .ok_or(CallError::Missing("gi_object_class"))?;
        let raw = unsafe { entry(engine, entity, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// What GI makes of an object's or a material's emission.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn gi_emission_set(
        &self,
        engine: ffi::CyEngine,
        entity: ffi::CyEntity,
        material: u64,
        mode: u32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .gi_emission_set
            .ok_or(CallError::Missing("gi_emission_set"))?;
        let raw = unsafe { entry(engine, entity, material, mode) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// The indirect light arriving at a point.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn gi_sample_irradiance(
        &self,
        engine: ffi::CyEngine,
        position: *const f32,
        normal: *const f32,
        into: *mut ffi::CyGiIrradiance,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .gi_sample_irradiance
            .ok_or(CallError::Missing("gi_sample_irradiance"))?;
        let raw = unsafe { entry(engine, position, normal, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// What the global illumination did on the last frame.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn gi_status(
        &self,
        engine: ffi::CyEngine,
        into: *mut ffi::CyGiStatus,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .gi_status
            .ok_or(CallError::Missing("gi_status"))?;
        let raw = unsafe { entry(engine, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Give an entity a vision: its team's sight to a reveal radius.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn fog_set_vision(
        &self,
        engine: ffi::CyEngine,
        entity: ffi::CyEntity,
        vision: *const ffi::CyFogVision,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .fog_set_vision
            .ok_or(CallError::Missing("fog_set_vision"))?;
        let raw = unsafe { entry(engine, entity, vision) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// The vision an entity was given.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn fog_get_vision(
        &self,
        engine: ffi::CyEngine,
        entity: ffi::CyEntity,
        into: *mut ffi::CyFogVision,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .fog_get_vision
            .ok_or(CallError::Missing("fog_get_vision"))?;
        let raw = unsafe { entry(engine, entity, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// How a team knows the fog of war cell holding a position.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn fog_cell(
        &self,
        engine: ffi::CyEngine,
        team: u32,
        position: *const ffi::CyFixedVec2,
        into: *mut u32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .fog_cell
            .ok_or(CallError::Missing("fog_cell"))?;
        let raw = unsafe { entry(engine, team, position, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// How a team sees an entity through the fog of war.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn fog_sight(
        &self,
        engine: ffi::CyEngine,
        team: u32,
        entity: ffi::CyEntity,
        into: *mut u32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .fog_sight
            .ok_or(CallError::Missing("fog_sight"))?;
        let raw = unsafe { entry(engine, team, entity, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// The fog of war grid and its last update.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn fog_status(
        &self,
        engine: ffi::CyEngine,
        into: *mut ffi::CyFogStatus,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .fog_status
            .ok_or(CallError::Missing("fog_status"))?;
        let raw = unsafe { entry(engine, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// A light a game makes: a muzzle flash, a spark, a torch.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn light_spawn(
        &self,
        engine: ffi::CyEngine,
        desc: *const ffi::CyLightDesc,
        into: *mut ffi::CyLight,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .light_spawn
            .ok_or(CallError::Missing("light_spawn"))?;
        let raw = unsafe { entry(engine, desc, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Replace a live light's description, keeping its age.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn light_update(
        &self,
        engine: ffi::CyEngine,
        light: ffi::CyLight,
        desc: *const ffi::CyLightDesc,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .light_update
            .ok_or(CallError::Missing("light_update"))?;
        let raw = unsafe { entry(engine, light, desc) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// End a light now.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn light_destroy(
        &self,
        engine: ffi::CyEngine,
        light: ffi::CyLight,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .light_destroy
            .ok_or(CallError::Missing("light_destroy"))?;
        let raw = unsafe { entry(engine, light) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Whether a light is alive.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn light_alive(
        &self,
        engine: ffi::CyEngine,
        light: ffi::CyLight,
        into: *mut u32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .light_alive
            .ok_or(CallError::Missing("light_alive"))?;
        let raw = unsafe { entry(engine, light, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// The light pool: live, capacity, spawned, expired, refused.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn light_status(
        &self,
        engine: ffi::CyEngine,
        into: *mut ffi::CyLightStatus,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .light_status
            .ok_or(CallError::Missing("light_status"))?;
        let raw = unsafe { entry(engine, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Make a UI document's widgets under a parent.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn ui_load_document(
        &self,
        engine: ffi::CyEngine,
        parent: ffi::CyUiElement,
        desc: *const ffi::CyUiDocumentDesc,
        into: *mut ffi::CyUiElement,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .ui_load_document
            .ok_or(CallError::Missing("ui_load_document"))?;
        let raw = unsafe { entry(engine, parent, desc, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Replace the widget toolkit's style sheet.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn ui_load_stylesheet(
        &self,
        engine: ffi::CyEngine,
        text: *const ::std::ffi::c_char,
        size: u64,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .ui_load_stylesheet
            .ok_or(CallError::Missing("ui_load_stylesheet"))?;
        let raw = unsafe { entry(engine, text, size) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// The first widget under a scope with an id.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn ui_find(
        &self,
        engine: ffi::CyEngine,
        scope: ffi::CyUiElement,
        id: *const ::std::ffi::c_char,
        into: *mut ffi::CyUiElement,
    ) -> Result<(), CallError> {
        let entry = self.table().ui_find.ok_or(CallError::Missing("ui_find"))?;
        let raw = unsafe { entry(engine, scope, id, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Make a widget under a parent.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn ui_create_widget(
        &self,
        engine: ffi::CyEngine,
        parent: ffi::CyUiElement,
        desc: *const ffi::CyUiWidgetDesc,
        into: *mut ffi::CyUiElement,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .ui_create_widget
            .ok_or(CallError::Missing("ui_create_widget"))?;
        let raw = unsafe { entry(engine, parent, desc, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// A widget's caption or text.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn ui_widget_set_text(
        &self,
        engine: ffi::CyEngine,
        widget: ffi::CyUiElement,
        text: *const ::std::ffi::c_char,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .ui_widget_set_text
            .ok_or(CallError::Missing("ui_widget_set_text"))?;
        let raw = unsafe { entry(engine, widget, text) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// A widget's text, into a buffer.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn ui_widget_text(
        &self,
        engine: ffi::CyEngine,
        widget: ffi::CyUiElement,
        buffer: *mut ::std::ffi::c_char,
        capacity: u32,
        size: *mut u32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .ui_widget_text
            .ok_or(CallError::Missing("ui_widget_text"))?;
        let raw = unsafe { entry(engine, widget, buffer, capacity, size) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// A slider's, progress bar's or toggle's value.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn ui_widget_set_value(
        &self,
        engine: ffi::CyEngine,
        widget: ffi::CyUiElement,
        value: f32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .ui_widget_set_value
            .ok_or(CallError::Missing("ui_widget_set_value"))?;
        let raw = unsafe { entry(engine, widget, value) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// A widget's value.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn ui_widget_value(
        &self,
        engine: ffi::CyEngine,
        widget: ffi::CyUiElement,
        into: *mut f32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .ui_widget_value
            .ok_or(CallError::Missing("ui_widget_value"))?;
        let raw = unsafe { entry(engine, widget, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// A widget's selected item.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn ui_widget_set_selected(
        &self,
        engine: ffi::CyEngine,
        widget: ffi::CyUiElement,
        index: u32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .ui_widget_set_selected
            .ok_or(CallError::Missing("ui_widget_set_selected"))?;
        let raw = unsafe { entry(engine, widget, index) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// A widget's selected item.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn ui_widget_selected(
        &self,
        engine: ffi::CyEngine,
        widget: ffi::CyUiElement,
        into: *mut u32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .ui_widget_selected
            .ok_or(CallError::Missing("ui_widget_selected"))?;
        let raw = unsafe { entry(engine, widget, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// A radio group's, drop-down's or list's items.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn ui_widget_set_items(
        &self,
        engine: ffi::CyEngine,
        widget: ffi::CyUiElement,
        items: *const *const ::std::ffi::c_char,
        count: u32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .ui_widget_set_items
            .ok_or(CallError::Missing("ui_widget_set_items"))?;
        let raw = unsafe { entry(engine, widget, items, count) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Whether a widget takes input.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn ui_widget_set_enabled(
        &self,
        engine: ffi::CyEngine,
        widget: ffi::CyUiElement,
        enabled: u32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .ui_widget_set_enabled
            .ok_or(CallError::Missing("ui_widget_set_enabled"))?;
        let raw = unsafe { entry(engine, widget, enabled) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// A widget's style classes.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn ui_widget_set_classes(
        &self,
        engine: ffi::CyEngine,
        widget: ffi::CyUiElement,
        classes: *const ::std::ffi::c_char,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .ui_widget_set_classes
            .ok_or(CallError::Missing("ui_widget_set_classes"))?;
        let raw = unsafe { entry(engine, widget, classes) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Open or close a drop-down or a dialog.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn ui_widget_open(
        &self,
        engine: ffi::CyEngine,
        widget: ffi::CyUiElement,
        open: u32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .ui_widget_open
            .ok_or(CallError::Missing("ui_widget_open"))?;
        let raw = unsafe { entry(engine, widget, open) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Animate one of a widget's paint properties.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn ui_widget_animate(
        &self,
        engine: ffi::CyEngine,
        widget: ffi::CyUiElement,
        animation: *const ffi::CyUiAnimation,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .ui_widget_animate
            .ok_or(CallError::Missing("ui_widget_animate"))?;
        let raw = unsafe { entry(engine, widget, animation) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Deliver a semantic interface action.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn ui_navigate(
        &self,
        engine: ffi::CyEngine,
        action: u32,
        consumed: *mut u32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .ui_navigate
            .ok_or(CallError::Missing("ui_navigate"))?;
        let raw = unsafe { entry(engine, action, consumed) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Give a camera first-person behaviours, or new settings.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn first_person_configure(
        &self,
        engine: ffi::CyEngine,
        camera: ffi::CyCamera,
        desc: *const ffi::CyFirstPersonDesc,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .first_person_configure
            .ok_or(CallError::Missing("first_person_configure"))?;
        let raw = unsafe { entry(engine, camera, desc) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// A first-person camera's input for this frame.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn first_person_input(
        &self,
        engine: ffi::CyEngine,
        camera: ffi::CyCamera,
        input: *const ffi::CyFirstPersonInput,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .first_person_input
            .ok_or(CallError::Missing("first_person_input"))?;
        let raw = unsafe { entry(engine, camera, input) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// A shot's kick into the recoil spring.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn first_person_kick(
        &self,
        engine: ffi::CyEngine,
        camera: ffi::CyCamera,
        pitch: f32,
        yaw: f32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .first_person_kick
            .ok_or(CallError::Missing("first_person_kick"))?;
        let raw = unsafe { entry(engine, camera, pitch, yaw) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// A cut: the look set and every smoothed state at rest.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn first_person_reset(
        &self,
        engine: ffi::CyEngine,
        camera: ffi::CyCamera,
        yaw: f32,
        pitch: f32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .first_person_reset
            .ok_or(CallError::Missing("first_person_reset"))?;
        let raw = unsafe { entry(engine, camera, yaw, pitch) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// What a first-person camera's last frame produced.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn first_person_state(
        &self,
        engine: ffi::CyEngine,
        camera: ffi::CyCamera,
        into: *mut ffi::CyFirstPersonState,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .first_person_state
            .ok_or(CallError::Missing("first_person_state"))?;
        let raw = unsafe { entry(engine, camera, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Take a camera's first-person behaviours away.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn first_person_release(
        &self,
        engine: ffi::CyEngine,
        camera: ffi::CyCamera,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .first_person_release
            .ok_or(CallError::Missing("first_person_release"))?;
        let raw = unsafe { entry(engine, camera) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Set a camera's weapon view: its layers, lens and shadows.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn viewmodel_configure(
        &self,
        engine: ffi::CyEngine,
        camera: ffi::CyCamera,
        desc: *const ffi::CyViewmodelDesc,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .viewmodel_configure
            .ok_or(CallError::Missing("viewmodel_configure"))?;
        let raw = unsafe { entry(engine, camera, desc) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// A camera's weapon view as it was set.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn viewmodel_get(
        &self,
        engine: ffi::CyEngine,
        camera: ffi::CyCamera,
        into: *mut ffi::CyViewmodelDesc,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .viewmodel_get
            .ok_or(CallError::Missing("viewmodel_get"))?;
        let raw = unsafe { entry(engine, camera, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Point a character's aim at a place in the world.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn animation_aim_at(
        &self,
        engine: ffi::CyEngine,
        entity: ffi::CyEntity,
        target: *const ::std::ffi::c_char,
        point: *const f32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .animation_aim_at
            .ok_or(CallError::Missing("animation_aim_at"))?;
        let raw = unsafe { entry(engine, entity, target, point) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// What a character's foot placement stood on.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn animation_foot_placement(
        &self,
        engine: ffi::CyEngine,
        entity: ffi::CyEntity,
        index: u32,
        into: *mut ffi::CyFootPlacement,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .animation_foot_placement
            .ok_or(CallError::Missing("animation_foot_placement"))?;
        let raw = unsafe { entry(engine, entity, index, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// The effect the host registered under a name.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn effect_find(
        &self,
        engine: ffi::CyEngine,
        name: *const ::std::ffi::c_char,
        into: *mut ffi::CyEffect,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .effect_find
            .ok_or(CallError::Missing("effect_find"))?;
        let raw = unsafe { entry(engine, name, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Play an effect once, fire-and-forget: a muzzle burst, sparks.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn effect_play(
        &self,
        engine: ffi::CyEngine,
        effect: ffi::CyEffect,
        play: *const ffi::CyEffectPlay,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .effect_play
            .ok_or(CallError::Missing("effect_play"))?;
        let raw = unsafe { entry(engine, effect, play) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// The decal material the host registered under a name.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn decal_find_material(
        &self,
        engine: ffi::CyEngine,
        name: *const ::std::ffi::c_char,
        into: *mut ffi::CyDecalMaterial,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .decal_find_material
            .ok_or(CallError::Missing("decal_find_material"))?;
        let raw = unsafe { entry(engine, name, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// A decal projected onto the world: an impact's mark.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn decal_spawn(
        &self,
        engine: ffi::CyEngine,
        desc: *const ffi::CyDecalDesc,
        into: *mut ffi::CyDecal,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .decal_spawn
            .ok_or(CallError::Missing("decal_spawn"))?;
        let raw = unsafe { entry(engine, desc, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// The decal budget: live, capacity, spawned, evicted.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn decal_status(
        &self,
        engine: ffi::CyEngine,
        into: *mut ffi::CyDecalStatus,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .decal_status
            .ok_or(CallError::Missing("decal_status"))?;
        let raw = unsafe { entry(engine, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Give a lockstep unit health and a weapon before the first tick.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn lockstep_arm(
        &self,
        engine: ffi::CyEngine,
        unit: u32,
        desc: *const ffi::CyLockstepCombatDesc,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .lockstep_arm
            .ok_or(CallError::Missing("lockstep_arm"))?;
        let raw = unsafe { entry(engine, unit, desc) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Place a structure in the lockstep session before its first tick.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn lockstep_fortify(
        &self,
        engine: ffi::CyEngine,
        desc: *const ffi::CyLockstepStructureDesc,
        into: *mut u32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .lockstep_fortify
            .ok_or(CallError::Missing("lockstep_fortify"))?;
        let raw = unsafe { entry(engine, desc, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// A lockstep unit's health, target, stance and kills.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn lockstep_combatant(
        &self,
        engine: ffi::CyEngine,
        unit: u32,
        into: *mut ffi::CyLockstepCombatant,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .lockstep_combatant
            .ok_or(CallError::Missing("lockstep_combatant"))?;
        let raw = unsafe { entry(engine, unit, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// A lockstep structure's health.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn lockstep_structure(
        &self,
        engine: ffi::CyEngine,
        structure: u32,
        into: *mut ffi::CyLockstepStructure,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .lockstep_structure
            .ok_or(CallError::Missing("lockstep_structure"))?;
        let raw = unsafe { entry(engine, structure, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// The combat events from a sequence number on: blows, flights, hits, deaths.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn lockstep_events(
        &self,
        engine: ffi::CyEngine,
        first: u64,
        into: *mut ffi::CyLockstepEvent,
        capacity: u32,
        count: *mut u32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .lockstep_events
            .ok_or(CallError::Missing("lockstep_events"))?;
        let raw = unsafe { entry(engine, first, into, capacity, count) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// The lockstep session's projectiles in flight.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn lockstep_projectiles(
        &self,
        engine: ffi::CyEngine,
        into: *mut ffi::CyLockstepProjectile,
        capacity: u32,
        count: *mut u32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .lockstep_projectiles
            .ok_or(CallError::Missing("lockstep_projectiles"))?;
        let raw = unsafe { entry(engine, into, capacity, count) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Begin rebinding one of an action's controls.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn input_rebind_begin(
        &self,
        engine: ffi::CyEngine,
        user: u32,
        action: ffi::CyInputAction,
        scheme: u32,
        slot: u32,
        conflict: u32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .input_rebind_begin
            .ok_or(CallError::Missing("input_rebind_begin"))?;
        let raw = unsafe { entry(engine, user, action, scheme, slot, conflict) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Where a user's rebind is.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn input_rebind_poll(
        &self,
        engine: ffi::CyEngine,
        user: u32,
        into: *mut ffi::CyInputRebind,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .input_rebind_poll
            .ok_or(CallError::Missing("input_rebind_poll"))?;
        let raw = unsafe { entry(engine, user, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Cancel a user's rebind.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn input_rebind_cancel(
        &self,
        engine: ffi::CyEngine,
        user: u32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .input_rebind_cancel
            .ok_or(CallError::Missing("input_rebind_cancel"))?;
        let raw = unsafe { entry(engine, user) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// The control a binding has now, as a path.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    #[allow(clippy::too_many_arguments, reason = "mirrors the C ABI entry")]
    pub unsafe fn input_binding(
        &self,
        engine: ffi::CyEngine,
        user: u32,
        action: ffi::CyInputAction,
        scheme: u32,
        slot: u32,
        buffer: *mut ::std::ffi::c_char,
        capacity: u32,
        size: *mut u32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .input_binding
            .ok_or(CallError::Missing("input_binding"))?;
        let raw = unsafe { entry(engine, user, action, scheme, slot, buffer, capacity, size) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// A user's rebinding profile, as text.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn input_profile_save(
        &self,
        engine: ffi::CyEngine,
        user: u32,
        buffer: *mut ::std::ffi::c_char,
        capacity: u32,
        size: *mut u32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .input_profile_save
            .ok_or(CallError::Missing("input_profile_save"))?;
        let raw = unsafe { entry(engine, user, buffer, capacity, size) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Replace a user's overrides with a saved profile.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn input_profile_load(
        &self,
        engine: ffi::CyEngine,
        user: u32,
        text: *const ::std::ffi::c_char,
        size: u64,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .input_profile_load
            .ok_or(CallError::Missing("input_profile_load"))?;
        let raw = unsafe { entry(engine, user, text, size) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Drop every override of a user.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn input_profile_reset(
        &self,
        engine: ffi::CyEngine,
        user: u32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .input_profile_reset
            .ok_or(CallError::Missing("input_profile_reset"))?;
        let raw = unsafe { entry(engine, user) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// The display settings in effect.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn video_get_settings(
        &self,
        engine: ffi::CyEngine,
        into: *mut ffi::CyVideoSettings,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .video_get_settings
            .ok_or(CallError::Missing("video_get_settings"))?;
        let raw = unsafe { entry(engine, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Apply display settings from the next frame.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn video_set_settings(
        &self,
        engine: ffi::CyEngine,
        settings: *const ffi::CyVideoSettings,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .video_set_settings
            .ok_or(CallError::Missing("video_set_settings"))?;
        let raw = unsafe { entry(engine, settings) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// The resolutions the display offers.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn video_modes(
        &self,
        engine: ffi::CyEngine,
        modes: *mut ffi::CyVideoMode,
        capacity: u32,
        count: *mut u32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .video_modes
            .ok_or(CallError::Missing("video_modes"))?;
        let raw = unsafe { entry(engine, modes, capacity, count) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Write one of the player's files.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn user_data_write(
        &self,
        engine: ffi::CyEngine,
        name: *const ::std::ffi::c_char,
        bytes: *const ::std::ffi::c_void,
        size: u64,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .user_data_write
            .ok_or(CallError::Missing("user_data_write"))?;
        let raw = unsafe { entry(engine, name, bytes, size) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Read one of the player's files.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn user_data_read(
        &self,
        engine: ffi::CyEngine,
        name: *const ::std::ffi::c_char,
        buffer: *mut ::std::ffi::c_void,
        capacity: u64,
        size: *mut u64,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .user_data_read
            .ok_or(CallError::Missing("user_data_read"))?;
        let raw = unsafe { entry(engine, name, buffer, capacity, size) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// A widget's tooltip.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn ui_widget_set_tooltip(
        &self,
        engine: ffi::CyEngine,
        widget: ffi::CyUiElement,
        text: *const ::std::ffi::c_char,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .ui_widget_set_tooltip
            .ok_or(CallError::Missing("ui_widget_set_tooltip"))?;
        let raw = unsafe { entry(engine, widget, text) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Resolve a streamed track the host registered, by name.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn audio_find_track(
        &self,
        engine: ffi::CyEngine,
        name: *const ::std::ffi::c_char,
        into: *mut ffi::CyAudioTrack,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .audio_find_track
            .ok_or(CallError::Missing("audio_find_track"))?;
        let raw = unsafe { entry(engine, name, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Stream a track, optionally crossfading from another stream.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn audio_stream_play(
        &self,
        engine: ffi::CyEngine,
        play: *const ffi::CyAudioStreamPlay,
        stream: *mut ffi::CyAudioStream,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .audio_stream_play
            .ok_or(CallError::Missing("audio_stream_play"))?;
        let raw = unsafe { entry(engine, play, stream) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Stop a stream, optionally fading out.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn audio_stream_stop(
        &self,
        engine: ffi::CyEngine,
        stream: ffi::CyAudioStream,
        fade_out: f32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .audio_stream_stop
            .ok_or(CallError::Missing("audio_stream_stop"))?;
        let raw = unsafe { entry(engine, stream, fade_out) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Jump a stream to a position in its track.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn audio_stream_seek(
        &self,
        engine: ffi::CyEngine,
        stream: ffi::CyAudioStream,
        seconds: f64,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .audio_stream_seek
            .ok_or(CallError::Missing("audio_stream_seek"))?;
        let raw = unsafe { entry(engine, stream, seconds) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Ramp a stream's linear gain.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn audio_stream_set_volume(
        &self,
        engine: ffi::CyEngine,
        stream: ffi::CyAudioStream,
        volume: f32,
        fade: f32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .audio_stream_set_volume
            .ok_or(CallError::Missing("audio_stream_set_volume"))?;
        let raw = unsafe { entry(engine, stream, volume, fade) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// A stream's position, length, gain and underruns.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn audio_stream_state(
        &self,
        engine: ffi::CyEngine,
        stream: ffi::CyAudioStream,
        into: *mut ffi::CyAudioStreamState,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .audio_stream_state
            .ok_or(CallError::Missing("audio_stream_state"))?;
        let raw = unsafe { entry(engine, stream, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// What the embedder was started to do: host, join or play offline.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn net_launch(
        &self,
        engine: ffi::CyEngine,
        into: *mut ffi::CyNetLaunch,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .net_launch
            .ok_or(CallError::Missing("net_launch"))?;
        let raw = unsafe { entry(engine, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Replicate a component's named fields, before hosting or joining.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn net_replicate(
        &self,
        engine: ffi::CyEngine,
        world: ffi::CyWorld,
        component: ffi::CyComponentTypeId,
        fields: *const ffi::CyNetField,
        count: u32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .net_replicate
            .ok_or(CallError::Missing("net_replicate"))?;
        let raw = unsafe { entry(engine, world, component, fields, count) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Host an online session; the local player's avatar is the engine's.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn net_host(
        &self,
        engine: ffi::CyEngine,
        desc: *const ffi::CyNetSessionDesc,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .net_host
            .ok_or(CallError::Missing("net_host"))?;
        let raw = unsafe { entry(engine, desc) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Join an online session at an address, with the server's key.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn net_join(
        &self,
        engine: ffi::CyEngine,
        desc: *const ffi::CyNetSessionDesc,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .net_join
            .ok_or(CallError::Missing("net_join"))?;
        let raw = unsafe { entry(engine, desc) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Leave the online session.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn net_leave(&self, engine: ffi::CyEngine) -> Result<(), CallError> {
        let entry = self
            .table()
            .net_leave
            .ok_or(CallError::Missing("net_leave"))?;
        let raw = unsafe { entry(engine) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// The session's role, phase, players, round trip and counters.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn net_status(
        &self,
        engine: ffi::CyEngine,
        into: *mut ffi::CyNetStatus,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .net_status
            .ok_or(CallError::Missing("net_status"))?;
        let raw = unsafe { entry(engine, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// The session's players, where this end draws each.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn net_players(
        &self,
        engine: ffi::CyEngine,
        into: *mut ffi::CyNetPlayerInfo,
        capacity: u32,
        count: *mut u32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .net_players
            .ok_or(CallError::Missing("net_players"))?;
        let raw = unsafe { entry(engine, into, capacity, count) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// The local player's input for this fixed step.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn net_submit(
        &self,
        engine: ffi::CyEngine,
        input: *const ffi::CyNetInput,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .net_submit
            .ok_or(CallError::Missing("net_submit"))?;
        let raw = unsafe { entry(engine, input) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// The input the server applied for a player at its last tick.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn net_input(
        &self,
        engine: ffi::CyEngine,
        player: ffi::CyNetPlayer,
        into: *mut ffi::CyNetInput,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .net_input
            .ok_or(CallError::Missing("net_input"))?;
        let raw = unsafe { entry(engine, player, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// A lag-compensated shot along a player's last aim.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn net_hitscan(
        &self,
        engine: ffi::CyEngine,
        shot: *const ffi::CyNetShot,
        into: *mut ffi::CyNetHit,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .net_hitscan
            .ok_or(CallError::Missing("net_hitscan"))?;
        let raw = unsafe { entry(engine, shot, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Send an event to the server, or from it to a player or to all.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn net_send(
        &self,
        engine: ffi::CyEngine,
        event: *const ffi::CyNetEvent,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .net_send
            .ok_or(CallError::Missing("net_send"))?;
        let raw = unsafe { entry(engine, event) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// The events received from a number on.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn net_events(
        &self,
        engine: ffi::CyEngine,
        first: u64,
        into: *mut ffi::CyNetEvent,
        capacity: u32,
        count: *mut u32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .net_events
            .ok_or(CallError::Missing("net_events"))?;
        let raw = unsafe { entry(engine, first, into, capacity, count) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// The server teleports a player or sets it inactive.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn net_control(
        &self,
        engine: ffi::CyEngine,
        player: ffi::CyNetPlayer,
        control: *const ffi::CyNetControl,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .net_control
            .ok_or(CallError::Missing("net_control"))?;
        let raw = unsafe { entry(engine, player, control) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Where the online match is: role, phase, slot, delay, traffic.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn net_match_status(
        &self,
        engine: ffi::CyEngine,
        into: *mut ffi::CyNetMatchStatus,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .net_match_status
            .ok_or(CallError::Missing("net_match_status"))?;
        let raw = unsafe { entry(engine, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// One slot of the match: kind, team, flags and name.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn net_match_slot(
        &self,
        engine: ffi::CyEngine,
        index: u32,
        into: *mut ffi::CyNetMatchSlot,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .net_match_slot
            .ok_or(CallError::Missing("net_match_slot"))?;
        let raw = unsafe { entry(engine, index, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// This side's ready flag in the lobby.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn net_match_set_ready(
        &self,
        engine: ffi::CyEngine,
        ready: u32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .net_match_set_ready
            .ok_or(CallError::Missing("net_match_set_ready"))?;
        let raw = unsafe { entry(engine, ready) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// The host starts the match.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn net_match_start(&self, engine: ffi::CyEngine) -> Result<(), CallError> {
        let entry = self
            .table()
            .net_match_start
            .ok_or(CallError::Missing("net_match_start"))?;
        let raw = unsafe { entry(engine) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Ask the host to pause or resume the match.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn net_match_pause(
        &self,
        engine: ffi::CyEngine,
        paused: u32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .net_match_pause
            .ok_or(CallError::Missing("net_match_pause"))?;
        let raw = unsafe { entry(engine, paused) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// The divergence report, narrowed to a field.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn net_match_desync(
        &self,
        engine: ffi::CyEngine,
        into: *mut ffi::CyNetDesyncReport,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .net_match_desync
            .ok_or(CallError::Missing("net_match_desync"))?;
        let raw = unsafe { entry(engine, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// The slot that may order a lockstep unit.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn net_match_unit_owner(
        &self,
        engine: ffi::CyEngine,
        unit: u32,
        into: *mut u32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .net_match_unit_owner
            .ok_or(CallError::Missing("net_match_unit_owner"))?;
        let raw = unsafe { entry(engine, unit, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Leave the match.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn net_match_leave(&self, engine: ffi::CyEngine) -> Result<(), CallError> {
        let entry = self
            .table()
            .net_match_leave
            .ok_or(CallError::Missing("net_match_leave"))?;
        let raw = unsafe { entry(engine) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// How many exported properties a behaviour type declares.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn behaviour_export_count(
        &self,
        behaviour: ffi::CyBehaviourType,
    ) -> Result<u32, CallError> {
        let entry = self
            .table()
            .behaviour_export_count
            .ok_or(CallError::Missing("behaviour_export_count"))?;
        Ok(unsafe { entry(behaviour) })
    }

    /// Describe one exported property: name, type and range.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn behaviour_export(
        &self,
        behaviour: ffi::CyBehaviourType,
        index: u32,
        into: *mut ffi::CyExportDesc,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .behaviour_export
            .ok_or(CallError::Missing("behaviour_export"))?;
        let raw = unsafe { entry(behaviour, index, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Send several crowd agents to one place along one flow field.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn nav_group_move_to(
        &self,
        engine: ffi::CyEngine,
        entities: *const ffi::CyEntity,
        count: u32,
        target: *const f32,
        spacing: f32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .nav_group_move_to
            .ok_or(CallError::Missing("nav_group_move_to"))?;
        let raw = unsafe { entry(engine, entities, count, target, spacing) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// The prefab an authored node is, to make more of it.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn spawn_prefab_of(
        &self,
        engine: ffi::CyEngine,
        entity: ffi::CyEntity,
        into: *mut ffi::CyPrefab,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .spawn_prefab_of
            .ok_or(CallError::Missing("spawn_prefab_of"))?;
        let raw = unsafe { entry(engine, entity, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Give an entity a side, health and a weapon.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn combat_arm(
        &self,
        engine: ffi::CyEngine,
        entity: ffi::CyEntity,
        spec: *const ffi::CyCombatSpec,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .combat_arm
            .ok_or(CallError::Missing("combat_arm"))?;
        let raw = unsafe { entry(engine, entity, spec) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Order units to move, fight, stop or hold.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn combat_order(
        &self,
        engine: ffi::CyEngine,
        entities: *const ffi::CyEntity,
        count: u32,
        order: *const ffi::CyCombatOrder,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .combat_order
            .ok_or(CallError::Missing("combat_order"))?;
        let raw = unsafe { entry(engine, entities, count, order) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// What an armed entity is at.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn combat_state(
        &self,
        engine: ffi::CyEngine,
        entity: ffi::CyEntity,
        into: *mut ffi::CyCombatState,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .combat_state
            .ok_or(CallError::Missing("combat_state"))?;
        let raw = unsafe { entry(engine, entity, into) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Give an armed entity more health, or less.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn combat_set_health(
        &self,
        engine: ffi::CyEngine,
        entity: ffi::CyEntity,
        health: u32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .combat_set_health
            .ok_or(CallError::Missing("combat_set_health"))?;
        let raw = unsafe { entry(engine, entity, health) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Draw health bars over a side.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn combat_show_side(
        &self,
        engine: ffi::CyEngine,
        side: u32,
        colour: u32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .combat_show_side
            .ok_or(CallError::Missing("combat_show_side"))?;
        let raw = unsafe { entry(engine, side, colour) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Draw the picture as a team sees it.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn fog_show(&self, engine: ffi::CyEngine, team: u32) -> Result<(), CallError> {
        let entry = self
            .table()
            .fog_show
            .ok_or(CallError::Missing("fog_show"))?;
        let raw = unsafe { entry(engine, team) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Ask the host to start the world over, or to end.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn play_request(
        &self,
        engine: ffi::CyEngine,
        request: u32,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .play_request
            .ok_or(CallError::Missing("play_request"))?;
        let raw = unsafe { entry(engine, request) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// The simulation between two steps, as bytes.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn play_state_save(
        &self,
        engine: ffi::CyEngine,
        buffer: *mut ::std::ffi::c_void,
        capacity: u64,
        out_size: *mut u64,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .play_state_save
            .ok_or(CallError::Missing("play_state_save"))?;
        let raw = unsafe { entry(engine, buffer, capacity, out_size) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }

    /// Go on from such bytes.
    ///
    /// # Safety
    ///
    /// The handles and pointers are the ABI's, and the ABI's rules apply unchanged: a handle must be
    /// live, a pointer must point at what its type says for the duration of the call, and a
    /// `CyBorrow` must be re-validated against the world's epoch before it is read. The safe API in
    /// the crate root is what discharges these; nothing outside the SDK calls this directly.
    pub unsafe fn play_state_restore(
        &self,
        engine: ffi::CyEngine,
        bytes: *const ::std::ffi::c_void,
        size: u64,
    ) -> Result<(), CallError> {
        let entry = self
            .table()
            .play_state_restore
            .ok_or(CallError::Missing("play_state_restore"))?;
        let raw = unsafe { entry(engine, bytes, size) };
        match Status::from_raw(raw) {
            Some(Status::Ok) => Ok(()),
            Some(status) => Err(CallError::Failed(status)),
            None => Err(CallError::UnknownStatus(raw)),
        }
    }
}
