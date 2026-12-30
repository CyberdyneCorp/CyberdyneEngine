# Shipping a game

How a game that plays in a window becomes an artefact you can hand to someone: one recipe per game
and desktop target, cooked content cut into chunks, a signed manifest the game checks before it
starts, the Swift runtime carried with it, its settings and crash reports in the player's own
directories, and continuous integration uploading all of it. Issue #87, the packaging half of M11.e.

**Governed by**: [`build-and-packaging`](../../openspec/specs/build-and-packaging/spec.md) —
"Manifest integrity and content protection" — and
[`build-system-and-platforms`](../../openspec/specs/build-system-and-platforms/spec.md) —
"Distribution artefacts". The reference for every part is
[`tools/ship/README.md`](../../tools/ship/README.md); the change is
[`add-shipping-packages`](../../openspec/changes/add-shipping-packages/proposal.md).

![The packaged RTS played from a clean directory, and its launch and refusal in a terminal](../design/images/ship-rts-packaged.png)

*The RTS artefact unpacked into an empty temporary directory and played there by
`samples/13-rts-api/play/skirmish.input`, frame 1200 at 1280x720. Below, the commands run on that
directory: the scripted battle from the artefact ends in the build tree's digest (`310fcf0defc657b8`),
then one byte of the second content chunk is overwritten and the game refuses to start, naming the
chunk. `$TMP` is the temporary directory. The played session is
[`docs/design/videos/ship-rts-packaged.mp4`](../design/videos/ship-rts-packaged.mp4).*

## Packaging

```
just package rts linux                 the RTS from the release profile, dist/packages/
just package fps host --profile dev    the first-person game from the tree you already built
just package all host                  every game this tree built: rts, fps, tps, ship and world
just package world linux --project <dir> --world worlds/<name>.cyworld    a world of your own (below)
just release-games                     every game, release profile only, dist/releases/<version>/games
just package-test                      smoke.ship_games: each artefact launched from a clean directory
```

`<game>` is `rts` (samples/13-rts-api), `fps` (samples/15-first-person), `tps`
(samples/14-third-person), `ship` (samples/11-ship's card), `world` (samples/17-authored-world, on
Linux) or `all`. `<target>` is `linux`,
`windows`, `macos` or `host`. **A target is packaged on its own operating system**: the binaries
come from the build tree that host made, and `just package rts macos` on Linux is refused by name
rather than writing Linux binaries into a `.app`.

What each target's artefact holds:

| Target | Artefact | Layout |
|---|---|---|
| Linux | `CyberdyneRTS-0.5.0-linux-x86_64.tar.gz` and `...-symbols.tar.gz` | `bin/` (stripped), `lib/` (the Swift module, `RUNPATH $ORIGIN`), `content/`, the manifest |
| Windows | `CyberdyneRTS-0.5.0-windows-x86_64.zip` | `bin/` with the executable and its DLLs, `content/`, the manifest |
| macOS | `CyberdyneRTS-0.5.0-macos-arm64.zip` | `CyberdyneRTS.app`, ad-hoc signed; the manifest and the chunks in `Contents/Resources/` |

Every artefact carries `README.txt` (how to run it, what it needs from the machine), `LICENSE`,
`THIRD_PARTY.md`, `licences.txt`, and a `CHANGELOG.md` written by `tools/release/release.py changelog` — the same
function `just release-changelog` runs — for the engine version in `CMakeLists.txt`.

### Licences

`licences.txt` holds the licence of each third-party library and font in that game, and of no other;
the game prints it with `--licences`. For a credits screen, a host reads
`cy::attribution::notices()` (`cy/core/attribution/notices.h`).

A game of your own gets both from one line in its `CMakeLists.txt`, after its target is declared:

```cmake
cy_ships(my_game)
```

It also makes the build refuse the game when it links what only tools need: the shader compiler, the
importers and texture encoders, the navmesh generator. The message names the route. A game that reads
cooked meshes and textures links `cy::import-content`; only a cook links `cy::import`.

### A world made in the editor

`just package world linux` packages the sample's world. With `--project` and `--world` it packages
yours: its sculpted ground, painted layers, objects, lights, sky, and the plants and grass painted on it.

```
just build-editor
just package world linux --profile dev --project ~/CyberdyneProjects/MyGame --world worlds/main.cyworld
```

