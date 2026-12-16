# Proposal

## Why

The unit suite still intermittently crashes in CI on Ubuntu 26.04 with heap corruption or `SIGSEGV` in `tests/unit/src/test_mutation_round6.cpp` (`SET TILE COLOR preserves operands and normalizes banks`), even after compiler/parser ownership cycles and process-startup hazards were removed. Because the entire suite runs in one long-lived process, any corrupted allocation, leaked graph, or allocator state from an earlier case can affect later cases and mask the true failing test. Reclaiming heap state at a process boundary makes every test case reproducible and bounds memory growth independently of how many cases run.

## What Changes

- Add an isolated unit-test runner that executes each doctest test case in a fresh child process and reports results from the parent, so the operating system reclaims all heap allocations, destructors, and allocator state when each case exits.
- Make the default unit-test entry points (`make test-unit`, coverage, sanitizer, and CI unit job) use process-per-test-case execution while preserving doctest filters, skipped counts, assertion totals, and nonzero failure reporting.
- Preserve the complete behavioral test inventory: no existing test case, assertion, or skip behavior may be removed; a crashing child must be reported as that case's failure without aborting the parent's reporting of other cases.
- Keep mutation testing on its existing in-process invocation path (or make isolation opt-out explicitly) so mutation instrumentation and per-mutant runtime remain compatible and practical.
- Document the isolation boundary and provide a focused regression test proving that allocations retained by one test case are not visible to or retained by the next case.

## Capabilities

### New Capabilities

- `unit-test-isolation`: Defines process isolation between unit test cases, deterministic child failure reporting, memory reclamation guarantees, and compatibility with filters, coverage, sanitizers, and mutation execution.

## Impact

Affected code is confined to the unit-test harness under `tests/unit/` (`test_main.cpp` and/or a new runner executable), the unit-test Makefile targets, and test-runner documentation/tests. No compiler, ROM builder, CLI, MCP, or production runtime behavior changes are intended. The change reduces cross-test contamination and memory growth in CI, but does not by itself claim to fix the underlying undefined behavior that triggers the intermittent compiler test crash; isolated child failures make that defect directly attributable and reproducible.
