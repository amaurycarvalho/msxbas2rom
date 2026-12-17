# Design

## Context

See `proposal.md` for the motivation. The branch push workflow currently calls `make test-unit`, which runs the complete doctest unit binary. The repository default branch is `master`, and the branch workflow checkout is shallow. Unit tests build with `-MMD -MP`, producing `tests/unit/obj/test_*.d` files that list every header each test translation unit depends on. The isolated doctest runner already forwards `--source-file` (`--sf`) comma-separated wildcard filters to case selection.

## Goals / Non-Goals

**Goals:**
- Select only unit test cases related to changed files on branch pushes.
- Keep the implementation small and fail-open: uncertain changes run the full suite.
- Preserve full validation on pull requests.

**Non-Goals:**
- Do not selectively compile test or production translation units; compilation stays complete.
- Do not change production source behavior or the unit test runner.

## Decisions

- **Map changed files to test files using generated `.d` files.** After building the unit tests, map a changed `tests/unit/src/test_*.cpp` to itself; map a changed `src/` header to every `test_*.d` listing it; map a changed `src/` `.cpp` to its same-stem header and use the same lookup. Generated dependency files are already maintained by the build and capture transitive header dependencies, avoiding a custom include parser.
- **Run doctest with `--source-file` wildcard filters.** The selector emits `--sf=*test_a.cpp,*test_b.cpp`; the custom isolated runner and doctest already support this filter. An empty filter runs the full suite.
- **Fallback to full suite on uncertainty.** Changes to the test runner (`test_main.cpp`), Makefile, scripts, workflows, non-source files, or any source file with no mapped test produce no filter and run the full suite.
- **Add a `test-ci` target in the root `Makefile`.** It builds `tests/unit` first so `.d` files exist, computes the selector output, and invokes `make -C tests/unit TEST_ARGS="..." run`. Add a `TEST_ARGS ?=` variable to `tests/unit/Makefile` and pass it to the test binary.
- **Keep selector logic in `scripts/select_unit_tests.py`.** A small Python script is easier to keep correct than nested shell parsing of dependency files.
- **Use `origin/master...HEAD` as the diff base.** Update the branch workflow checkout to `fetch-depth: 0` so the base ref and merge-base exist. Replace `make test-unit` with `make test-ci` only in the branch push job; pull-request jobs keep the full quality gate.

## Risks / Trade-offs

- **Hub headers over-select tests** (for example `test_support.h` and strategy factories) -> Acceptable: still narrower than the full suite and avoids false negatives.
- **Cross-cutting tests may not run on a push** when they do not depend on the changed header -> Mitigation: pull-request quality gate always runs the full suite, and unmapped source changes fall back to the full suite.
- **Shallow checkout breaks the diff** -> Mitigation: set `fetch-depth: 0` in the branch workflow checkout.
- **Compilation time is unchanged** -> Accepted non-goal; only execution time is reduced.
