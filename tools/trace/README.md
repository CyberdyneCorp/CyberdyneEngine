# `tools/trace/`

Tools for the two artefacts `src/core/diagnostics/` writes. Layer 7; they depend on nothing in the
engine, because their whole purpose is to be usable where the engine is not.

| Tool | Reads | Recipe |
|---|---|---|
| `trace_inspect.py` | a `.cytrace` capture | `just diagnose-trace <file>` |
| `crash_inspect.py` | a crash report | `just diagnose-crash [file] [--symbols <archive>]` |
| `logs.py` | the log lines in either | `just diagnose-logs <file> [--level warning]` |
| `bundle.py` | either, and packs both with what goes with them | `just diagnose-bundle` |

`just diagnose-profile <sample>` runs a sample with its trace open and prints the capture's summary.

With no file named, `diagnose-crash` and `diagnose-bundle` take the newest report from where the
engine writes them: `CY_CRASH_DIR`, then `XDG_STATE_HOME` or `HOME` (`LOCALAPPDATA` on Windows).

**The bundle** is a zip of the engine's own artefacts, converted by nothing: build identity, CY_
options, logs, trace, crash report, and the reproduction artefact, replay and view state when there
is one. `MANIFEST.txt` lists every part with its size and SHA-256, or says why it is absent, and
`bundle.py --verify <zip>` checks it. A crash report alone fills the log and trace parts, because it
carries the tails of both whether or not the game had a trace open. Two files with one name are both
packed, the later one numbered in the order they were given: `x.log`, `x-2.log`.

The options are the one part a report does not carry. They come from this checkout's build tree of
the same configuration as the crashed build, every line marked `checkout.`, and the part is absent
when there is no such tree. They are the crashed build's options only if it was built the same way.
`test_bundle.py` covers it without a build, and
`diagnostics.crash` packs one from a real crash.

**Why Python, and why a second implementation.** `diagnostics-profiling-and-crash` requires that a
capture is "openable without the game runtime" and that its identifiers "resolve to names from the
capture's metadata". A reader that shares code with the writer proves neither. These parse
`src/core/diagnostics/include/cy/core/diagnostics/format.h` independently, as does the reader the
diagnostics tests use, so a format change that breaks one breaks all three loudly.

`trace_inspect.py` reads the chunk index at the file's tail and loads only the chunks it needs — the
"a long capture opens quickly" scenario — and falls back to a forward scan for a capture a crash
truncated before its index was written.

**Governed by**: `diagnostics-profiling-and-crash`, `developer-workflow-and-just`.