1. The editor opens the world, without a window, and runs `world.ground.export`. It is the newest one
   under `build/editor`, or the one `--editor <path>` names.
2. `cy_world_cook` evaluates the ground and the plants once, with the code the viewport uses, and stores
   the result: where every plant stands, not the strokes. It copies the images, meshes and materials the
   world uses.
3. The game reads that and draws it with the viewport's own code. Placing is never run again, so the
   game's plants are the editor's, bit for bit.

4. If a node has a `ScriptBehaviour`, the project's `game/*.swift` is compiled in release with the Swift
   runtime inside it, and ships as `lib/libCyGame_g0.so`. No source and no compiler go with it. The
   packager then starts the world once, so a node naming a class the module lacks, or an export out of its
   range, is refused here, by name.

**The packaged game runs your world.** Behaviours tick at 60 Hz with their authored exports, bodies and
the ground are solid, as are the trunks of painted trees, and a behaviour can make a character, read input and drive the camera. It is the code
the editor's Play mode runs, so the two give the same result for the same input. A world in which no
behaviour drives the camera is flown through: WASD, Q and E, the mouse, Shift to hurry.

Its sounds are the ones Play mode plays, too: the project's mixer, its audio sources, and what its
behaviours play. The package carries the cues and clips those can name, and the packager refuses one a game
cannot play, by name.

To try it with the example level, in which you push a crate against a plate to open a gate:

```
just package world linux --profile dev --project samples/17-authored-world/playable --world worlds/yard.cyworld
```

![The packaged example level being played](../design/images/packaged-playable-world.png)

**Animated characters and effects are packaged.** The rigs you baked are carried, and the effects your objects
name are compiled. Bake a rig again after you edit its graph.

**The game is called what its project is.** `project.json` declares the name, the version and the icon, and the
editor's Settings edit them there (`project.name`, `project.version`, `project.icon`):

```json
{ "name": "My Game", "version": "1.2.0", "icon": "icon.png", "engine": "CyberEngine", "worlds": "worlds" }
```

| | For this project | With nothing declared |
|---|---|---|
| Archive | `My-Game-1.2.0-linux-x86_64.tar.gz` | `CyberdyneWorld-<engine version>-…` |
| Program | `bin/my-game` | `bin/cyberdyne-world` |
| Window's title and icon | `My Game` and the icon | `CyberdyneEngine World`, the desktop's own icon |
| Menu entry | `share/applications/my-game.desktop`, and the icon under `share/icons/` | the same, with no icon |
| Settings, saves and cache | `~/.local/share/CyberdyneEngine/My Game/` | `…/CyberdyneWorld/` |

The packager refuses, saying why, a name that cannot be a file name on Linux, Windows or macOS (`Half: Life`,
`CON`, one that starts with a dot, more than 64 bytes), a version that is not three numbers with an optional
suffix, and an icon that is not a square PNG of 64, 128, 256 or 512 pixels in the project. The archive's
`README.txt` has the two lines that put the game in a desktop's menu; where `~/.local/bin` is new, it shows after the next
login. On Wayland the window's icon comes from
that menu entry, except on a desktop that lets a program set its own. `--play` prints `world window title="…" icon=…`
once the window is open: the icon's size, or `none` and why the desktop refused it.

**The fast cores.** On a processor with fast and slow cores a packaged world keeps its main thread on the fast
ones ([Making a game playable](playing-a-game.md), "The main thread's cores"). `"fast_cores": false` in
`project.json` turns that off for the project: the manifest carries it as `cores any`. A player turns it off with
`fast_cores = off` in the settings file or with `--any-core`, and overrules the project with `--fast-cores`.

Renaming a game that people already have gives it a new folder: their settings stay in the old one.

