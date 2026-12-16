# Tasks

## 1. Isolated unit runner

- [x] 1.1 Replace the default doctest `main` with a runner entry point that supports POSIX fork-per-test-case execution, an explicit in-process mode, and parent-side doctest filter/query selection; verify `--list-test-cases` and filtered runs match the existing baseline.
- [x] 1.2 Implement parent/child result aggregation, child output forwarding/retention, signal/crash attribution, continuation after failure, and nonzero aggregate exit status; verify existing failing/crashing behavior is attributed to the correct case.
- [x] 1.3 Ensure child exits flush coverage/sanitizer runtimes and document the selected-case identity used to avoid duplicate-name ambiguity; verify all registered cases execute exactly once in isolated mode.

## 2. Regression tests and workflows

- [x] 2.1 Add isolation regression cases proving distinct child processes, fresh process-local/static state, and no heap retention between paired cases; verify the isolated suite passes with the new cases and preserves the existing test inventory.
- [x] 2.2 Wire isolated mode into `tests/unit/Makefile` and CI defaults, keep mutation testing on explicit in-process mode with its existing slow-suite exclusion, and verify `make test-coverage`, `make test-sanitize`, and the mutation runner argument path.
- [x] 2.3 Verify coverage aggregation still meets the 85% gcovr threshold with isolated children; if merging is insufficient, add per-child coverage output and merge handling without disabling instrumentation.

## 3. Documentation and quality gates

- [x] 3.1 Document unit-test isolation, its memory-reclamation guarantee, the in-process opt-out for mutation testing, and non-POSIX behavior in the unit-test documentation/help; verify documented commands match the Makefile targets.
- [x] 3.2 Run `make lint`, `make test-architecture`, `make test-unit`, `make test-coverage`, `make test-sanitize`, and `openspec validate isolate-unit-test-cases --strict`; verify all pass.
