//! The runtime session: which of the three hosting modes is in force, and what happens when it dies.
//!
//! `editor-rust-application` makes **Hosted the production default**, and requires that "A runtime
//! failure SHALL NOT terminate the editor: the editor SHALL survive, surface the crash artefact ...
//! and offer to restart the runtime or open the reproduction."
//!
//! [`RuntimeSession`] is where those meet. It owns the protocol session when hosted, the loaded
//! library when embedded, and nothing at all when there is no runtime — and in every one of the
//! three, the editor's documents are somewhere else entirely, which is why losing it costs a
//! reconnect.
//!
//! --- WHY `NoRuntime` IS A FIRST-CLASS MODE RATHER THAN AN ERROR ------------------------------------------
//!
//! Because a large part of what an editor does needs no engine: browsing a project, reading source
//! assets, configuring a build, source control, specification tooling. Making those depend on a
//! runtime being up would mean a crashed runtime blocks work that has nothing to do with it — which
//! is the failure being out of process exists to prevent, reintroduced one layer higher.

use cy_editor_core::problem::{Problem, Result};
use cy_editor_protocol::{ApplyWhen, Message, RequestId, Session, SessionEvent, SessionState};
use cy_editor_sdk::HostingMode;
use cy_editor_viewport::play::PlayMode;

use crate::notifications::{Notification, NotificationService};

/// The editor's connection to an engine, or the considered absence of one.
pub struct RuntimeSession {
    mode: HostingMode,
    session: Option<Session>,
    /// Where to reconnect, so that "offer to restart the runtime" has something to offer.
    endpoint: Option<String>,
    /// Earliest next connection attempt. A local socket refusal is immediate, but trying it every
    /// interface frame would still turn a stopped runtime into needless work.
    #[cfg(unix)]
    retry_at: Option<std::time::Instant>,
}

impl Default for RuntimeSession {
    /// No runtime. The state an editor starts in and returns to when one dies.
    fn default() -> Self {
        Self {
            mode: HostingMode::NoRuntime,
            session: None,
            endpoint: None,
            #[cfg(unix)]
            retry_at: None,
        }
    }
}

impl RuntimeSession {
    /// No runtime.
    #[must_use]
    pub fn none() -> Self {
        Self::default()
    }

    /// Connect to a hosted runtime over a Unix domain socket.
    #[cfg(unix)]
    pub fn connect_hosted(endpoint: impl AsRef<std::path::Path>) -> Result<Self> {
        let endpoint = endpoint.as_ref();
        let session = Session::connect_unix(endpoint)?;
        session.send(&Message::Hello {
            abi_major: cy_editor_sdk::abi::MAJOR,
            abi_minor: cy_editor_sdk::abi::MINOR,
            editor: env!("CARGO_PKG_VERSION").to_string(),
        })?;
        Ok(Self {
            mode: HostingMode::Hosted,
            session: Some(session),
            endpoint: Some(endpoint.display().to_string()),
            retry_at: None,
        })
    }

    /// Adopt an already-connected session. The seam a test double connects to.
    #[must_use]
    pub fn over(session: Session) -> Self {
        Self {
            mode: HostingMode::Hosted,
            session: Some(session),
            endpoint: None,
            #[cfg(unix)]
            retry_at: None,
        }
    }

    /// Reattach to a hosted runtime that has returned at the remembered local endpoint.
    ///
    /// Called from the interface pump, so a failed attempt is both local and bounded. Failures are
    /// kept quiet until the one-second retry deadline; the original loss notification already tells
    /// the designer what happened and a toast per frame would hide useful work.
    #[cfg(unix)]
    pub fn reconnect_if_due(&mut self) -> bool {
        const RETRY_INTERVAL: std::time::Duration = std::time::Duration::from_secs(1);

        if self.session.is_some() || self.endpoint.is_none() {
            return false;
        }
        let now = std::time::Instant::now();
        if self.retry_at.is_some_and(|deadline| deadline > now) {
            return false;
        }
        self.retry_at = Some(now + RETRY_INTERVAL);
        let endpoint = self.endpoint.as_deref().expect("checked above");
        let Ok(session) = Session::connect_unix(endpoint) else {
            return false;
        };
        if session
            .send(&Message::Hello {
                abi_major: cy_editor_sdk::abi::MAJOR,
                abi_minor: cy_editor_sdk::abi::MINOR,
                editor: env!("CARGO_PKG_VERSION").to_string(),
            })
            .is_err()
        {
            return false;
        }
        self.mode = HostingMode::Hosted;
        self.session = Some(session);
        self.retry_at = None;
        true
    }

