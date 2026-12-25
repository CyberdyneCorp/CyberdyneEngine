// SPDX-License-Identifier: MIT
//! The Game view's keyboard and mouse, on their way to the game the runtime is playing.
//!
//! The runtime answers a batch only to refuse it, and a refusal has to reach whoever gave the game
//! the input: an editor that went on holding the mouse for a game that takes none is one a person
//! cannot use. [`GameInputLink::take_refusal`] is how it does.

use cy_editor_core::problem::{Problem, Result};
use cy_editor_protocol::Message;
use cy_editor_viewport::game_input::GAME_INPUT_SCHEMA;

use crate::runtime::RuntimeSession;

/// How many unanswered batches a refusal is matched against: seconds of play, where the runtime
/// answers within a frame or two.
const REMEMBERED: usize = 256;

/// The batches sent, and whether one was refused.
#[derive(Default)]
pub struct GameInputLink {
    sent: std::collections::VecDeque<u64>,
    refused: bool,
}

impl GameInputLink {
    /// Send one batch.
    pub fn send(&mut self, runtime: &RuntimeSession, batch: Vec<u8>) -> Result<()> {
        let request = runtime.game_input(GAME_INPUT_SCHEMA, batch)?;
        if self.sent.len() == REMEMBERED {
            self.sent.pop_front();
        }
        self.sent.push_back(request.as_u64());
        Ok(())
    }

    /// Whether the runtime refused a batch since this was last asked.
    pub fn take_refusal(&mut self) -> bool {
        std::mem::take(&mut self.refused)
    }

    /// Take a refusal of one of these batches. One problem for all that were in flight: they were
    /// refused for the same reason.
    pub(crate) fn accept(&mut self, message: &Message) -> Option<Problem> {
        let Message::Rejected {
            request,
            reason,
            remedy,
        } = message
        else {
            return None;
        };
        if !self.sent.contains(&request.as_u64()) {
            return None;
        }
        self.sent.clear();
        self.refused = true;
        Some(
            Problem::new("send the keyboard and mouse to the game", reason.clone())
                .with_remedy(remedy.clone()),
        )
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use cy_editor_protocol::{RequestId, Session, read_frame};

    fn rejected(request: RequestId) -> Message {
        Message::Rejected {
            request,
            reason: "\"keyboard/any\" is not a key or a mouse control".into(),
            remedy: "run an editor and a runtime of the same version".into(),
        }
    }

    #[test]
    fn a_batch_carries_its_schema_and_its_refusal_comes_back_once() {
        let (editor_reader, _runtime_writer) = std::io::pipe().unwrap();
        let (mut runtime_reader, editor_writer) = std::io::pipe().unwrap();
        let runtime = RuntimeSession::over(Session::over(editor_reader, editor_writer));
        let mut link = GameInputLink::default();
        let mut requests = Vec::new();
        for _ in 0..2 {
            link.send(&runtime, vec![1, 0, 0, 0, 0]).unwrap();
            let frame = read_frame(&mut runtime_reader).unwrap().unwrap();
            let Message::PlayInput {
                request,
                schema_version,
                payload,
            } = Message::decode(&frame).unwrap()
            else {
                panic!("not game input");
            };
            assert_eq!(schema_version, GAME_INPUT_SCHEMA);
            assert_eq!(payload, [1, 0, 0, 0, 0]);
            requests.push(request);
        }
        // Another request's refusal is not this one's.
        assert!(link.accept(&rejected(RequestId::from_raw(9_999))).is_none());
        assert!(!link.take_refusal());

        let problem = link.accept(&rejected(requests[0])).expect("a problem");
        assert!(problem.to_string().contains("keyboard/any"), "{problem}");
        assert!(link.accept(&rejected(requests[1])).is_none(), "said once");
        assert!(link.take_refusal());
        assert!(!link.take_refusal());
    }

    #[test]
    fn without_a_runtime_there_is_nobody_to_send_to() {
        let mut link = GameInputLink::default();
        assert!(link.send(&RuntimeSession::none(), Vec::new()).is_err());
    }
}
