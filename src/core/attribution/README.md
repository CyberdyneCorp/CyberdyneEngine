# `src/core/attribution/` — layer 0

`cy::core-attribution`: the licences of the third-party code and data in this program.

A shipped game owes the authors of what it links their notices, and has to be able to show them, in a
credits screen for example:

```cpp
#include <cy/core/attribution/notices.h>

for (const cy::attribution::Notice& notice : cy::attribution::notices()) {
    draw_credit(notice.name, notice.version, notice.licence, notice.text);
}
```

The table holds exactly what the program links. `cy_ships(<executable>)`
([`cmake/shipping.cmake`](../../../cmake/shipping.cmake)) reads the link closure once every target is
declared, and generates a source file with each dependency's licence text from the copy that was
fetched. A program that does not call it has no notices and `notices()` is empty.

Third-party data compiled into a target brings its own with `cy_carries_notice`: the interface font
does. A game built on `cy::ship` prints everything with `--licences`, and `just package` ships the
same text as `licences.txt`.

A game module cannot read the table through the C ABI; its host shows it.

**Tested by** `integration.shipping` (two programs of one tree, each with its own notices) and
`smoke.ship_games` (a packaged game against the symbols in its binary).

**Governed by**: `thirdparty-dependencies` (Attribution).