    /// Which mode is in force.
    #[must_use]
    pub const fn mode(&self) -> HostingMode {
        self.mode
    }

    /// Where a reconnect would go.
    #[must_use]
    pub fn endpoint(&self) -> Option<&str> {
        self.endpoint.as_deref()
    }

    /// Whether the editor can currently reach an engine.
    #[must_use]
    pub fn is_connected(&self) -> bool {
        self.session
            .as_ref()
            .is_some_and(|session| session.state().is_connected())
    }

    /// Send an encoded transaction to the hosted world.
    ///
    /// Returns the request to reconcile the editor's prediction against, or a [`Problem`] when there
    /// is no runtime — which is not an error the caller must handle loudly: an authoring edit with
    /// no runtime attached is a perfectly ordinary thing to do, and the document has already
    /// recorded it.
    pub fn apply(&self, transaction: Vec<u8>, when: ApplyWhen) -> Result<RequestId> {
        let session = self.session.as_ref().ok_or_else(|| {
            Problem::new("send a change to the runtime", "no runtime is attached")
                .with_remedy("start a runtime, or keep editing; the change is in the document")
        })?;
        session.apply(transaction, when)
    }

    /// Send an unsaved world snapshot so the runtime learns newly declared component fields.
    pub fn sync_world(&self, world: Vec<u8>) -> Result<RequestId> {
        let session = self.session.as_ref().ok_or_else(|| {
            Problem::new("sync the authored world", "no runtime is attached")
                .with_remedy("start a runtime; the world remains in the editor document")
        })?;
        session.sync_world(world)
    }

    /// Ask the attached runtime what is under the pointer. M6 task 2.6.
    ///
    /// **Picking is the engine's**, because what is picked has to match what was rendered — virtual
    /// geometry, instancing, foliage, terrain and skinning are all things the editor has no
    /// description of. M5.5 built both ends and no wire between them; this is the wire.
    ///
    /// Refused with a remedy when there is no runtime, exactly as [`RuntimeSession::apply`] is: a
    /// click in an editor with no engine attached is an ordinary thing to do and the answer is
    /// "start one", not an error the caller must treat as a failure of the click.
    pub fn pick(&self, frame: cy_editor_protocol::FrameId, request: Vec<u8>) -> Result<RequestId> {
        let session = self.session.as_ref().ok_or_else(|| {
            Problem::new("resolve a pick", "no runtime is attached")
                .with_remedy("start a runtime; picking is resolved against the frame it rendered")
        })?;
        session.pick(frame, request)
    }

    /// Ask the attached runtime to draw a gizmo and to say where it drew it. M6 task 2.7.
    ///
    /// `editor-viewport-and-gizmos` gives the engine "gizmo geometry generation, depth handling, and
    /// screen-constant sizing" and leaves the editor "intent and manipulation state". This carries
    /// the intent; `crate::gizmo::accept` takes the answer.
    pub fn gizmo(&self, viewport: u64, intent: Vec<u8>) -> Result<RequestId> {
        let session = self.session.as_ref().ok_or_else(|| {
            Problem::new("ask for a gizmo", "no runtime is attached")
                .with_remedy("start a runtime; the gizmo is drawn by the engine, not by the editor")
        })?;
        let request = session.next_request();
        session.send(&Message::GizmoIntent {
            request,
            viewport,
            intent,
        })?;
        Ok(request)
    }

    /// Submit one asynchronous engine-owned editor service operation.
    pub fn service_request(
        &self,
        schema_version: u32,
        operation: impl Into<String>,
        payload: Vec<u8>,
    ) -> Result<RequestId> {
        let session = self.session.as_ref().ok_or_else(|| {
            Problem::new("call an editor backend service", "no runtime is attached")
                .with_remedy("start a runtime; authored documents remain available without it")
        })?;
        let operation = operation.into();
        if schema_version == 0 || operation.is_empty() {
            return Err(Problem::new(
                "call an editor backend service",
                "the schema version and operation identity must be non-zero and non-empty",
            ));
        }
        let request = session.next_request();
        session.send(&Message::ServiceRequest {
            request,
            schema_version,
            operation,
            payload,
        })?;
        Ok(request)
    }

