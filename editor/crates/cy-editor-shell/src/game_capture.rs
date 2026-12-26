// SPDX-License-Identifier: MIT
//! The keyboard and mouse, taken from the interface and given to the game in the Game view.
//!
//! [`GameInput`] decides what the game is told. This is the toolkit's half: it takes the events out
//! of the frame before egui reads them, so while the game has them no shortcut, text field or panel
//! can act on a key meant for it. It also holds the cursor and gives it back.
//!
//! A game that points at things keeps the cursor: its input file says `cursor free` on the context
//! it starts with. The cursor then stays shown, the game is told where it is on the picture, and a
//! press beside the picture gives the input back and is the interface's.
//!
//! --- WHAT IS STILL HELD WHEN THE GAME LOSES THEM -----------------------------------------------------
//!
//! A person who presses `Escape` with `W` down is still holding `W`, and the operating system goes on
//! repeating it. Those repeats, and the letters they type, are the game's leftovers: they are dropped
//! until the key comes up.

use std::collections::BTreeSet;

use cy_editor_viewport::GameInput;

/// The Game view as the panel drew it this frame.
#[derive(Clone, Copy, PartialEq, Eq, Debug, Default)]
pub enum GameView {
    /// Not on screen, covered, or showing no picture of a playing game.
    #[default]
    Unavailable,
    /// A playing game is on screen.
    Playing,
    /// And a person clicked it.
    Clicked,
}

impl GameView {
    /// What a playing game's view says this frame. The press counts, not the click: a click needs a quick
    /// release by a still hand, and a window that stalled in between would ignore the person.
    pub fn of(response: &egui::Response) -> Self {
        let pressed = response
            .ctx
            .input(|input| input.pointer.button_pressed(egui::PointerButton::Primary));
        if pressed && (response.is_pointer_button_down_on() || response.clicked()) {
            Self::Clicked
        } else {
            Self::Playing
        }
    }
}

/// Who has the window's keyboard and mouse.
#[derive(Default)]
pub struct GameCapture {
    input: GameInput,
    /// What the panel says each frame it draws the Game view.
    pub view: GameView,
    /// Where it drew the picture.
    pub picture: Option<egui::Rect>,
    /// Whether the game leaves the cursor free. Said with [`GameView::Clicked`].
    pub cursor_free: bool,
    /// The keys pressed while the game had them and not yet released.
    keys: BTreeSet<egui::Key>,
    /// The same for the mouse's buttons.
    buttons: Vec<egui::PointerButton>,
    /// The last key event was dropped, so the text it typed is dropped too.
    drop_text: bool,
    pointer: Option<egui::Pos2>,
    cursor_held: bool,
}

impl GameCapture {
    /// Whether the game has the keyboard and mouse.
    #[must_use]
    pub const fn active(&self) -> bool {
        self.input.captured()
    }

    /// Give them back to the interface.
    pub fn end(&mut self) {
        self.input.end();
    }

    /// The next batch for the runtime. Called until there is none.
    pub fn take_batch(&mut self) -> Option<Vec<u8>> {
        self.input.take_batch()
    }

    /// Take the game's events out of the frame's input, before egui sees it.
    pub fn filter(&mut self, raw: &mut egui::RawInput) {
        if !raw.focused {
            self.lose_focus();
        }
        let events = std::mem::take(&mut raw.events);
        raw.events = events
            .into_iter()
            .filter(|event| self.passes(event))
            .collect();
    }

    /// The panels are drawn: start on a click, and stop when there is no game left to play.
    ///
    /// `blocked` is a dialogue or the palette, which owns the keyboard while it is open.
    pub fn follow(&mut self, ctx: &egui::Context, blocked: bool) {
        let view = std::mem::take(&mut self.view);
        if blocked || view == GameView::Unavailable {
            self.end();
        } else if view == GameView::Clicked {
            self.pointer = ctx.input(|input| input.pointer.latest_pos());
            self.input.begin();
            if let Some(position) = self.pointer {
                self.point(position);
            }
        }
        self.hold_cursor(ctx);
    }

