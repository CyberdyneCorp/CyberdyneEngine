# Tasks

## 1. The doctor
- [x] 1.1 Report a `toolchain` entry whose compiler is on PATH but fails `--version` as a line, not an
      exit of the doctor. Regression: `tools/ci/test_env_doctor.py`, the two "cannot report its
      version" cases.

## 2. The apt index
- [x] 2.1 Add `just ci-apt-update` and `tools/ci/apt_sources.py`; route every workflow `apt-get
      update` and `ci-cross-install`'s through it. Regression: `tools/ci/test_recipes.py`, "apt
      update sets aside only third-party sources".
- [x] 2.2 Refuse a bare `apt-get update` in a workflow. Regression: `check_workflows.py --selftest`.
