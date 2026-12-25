// SPDX-License-Identifier: MIT
//! "Press a key": the next key goes to a binding, and to nothing else.
//!
//! The panel asks with [`KeyBind::listen`] and takes the answer with [`KeyBind::take`]. Between the
//! two the keys are taken out of the frame before egui reads them, as [`crate::game_capture`] does,
//! so the key a person binds neither runs its shortcut nor types into a field. `Escape` cancels,
//! which it can because nothing may be bound to it.

use std::collections::BTreeSet;

use crate::game_capture::key_control;

/// What a key that is waited for will do.
#[derive(Clone, PartialEq, Eq, Debug)]
pub enum Wanted {
    /// Make a new binding of an action, of this many keys pressed one after another.
    New {
        /// The action.
        action: String,
        /// How many keys.
        keys: usize,
    },
    /// Take the place of one control of a binding.
    Part {
        /// The action.
        action: String,
        /// Which of its bindings.
        binding: usize,
        /// Which of that binding's controls.
        part: usize,
    },
}

impl Wanted {
    const fn keys(&self) -> usize {
        match self {
            Self::New { keys, .. } => *keys,
            Self::Part { .. } => 1,
        }
    }
}

/// Whether a key is being waited for, and what has been pressed.
#[derive(Default)]
pub struct KeyBind {
    wanted: Option<Wanted>,
    pressed: Vec<&'static str>,
    /// The last key could not be bound, and why.
    refused: Option<&'static str>,
    /// The panel drew this frame. A key is not taken for a panel nobody can see.
    drawn: bool,
    /// Keys taken and not yet released: their repeats and letters are taken too.
    held: BTreeSet<egui::Key>,
    drop_text: bool,
}

impl KeyBind {
    /// Wait for what `wanted` says.
    pub fn listen(&mut self, wanted: Wanted) {
        self.cancel();
        self.drawn = true;
        self.wanted = Some(wanted);
    }

    /// Stop waiting.
    pub fn cancel(&mut self) {
        self.wanted = None;
        self.pressed.clear();
        self.refused = None;
    }

    /// What is waited for, with the keys pressed so far. The panel calls this each frame it draws.
    pub fn waiting(&mut self) -> Option<(&Wanted, &[&'static str])> {
        self.drawn = true;
        self.wanted
            .as_ref()
            .map(|wanted| (wanted, self.pressed.as_slice()))
    }

    /// Why the last key was not taken.
    #[must_use]
    pub const fn refused(&self) -> Option<&'static str> {
        self.refused
    }

    /// The keys, once every one has been pressed.
    pub fn take(&mut self) -> Option<(Wanted, Vec<&'static str>)> {
        if self.pressed.len() < self.wanted.as_ref()?.keys() {
            return None;
        }
        let pressed = std::mem::take(&mut self.pressed);
        self.wanted.take().map(|wanted| (wanted, pressed))
    }

    /// The panels are drawn: stop when the asking one was not, or something else owns the keyboard.
    pub fn follow(&mut self, blocked: bool) {
        if blocked || !std::mem::take(&mut self.drawn) {
            self.cancel();
        }
    }

    /// Take the keys out of the frame's input, before egui sees it.
    pub fn filter(&mut self, raw: &mut egui::RawInput) {
        if !raw.focused {
            // The releases go to the window that has the keyboard now.
            self.cancel();
            self.held.clear();
        }
        raw.events.retain(|event| match event {
            egui::Event::Key {
                key,
                physical_key,
                pressed,
                repeat,
                ..
            } => {
                let taken = self.key(physical_key.unwrap_or(*key), *pressed, *repeat);
                self.drop_text = taken;
                !taken
            }
            egui::Event::Text(_) => !self.listening() && !self.drop_text,
            egui::Event::Copy | egui::Event::Cut | egui::Event::Paste(_) => !self.listening(),
            _ => true,
        });
    }

    /// Whether the next key is for the binding.
    fn listening(&self) -> bool {
        self.wanted
            .as_ref()
            .is_some_and(|wanted| self.pressed.len() < wanted.keys())
    }