**Material graphs are compiled when you package**, and the game carries the shaders and no compiler. A
release build has no compiler either, so packaging one runs the cook of a development build: have one with
`just build-engine --profile dev`, or packaging says so and writes nothing. It says the same when that build is
older than the release's shader sources. **Package your worlds again after any update that touches the engine's shader
sources**, a comment in one included: a package holds the shaders it was cooked with and a digest of the sources they came
from, and a game built from other sources refuses it by name, `its stored shaders were compiled from other shader sources
than this game's; package the world again`. A package that was shipped carries its own game and keeps working. The cook refuses, naming the object, a graph the viewport cannot draw
(cut-out or see-through) and a world with a missing file. It refuses, by its number, a navigation world whose
mesh was never baked, is stale, is missing or is damaged
([navigation](navigation.md#what-is-baked-and-what-walks-on-it)). At start the
game checks every file against the hash the cook recorded, and does not start if one is missing or
changed. [`samples/17-authored-world`](../../samples/17-authored-world/README.md) has the details.

![The packaged world beside the editor's viewport](../design/images/packaged-painted-foliage.png)

### Linux and the Vulkan loader

The artefact carries everything the game loads except the graphics stack: the executable links SDL3
statically and finds Vulkan at run time through `volk`, which opens the system loader
(`libvulkan.so.1`, package `libvulkan1`) and, through it, the GPU driver's ICD. Neither is carried,
and neither can be: the ICD belongs to the driver. `vulkaninfo --summary` says whether a machine
has both. Without them the game says so and plays headless.

The Swift module needs the Swift runtime. **A release-profile module carries it inside**: in the
Shipping configuration on Linux, `bindings/swift/tools/cy_swift_module.py --static-stdlib` links
`libswiftCore` and the rest into `libCyGame_g0.so` (issue #81's shipping static link), so nothing
else goes in `lib/`. A development module loads the toolchain's runtime dynamically; the packager
then copies those libraries beside it and points the module at them with `patchelf --set-rpath
'$ORIGIN'`, which is why packaging a development build needs `patchelf`. A static runtime is for
shipping only — two modules each carrying a runtime cannot share one process, and hot reload loads
a generation per edit.

No AppImage is produced: `appimagetool` is not part of this toolchain, and the tarball already runs
from wherever it is unpacked.

### Windows

The Windows legs of continuous integration install the pinned Swift (compnerd/gha-setup-swift — the
note above the `build` matrix in `.github/workflows/ci.yml`) and run the CyberdyneKit package's own
`swift test` there, but no Swift game module is built on Windows: a module is a shared library the
driver names `lib<target>.so`, and a DLL build with its loader search path is not ported
(`bindings/swift/tools/cy_swift_module.py --probe` declines). So on Windows only `samples/11-ship`'s
card is packaged. The recipe packages a Windows game the moment the tree has its Swift module.

### macOS, codesign and notarization

The bundle is signed **ad hoc** (`codesign --sign -`), which is enough to run on the machine that
built it and on any Mac where the user allows it from the context menu. The order matters, and it
is the reason the main executable is `sealed` in the manifest rather than hashed:

1. the Swift module in `Contents/Frameworks/` is signed first, so the bytes the manifest pins are
   the signed bytes;
2. `cy_ship pack` writes and signs the manifest in `Contents/Resources/`;
3. the bundle is signed last — which seals `Resources/`, manifest included, and rewrites the main
   executable's signature, so that one file's integrity is the bundle seal's to check, not ours;
4. `codesign --verify --deep --strict` must pass, and the bundle is zipped with `ditto`.

**Notarization needs credentials this project does not hold**: an Apple Developer ID Application
certificate and an App Store Connect API key. With them, the steps are:

```
codesign --force --options runtime --timestamp --sign "Developer ID Application: <team>" \
    CyberdyneRTS.app/Contents/Frameworks/libCyGame_g0.so
cy_ship pack ... (as package.py does)
codesign --force --options runtime --timestamp --sign "Developer ID Application: <team>" CyberdyneRTS.app
ditto -c -k --keepParent CyberdyneRTS.app CyberdyneRTS.zip
xcrun notarytool submit CyberdyneRTS.zip --key <AuthKey.p8> --key-id <id> --issuer <issuer> --wait
xcrun stapler staple CyberdyneRTS.app
```

Nothing here runs on the macOS leg yet beyond the ad-hoc path; the macOS artefacts are built in CI
and were not run on a Mac by the change that added them.

### iOS

`just package-ios [device|simulator]` packages the empty project as an iOS bundle. A device build
produces an unsigned `.ipa` with the bundle under `Payload/`. A simulator build produces a zipped
`.app`. `just package-ios-test` installs the simulator archive and launches it. These archives
carry no signed manifest and no content chunks, because the empty project reads no content. The
device archive is unsigned because a hosted runner has no Apple identity. A distributor re-signs it
with their own certificate and provisioning profile, for example with `codesign` and an
`.mobileprovision` copied into the bundle. `.github/workflows/mobile.yml` produces both archives;
[`tools/ship/README.md`](../../tools/ship/README.md#an-ios-artefact) says what each holds.

## The signed manifest

`ship.manifest` is one text file a person can read:

```
cyship 1
game rts
title CyberdyneEngine RTS
version 0.5.0
revision 28edcceb774a9829920764d53d063d23b69e8d79
target linux-x86_64
profile dev
signer 08f8183d38c8fc24
chunk-bytes 4194304
content-bytes 7208003
chunk 4194304 2a998fd5…  content/chunk-0000.cychunk
chunk 3013699 557550ab…  content/chunk-0001.cychunk
file 11228552 …          bin/cyberdyne-rts
file 5086552 …           lib/libCyGame_g0.so
...
entry 0 7207068 …        frontier.cypak
entry 7207068 935 …      module.toml
```

**The cooked content is one stream cut into chunks.** Every content file — the RTS's
`frontier.cypak`, the third-person hillside and its streamed wind, the first-person arena's
textures, the game module's manifest, samples/11-ship's whole `cy_build` installation — is
concatenated in name order and cut every 4 MiB; an `entry` names a file by its offset and size in
that stream and pins its own digest, and a `chunk` pins each slice. A modified chunk therefore
names a narrow slice of the content, and the chunk files are the unit a patch would replace.

**Every file of the artefact is listed** — chunks, binaries, libraries, documents — by size and
BLAKE3 digest, and the manifest is signed by `ship.manifest.sig`, an Ed25519 (RFC 8032) signature
over its exact bytes. The signature comes from Monocypher, an audited single-file library
(`deps/manifest.toml`); `tools/ship/src/signature.cpp` is the only translation unit that names it,
and `integration.ship_manifest` holds it to RFC 8032's own test vectors, so any Ed25519
implementation can check what it signs.

### Keys

A build trusts exactly one public key, compiled in:

| | |
|---|---|
| By default | **the development key**, whose seed is the BLAKE3 digest of a published sentence. Anyone can sign with it; it exists so a checkout packages and launches with no key handling. Every launch says `trusted=development`. |
| A release key | `cy_ship keygen --out release.key` writes a new secret (32 random bytes from the operating system) and prints its public half. Configure the build with `-D CY_SHIP_PUBLIC_KEY=<that hex>`; it then refuses content the development key signed. |
| Signing | `just package ... --key release.key`, or the secret's hex in `CY_SHIP_SIGNING_KEY` — how a CI secret reaches the packager without being written to disk. |

Keep the secret out of the repository and out of build logs; rotate it by configuring a new public
key, which makes every artefact signed by the old one refuse to start under the new build.

## What a packaged game does at startup

Every game's `main()` begins with `cy::ship::start` (`tools/ship/include/cy/ship/launch.h`). Out of
a build tree it finds no manifest beside the executable and changes nothing. From an installation:

1. **The signature, first and alone.** A manifest whose signature does not hold, or that a key this
   build does not trust signed, is not read for anything else.
2. **Every file.** Present, the size the manifest says, the digest it says — and every file present
   that the manifest does NOT list, so a library dropped beside the executable is refused rather
   than loaded. Every problem is collected and printed by name, and the game exits 3:

   ```
   ship: refusing to start: the installation at /opt/CyberdyneRTS-0.5.0-linux-x86_64 does not verify
   ship:   content/chunk-0001.cychunk was modified: its BLAKE3 digest is not the one the signed manifest records
   ship:   lib/libinjected.so is not listed: the signed manifest does not list it
   ```

3. **The content, materialised.** The games read cooked packages by path, so the entries are cut
   back out of the verified chunks into `<user cache>/content/<manifest digest>/` on the first
   launch; every later launch re-verifies those files by digest and rewrites only what does not
   match. A cached file is never trusted because it exists. Copies of the game started at the same moment
   fill one cache together: each writes a file under a name of its own and moves it into place whole, unless
   another copy already has. What a killed launch left half written is never read, and goes after an hour.
4. **Crash reports** go to `<user data>/crashes/` through the engine's crash handler
   (`cy/core/diagnostics/crash.h`), stamped with the game, version, target and revision. A lost
   graphics device leaves one too, `crash-*-graphics.txt`, naming the pass the card was in
   ([When the graphics device is lost](graphics-device-loss.md)).
5. **The settings file**, `<user config>/settings.cfg`, is read — or written with every default
   and a line saying what each does. Settings become the game's own flags ahead of the player's
   arguments, so a flag typed on the command line wins; a value the game cannot take is a warning,
   never a refusal.

   | Game | Settings |
   |---|---|
   | RTS | `vsync = on`, `width = 1920` (the height follows at 16:9), `validation = off`, `fast_cores = on` |
   | first- and third-person | `window = 1280x720`, `fullscreen = off`, `vsync = on`, `fast_cores = on` |
   | a world made in the editor | the same, and `render_scale = auto`, `sharpness = auto` ([upscaling](world-effects.md#upscaling)) |

6. **No arguments — a double-click — plays.** The RTS and the first- and third-person games start
   with `--play`; samples/11-ship's card opens its window.

The user directories, asked for once the manifest is verified, are the SDL3 platform's:
`~/.local/share/CyberdyneEngine/<Game>/` on Linux,
`%APPDATA%\CyberdyneEngine\<Game>\` on Windows, `~/Library/Application Support/CyberdyneEngine/<Game>/`
on macOS, each with `config/` and `cache/` under it — or `$CY_SHIP_USER_DIR/<Game>/` when that is
set. `<Game>` is the manifest's `application` line when it has one, which a packaged world's project names. The
installation itself is never written to.

One line reports it all:

```
ship launch game=rts version=0.5.0 target=linux-x86_64 profile=dev files=15 chunks=2
    content_bytes=7208003 signer=08f8183d38c8fc24 trusted=development verify_ms=13.72
    materialise_ms=6.16 startup_ms=20.05 content=... settings=... crashes=...
```

A build configured with `-D CY_SHIP_REQUIRE_INSTALLATION=ON` refuses to start anywhere but a
verified installation.

## Shipping builds

The release profile is the default for `just package` because it is what ships: the Shipping
configuration, link-time optimisation, assertions off, no `CY_DEVELOPMENT`, no Slang compiler
(`CY_SHADER_SLANG` is off in Shipping, which `shader-system` requires), and the editor is a separate
Rust application no game links. `just release-games` refuses any other profile, and refuses an executable whose symbols show
the editor's backend (`cy::editor…`) or the Slang compiler (`slang::`) linked into it — the release
RTS and first-person game carry neither; every manifest's `profile` line says which profile an
artefact came from. Continuous integration packages the dev
profile, because it reuses the tree each leg already built rather than building a second one.

## Continuous integration

The `package` job runs `just package all host --profile dev` on linux-x86_64, macos-arm64 and
windows-x86_64 from the tree each leg's `build` job packed, and uploads `games-<label>` — the
artefacts, their SHA-256 sums and the Linux symbols — for fourteen days. `smoke.ship_games`, which
the `test` job runs, unpacks each artefact into a clean temporary directory and launches it there.

The `mobile` workflow packages the iOS empty project as an unsigned `.ipa` and a simulator `.app`
on a hosted macOS runner, launches the simulator archive, and uploads `ios-artefacts`.

## Measured

Linux x86_64, GCC 13, RTX 5060. Sizes are the compressed artefact and, in brackets, unpacked.
`startup_ms` runs from the start of `cy::ship::start` to the moment it hands the game its arguments —
the signature, every file hashed, the content materialised, the settings read; the first launch
writes the content cache, later launches re-verify it. Medians of five later launches.

| Game | Release artefact | Release startup, first / later | Development artefact | Development startup, first / later |
|---|---|---|---|---|
| RTS | 14.1 MB (26 MB) | 20.3 / 10.7 ms | 17.2 MB | 24.7 / 16.8 ms |
| third person | 15.5 MB (28 MB) | 18.1 / 11.7 ms | 18.8 MB | 22.5 / 17.0 ms |
| first person | 8.4 MB (21 MB) | 12.3 / 7.9 ms | 11.4 MB | 13.4 / 13.5 ms |
| samples/11-ship | 1.7 MB (3.9 MB) | 2.5 / 2.2 ms | 1.6 MB | 3.0 / 2.7 ms |

Content: the RTS 7.2 MB in 2 chunks, the third-person game 7.0 MB in 2, the first-person game
0.2 MB in 1, the card 6 KB in 1. The release artefacts hold six files and the content chunks — the
Swift runtime is inside the module — where a development artefact also carries ten Swift runtime
libraries. Most of the startup is hashing every file: 26 MB for the release RTS.

## Testing

| Suite | What it proves |
|---|---|
| `integration.ship_manifest` | RFC 8032 vectors; a signature holds only for its bytes and its key; the manifest round-trips and refuses a path outside the artefact, a repeated path and chunks that do not tile the stream; every file listed; entries read back across chunk boundaries; a tampered or short chunk, a missing file, an unlisted file, an edited manifest and an untrusted key each refused by name; a cached file re-verified by digest; copies launched at once all starting, over one cache and one settings file; a launch from a build tree unchanged; a packaged launch verifying, materialising and applying its settings; a tampered or planted installation not starting; a bad setting a warning; the player's folder taken from the manifest, and one that climbs out refused |
| `integration.project_identity` | the names, versions and icons a project may declare, by the cases the editor's tests read too; what the archive, the program and the menu entry are called |
| `smoke.ship_games` | `--require-shipping`'s symbol check refuses `cy_shaderc`, which links Slang; each game this tree built, packaged and unpacked into a clean temporary directory: its scripted run ends in the build tree's digests; played headless it writes its settings file and takes every flag the settings become; under `strace` it opens nothing in the checkout (the first-person game also draws twenty frames, the only time it reads its textures); the archive holds exactly what the manifest lists; a Swift game's packaged engine executable links no Swift library, and every Swift library its module needs is in the archive beside it (or the operating system's, on macOS); a flipped chunk byte, a deleted chunk and a planted library each refuse the launch by name; `--ship-crash` leaves a report naming SIGSEGV |

Both were watched going red under sixteen mutations — the signature not checked, any key accepted,
a digest or a size not compared, unlisted files not looked for, a missing file skipped, an entry
losing a byte at a chunk boundary, a path allowed to climb, a cached file trusted by its size, a
launch ignoring its verification, the settings after the player's arguments, a setting becoming a
flag the game does not take, the RTS loading its module and the first-person game its textures from
the build tree:
[`evidence/falsification.txt`](../../openspec/changes/add-shipping-packages/evidence/falsification.txt).

## Pitfalls

- **Packaging one target on another.** Refused: the binaries are the host's.
- **A development build without `patchelf`.** Its module loads the toolchain's Swift runtime, and
  the packager needs `patchelf` to point it at the copies; a release build needs neither.
- **Writing into the installation.** A game that saved anything beside its executable would fail
  its own next launch as an unlisted file. Everything a game writes goes to the user directories.
- **The development key in a release.** `trusted=development` on the launch line means anyone could
  have signed what the game loaded. Configure `CY_SHIP_PUBLIC_KEY` for a release.

## Release candidate evidence

Record the candidate commit and keep artefacts and logs together. Do not use a green simulator
run or an earlier hardware capture to sign off a new revision.

| Check | Evidence to keep | Limit |
| --- | --- | --- |
| Desktop package | On each supported desktop target, `just package-test --profile release` plus a manual launch of the delivered archive from a clean install outside the checkout. Record the artefact name and what was launched. | A build or headless smoke alone is not manual acceptance; note targets where a packaged game is unavailable. |
| Hosted iOS smoke | The `ios-artefacts` archive and simulator launch report from the same revision. | Empty project, not signed physical Metal. |
| Signed iPhone Metal | Run [the physical-device recipe](building.md#physical-device) on the candidate; retain its report, screenshot and device log. | The historical iPhone runs remain baselines. Do not publish signing credentials or raw device identifiers. |
| Encrypted package and save | Only on a candidate that contains the implementation: open encrypted content, write a save, restart, and read the save back; record the revision and target. | Pending until tested. Neither the empty app nor the Metal scene alone exercises this. |

## What is not built yet

- Notarization (credentials), an AppImage (`appimagetool`), and Windows games (no Swift on the
  Windows leg).
- Mach-O and PE/PDB symbol splitting: only the Linux artefact is stripped with its symbols archived.
- Encrypted content, and signature checks for content delivered after installation — downloadable
  content and patches carry their own manifests in `tools/build/` and are not signed yet.
- A run of the macOS and Windows artefacts by a person: CI builds them (`package`) and
  `smoke.ship_games` launches them headless on each leg that tests; the change that added them ran
  them by hand only on Linux.
