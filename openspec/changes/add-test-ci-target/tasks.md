# Tasks

## 1. Changed-file selector

- [ ] 1.1 Implement `scripts/select_unit_tests.py` to read `git diff --name-only origin/master...HEAD`, map changed test files and `src/` headers/sources through `tests/unit/obj/test_*.d`, emit `--sf=*test_*.cpp` filters, and emit nothing when the full suite must run; verify by running the script on a branch with one changed test file and one changed source file and checking the emitted filters.
- [ ] 1.2 Add fallback handling for unmapped `src/` changes, `test_main.cpp`, build files, scripts, workflows, and non-source paths; verify each case emits no filter so the full suite runs.
- [ ] 1.3 Add script unit tests under `scripts/tests/` using temporary dependency data; verify with `python3 -m unittest discover -s scripts/tests`.

## 2. Makefile integration

- [ ] 2.1 Add `TEST_ARGS ?=` to `tests/unit/Makefile` and pass it to the unit binary; verify with `make -C tests/unit TEST_ARGS="--count" run` printing the filtered test count.
- [ ] 2.2 Add the `test-ci` target and `.PHONY` entry to the root `Makefile` to build `tests/unit`, run the selector, and invoke `tests/unit` with the selected `TEST_ARGS`; verify `make test-ci` runs a filtered subset when a test file changes and the full suite when an unmapped source file changes.

## 3. CI workflow

- [ ] 3.1 Update `.github/workflows/ci.yml` `branch-checks` to fetch full history (`fetch-depth: 0`) and replace `make test-unit` with `make test-ci`; verify the workflow YAML parses and pull-request jobs still run the full quality gate.

## 4. Integration verification

- [ ] 4.1 Run `make test-ci` on a feature branch and confirm only mapped doctest cases execute.
- [ ] 4.2 Run `make test-architecture` and `openspec validate add-test-ci-target --strict` and confirm both pass.

## Workflow follow-up

- Archive the change after review and pull-request integration.
