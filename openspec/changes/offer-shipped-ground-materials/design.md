# Design

## A reference, not a copy

A layer records `engine:ground/grass`. Copying the images into the project was the alternative: it adds
about 1.5 MB per ground to every project and leaves each copy behind when the engine's improves. The
scheme cannot be mistaken for a project path, and a world that uses none is untouched.

## One list, read twice

The editor is Rust and the runtime is C++, and neither may link the other. Both read `materials.txt`: a
row is a name, a linear colour, a repeat in metres, whether the texture keeps its direction, and a label.
Colours and repeats are the RTS map's, so ground authored here looks like the ground the game draws.

The colour is needed because the photographs are not: the grass photograph averages to tan. The game
moves each photograph to its layer's colour, and so do the viewport (a tint of colour over mean) and the
panel's previews.

## Where the content is

1. `CY_ENGINE_CONTENT_ROOT`, when it is set.
2. The nearest directory above the running program that has `content/terrain/textures/materials.txt`.
3. The editor: above its current directory. The runtime: the source tree it was built from.

A build in the repository finds the repository's copy by rule 2, and so does a program that has the
content beside it. The project's own directory is never searched for shipped content, so a project
outside the repository works. The repository has no recipe that packages the editor;
one has to include `content/terrain/textures/`.

## Missing files

The runtime draws a layer it has no image for in the tint it always used, never black. The editor checks
the same files itself and reports them in the panel's diagnostics, because the runtime has no message for
it. The two processes can therefore disagree when they are installed apart.

## Nothing is read on the interface thread

`cy_editor_services::ground_images` reads, decodes and checks the files on a thread of its own. The panel
asks by reference and is answered from memory. Until an image arrives its button shows a square of the
listed colour, a project image's layer keeps its tint, and nothing is called missing. The files are checked
again, on the same thread, after a command, a settled runtime request or the window regaining focus, which
are the events that re-check the project's other files. No frame checks them.

## Painting stays cheap

The runtime keeps a layer's textures by image and a stroke changes only the layer map.
`AuthoredFrame::terrain_texture_uploads()` counts what was sent, and a test holds it still over strokes.
The panel redraws the tiles that changed, and the whole picture only when a colour did.
