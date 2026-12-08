# Tasks

- [x] Add the empty project as an iOS bundle that needs no Metal device and reports its run.
- [x] Add `just package-ios` and `just package-ios-test` over `tools/ship/package_ios.py`: build,
      archive, re-verify the archive, report, and launch on a simulator.
- [x] Test the verifier and the report parser on fabricated bundles under `just release-test`,
      and watch each check fail under a mutation.
- [x] Add `.github/workflows/mobile.yml` and run it on the branch before merge.
- [x] Assess Android against the four axes and record why it is not built here.
- [x] Record the spike's answer in the roadmap, the risk register, `implement-m11e-ship` and the
      requirements coverage notes.
