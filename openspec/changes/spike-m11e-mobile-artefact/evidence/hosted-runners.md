# Evidence: the M11.e mobile spike on hosted runners

All runs are `.github/workflows/mobile.yml` on branch `m11e/mobile-ci-spike`. None ran on this
project's own hardware, which is Linux with no Apple toolchain.

## iOS on `macos-26`

Run 48163836204, job `ios`. Xcode 26.6 (17F113), the newest Xcode on the image and the target of
the `/Applications/Xcode.app` symlink the iOS presets build with. iOS SDK 26.5, three parallel jobs.

| | Device `.ipa` (unsigned) | Simulator `.zip` |
|---|---|---|
| Artefact | `CyberdyneEmpty-0.5.0-ios-arm64-development-unsigned.ipa` | `CyberdyneEmpty-0.5.0-iossimulator-arm64-development.zip` |
| Archive | 133,262 bytes | 138,456 bytes |
| Bundle, unpacked | 485,067 bytes | 473,238 bytes |
| Executable | 483,776 bytes, arm64, `LC_BUILD_VERSION` iOS, minimum 17.0.0, SDK 26.5.0 | 471,920 bytes, arm64, iOS simulator, minimum 17.0.0, SDK 26.5.0 |
| `package-ios`, configure and build | 670.8 s | 804.4 s |

Most of each figure is configuration. In run 48131044897, the `cmake --preset` step took
11 min 6 s for the device and 8 min 7 s for the simulator. Most of that was the Xcode generator's
try-compile checks for SDL3, ICU, HarfBuzz and FreeType. Compiling and linking `cy_sample_empty_ios`
and the engine libraries it depends on took 31 s in each.
The two configures share nothing, because each preset has its own build tree.

**Toolchain acquisition took no time**: Xcode and the iOS simulator runtimes (26.2, 26.4 and 26.5) are
preinstalled on the image. **Configure** resolved every dependency the iOS preset enables (`sdl3`,
`zstd`, `blake3`, `monocypher`, `ufbx`, `xatlas`, `harfbuzz`, `freetype`, `msdfgen` and `icu`).
**Build and link** completed for the runtime, ECS, scene, jobs, determinism, diagnostics and the iOS
port. **The artefact** was uploaded as `ios-artefacts`, with both archives and their JSON reports.

### Simulator launch

`just package-ios-test` chose an iPhone Air on iOS 26.5, booted it headless in 99.9 s, then
installed and launched the unpacked archive:

```
iOS simulator PASS: com.cyberdyne.engine.empty ran 120 frames, 121 ticks, exit 0
trace_bytes=22194 (in <container>/Library/Application Support/00-empty.cytrace)
```

From launch to report took 205.9 s. The job took 33 minutes in total. Before it started, it waited
in the hosted macOS queue for about 2 h 20 min (run 48131044897) and about 2 min
(run 48163836204).

## The defect the first launch found

Run 48131044897 built and verified both archives. The launch then failed:

```
CY_IOS_EMPTY_ERROR operation=runtime startup code=Io message=the trace file could not be created
```

`IosPlatform` returned `Library/Application Support/` as the user data directory. The iOS sandbox
does not create that directory, so the first file the runtime opened there could not be created.
`Platform`'s contract says the three user directories are the only paths the engine may write to,
so they must exist when they are returned. `platform/ios/src/ios_platform.mm` now creates them.
Run 48163836204 is the same launch passing with a 22,194-byte trace. The sample prints
`trace_bytes`, and `report_problems` refuses a run that wrote no trace, so a run without a trace
cannot pass either.

The same run exposed a defect in the report parser. It split fields on spaces and read the trace
path as `.../Library/Application`. `test_a_trace_path_with_a_space_is_read_whole` fails on the
earlier parser and passes on the current one.

## Android on `ubuntu-24.04`

Run 48131044897, job `probe-android`. This was a one-off configure probe, and it was removed from
the workflow after it ran.

| Axis | Answer |
|---|---|
| Toolchain acquisition | No time: NDK 27.3, 29.0 and 30.0 are preinstalled (`ANDROID_NDK_LATEST_HOME`) |
| Configure | Every desktop-default dependency was fetched and configured for `arm64-v8a`, `android-26`: `sdl3;zstd;blake3;monocypher;vulkan_headers;volk;vma;slang;jolt;miniaudio;stb_vorbis;ufbx;xatlas;recast;harfbuzz;freetype;msdfgen;icu`. Then `cmake/modules.cmake:317` refused: *"CMAKE_SYSTEM_NAME is 'Android', which is not a supported platform"* (195 s) |
| Build and link | Not reached |
| Artefact | Not reached |

## Mutation proofs

`tools/ship/test_package_ios.py` was run with each check in `tools/ship/package_ios.py` removed in
turn:

```
RED   platform not compared: test_a_device_slice_is_refused_by_the_simulator_target, test_a_simulator_slice_is_a_simulator_executable_and_not_a_device_one
RED   architecture not compared: test_an_intel_slice_is_refused, test_every_slice_of_a_universal_file_is_judged
RED   deployment target not compared: test_a_deployment_target_below_the_minimum_is_refused
RED   every universal slice not read: test_every_slice_of_a_universal_file_is_judged
RED   package type not checked: test_a_bundle_that_is_not_an_application_is_refused
RED   unexpanded build setting accepted: test_an_unexpanded_bundle_identifier_is_refused
RED   missing executable accepted: test_an_executable_the_plist_names_but_the_bundle_lacks_is_refused
RED   ipa without Payload/: test_a_device_archive_is_an_ipa_with_the_bundle_under_payload, test_a_simulator_archive_is_not_accepted_as_a_device_ipa
RED   unsafe archive path accepted: test_an_archive_escaping_its_directory_is_refused
RED   file mode not kept: test_a_device_archive_is_an_ipa_with_the_bundle_under_payload
RED   timestamps leak into the archive: test_packaging_the_same_bundle_twice_gives_the_same_bytes
RED   frame count not checked: test_a_short_run_or_a_runtime_that_never_stepped_is_refused
RED   ticks not checked: test_a_run_that_wrote_no_trace_is_refused, test_a_short_run_or_a_runtime_that_never_stepped_is_refused
RED   trace not required: test_a_run_that_wrote_no_trace_is_refused
RED   an iPad accepted: test_the_newest_supported_iphone_is_chosen
RED   an iOS 16 runtime accepted: test_no_supported_iphone_is_an_error_naming_the_minimum
```
