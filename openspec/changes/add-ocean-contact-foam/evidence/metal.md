# Same-camera Metal contact foam

Exact source: `fb91664b2973db49556f70c37de64a2aec82ac32`, Apple M3 Pro / Metal.
The only toggled option is `--ocean-interactions`. Both runs use
`cy_sample_world --water-detail --water-shore-fixture --width 1280 --height 720
--seconds 4 --fps 30 --still-frame 36 --no-frame-files --frames DIR --still FILE.png`.
The longer time-lapse duration keeps the same scripted contact instant in daylight.

The real rendered stills differ on 103,984 pixels. Both takes had authoritative
digest `0x33083118FA480E5C` and zero RHI validation errors. The third image in
the close-up strip is a 4× difference diagnostic, not a rendered third view.
This verifies rendered scripted surface foam only, not actual boat/character
integration or airborne spray.
