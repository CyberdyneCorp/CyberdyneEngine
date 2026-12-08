# samples/00-empty on iOS

The empty project as an iOS application bundle, and the artefact M11.e's risk spike produces on a
hosted runner. It links the runtime and the iOS port (`platform/ios/`) and nothing else. It needs
no Metal device: the view's layer is a `CAMetalLayer` because `IosDisplayServer` requires one, and
creating that layer does not create a device.

UIKit owns the loop, so a `CADisplayLink` calls `Runtime::tick()` where the desktop sample calls
`run_host_loop()`. After 120 frames the runtime shuts down, the application prints its report and
exits with status 0:

```
CY_IOS_EMPTY_READY display=ios-uikit platform=ios window=1 trace=<sandbox>/00-empty.cytrace
CY_IOS_EMPTY_DONE frames=120 ticks=<n> trace_bytes=<n> exit=0
```

A failure prints `CY_IOS_EMPTY_ERROR operation=<stage> code=<code> message=<text>` and exits with
status 1.

```bash
just package-ios device       # dist/ios/CyberdyneEmpty-<v>-ios-arm64-development-unsigned.ipa
just package-ios simulator    # dist/ios/CyberdyneEmpty-<v>-iossimulator-arm64-development.zip
just package-ios-test         # install the simulator archive, launch it, check the report
```

Each archive is unpacked again and verified: `Info.plist` must name an executable that is in the
bundle, and every Mach-O slice of that executable must be arm64 built for the requested platform.
The `.json` file next to each archive records its sizes, the build time and those facts.
[`tools/ship/package_ios.py`](../../../tools/ship/package_ios.py) is the reference, and
`.github/workflows/mobile.yml` runs all three recipes. The device archive is unsigned. To install
it, a distributor re-signs it with their own identity and provisioning profile.
