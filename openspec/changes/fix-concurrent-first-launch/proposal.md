# Copies of a packaged game started together all start

## Why

Starting a packaged game twice at the same moment, on its very first launch, sometimes left one copy refusing
to start: `cannot move …png.partial into place`, exit 3. It was 2 to 6 of 200 pairs.

Both copies unpack the content into one cache folder, and both wrote a file under the same temporary name,
`<file>.partial`, before renaming it. The first to finish renamed the file the second was still writing, so the
second had nothing left to rename. In between, the name could hold the bytes of both.

## What changes

- **Each copy writes under a temporary name of its own**, with `assets::fs::write_atomic`, which the artefact
  store and the editor's saves already use. Nothing is locked.
- **A whole file is never replaced.** The first copy to publish a file wins, and a slower one drops its own.
  Replacing it with the same bytes looked harmless, but Windows refuses to open a file while it is being
  replaced, so a copy that had finished unpacking could still fail to start: 2 of 60 on a hosted Windows runner.
- **On Windows**, where a file cannot be opened for the instant another copy is naming it, a launch tries again
  for up to a second.
- **What a killed launch leaves is deleted** by a launch that finds it more than an hour old. A younger one may
  belong to a copy still writing it.
- **The settings file had the same fault, unreported.** The first launch wrote the defaults in place, so a
  second copy could read half of them and warn about the rest; a changed setting went through one shared
  `.tmp`. Both are now published whole.

## Impact

- Spec: `build-and-packaging`.
- `tools/ship/src/installation.cpp` and `settings.cpp`, so all the packaged games.
- `src/core/assets`: `write_atomic` takes a `Durability`, and what it did until now is the default. The cache is
  written without waiting for the disk. With the wait, the tests took up to 49 s on a busy disk instead of half a
  second, and it protects nothing here: a file spoilt by a power cut fails its digest at the next launch and is written again.
