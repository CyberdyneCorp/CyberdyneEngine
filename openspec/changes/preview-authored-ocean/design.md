## Context

The world sample uses a packed vertex stream, two image pairs and an encoded lighting convention. The editor shades into linear HDR and owns the final exposure.

## Decisions

Share the world water pipeline, material parameter preparation and vertex contract. Snapshot pre-water HDR and reversed depth through graph resources. Render rigid scene meshes with the mirrored clip plane and atmosphere from the frame. Use the same jittered projection and clock for displacement and reconstruction. Preserve the sky callback for independent cloud rendering.

## Scope and risks

The editor previews authored wind without advancing game weather or persistent foam. Reflection shading can simplify materials. Keep allocations lazy and check the no-actor path and fixed-time edits on device.
