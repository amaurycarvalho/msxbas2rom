# Proposal

## Why

Branch pushes currently run the full unit test suite (`make test-unit`), duplicating the heavier validation done on pull requests and slowing CI feedback after each push. A targeted `test-ci` target can run only the doctest cases related to changed files on branch pushes, while pull requests keep the full quality gate.

## What Changes

- Add a `test-ci` Makefile target that uses `git diff --name-only origin/master...HEAD` to identify changed files, maps them to unit test files, and runs only those doctest cases.
- Map changed `tests/unit/src/test_*.cpp` files to themselves and changed `src/` headers or source files to the test files whose generated dependency files (`tests/unit/obj/test_*.d`) include the corresponding header; fall back to the full unit suite when any changed file cannot be mapped or affects the build, test runner, scripts, or CI workflows.
- Add a small selector script and allow `tests/unit/Makefile` to pass extra arguments to the unit test binary.
- Update the branch push CI job to use `make test-ci` and fetch full history so the base diff against `origin/master` is available; keep pull-request quality gates running the full suite.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `ci-cd`: Branch pushes run targeted unit tests for changed files instead of the full unit suite.

## Impact

- Affected files: `Makefile`, `tests/unit/Makefile`, `.github/workflows/ci.yml`, and a new selector script under `scripts/`.
- No production source behavior changes.
- Branch push CI checkout requires full git history (`fetch-depth: 0`).
- Pull-request validation continues to run the complete lint, coverage, kernel, integration, and sanitizer checks.
