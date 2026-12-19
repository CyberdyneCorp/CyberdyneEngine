# Proposal

## Why

M12's RTS slice orders 200 units across one map. The RTS game (`samples/13-rts-api`) missed its
16.7 ms frame budget at 1080p: the renderer's worst frame was 17.9 ms
(`fix-third-person-frame-spikes/evidence/frame-times.txt`), and no run put 200 units under the
player's orders. With 200 units the whole frame (the host's work plus the renderer's) measured a
mean of 20.6 to 25.3 ms, a p99 of 32.6 to 37.2 ms and a worst of 49.9 to 51.4 ms on the RTX 5060.

## What Changes

- Add a 200-unit strategy stress to the RTS (`--play --stress`, with the written hand
  `play/stress.input`), and record each frame's host and renderer costs (`--frame-log`).
- Add `smoke.rts_api_stress`, which fails when the whole frame's p99 or worst frame is over
  16.7 ms. It is red on the code before this change.
- Fix the causes the frame log found:
  - A GI `MaterialChanged` invalidation (the beacon going out or coming back) re-solved every
    distance-field brick in its region: 3 072 bricks, 31 to 57 ms in one frame. A material change
    moves no surface, so it now leaves the field alone.
  - The render graph's transient pool was reallocated, with the device idle, every time a frame's
    peak grew, even by 64 bytes: 14 times in a 1 000-frame run, 3 to 14 ms each. A pool that has
    to grow now grows by at least a quarter.
  - The play host waited for the device right after each submit, so CPU and GPU ran one after the
    other. The next host frame now runs while the device draws (`MapRenderer::settle`), up to the
    GI's update, which writes the device caches and so waits for the frame first
    (`RtsHost::set_device_fence`).
  - The in-process lockstep follower ran each tick after the issuer, on the same thread. It now
    runs beside the issuer as a job (`LockstepAdapter::run_follower_on`), with the same bits.
  - Crowd avoidance scored lattice candidates that could not win, and called `sincos` for every
    candidate. Both are now skipped or cached; the winner and the bits are the same.

After these fixes the mean whole frame is about 13 ms, but the p99 and the worst frame are still
over 16.7 ms on the RTX 5060, so `smoke.rts_api_stress` is still red there. The rest needs frames in
flight in the renderer, which `design.md` records as a gap.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `rendering-global-illumination`: a material change invalidates the illumination that depends on
  the material. It never invalidates the distance field.
- `rhi-and-render-graph`: transient pool growth is amortised.
- `simulation-and-determinism`: an in-process lockstep verification peer may run concurrently with
  the issuer and must agree with it bit for bit.

## Impact

Affected: `samples/13-rts-api` (host, game, tests, written hands), `src/rendering/gi`,
`src/rendering/graph`, `src/game_backend/lockstep`, `src/navigation` and `src/movement` (crowd).
The change adds no ABI entries, and the committed lockstep digests are unchanged
(`battle 310fcf0defc657b8`, `company a61e5414c179f54a`).
