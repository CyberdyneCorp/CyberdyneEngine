//! Driving the editor through commands alone, with no interface at all.
//!
//! `editor-rust-application`: "Tests SHALL be able to drive the editor through commands and assert
//! on model and view model state — selection, property values, transaction history, filtering, and
//! workspace state." This is the driver those tests use, and it is the same one the command line
//! uses, which is what stops it from being a test-only path that drifts.
//!
//! A script is one command per line: an identifier, then `name=value` arguments. Deliberately
//! austere — it is not a language and must not become one. When a script needs control flow, the
//! thing it needs is a real host binding to the command registry, and the registry is already the
//! projection that makes writing one straightforward.

use cy_editor_commands::{Arguments, Registry};
use cy_editor_core::problem::{Problem, Result};
use cy_editor_core::value::Value;
use cy_editor_protocol::{Message, SessionEvent};
use cy_editor_services::components::parse_value;
use std::fmt::Write as _;

use crate::application::Application;

/// What running a script produced.
#[derive(Clone, PartialEq, Debug, Default)]
pub struct ScriptOutcome {
    /// One summary line per command that ran.
    pub summaries: Vec<String>,
}

/// Run a script against an application, stopping at the first command that fails.
///
/// Stopping rather than continuing, because a script is a sequence in which each step assumes the
/// last one worked; carrying on after a failure produces a cascade of consequential errors and hides
/// the one that mattered.
pub fn run_script(application: &mut Application, script: &str) -> Result<ScriptOutcome> {
    let mut outcome = ScriptOutcome::default();
    for (number, line) in script.lines().enumerate() {
        let line = line.trim();
        if line.is_empty() || line.starts_with('#') {
            continue;
        }
        let (id, arguments) = parse_line(line, number + 1)?;
        let arguments = typed(&application.registry, id, arguments, number + 1)?;
        let mut result = application.invoke(id, &arguments).map_err(|problem| {
            Problem::new(
                format!("line {}: {}", number + 1, problem.what),
                problem.because.clone(),
            )
            .with_remedy(
                problem
                    .remedy
                    .unwrap_or_else(|| "see the command's metadata".into()),
            )
        })?;
        settle_runtime_play(application, id, number + 1, &mut result.summary)?;
        outcome.summaries.push(result.summary);
    }
    Ok(outcome)
}

/// Wait for the engine's answer when a command-line script changes play state.
///
/// The desktop remains fully asynchronous. A script has no next interface frame, though, and
/// dropping its application immediately after queuing a play message can stop the writer thread
/// before the runtime sees it. Sequential scripts also need the previous state to be authoritative
/// before issuing the next one.
fn settle_runtime_play(
    application: &Application,
    command: &str,
    line: usize,
    summary: &mut String,
) -> Result<()> {
    let expected = match command {
        "play.enter" => "playing",
        "play.pause" => "paused",
        "play.leave" => "editing",
        _ => return Ok(()),
    };
    if !summary.contains("asked the runtime") {
        return Ok(());
    }

    let answer =
        application
            .editor
            .runtime
            .block_until(std::time::Duration::from_secs(5), |event| match event {
                SessionEvent::Message(Message::Playing { state, detail, .. }) => {
                    Some(Ok((state.clone(), detail.clone())))
                }
                SessionEvent::Message(Message::Rejected { reason, remedy, .. }) => {
                    Some(Err(Problem::new(
                        format!("line {line}: the runtime refused {command}"),
                        reason.clone(),
                    )
                    .with_remedy(remedy.clone())))
                }
                SessionEvent::Lost(problem) => Some(Err(Problem::new(
                    format!("line {line}: wait for {command}"),
                    problem.because.clone(),
                )
                .with_remedy(
                    problem
                        .remedy
                        .clone()
                        .unwrap_or_else(|| "restart the runtime and run the script again".into()),
                ))),
                SessionEvent::Message(_) => None,
            });
    let (state, detail) = answer.ok_or_else(|| {
        Problem::new(
            format!("line {line}: wait for {command}"),
            "the runtime did not answer within 5 seconds",
        )
        .with_remedy("check the runtime log and connection, then run the script again")
    })??;
    if state != expected {
        return Err(Problem::new(
            format!("line {line}: confirm {command}"),
            format!("the runtime answered with {state:?}, expected {expected:?}"),
        )
        .with_remedy("inspect the runtime play-session log; it accepted a different state"));
    }
    let _ = write!(summary, " — runtime confirmed {state}: {detail}");
    Ok(())
}

