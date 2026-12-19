# Shore foam on Apple M3 Pro · Metal

**Left — before** (`b81465301`) · **Right — after** (`47647f270`). Both builds include the same CI fixes. The detailed shader reuses the crest pattern for shore foam and varies the front with depth and wave height. The reflection filter is unchanged.

### World sample · frame 80 · before left, after right

![Moving daylight shore at frame 80, before on the left and after on the right](shore-80-before-left-after-right.png)

The foreground foam is less uniform. The change is subtle and the shore still has angular sections. Both takes used the same moving camera, 1920 × 1080, 30 fps, four seconds, −0.350 EV and seed `0x100D5EEDC0DE`. Both reported zero RHI errors and digest `0x73CA69AA2D710384`. All 120 PNG pairs in the separate legacy control were byte-identical.

### Native editor · edited pier · before left, after right

![Edited Ocean at the pier, before on the left and after on the right](editor-pier-before-left-after-right.png)

The bright band at the pillar narrows. Each edited view matched its reopened PNG exactly. The disabled preview matched across builds.

### Moving shore · GPU median / p95 in ms

| Execution order | Before | After |
| --- | ---: | ---: |
| Before then after | 3.6818 / 5.3467 | 3.6094 / 5.2042 |
| After then before | 3.7067 / 5.5857 | 3.6151 / 5.2080 |

Metal System Trace measured the union of active vertex and fragment intervals across four render encoders. Each trace retained 100 groups after discarding 22. The scope includes other scene draws and excludes compute and idle gaps. These two pairs cannot establish isolated water cost, total frame time or performance on other hardware.
