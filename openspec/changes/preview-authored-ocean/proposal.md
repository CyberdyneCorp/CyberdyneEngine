## Why

The Inspector persists Ocean edits and the world sample renders them. The native editor currently leaves the surface invisible.

## What Changes

- Render an enabled Ocean through CyberWater and the world water pipeline in AuthoredFrame.
- Give the forward frame an optional stage after sky and before transparency.
- Exercise the native viewport with live edits, persistence, depth and disabling.

## Capabilities

### Modified Capabilities

- `editor-viewport-and-gizmos` gains authored Ocean rendering.

## Impact

The editor runtime links water. Existing worlds and game shader defaults retain their behavior.
