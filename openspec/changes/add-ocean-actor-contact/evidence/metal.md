# Actor contact fixture, matched Metal frames

On Apple M3 Pro with the world sample at 1280 × 720, render the same fixture
with and without `--ocean-contact-actors`. Command settings:
`--water-detail --water-shore-fixture --width 1280 --height 720 --seconds 4
--fps 30 --still-frame 36 --no-frame-files --frames DIR --still FILE.png`.

The stills differ on 12,926 pixels; both takes have authoritative digest
`0x33083118FA480E5C` and zero RHI validation errors. This frame shows the
visible scripted craft and walker with the contact implementation enabled;
it is not a standalone airborne droplet proof or a player-controlled demo.

![Matched capture, actors disabled and enabled](ocean-actor-contact-metal.png)
