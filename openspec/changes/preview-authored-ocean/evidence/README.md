# Authored ocean in the native viewport

These frames come from the [pier fixture](../../../../samples/05b-editor-window/runtime/tests/ocean.cyworld)
on Apple M3 Pro, Metal, 640 × 360. The GPU test reads the final tone-mapped viewport at
three seconds with a fixed camera and temporal accumulation disabled.

| Disabled | Initial optics | Edited optics |
| --- | --- | --- |
| ![Dry seabed](disabled.png) | ![Initial water](clear.png) | ![Edited water](edited.png) |

Changing clarity from 1 to 0.5 and scattering scale from 1 to 4 changed 166,793 of
230,400 RGB pixels, with a peak channel difference of 27/255. The pier's centre
pixel remained unchanged. Writing the world and loading it into a fresh WorldView
reproduced every edited RGB pixel. Switching off or removing the Ocean reproduced
the disabled frame exactly.

## Reproduction

With a device-enabled development build, the capture prefix is optional.

```sh
cmake --build build/dev --target cy_test_smoke_editor_ocean
CY_EDITOR_OCEAN_CAPTURE=/tmp/ocean build/dev/cy_test_smoke_editor_ocean
```

The test also exercises a world containing only an Ocean, advancement of the clock,
and a change in sea level. A machine without the selected graphics device skips
the device check under CTest.

## Additional checks

- A separate Rust client used the editor's document, protocol and viewport transport
  with the native host. It saved and reloaded the document, resynchronised the world
  and captured IOSurfaces before and after the edit, after reload, while disabled and
  after re-enabling. The host applied three transactions in their arrival frames.
  The live clock and temporal history were active, so pixel equality is checked in
  the fixed-time test above.
- The game sample's frame 15 of the 640 × 360 shore fixture matched the parent
  branch byte for byte at 30 Hz with water detail enabled.
- A separate compatibility build with the cloud preview passed both device tests.
  Clear and overcast cloud-only captures matched their reference PNGs byte for byte.

These checks cover Metal. Vulkan execution, input through the graphical Inspector,
moving-camera stability and water-only timing remain unverified.
