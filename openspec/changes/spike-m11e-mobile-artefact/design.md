# Design

## What the spike measures

The four axes in `implement-m11e-ship` design §1 are toolchain acquisition, configure, build and
link, and artefact. They are measured for one empty project on one mobile ABI. The empty project
is `samples/00-empty` with UIKit owning the loop. It needs no Metal device, so the answer does not
depend on the simulator's GPU. M11.d's spike found that hosted macOS runners report no Apple GPU
family. A project that needs a GPU would therefore measure the runner rather than the toolchain.

## Why the archive, not the build tree, is verified

A device binary and a simulator binary are both arm64 Mach-O files. They differ only in the
platform field of `LC_BUILD_VERSION`. A check of the build tree would pass a simulator executable
placed in an `.ipa`, or an archive whose bundle is not under `Payload/`. The packager therefore
unpacks the file it wrote, reads every slice's load commands in Python, and judges what a person
would download. Python means the same checks run on Linux under `just release-test`, against bundles
whose Mach-O headers are written byte by byte.

## Why a separate workflow

The job is slow: about 33 minutes, most of it two cold configures. A hosted macOS runner is the
scarcest leg this project uses; one run waited 2 h 20 min for one. `ci.yml` is also being
restructured in parallel. The workflow therefore runs on `main`, by hand, and on pull requests that
touch the paths it builds. That makes the exit criterion's *"produced by the continuous-integration
matrix"* true on every merge without charging every pull request.

## Android

Android is measured and not built. The NDK is preinstalled and every dependency resolves, so the
runner and the dependency set are not the obstacle. The obstacle is the platform layer:
`cmake/modules.cmake` refuses `Android`, there is no `platform/android/` to implement `Platform`
and `DisplayServer` over a native activity, and there is no Gradle or `aapt2` step to make an APK.
That is a port, and the roadmap already places it at M13 by decision. The probe confirms that
re-entry point; it does not move it.