/// `scene.create-entity parent=<identity>` into an identifier and its arguments.
///
/// Every value is text here. `typed` reads it as the kind the command declares, so this parser never
/// guesses whether `1` is a number.
fn parse_line(line: &str, number: usize) -> Result<(&str, Arguments)> {
    let (id, mut rest) = line.split_once(char::is_whitespace).unwrap_or((line, ""));
    let mut arguments = Arguments::new();
    loop {
        rest = rest.trim_start();
        if rest.is_empty() {
            return Ok((id, arguments));
        }
        let end = rest.find(char::is_whitespace).unwrap_or(rest.len());
        let (name, value) = rest
            .split_once('=')
            .filter(|(name, _)| name.len() < end)
            .ok_or_else(|| {
                Problem::new(
                    format!("line {number}: the argument {:?}", &rest[..end]),
                    "it has no `=`",
                )
                .with_remedy("write arguments as name=value")
            })?;
        let (value, after) = take_value(value).ok_or_else(|| {
            Problem::new(
                format!("line {number}: the argument {name:?}"),
                "its quotation mark is not closed",
            )
            .with_remedy("write a value with spaces as name=\"a value\"")
        })?;
        arguments = arguments.with(name, Value::Text(value.to_string()));
        rest = after;
    }
}

/// A value up to the next space, or up to its closing mark when it is quoted, and what follows it.
fn take_value(text: &str) -> Option<(&str, &str)> {
    match text.strip_prefix('"') {
        Some(quoted) => quoted.split_once('"'),
        None => Some(text.split_at(text.find(char::is_whitespace).unwrap_or(text.len()))),
    }
}

/// `arguments`, each read as the kind `id` declares it to be. One the command does not declare is
/// left for the registry to refuse.
fn typed(registry: &Registry, id: &str, arguments: Arguments, number: usize) -> Result<Arguments> {
    let Some(metadata) = registry.metadata(id) else {
        return Ok(arguments);
    };
    let mut read = arguments.clone();
    for parameter in &metadata.parameters {
        if let Some(Value::Text(text)) = arguments.get(&parameter.name) {
            let value = parse_value(parameter.kind, text).map_err(|problem| {
                Problem::new(
                    format!("line {number}: the argument {:?}", parameter.name),
                    problem.because,
                )
                .with_remedy(parameter.description.clone())
            })?;
            read = read.with(parameter.name.clone(), value);
        }
    }
    Ok(read)
}

#[cfg(test)]
mod tests {
    use cy_editor_core::Actor;

    use super::*;

    fn application() -> Application {
        let mut application = Application::new(Actor::human("designer")).unwrap();
        application
            .editor
            .open_document("worlds/city.cyworld")
            .unwrap();
        application
    }

    #[cfg(unix)]
    fn play_runtime(
        path: &std::path::Path,
    ) -> (
        std::sync::Arc<std::sync::Mutex<Vec<String>>>,
        std::thread::JoinHandle<()>,
    ) {
        use std::os::unix::net::UnixListener;

        let listener = UnixListener::bind(path).expect("a listening runtime socket");
        let received = std::sync::Arc::new(std::sync::Mutex::new(Vec::new()));
        let record = std::sync::Arc::clone(&received);
        let runtime =
            std::thread::spawn(move || {
                let (stream, _) = listener.accept().expect("the editor connects");
                let mut reader = stream.try_clone().expect("a runtime reader");
                let mut writer = stream;
                let _ = cy_editor_protocol::server::serve(&mut reader, &mut writer, |message| {
                    match message {
                        Message::Hello { .. } => Some(vec![Message::Welcome {
                            abi_major: 1,
                            abi_minor: 1,
                            runtime: "script play double".into(),
                        }]),
                        Message::Play {
                            request,
                            state,
                            mode,
                        } => {
                            record.lock().expect("the play record").push(state.clone());
                            Some(vec![Message::Playing {
                                request,
                                detail: format!("{state} accepted"),
                                state,
                                mode,
                            }])
                        }
                        _ => Some(Vec::new()),
                    }
                });
            });
        (received, runtime)
    }