    /// Cooperatively cancel an editor service operation by its original request identity.
    pub fn cancel_service(&self, request: RequestId) -> Result<()> {
        let session = self.session.as_ref().ok_or_else(|| {
            Problem::new("cancel an editor backend request", "no runtime is attached")
                .with_remedy("the disconnected runtime can no longer publish a result")
        })?;
        if request.as_u64() == 0 {
            return Err(Problem::new(
                "cancel an editor backend request",
                "request zero is reserved and cannot identify work",
            ));
        }
        session.send(&Message::ServiceCancel { request })
    }

    /// Ask the attached runtime to enter, pause or leave play. M8.a task 5.1.
    ///
    /// **This is what pressing play now does that it did not before.** Until M8.a, `play.enter` set
    /// a badge on every viewport and told the runtime nothing, so the world simulated nothing and
    /// the editor reported `hosting: NoRuntime` — design.md §4's opening sentence. The runtime end
    /// is `cy::gameplay::PlaySession`: it builds a simulation from the authored world, steps it in
    /// the `Physics` stage, and restores the world exactly when play ends.
    ///
    /// Refused with a remedy when there is no runtime, exactly as [`RuntimeSession::apply`] is.
    /// The editor remains usable for authoring, but does not switch its local play badge unless an
    /// engine accepted the request.
    /// `mode` says WHERE the runtime is to run it. M11.b task 3.1.
    ///
    /// The mode is sent on every play message rather than only on the one that enters play, because
    /// the runtime's session is the thing that carries it and a pause or a stop that omitted it
    /// would leave the two ends disagreeing about which machine is simulating.
    ///
    /// **A mode this editor does not know is refused here, by name, and nothing is sent.** That is
    /// `specs/live-editing/`'s first scenario: a request for a mode with no implementation must fail
    /// naming the mode, and no other mode may start. The engine refuses again at its own end — two
    /// refusals rather than one, because the editor's knows the word is wrong and the engine's knows
    /// the build cannot do it, and they are different facts.
    pub fn play(&self, state: &str, mode: PlayMode) -> Result<RequestId> {
        let session = self.session.as_ref().ok_or_else(|| {
            Problem::new(
                format!("switch the runtime to {state}"),
                "no runtime is attached",
            )
            .with_remedy(
                "start a runtime and connect to it; there is nothing to simulate the world in",
            )
        })?;
        let request = session.next_request();
        session.send(&Message::Play {
            request,
            state: state.to_string(),
            mode: mode.name().to_string(),
        })?;
        Ok(request)
    }

    /// Send what a person pressed in the Game view. See [`crate::play_input`].
    pub fn game_input(&self, schema_version: u32, batch: Vec<u8>) -> Result<RequestId> {
        let session = self.session.as_ref().ok_or_else(|| {
            Problem::new(
                "send the keyboard and mouse to the game",
                "no runtime is attached",
            )
        })?;
        let request = session.next_request();
        session.send(&Message::PlayInput {
            request,
            schema_version,
            payload: batch,
        })?;
        Ok(request)
    }

    /// Ask the attached runtime to load a newly built generation of a script module.
    ///
    /// Task 3.7. Refused with a remedy when there is no runtime, for the same reason
    /// [`RuntimeSession::apply`] is: an editor with no engine attached is an ordinary state, and the
    /// answer is "start one", not an error a caller has to treat as a failure of the build.
    pub fn reload(&self, module: &str, library: &str, generation: u32) -> Result<RequestId> {
        let session = self.session.as_ref().ok_or_else(|| {
            Problem::new(
                format!("reload {module} into the running world"),
                "no runtime is attached",
            )
            .with_remedy(
                "start a runtime and connect to it; the library is built and will still be there",
            )
        })?;
        session.reload(module, library, generation)
    }

    /// Wait, up to `timeout`, for an event the caller recognises.
    ///
    /// The one place the editor may wait, and it is not on the interface thread: a test and a
    /// scripted session both need "the runtime answered request 7" as a single statement, and the
    /// alternative — polling in a loop at every call site — is where a flake comes from. The
    /// interactive path never calls this; it calls [`RuntimeSession::pump`] once per frame.
    pub fn block_until<T>(
        &self,
        timeout: std::time::Duration,
        accept: impl FnMut(&SessionEvent) -> Option<T>,
    ) -> Option<T> {
        self.session
            .as_ref()
            .and_then(|session| session.block_until(timeout, accept))
    }

