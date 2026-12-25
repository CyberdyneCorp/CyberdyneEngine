# The yard's sounds — licence and provenance

Every clip is synthesised by `tools/content/make_yard_sounds.py` from fixed seeds. Nothing was recorded,
downloaded or derived from anything outside this repository, so they have the repository's own licence
([`LICENSE`](../../../../../LICENSE)) and `THIRD_PARTY.md` lists none of them.

```sh
python3 tools/content/make_yard_sounds.py samples/17-authored-world/playable/game/audio/clips
```

needs Python and nothing else, and writes the same bytes each time:

| file | what it is | bytes | sha256 |
|---|---|---:|---|
| `clips/step.wav` | a boot on dry dirt; `Walker.swift` plays it every `stride` metres | 15,404 | `d9cdb71ae7e22d0a37e2e27d217828f14a477ef7ce570fc8e5ae42457cb58219` |
| `clips/button.wav` | a crate against a steel plate; `GateButton.swift`, on each strike | 57,644 | `a4bf082f2392c213fc9a858b587ec9fc631305db1fe8af8010da1f247b83a35c` |
| `clips/gate.wav` | a chain hoist, a loop; `GateButton.swift`, while the gate moves | 48,044 | `8abab3f38e2075da3c028af4aec75e1671ec8bfe34018c683e031f16ab79b234` |
| `clips/wind.wav` | wind, a four-second loop; the world's `wind` source | 384,044 | `daef5b0fb9707ed0bbce946c896f71aff4cb7686a32f6c3cdc4aa751fadb16cc` |
