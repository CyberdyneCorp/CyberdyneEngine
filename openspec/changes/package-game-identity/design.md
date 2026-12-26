# Design

## Where a project says it

The spec already has the manifest name "the project and its version", and the editor's template writes `name`
into it. The editor's Settings also had a `project.name`, which was saved nowhere. So the manifest is the one
place, and the setting is a view of it.

`project.json` has two shapes: the editor's, flat, and the one `tools/project/schema.py` validates, with a
`project` object. Both are read, and the editor writes into the one it finds.

## One name, several uses

| For `My Game!`, version 1.2.0 | |
|---|---|
| Window, menu entry | `My Game!` |
| Player's folder | `CyberdyneEngine/My Game!/` |
| Program, menu entry's file, icon's file | `my-game` |
| Archive | `My-Game!-1.2.0-linux-x86_64.tar.gz` |

The name is used whole where a person reads it, so it has to be a file name. It is held to what every desktop
allows and not only Linux, because the project may be opened on another one and a name is hard to change after
players have files under it. It is refused, not repaired: two names that repair to the same one would share a
folder.

## The folder comes from the signed manifest

The game asks for the user's directories after it has verified the manifest and not before, so nothing is
created for an installation that does not verify. The parser takes one folder's name and nothing that could
climb out.

## The icon

It is content: signed, unpacked and checked with the rest. The game decodes it with the PNG reader it already
has for textures, and the packager has `cy_world_cook --icon` read it with the same code first. The window takes
it on X11. On Wayland only some desktops let a program set its icon; the others find it by the menu entry, whose
name is the program's, which is also the name SDL gives the window.

A window that is refused its icon still opens, and the game prints the platform's reason. That answer is also what
the tests read: SDL's headless driver has no window icons, so its refusal shows the open window was given one.
`integration.play_host_without_vulkan` and `smoke.playable_world` both check it. Neither can see the pixels; those
were read back once from a real X11 window (`evidence/window.txt`).

The menu entry names the program without a path, and so does its icon. The archive does not know where it will
be unpacked; its `README.txt` has the two lines that install it for one user.

## Two readers of one rule

The packager is Python and the editor is Rust. `tools/ship/identity_cases.json` holds them together: every name
and version in it is taken by both or refused by both. The icon is decoded in both, by different readers, so a
strange PNG could pass the editor and stop at the packager.