    /// Advance the editor's frame counter, which every request is keyed by.
    pub fn advance_frame(&self) {
        if let Some(session) = &self.session {
            session.advance_frame();
        }
    }

    /// Drain what has arrived, turning a lost connection into a notification.
    ///
    /// Called once per interface frame. Never blocks — see [`Session::poll`] — and the editor
    /// survives whatever it finds, which is the milestone's headline in one function.
    pub fn pump(&mut self, notifications: &mut NotificationService) -> Vec<Message> {
        let Some(session) = &self.session else {
            return Vec::new();
        };
        let mut messages = Vec::new();
        let mut announced = false;
        for event in session.poll() {
            match event {
                SessionEvent::Message(message) => messages.push(message),
                SessionEvent::Lost(problem) => {
                    notifications.post(Notification::error("The hosted runtime stopped", problem));
                    announced = true;
                }
            }
        }
        // A session that has been lost is dropped rather than kept in a broken state: the editor
        // returns to NoRuntime, which is a mode it works perfectly well in, and the notification
        // carries the offer to restart.
        //
        // THE STATE IS THE AUTHORITY AND THE EVENT IS ONLY THE FAST PATH, which is not a nicety —
        // it is the difference between the editor saying its runtime died and the editor going
        // quiet. Two interleavings lose the event, and the session is dropped here, so anything
        // the event was carrying is gone for good:
        //
        //   * `Session::lose` marks the state lost and *then* sends `SessionEvent::Lost`. A pump
        //     that lands between the two polls an empty queue, sees a state that is no longer
        //     connected, and drops the session; the event is delivered to a receiver nobody will
        //     read again. Reproduced at roughly one run in ten of
        //     `a_runtime_that_dies_becomes_a_notification_and_the_editor_returns_to_no_runtime`
        //     in the `dev` and `profiling` Cargo profiles, which is how it was found.
        //   * The writer thread calls `mark_lost` and sends NO event at all, deliberately — see
        //     `Session::spawn_writer`, which reasons that "the reader thread will notice too and
        //     is the one that reports". It does not always: a peer that stops reading while its
        //     own write end stays open fails the write and never closes the stream, so the reader
        //     blocks forever and the only record of the failure is the state.
        //
        // So the loss is announced from whichever of the two arrived, and `announced` keeps it to
        // one notification when both do.
        if let SessionState::Lost(problem) = session.state() {
            if !announced {
                notifications.post(Notification::error("The hosted runtime stopped", problem));
            }
            self.session = None;
            self.mode = HostingMode::NoRuntime;
            #[cfg(unix)]
            {
                self.retry_at = Some(std::time::Instant::now());
            }
        }
        messages
    }

    /// Why the session ended, when it has.
    #[must_use]
    pub fn failure(&self) -> Option<Problem> {
        match self.session.as_ref()?.state() {
            SessionState::Connected => None,
            SessionState::Lost(problem) => Some(problem),
        }
    }
}

#[cfg(test)]
mod tests {
    use std::time::Duration;

    use super::*;

    #[test]
    fn no_runtime_is_a_mode_rather_than_a_failure() {
        let session = RuntimeSession::none();
        assert_eq!(session.mode(), HostingMode::NoRuntime);
        assert!(!session.is_connected());

        let problem = session.apply(Vec::new(), ApplyWhen::OnArrival).unwrap_err();
        assert!(
            problem.remedy.as_deref().unwrap().contains("keep editing"),
            "an edit with no runtime attached is ordinary, and the remedy should say so"
        );
    }