    /// Hide and hold the cursor while the game has the mouse, and put it back where it was after.
    fn hold_cursor(&mut self, ctx: &egui::Context) {
        let held = self.active() && !self.cursor_free;
        if held {
            ctx.set_cursor_icon(egui::CursorIcon::None);
        }
        if held == self.cursor_held {
            return;
        }
        self.cursor_held = held;
        let grab = if held {
            grab()
        } else {
            egui::viewport::CursorGrab::None
        };
        ctx.send_viewport_cmd(egui::ViewportCommand::CursorGrab(grab));
        if !held && let Some(position) = self.pointer.take() {
            ctx.send_viewport_cmd(egui::ViewportCommand::CursorPosition(position));
        }
    }

    /// Tell a game that leaves the cursor free where it is.
    fn point(&mut self, position: egui::Pos2) {
        if let Some(picture) = self.picture.filter(|_| self.cursor_free) {
            let at = (position - picture.min) / picture.size();
            self.input.pointed(at.x, at.y);
        }
    }

    /// Whether a press here is on something else than the game, which only a free cursor can reach.
    fn beside_the_game(&self, position: egui::Pos2) -> bool {
        self.active()
            && self.cursor_free
            && self
                .picture
                .is_some_and(|picture| !picture.contains(position))
    }

    /// Another window has the keyboard, and the releases go to it.
    fn lose_focus(&mut self) {
        self.end();
        self.keys.clear();
        self.buttons.clear();
        // The cursor is where the person took it.
        self.pointer = None;
    }

    /// Whether the interface gets this event. What it does not get, the game may.
    fn passes(&mut self, event: &egui::Event) -> bool {
        match event {
            egui::Event::Key {
                key,
                physical_key,
                pressed,
                repeat,
                ..
            } => {
                let passes = self.key(*key, physical_key.unwrap_or(*key), *pressed, *repeat);
                self.drop_text = !passes;
                passes
            }
            egui::Event::Text(_) => !self.active() && !self.drop_text,
            egui::Event::PointerButton {
                pos,
                button,
                pressed,
                ..
            } => {
                if *pressed && self.beside_the_game(*pos) {
                    self.end();
                }
                self.button(*button, *pressed)
            }
            // The interface keeps following a free cursor, so a press beside the game lands.
            egui::Event::PointerMoved(position) => {
                self.point(*position);
                !self.active() || self.cursor_free
            }
            egui::Event::MouseMoved(delta) => {
                self.input.moved(delta.x, delta.y);
                !self.active()
            }
            egui::Event::MouseWheel { unit, delta, .. } => {
                let notches = notches(*unit, *delta);
                // The toolkit's x is the content's direction, which is the wheel's reversed.
                self.input.wheel(-notches.x, notches.y);
                !self.active()
            }
            egui::Event::WindowFocused(false) => {
                self.lose_focus();
                true
            }
            egui::Event::Copy
            | egui::Event::Cut
            | egui::Event::Paste(_)
            | egui::Event::Ime(_)
            | egui::Event::Zoom(_)
            | egui::Event::Rotate(_)
            | egui::Event::Touch { .. } => !self.active(),
            // `ModifiersChanged` among them: egui must know which are down when the game is left.
            _ => true,
        }
    }

    fn key(&mut self, key: egui::Key, physical: egui::Key, pressed: bool, repeat: bool) -> bool {
        if !pressed {
            self.keys.remove(&physical);
            if let Some(control) = key_control(physical) {
                self.input.press(control, false);
            }
            // A release acts on nothing, and egui must not go on believing a key is down.
            return true;
        }
        if !self.active() {
            // A press that is not a repeat is a new one, whatever became of the last release.
            if !repeat {
                self.keys.remove(&physical);
            }
            return !self.keys.contains(&physical);
        }
        self.keys.insert(physical);
        if key == egui::Key::Escape {
            self.end();
        } else if let Some(control) = key_control(physical) {
            self.input.press(control, true);
        }
        false
    }

    fn button(&mut self, button: egui::PointerButton, pressed: bool) -> bool {
        self.input.press(button_control(button), pressed);
        if self.active() && pressed {
            self.buttons.push(button);
            return false;
        }
        let held = self.buttons.len();
        self.buttons.retain(|other| *other != button);
        // Its press never reached the interface, so neither does its release.
        pressed || held == self.buttons.len()
    }
}

