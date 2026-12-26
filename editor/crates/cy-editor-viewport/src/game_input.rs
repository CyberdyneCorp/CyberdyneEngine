// SPDX-License-Identifier: MIT
//! Who has the keyboard and mouse while a game plays: the editor, or the game in the Game view.
//!
//! No toolkit here: [`GameInput`] is told what was pressed by its control's name and gives back the
//! batches the runtime takes. What it owes is that nothing stays held. Whatever ends the game's hold
//! on the input, the next batch lets go of all of it.
//!
//! The controls are the engine's own names (`cy::input::cook::parse_control_path`), which its input
//! recordings are written with, and what they do in the game is the engine's mapping. A key without
//! a name there cannot be bound, so it is not sent.

use std::collections::BTreeSet;

use cy_editor_core::codec::Writer;

/// The version of the batch, which the runtime refuses when it is not its own.
pub const GAME_INPUT_SCHEMA: u32 = 1;

/// The mouse's motion and wheel, which add up rather than being held.
const MOVE_X: &str = "mouse/moveX";
const MOVE_Y: &str = "mouse/moveY";
const WHEEL_X: &str = "mouse/wheelX";
const WHEEL_Y: &str = "mouse/wheel";
/// Where a free cursor is, as shares of the picture: the runtime draws it at a size of its own.
const POSITION_X: &str = "mouse/positionX";
const POSITION_Y: &str = "mouse/positionY";

/// Whether the game has the keyboard and mouse, what it holds, and what it has yet to be told.
#[derive(Clone, PartialEq, Debug, Default)]
pub struct GameInput {
    captured: bool,
    /// The keys and buttons the game was told are down.
    held: BTreeSet<&'static str>,
    pending: Vec<(&'static str, f32)>,
    /// The game had the input and has not been told that it no longer does.
    letting_go: bool,
}

impl GameInput {
    /// Whether the game has the keyboard and mouse.
    #[must_use]
    pub const fn captured(&self) -> bool {
        self.captured
    }

    /// Give the game the keyboard and mouse.
    pub fn begin(&mut self) {
        self.captured = true;
    }

    /// Take them back. The next batch releases everything.
    pub fn end(&mut self) {
        if self.captured {
            self.captured = false;
            self.letting_go = true;
            self.held.clear();
            self.pending.clear();
        }
    }

    /// A key or a button went down or came up. A repeat, or the release of something pressed
    /// before the game had the input, tells the game nothing.
    pub fn press(&mut self, control: &'static str, down: bool) {
        if !self.captured {
            return;
        }
        let changed = if down {
            self.held.insert(control)
        } else {
            self.held.remove(control)
        };
        if changed {
            self.pending.push((control, f32::from(u8::from(down))));
        }
    }

    /// The mouse moved, in pixels, `down` towards the person. The engine's `moveY` grows upwards.
    pub fn moved(&mut self, right: f32, down: f32) {
        self.add(MOVE_X, right);
        self.add(MOVE_Y, -down);
    }

    /// The wheel turned, in notches.
    pub fn wheel(&mut self, right: f32, up: f32) {
        self.add(WHEEL_X, right);
        self.add(WHEEL_Y, up);
    }

    /// The cursor is at this share of the picture, from its top left. Outside it is below 0 or above 1.
    pub fn pointed(&mut self, across: f32, down: f32) {
        if !self.captured || !across.is_finite() || !down.is_finite() {
            return;
        }
        // Only where it is now matters, unless something was pressed on the way.
        if let [.., (x, was_across), (y, was_down)] = self.pending.as_mut_slice()
            && (*x, *y) == (POSITION_X, POSITION_Y)
        {
            (*was_across, *was_down) = (across, down);
            return;
        }
        self.pending.push((POSITION_X, across));
        self.pending.push((POSITION_Y, down));
    }

    /// Add to a motion the batch already has, unless a press came between: the order matters then.
    fn add(&mut self, control: &'static str, amount: f32) {
        if !self.captured || amount == 0.0 || !amount.is_finite() {
            return;
        }
        let motion = |name: &str| [MOVE_X, MOVE_Y, WHEEL_X, WHEEL_Y].contains(&name);
        let same = self
            .pending
            .iter_mut()
            .rev()
            .take_while(|(name, _)| motion(name))
            .find(|(name, _)| *name == control);
        match same {
            Some((_, total)) => *total += amount,
            None => self.pending.push((control, amount)),
        }
    }