    #[test]
    fn service_requests_and_cancellation_share_the_session_request_identity() {
        let (editor_reader, runtime_writer) = std::io::pipe().unwrap();
        let (mut runtime_reader, editor_writer) = std::io::pipe().unwrap();
        let runtime = RuntimeSession::over(Session::over(editor_reader, editor_writer));

        let request = runtime
            .service_request(1, "material.compile", vec![1, 2, 3])
            .unwrap();
        runtime.cancel_service(request).unwrap();

        let submitted = cy_editor_protocol::read_frame(&mut runtime_reader)
            .unwrap()
            .unwrap();
        assert_eq!(
            Message::decode(&submitted).unwrap(),
            Message::ServiceRequest {
                request,
                schema_version: 1,
                operation: "material.compile".into(),
                payload: vec![1, 2, 3],
            }
        );
        let cancelled = cy_editor_protocol::read_frame(&mut runtime_reader)
            .unwrap()
            .unwrap();
        assert_eq!(
            Message::decode(&cancelled).unwrap(),
            Message::ServiceCancel { request }
        );
        drop(runtime_writer);
    }

    #[test]
    fn a_runtime_that_dies_becomes_a_notification_and_the_editor_returns_to_no_runtime() {
        let (editor_reader, runtime_writer) = std::io::pipe().unwrap();
        let (runtime_reader, editor_writer) = std::io::pipe().unwrap();
        let mut runtime = RuntimeSession::over(Session::over(editor_reader, editor_writer));
        assert!(runtime.is_connected());

        drop(runtime_writer);
        drop(runtime_reader);

        let mut notifications = NotificationService::new();
        let deadline = std::time::Instant::now() + Duration::from_secs(5);
        while runtime.is_connected() && std::time::Instant::now() < deadline {
            runtime.pump(&mut notifications);
            std::thread::sleep(Duration::from_millis(1));
        }
        runtime.pump(&mut notifications);

        assert_eq!(runtime.mode(), HostingMode::NoRuntime);
        let mut cursor = cy_editor_core::observe::Cursor::default();
        let posted = notifications.drain_from(&mut cursor);
        assert_eq!(posted.len(), 1);
        assert_eq!(posted[0].message, "The hosted runtime stopped");
        assert!(posted[0].problem.as_ref().unwrap().remedy.is_some());
    }

    /// A writer that always fails, so the write side of a session dies while the read side does not.
    struct RefusesToWrite;

    impl std::io::Write for RefusesToWrite {
        fn write(&mut self, _: &[u8]) -> std::io::Result<usize> {
            Err(std::io::Error::new(
                std::io::ErrorKind::BrokenPipe,
                "the runtime stopped reading",
            ))
        }

        fn flush(&mut self) -> std::io::Result<()> {
            Ok(())
        }
    }

    /// REGRESSION, and the deterministic half of the defect the racy sibling above caught.
    ///
    /// `Session::spawn_writer` marks the state lost and sends no `SessionEvent::Lost`, reasoning
    /// that the reader will notice. Here the reader cannot: the pipe's write end is held open for
    /// the whole test, so the reader blocks and the *only* record of the failure is the state.
    /// `pump` used to drop the session on that state without saying anything, which returned the
    /// editor to `NoRuntime` in silence and threw away the offer to restart —
    /// `editor-rust-application` requires a runtime failure to be surfaced, not merely survived.
    /// Before the fix this failed on every run rather than one in ten.
    #[test]
    fn a_write_side_failure_is_surfaced_even_though_the_reader_never_posts_an_event() {
        let (editor_reader, runtime_writer) = std::io::pipe().unwrap();
        let mut runtime = RuntimeSession::over(Session::over(editor_reader, RefusesToWrite));
        assert!(runtime.is_connected());
        runtime
            .apply(vec![1, 2, 3], ApplyWhen::OnArrival)
            .expect("the send is queued; the failure happens on the writer thread");

        let mut notifications = NotificationService::new();
        let deadline = std::time::Instant::now() + Duration::from_secs(5);
        while runtime.is_connected() && std::time::Instant::now() < deadline {
            runtime.pump(&mut notifications);
            std::thread::sleep(Duration::from_millis(1));
        }
        runtime.pump(&mut notifications);

        assert_eq!(runtime.mode(), HostingMode::NoRuntime);
        let mut cursor = cy_editor_core::observe::Cursor::default();
        let posted = notifications.drain_from(&mut cursor);
        assert_eq!(
            posted.len(),
            1,
            "a lost runtime is announced once, whichever half of the session noticed it"
        );
        assert_eq!(posted[0].message, "The hosted runtime stopped");
        assert!(posted[0].problem.as_ref().unwrap().remedy.is_some());

        // Held to the end on purpose: it is what keeps the reader thread blocked, which is what
        // makes this test about the writer.
        drop(runtime_writer);
    }
}
