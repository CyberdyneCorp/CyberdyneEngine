# `tools/ship` — distributable game builds

Issue #87, the packaging half of M11.e's "Ship". The guide is
[`docs/guides/shipping.md`](../../docs/guides/shipping.md); this is the reference.

```
just package rts linux                       the RTS, release profile, a tarball in dist/packages/
just package all host --profile dev          every game this tree built, for this host
just package world linux --project <dir> --world <file>    an editor project's world
just release-games                           every game, release profile only, dist/releases/<v>/games
just package-test                            smoke.ship_games: each artefact launched from a clean dir
```

| Part | What it is |
|---|---|
| `include/cy/ship/signature.h` | Ed25519 (RFC 8032) from Monocypher; the key this build trusts; the published development key |
| `include/cy/ship/manifest.h` | `ship.manifest`: every file by size and BLAKE3, the content chunks, the content entries |
| `include/cy/ship/pack.h` | content cut into 4 MiB chunks, every file of the staged root listed, the manifest signed |
| `include/cy/ship/installation.h` | the startup check, and the content materialised into the user's cache |
| `include/cy/ship/settings.h` | the settings file in the user's configuration directory |
| `include/cy/ship/launch.h` | what a game's `main()` calls first: `cy::ship::start` |
| `src/main.cpp` | `cy_ship pack \| verify \| read \| keygen \| public-key \| trusted` |
| `identity.py`, `identity_cases.json` | the name, version and icon a project declares, why one is refused, and the menu entry; the cases the editor's tests are held to as well |
| `package.py` | stages a game for a target, runs `cy_ship pack`, archives it |
| `package_ios.py` | cross-compiles an iOS bundle, archives it as an `.ipa` or a zipped `.app`, re-verifies the archive, launches it on a simulator |
| `notices.py` | writes the licences a game carries, from its link closure (`cy_ships`, [`cmake/shipping.cmake`](../../cmake/shipping.cmake)) |
| `footprint.py` | refuses a linked game that holds an encoder, a model parser, an unwrapper, a navmesh generator or a shader compiler |
| `test_shipping.py` | `integration.shipping`: both refusing, and two games with their own notices |
| `test_ship_games.py` | `smoke.ship_games` |
| `test_packaged_world.py` | `smoke.packaged_world`: a world painted by a staged editor, packaged, and its plants compared with the editor's |
| `test_packaged_materials.py` | `smoke.packaged_materials`: a level's material graphs compiled by the cook, drawn by a game with no compiler, and compared with the viewport. `--light`, `smoke.packaged_light`: the same with GI, and of the abbey world. `--waters`, `smoke.packaged_waters`: the same with a wind, an ocean, a lake and a river |
| `test_gltf_textures.py` | `smoke.gltf_textures`: a textured glTF imported from the command line, packaged, and every map compared with the colours it should give |
| `test_gltf_editor.py` | `smoke.gltf_editor`: the same model placed by the editor's import command, in the viewport, in Play and in the game |
| `test_playable_world.py` | `smoke.playable_world`: a level packaged, installed under its project's name and played |
| `test_rts_game.py` | `smoke.rts_game`: the strategy game authored, packaged, played by a recorded hand and compared with Play; `smoke.rts_game_controls`: its selecting and camera |
| `test_rts_economy.py` | `smoke.rts_game_economy`: the same game, by a hand that gathers, builds and trains; the stock is counted at eleven moments |
| `test_rts_battle.py` | `smoke.rts_game_battle`: the same game, by a hand that storms the red base, razes it and walks on through where its keep stood |
| `authored_level.py` | what the four tests above share: authoring a level with the editor, keeping it current, packaging and playing it |
| `test_identity.py` | `integration.project_identity` |
| `test_package_ios.py` | the iOS verifier on fabricated bundles; `just release-test` runs it |
| `tests/test_ship.cpp` | `integration.ship_manifest` |

## An artefact

```
CyberdyneRTS-0.5.0-linux-x86_64/
  bin/cyberdyne-rts              the host, stripped (symbols in ...-symbols.tar.gz)
  lib/libCyGame_g0.so            the Swift game module; RUNPATH $ORIGIN
  lib/libswiftCore.so ...        a development module's Swift runtime (none in a release build)
  content/chunk-0000.cychunk     the cooked content stream, cut every 4 MiB
  ship.manifest                  every file above, signed by ship.manifest.sig
  README.txt CHANGELOG.md LICENSE THIRD_PARTY.md
  licences.txt                   the licences of what this game links, which --licences also prints
```