/// How this window system holds a cursor. X11 cannot lock one in place, and Windows confines it as
/// SDL does; the motion the game reads is the mouse's own either way, not the cursor's.
fn grab() -> egui::viewport::CursorGrab {
    // winit's own choice between the two, which it makes from the same variables.
    let wayland = ["WAYLAND_DISPLAY", "WAYLAND_SOCKET"]
        .iter()
        .any(|name| std::env::var_os(name).is_some_and(|value| !value.is_empty()));
    if cfg!(target_os = "macos") || (cfg!(target_os = "linux") && wayland) {
        egui::viewport::CursorGrab::Locked
    } else {
        egui::viewport::CursorGrab::Confined
    }
}

/// A wheel's turn in notches. A trackpad reports points, about fifty to a notch.
fn notches(unit: egui::MouseWheelUnit, delta: egui::Vec2) -> egui::Vec2 {
    match unit {
        egui::MouseWheelUnit::Point => delta / 50.0,
        egui::MouseWheelUnit::Line | egui::MouseWheelUnit::Page => delta,
    }
}

const fn button_control(button: egui::PointerButton) -> &'static str {
    match button {
        egui::PointerButton::Primary => "mouse/left",
        egui::PointerButton::Secondary => "mouse/right",
        egui::PointerButton::Middle => "mouse/middle",
        egui::PointerButton::Extra1 => "mouse/extra1",
        egui::PointerButton::Extra2 => "mouse/extra2",
    }
}