    #[test]
    fn a_session_runs_with_no_window_and_no_graphics_device() {
        let mut application = application();
        let outcome = run_script(
            &mut application,
            "# create three entities and undo one\n\
             scene.create-entity\n\
             scene.create-entity\n\
             scene.create-entity\n\
             edit.undo\n",
        )
        .unwrap();

        assert_eq!(outcome.summaries.len(), 4);
        let id = application.editor.workspace.active().unwrap();
        assert_eq!(
            application
                .editor
                .documents
                .get(id)
                .unwrap()
                .content()
                .node_count(),
            2
        );
    }

    #[cfg(unix)]
    #[test]
    fn a_script_waits_until_the_runtime_confirms_each_play_state() {
        let directory = std::env::temp_dir().join(format!(
            "cy-editor-script-play-{}-{}",
            std::process::id(),
            line!()
        ));
        std::fs::create_dir_all(&directory).unwrap();
        let socket = directory.join("runtime.sock");
        let (received, runtime) = play_runtime(&socket);
        let mut application = application();
        application.attach_hosted_runtime(&socket).unwrap();

        let outcome = run_script(&mut application, "play.enter\nplay.pause\nplay.leave\n").unwrap();

        assert!(
            outcome
                .summaries
                .iter()
                .all(|summary| summary.contains("runtime confirmed")),
            "{outcome:?}"
        );
        assert_eq!(*received.lock().unwrap(), ["playing", "paused", "editing"]);

        // The protocol server owns a blocking read until the process exits. Dropping this handle
        // is deliberate, as in the end-to-end service tests that use the same server loop.
        drop(runtime);
        drop(application);
        let _ = std::fs::remove_dir_all(directory);
    }

    #[test]
    fn a_failing_line_names_itself_and_stops_the_script() {
        let mut application = application();
        let problem = run_script(
            &mut application,
            "scene.create-entity\n\
             edit.select entity=not-an-identity\n\
             scene.create-entity\n",
        )
        .unwrap_err();

        assert!(problem.what.starts_with("line 2:"), "{problem}");
        let id = application.editor.workspace.active().unwrap();
        assert_eq!(
            application
                .editor
                .documents
                .get(id)
                .unwrap()
                .content()
                .node_count(),
            1,
            "the third line did not run"
        );
    }

    #[test]
    fn an_argument_without_an_equals_sign_says_what_the_shape_is() {
        let mut application = application();
        let problem = run_script(&mut application, "edit.select entity").unwrap_err();
        assert_eq!(
            problem.remedy.as_deref(),
            Some("write arguments as name=value")
        );
    }

    #[test]
    fn a_value_is_read_as_the_kind_its_command_declares() {
        let mut application = application();
        let outcome = run_script(
            &mut application,
            "terrain.create name=\"North field\" extent=96 tiles=2\n",
        );
        // `terrain.create` has no name: the quoted value reached the registry whole.
        assert!(format!("{}", outcome.unwrap_err()).contains("name"));
        run_script(&mut application, "terrain.create extent=96 tiles=2\n").unwrap();
        let problem = run_script(&mut application, "terrain.create extent=wide\n").unwrap_err();
        assert!(problem.what.contains("line 1") && problem.what.contains("extent"));
    }

    #[test]
    fn a_quoted_value_keeps_its_spaces_and_an_open_one_is_refused() {
        let (id, arguments) = parse_line("a.b points=\"0.1 0.2; 0.3 0.4\" radius=2", 1).unwrap();
        assert_eq!(id, "a.b");
        assert_eq!(arguments.text("points"), Some("0.1 0.2; 0.3 0.4"));
        assert_eq!(arguments.text("radius"), Some("2"));
        let problem = parse_line("a.b points=\"0.1", 3).unwrap_err();
        assert!(problem.what.contains("line 3"));
        assert!(parse_line("a.b points radius=2", 1).is_err());
    }
}