    /// Whether the key was for the binding.
    fn key(&mut self, key: egui::Key, pressed: bool, repeat: bool) -> bool {
        if !pressed {
            // A release acts on nothing, and egui must not go on believing a key is down.
            self.held.remove(&key);
            return false;
        }
        if repeat && self.held.contains(&key) {
            return true;
        }
        if !self.listening() {
            return false;
        }
        self.held.insert(key);
        if key == egui::Key::Escape {
            self.cancel();
        } else {
            self.bind(key);
        }
        true
    }

    fn bind(&mut self, key: egui::Key) {
        self.refused = match key_control(key) {
            None => Some("The engine has no name for that key. Press another."),
            Some(control) if self.pressed.contains(&control) => {
                Some("That key is already one of these. Press another.")
            }
            Some(control) => {
                self.pressed.push(control);
                None
            }
        };
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use egui::{Event, Key, Modifiers};

    fn key(key: Key, pressed: bool, repeat: bool) -> Event {
        Event::Key {
            key,
            physical_key: Some(key),
            pressed,
            repeat,
            modifiers: Modifiers::NONE,
        }
    }

    /// What the interface is left with.
    fn passed(bind: &mut KeyBind, events: Vec<Event>, focused: bool) -> Vec<Event> {
        let mut raw = egui::RawInput {
            events,
            focused,
            ..Default::default()
        };
        bind.filter(&mut raw);
        raw.events
    }

    fn typed(letter: Key, repeat: bool) -> Vec<Event> {
        vec![
            key(letter, true, repeat),
            Event::Text(letter.name().to_lowercase()),
        ]
    }

    fn jump(keys: usize) -> Wanted {
        Wanted::New {
            action: "jump".into(),
            keys,
        }
    }

    #[test]
    fn the_key_a_person_binds_reaches_nothing_else_until_it_is_released() {
        let mut bind = KeyBind::default();
        assert_eq!(passed(&mut bind, typed(Key::W, false), true).len(), 2);
        bind.listen(jump(1));
        assert!(passed(&mut bind, typed(Key::W, false), true).is_empty());
        assert_eq!(bind.take(), Some((jump(1), vec!["keyboard/w"])));
        assert_eq!(bind.take(), None);

        assert!(passed(&mut bind, typed(Key::W, true), true).is_empty());
        assert_eq!(
            passed(&mut bind, vec![key(Key::W, false, false)], true).len(),
            1
        );
        assert_eq!(passed(&mut bind, typed(Key::W, false), true).len(), 2);
    }

    #[test]
    fn several_keys_are_taken_in_order_and_the_same_one_twice_is_not() {
        let mut bind = KeyBind::default();
        bind.listen(jump(2));
        passed(&mut bind, typed(Key::Num1, false), true);
        assert_eq!(bind.take(), None);
        passed(&mut bind, vec![key(Key::Num1, true, true)], true);
        assert!(bind.refused().is_none(), "a repeat is the same press");
        passed(&mut bind, typed(Key::Num1, false), true);
        assert!(bind.refused().is_some());
        passed(&mut bind, vec![key(Key::Home, true, false)], true);
        assert!(bind.refused().unwrap().contains("no name"));
        passed(&mut bind, vec![key(Key::F12, true, false)], true);
        assert!(bind.refused().is_none());
        // Both in one frame, and a third that belongs to nobody yet.
        assert_eq!(passed(&mut bind, typed(Key::A, false), true).len(), 2);
        assert_eq!(
            bind.take(),
            Some((jump(2), vec!["keyboard/1", "keyboard/f12"]))
        );
    }

    #[test]
    fn escape_another_window_or_a_hidden_panel_stops_the_waiting() {
        let mut bind = KeyBind::default();
        bind.listen(jump(1));
        assert!(passed(&mut bind, vec![key(Key::Escape, true, false)], true).is_empty());
        assert!(bind.waiting().is_none());

        bind.listen(jump(1));
        passed(&mut bind, Vec::new(), false);
        assert!(bind.waiting().is_none());

        bind.listen(jump(1));
        bind.follow(true);
        assert!(bind.waiting().is_none());

        bind.follow(false);
        bind.listen(jump(1));
        bind.follow(false);
        assert!(bind.waiting().is_some(), "the panel drew");
        bind.follow(false);
        bind.follow(false);
        assert!(bind.waiting().is_none(), "and then it did not");
    }
}