A packaged world is named by its project ([the guide](../../docs/guides/shipping.md#a-world-made-in-the-editor))
and also has `share/`: its menu entry and icon, laid out to be copied into `~/.local`. Its manifest has one more
line, `application`, the folder its player's files are kept in. A project with `"fast_cores": false` has a
second, `cores any`, which starts the game with `--any-core`.

Windows is the same tree with `bin/` holding the executable and its DLLs, zipped. macOS is
`CyberdyneRTS.app/Contents/{MacOS,Frameworks,Resources}` with the manifest and the chunks in
`Resources/` (codesign seals what is there and refuses loose files elsewhere), the main
executable listed as `sealed` (codesign rewrites it after the manifest is signed), and the bundle
ad-hoc signed and zipped with `ditto`.

## An iOS artefact

```
just package-ios device       CyberdyneEmpty-<v>-ios-arm64-development-unsigned.ipa   Payload/<App>.app
just package-ios simulator    CyberdyneEmpty-<v>-iossimulator-arm64-development.zip   <App>.app
just package-ios-test         the simulator archive installed, launched, its report checked
```

Both are written to `dist/ios/` with a `<artefact>.json` report beside each. The report records the
size, the SHA-256, the build time, the Xcode and SDK, and what the executable says about itself. The
packager verifies the archive after unpacking it again, not the build tree. `Info.plist` must
describe an application, and its bundle identifier and executable name must not be unexpanded build
settings. The named executable must be in the bundle. Every Mach-O slice must be arm64, target iOS
17 or newer, and carry an `LC_BUILD_VERSION` for the requested platform. A device binary and a
simulator binary have the same architecture and differ only in that load command, so this check is
the only thing that catches one placed in the other's archive. `--sample ship` packages
samples/11-ship's Metal scene the same way.
These archives carry no signed manifest and no cooked content: the empty project reads none. The
device archive is unsigned, because a hosted runner has no Apple identity. A distributor re-signs
it with their own. `.github/workflows/mobile.yml` produces both archives on a hosted macOS runner;
[`samples/00-empty/ios`](../../samples/00-empty/ios/README.md) is what they contain.

## The startup check

`cy::ship::start(argc, argv, spec, launch)` looks for `ship.manifest` beside the executable's
directory (`../ship.manifest`, or `../Resources/ship.manifest` in a bundle). None: the program is
running out of a build tree and nothing changes. Found:

1. the signature is verified against the key compiled into the build — and nothing else in the
   manifest is read until it holds;
2. every listed file is checked for presence, size and digest, and every file present but not
   listed is reported; any problem stops the game with exit 3, each file named;
3. the content entries are written out of the chunks into
   `<user cache>/content/<manifest digest>/`, re-verified on every later launch. Each file is written
   under a name of its own and moved into place whole, so copies started together do not collide;
4. the crash handler writes to `<user data>/crashes/`;
5. `<user config>/settings.cfg` is read, or written with its defaults, and becomes flags ahead of
   the player's own;
6. a game started with no arguments gets its defaults (`--play`).

The user directories are the SDL3 platform's (`~/.local/share/CyberdyneEngine/<Game>/` on Linux,
`%APPDATA%\CyberdyneEngine\<Game>\` on Windows, `~/Library/Application Support/CyberdyneEngine/<Game>/`
on macOS), or `$CY_SHIP_USER_DIR/<Game>/` when that is set.

## Keys

| | |
|---|---|
| Default | the published development key (`trusted=development` on every launch); anyone can sign with it |
| A release key | `cy_ship keygen --out release.key` prints the public half; configure with `-D CY_SHIP_PUBLIC_KEY=<hex>` |
| Signing | `just package ... --key release.key`, or `CY_SHIP_SIGNING_KEY=<secret hex>` in the environment (CI secrets) |

A build configured with a release key refuses content the development key signed.
`-D CY_SHIP_REQUIRE_INSTALLATION=ON` makes a game refuse to start outside a verified installation.

## What it is not

Not anti-tamper or anti-cheat: the check runs inside the executable, and the executable's own
integrity is the platform code signature's (macOS codesign, Windows Authenticode). Not encryption.
Not notarized (an Apple Developer ID is needed; the guide has the steps). Not an AppImage.

## Why it is in tools/

The games it packages are tools-layer samples, and the check they start with lives beside the packer
that writes what it checks. It should move to `src/runtime/` when a game outside `samples/` ships,
with the user directories taken from the game's own `Platform` rather than a short-lived SDL3 one.
