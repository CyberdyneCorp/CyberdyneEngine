# integration.input_scale, full-tilt case: before and after

Linux, GCC 13, 24 hardware threads, otherwise idle. `before` is main at 4414b241, `after` is this
change; both binaries built from the same tree, run alternately, 20 runs each, the case alone
(`--test-case="*full tilt*"`). Figures are the printed median tick in microseconds (main's
measurement: one median over 300 ticks). Raw figures: `timings-raw.txt` (`main-*` is before,
`new*-*` after).

| profile | before min / p50 / max | after min / p50 / max | p50 change |
|---------|------------------------|-----------------------|------------|
| dev     | 107.8 / 114.5 / 121.2  | 93.0 / 98.8 / 109.7   | -14%       |
| release | 91.2 / 96.0 / 103.9    | 70.7 / 85.3 / 89.6    | -11%       |

Where the tick went (a temporarily instrumented dev build, counters over one run of the case): of the end-of-tick pass's 860 400
binding visits over the run, 737 280 were `Hold` and `Tap` bindings, of which 723 888 were
republished from `steady_flags` and half were idle and unactuated. After: 481 830 visits are
answered by `rests()` without evaluating, and the republished share falls to 364 698 — the held
buttons, whose level has to be published every tick.

The hosted Windows runner (MSVC, dev, fastest-round measurement) printed 251.3 us before this
change (CI job 157924015402) and 133.5 us after it, in separate jobs. Those two figures do not
measure the change: hosted machines differ, and the unchanged code has also measured 334.5 us
(job 157347552415) there. The Linux figures above, taken alternately on one machine, do.