    /// The next batch to send, or `None` when the game knows everything. Called until it is.
    pub fn take_batch(&mut self) -> Option<Vec<u8>> {
        if std::mem::take(&mut self.letting_go) {
            return Some(encode(false, &[]));
        }
        if self.pending.is_empty() {
            return None;
        }
        Some(encode(true, &std::mem::take(&mut self.pending)))
    }
}

/// `focused`, how many events, and each one's control and value. `remote_input.h` reads it.
fn encode(focused: bool, events: &[(&str, f32)]) -> Vec<u8> {
    let mut writer = Writer::new();
    writer.u8(u8::from(focused));
    writer.u32(u32::try_from(events.len()).unwrap_or(u32::MAX));
    for (control, value) in events {
        writer.text(control);
        writer.f32(*value);
    }
    writer.finish()
}

#[cfg(test)]
mod tests {
    use super::*;

    /// The batch the engine's own suite plays: `src/game_backend/play/tests/data`.
    const WIRE: &str = concat!(
        env!("CARGO_MANIFEST_DIR"),
        "/../../../src/game_backend/play/tests/data/game_input_v1.wire"
    );

    fn captured() -> GameInput {
        let mut input = GameInput::default();
        input.begin();
        input
    }

    #[test]
    fn a_batch_is_the_bytes_the_engine_plays() {
        let mut input = captured();
        input.press("keyboard/w", true);
        input.moved(3.0, 1.5);
        input.moved(1.0, 0.5);
        input.press("mouse/left", true);
        assert_eq!(input.take_batch(), Some(std::fs::read(WIRE).unwrap()));
        assert_eq!(input.take_batch(), None);
    }

    #[test]
    fn the_schema_is_the_one_the_engine_reads() {
        let header = std::fs::read_to_string(concat!(
            env!("CARGO_MANIFEST_DIR"),
            "/../../../src/game_backend/play/include/cy/game_backend/remote_input.h"
        ))
        .unwrap();
        let ours = format!("kRemoteInputSchema = {GAME_INPUT_SCHEMA};");
        assert!(header.contains(&ours), "the engine does not say `{ours}`");
    }

    #[test]
    fn nothing_reaches_the_game_before_it_has_the_input() {
        let mut input = GameInput::default();
        input.press("keyboard/w", true);
        input.moved(3.0, 1.0);
        input.wheel(0.0, 1.0);
        assert_eq!(input.take_batch(), None);
        // The key was down already: its release is not the game's either.
        input.begin();
        input.press("keyboard/w", false);
        assert_eq!(input.take_batch(), None);
    }

    #[test]
    fn a_repeat_is_not_a_second_press() {
        let mut input = captured();
        input.press("keyboard/w", true);
        assert!(input.take_batch().is_some());
        input.press("keyboard/w", true);
        assert_eq!(input.take_batch(), None);
    }

    #[test]
    fn whatever_ends_it_lets_go_of_everything_once() {
        let mut input = captured();
        input.press("keyboard/w", true);
        assert!(input.take_batch().is_some());
        input.moved(5.0, 0.0);
        input.end();
        assert!(!input.captured());
        assert_eq!(input.take_batch(), Some(encode(false, &[])));
        assert_eq!(input.take_batch(), None);
        input.end();
        assert_eq!(input.take_batch(), None);
    }

    #[test]
    fn taken_back_and_given_again_the_release_goes_first_and_the_key_presses_anew() {
        let mut input = captured();
        input.press("keyboard/w", true);
        let pressed = input.take_batch();
        input.end();
        input.begin();
        input.press("keyboard/w", true);
        assert_eq!(input.take_batch(), Some(encode(false, &[])));
        assert_eq!(input.take_batch(), pressed);
    }

    #[test]
    fn a_free_cursor_is_where_it_was_when_each_button_went_down() {
        let mut input = captured();
        input.pointed(0.1, 0.2);
        input.pointed(0.25, 0.5);
        input.press("mouse/left", true);
        input.pointed(0.75, 1.5);
        let expected = encode(
            true,
            &[
                (POSITION_X, 0.25),
                (POSITION_Y, 0.5),
                ("mouse/left", 1.0),
                (POSITION_X, 0.75),
                (POSITION_Y, 1.5),
            ],
        );
        assert_eq!(input.take_batch(), Some(expected));
        input.end();
        assert!(input.take_batch().is_some());
        input.pointed(0.5, 0.5);
        assert_eq!(input.take_batch(), None);
    }

    #[test]
    fn a_press_between_two_motions_keeps_its_place() {
        let mut input = captured();
        input.moved(1.0, 0.0);
        input.press("mouse/left", true);
        input.moved(2.0, 0.0);
        let expected = encode(true, &[(MOVE_X, 1.0), ("mouse/left", 1.0), (MOVE_X, 2.0)]);
        assert_eq!(input.take_batch(), Some(expected));
    }
}