/// The engine's name for a key, by its place on the keyboard, as the packaged game reads it. `None`
/// for a key the engine has no name for, which nothing can be bound to.
pub(crate) const fn key_control(key: egui::Key) -> Option<&'static str> {
    use egui::Key;
    Some(match key {
        Key::A => "keyboard/a",
        Key::B => "keyboard/b",
        Key::C => "keyboard/c",
        Key::D => "keyboard/d",
        Key::E => "keyboard/e",
        Key::F => "keyboard/f",
        Key::G => "keyboard/g",
        Key::H => "keyboard/h",
        Key::I => "keyboard/i",
        Key::J => "keyboard/j",
        Key::K => "keyboard/k",
        Key::L => "keyboard/l",
        Key::M => "keyboard/m",
        Key::N => "keyboard/n",
        Key::O => "keyboard/o",
        Key::P => "keyboard/p",
        Key::Q => "keyboard/q",
        Key::R => "keyboard/r",
        Key::S => "keyboard/s",
        Key::T => "keyboard/t",
        Key::U => "keyboard/u",
        Key::V => "keyboard/v",
        Key::W => "keyboard/w",
        Key::X => "keyboard/x",
        Key::Y => "keyboard/y",
        Key::Z => "keyboard/z",
        Key::Num0 => "keyboard/0",
        Key::Num1 => "keyboard/1",
        Key::Num2 => "keyboard/2",
        Key::Num3 => "keyboard/3",
        Key::Num4 => "keyboard/4",
        Key::Num5 => "keyboard/5",
        Key::Num6 => "keyboard/6",
        Key::Num7 => "keyboard/7",
        Key::Num8 => "keyboard/8",
        Key::Num9 => "keyboard/9",
        Key::F1 => "keyboard/f1",
        Key::F2 => "keyboard/f2",
        Key::F3 => "keyboard/f3",
        Key::F4 => "keyboard/f4",
        Key::F5 => "keyboard/f5",
        Key::F6 => "keyboard/f6",
        Key::F7 => "keyboard/f7",
        Key::F8 => "keyboard/f8",
        Key::F9 => "keyboard/f9",
        Key::F10 => "keyboard/f10",
        Key::F11 => "keyboard/f11",
        Key::F12 => "keyboard/f12",
        Key::Space => "keyboard/space",
        Key::Enter => "keyboard/enter",
        Key::Tab => "keyboard/tab",
        Key::Backspace => "keyboard/backspace",
        Key::ShiftLeft => "keyboard/leftShift",
        Key::ShiftRight => "keyboard/rightShift",
        Key::ControlLeft => "keyboard/leftControl",
        Key::ControlRight => "keyboard/rightControl",
        Key::AltLeft => "keyboard/leftAlt",
        Key::AltRight => "keyboard/rightAlt",
        Key::ArrowLeft => "keyboard/left",
        Key::ArrowRight => "keyboard/right",
        Key::ArrowUp => "keyboard/up",
        Key::ArrowDown => "keyboard/down",
        _ => return None,
    })
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::keys::{Keys, Pressed};
    use cy_editor_interface::keymap::{GLOBAL, Keymap};
    use egui::{Event, Key, Modifiers, PointerButton};

    const LET_GO: [u8; 5] = [0; 5];

    /// A window with a shortcut table, a text field that has the keyboard or not, and a game.
    struct Window {
        ctx: egui::Context,
        keys: Keys,
        keymap: Keymap,
        text: String,
        typing: bool,
        capture: GameCapture,
        output: egui::FullOutput,
    }

    impl Window {
        fn new() -> Self {
            let mut registry = cy_editor_commands::Registry::new();
            cy_editor_services::builtin::register(&mut registry).unwrap();
            let shell = cy_editor_interface::shell::Shell::new(&registry).unwrap();
            Self {
                ctx: egui::Context::default(),
                keys: Keys::new(),
                keymap: shell.keymap,
                text: String::new(),
                typing: false,
                capture: GameCapture::default(),
                output: egui::FullOutput::default(),
            }
        }

        fn playing() -> Self {
            let mut window = Self::new();
            window.frame(GameView::Clicked, Vec::new());
            assert!(window.capture.active());
            window
        }

        /// One frame of the real window's order: filter, shortcuts, panels, follow.
        fn frame(&mut self, view: GameView, events: Vec<Event>) -> Pressed {
            self.focused_frame(view, events, true)
        }

        fn focused_frame(&mut self, view: GameView, events: Vec<Event>, focused: bool) -> Pressed {
            let mut raw = egui::RawInput {
                screen_rect: Some(egui::Rect::from_min_size(
                    egui::Pos2::ZERO,
                    egui::vec2(800.0, 600.0),
                )),
                events,
                focused,
                ..Default::default()
            };
            self.capture.filter(&mut raw);
            let mut pressed = Pressed::Nothing;
            let ctx = self.ctx.clone();
            self.output = ctx.run_ui(raw, |ui| {
                pressed = self.keys.pump(ui.ctx(), &self.keymap, GLOBAL);
                let field = ui.text_edit_singleline(&mut self.text);
                if self.typing {
                    field.request_focus();
                }
                self.capture.view = view;
                self.capture.follow(ui.ctx(), false);
            });
            self.output.textures_delta.clear();
            pressed
        }

        fn batches(&mut self) -> Vec<Vec<u8>> {
            std::iter::from_fn(|| self.capture.take_batch()).collect()
        }

        fn grabs(&self) -> Vec<egui::viewport::CursorGrab> {
            self.output.viewport_output[&egui::ViewportId::ROOT]
                .commands
                .iter()
                .filter_map(|command| match command {
                    egui::ViewportCommand::CursorGrab(grab) => Some(*grab),
                    _ => None,
                })
                .collect()
        }
    }

    fn key(key: Key, pressed: bool, repeat: bool) -> Event {
        Event::Key {
            key,
            physical_key: Some(key),
            pressed,
            repeat,
            modifiers: Modifiers::NONE,
        }
    }

    fn typed(letter: Key, repeat: bool) -> Vec<Event> {
        vec![
            key(letter, true, repeat),
            Event::Text(letter.name().to_lowercase()),
        ]
    }

    fn button(button: PointerButton, pressed: bool) -> Event {
        Event::PointerButton {
            pos: egui::pos2(400.0, 300.0),
            button,
            pressed,
            modifiers: Modifiers::NONE,
        }
    }

    fn contains(batch: &[u8], control: &str) -> bool {
        batch
            .windows(control.len())
            .any(|window| window == control.as_bytes())
    }

    #[test]
    fn a_game_key_is_not_a_shortcut_and_a_shortcut_is_not_a_game_key() {
        // `W` is the viewport's move tool.
        let mut window = Window::new();
        let shortcut = window.frame(GameView::Playing, typed(Key::W, false));
        assert!(matches!(shortcut, Pressed::Command(_)), "{shortcut:?}");
        assert!(window.batches().is_empty());

        let mut window = Window::playing();
        let pressed = window.frame(GameView::Playing, typed(Key::W, false));
        assert_eq!(pressed, Pressed::Nothing);
        let batches = window.batches();
        assert_eq!(batches.len(), 1);
        assert!(contains(&batches[0], "keyboard/w"));
    }

    #[test]
    fn a_text_field_gets_no_letter_meant_for_the_game() {
        let mut window = Window::new();
        window.typing = true;
        window.frame(GameView::Playing, Vec::new());
        window.frame(GameView::Playing, typed(Key::D, false));
        assert_eq!(window.text, "d");
        assert!(window.batches().is_empty());

        window.frame(GameView::Clicked, Vec::new());
        window.frame(GameView::Playing, typed(Key::W, false));
        window.frame(GameView::Playing, vec![Event::Paste("pasted".into())]);
        assert_eq!(window.text, "d");
    }

    #[test]
    fn escape_gives_the_input_back_and_the_key_still_held_does_nothing_until_it_is_released() {
        let mut window = Window::playing();
        window.typing = true;
        window.frame(GameView::Playing, typed(Key::W, false));
        assert_eq!(window.batches().len(), 1);

        window.frame(GameView::Playing, vec![key(Key::Escape, true, false)]);
        assert!(!window.capture.active());
        assert_eq!(window.batches(), [LET_GO]);
        assert_eq!(window.grabs(), [egui::viewport::CursorGrab::None]);

        window.frame(GameView::Playing, typed(Key::W, true));
        window.frame(GameView::Playing, typed(Key::W, true));
        assert_eq!(window.text, "", "the held key types nothing");
        window.frame(GameView::Playing, vec![key(Key::W, false, false)]);
        window.frame(GameView::Playing, typed(Key::W, false));
        assert_eq!(window.text, "w", "a new press is the field's");
        assert!(window.batches().is_empty());
    }

    #[test]
    fn losing_the_window_or_the_game_lets_go_and_frees_the_cursor() {
        for (view, focused) in [(GameView::Playing, false), (GameView::Unavailable, true)] {
            let mut window = Window::playing();
            assert_eq!(window.grabs(), [grab()]);
            assert_eq!(
                window.output.platform_output.cursor_icon,
                egui::CursorIcon::None
            );
            window.frame(GameView::Playing, typed(Key::W, false));
            window.batches();

            window.focused_frame(view, Vec::new(), focused);
            assert!(!window.capture.active(), "{view:?} {focused}");
            assert_eq!(window.batches(), [LET_GO]);
            assert_eq!(window.grabs(), [egui::viewport::CursorGrab::None]);
            assert_ne!(
                window.output.platform_output.cursor_icon,
                egui::CursorIcon::None
            );
        }
    }

    #[test]
    fn a_dialogue_over_the_game_takes_the_input_back() {
        let mut window = Window::playing();
        window.capture.view = GameView::Playing;
        let ctx = window.ctx.clone();
        window.capture.follow(&ctx, true);
        assert!(!window.capture.active());
        assert_eq!(window.batches(), [LET_GO]);
    }

    #[test]
    fn the_mouse_is_the_games_and_its_release_is_not_the_panels() {
        let mut window = Window::playing();
        window.frame(
            GameView::Playing,
            vec![
                Event::MouseMoved(egui::vec2(4.0, -2.0)),
                button(PointerButton::Primary, true),
            ],
        );
        assert!(!window.ctx.input(|input| input.pointer.any_down()));
        let batches = window.batches();
        for control in ["mouse/moveX", "mouse/moveY", "mouse/left"] {
            assert!(contains(&batches[0], control), "{control}");
        }

        window.frame(GameView::Playing, vec![key(Key::Escape, true, false)]);
        window.frame(
            GameView::Playing,
            vec![button(PointerButton::Primary, false)],
        );
        assert!(!window.ctx.input(|input| input.pointer.any_released()));
        window.frame(
            GameView::Playing,
            vec![button(PointerButton::Primary, true)],
        );
        assert!(window.ctx.input(|input| input.pointer.any_pressed()));
    }

    #[test]
    fn a_free_cursor_stays_shown_and_the_game_is_told_where_it_is() {
        let mut window = Window::new();
        window.capture.cursor_free = true;
        window.capture.picture = Some(egui::Rect::from_min_size(
            egui::pos2(100.0, 100.0),
            egui::vec2(400.0, 200.0),
        ));
        window.frame(GameView::Clicked, Vec::new());
        assert!(window.capture.active());
        assert!(window.grabs().is_empty());
        assert_ne!(
            window.output.platform_output.cursor_icon,
            egui::CursorIcon::None
        );

        window.batches();
        window.frame(
            GameView::Playing,
            vec![Event::PointerMoved(egui::pos2(200.0, 200.0))],
        );
        let mut expected = cy_editor_viewport::GameInput::default();
        expected.begin();
        expected.pointed(0.25, 0.5);
        assert_eq!(window.batches(), [expected.take_batch().unwrap()]);

        // Beside the picture the press is the interface's, and the game lets go.
        let beside = Event::PointerButton {
            pos: egui::pos2(50.0, 50.0),
            button: PointerButton::Primary,
            pressed: true,
            modifiers: Modifiers::NONE,
        };
        window.frame(GameView::Playing, vec![beside]);
        assert!(window.ctx.input(|input| input.pointer.any_pressed()));
        assert!(!window.capture.active());
        assert_eq!(window.batches(), [LET_GO]);
    }

    #[test]
    fn a_held_cursor_has_no_place_on_the_picture() {
        let mut window = Window::playing();
        window.capture.picture = Some(egui::Rect::EVERYTHING);
        window.frame(
            GameView::Playing,
            vec![Event::PointerMoved(egui::pos2(200.0, 200.0))],
        );
        assert!(window.batches().is_empty());
    }

    #[test]
    fn a_press_on_the_game_view_counts_however_slow_the_release() {
        let button = |pressed, x| egui::Event::PointerButton {
            pos: egui::pos2(x, 50.0),
            button: egui::PointerButton::Primary,
            pressed,
            modifiers: egui::Modifiers::NONE,
        };
        let ctx = egui::Context::default();
        let frame = |time, events: Vec<egui::Event>| {
            let mut view = GameView::Unavailable;
            let raw = egui::RawInput {
                time: Some(time),
                events,
                screen_rect: Some(egui::Rect::from_min_size(
                    egui::Pos2::ZERO,
                    egui::vec2(200.0, 200.0),
                )),
                ..Default::default()
            };
            let mut output = ctx.run_ui(raw, |ui| {
                let game = egui::Rect::from_min_size(egui::Pos2::ZERO, egui::vec2(100.0, 100.0));
                view = GameView::of(&ui.interact(game, "game".into(), egui::Sense::click()));
            });
            output.textures_delta.clear();
            view
        };
        let at = |x| egui::Event::PointerMoved(egui::pos2(x, 50.0));
        assert_eq!(frame(0.0, vec![at(50.0)]), GameView::Playing);
        assert_eq!(frame(0.1, vec![button(true, 50.0)]), GameView::Clicked);
        // Once: Escape before the release must not be undone by it.
        assert_eq!(frame(0.2, vec![]), GameView::Playing);
        assert_eq!(frame(2.0, vec![button(false, 50.0)]), GameView::Playing);
        // Both in one frame, which is how a window that stalled sees them.
        let both = vec![button(true, 50.0), button(false, 50.0)];
        assert_eq!(frame(3.0, both), GameView::Clicked);
        // And beside the view.
        assert_eq!(
            frame(4.0, vec![at(150.0), button(true, 150.0)]),
            GameView::Playing
        );
    }

    #[test]
    fn every_key_the_engine_names_is_sent_by_that_name() {
        let source = std::fs::read_to_string(concat!(
            env!("CARGO_MANIFEST_DIR"),
            "/../../../src/servers/input/src/types.cpp"
        ))
        .unwrap();
        let table = source
            .split_once("constexpr NamedControl kKeys[] = {")
            .and_then(|(_, rest)| rest.split_once("};"))
            .expect("the engine's key table")
            .0;
        let engine: BTreeSet<String> = table
            .lines()
            .filter_map(|line| line.split('"').nth(1))
            .map(|name| format!("keyboard/{name}"))
            .collect();
        let mut sent: BTreeSet<String> = Key::ALL
            .iter()
            .filter_map(|key| key_control(*key))
            .map(str::to_owned)
            .collect();
        // Escape gives the input back, so it is the one the game never hears.
        assert!(sent.insert("keyboard/escape".into()));
        assert_eq!(sent, engine);
    }
}
