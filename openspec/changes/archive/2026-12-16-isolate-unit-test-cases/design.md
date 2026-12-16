# Design

## Context

See `proposal.md` for motivation. The unit suite is built as one doctest binary whose default `main` runs all test cases in a single process. `tests/unit/Makefile` invokes that binary once for `make run`, coverage, and sanitizer runs; mutation testing invokes the same binary through `mull-runner`. The CI unit job still intermittently terminates in `Round6Graphics` with heap corruption or `SIGSEGV`, so cross-case allocator/memory residue can obscure which case originates a defect.

## Goals / Non-Goals

**Goals:**

- Isolate each doctest test case behind an operating-system process boundary on POSIX hosts so all memory and allocator state from a case is reclaimed deterministically before the next case starts.
- Keep the parent runner lightweight: it enumerates cases and orchestrates children but never executes test bodies or retains test allocations.
- Preserve doctest filters, query/list behavior, counts, coverage aggregation, sanitizer diagnostics, and mutation testing.
- Make crash/failure attribution explicit and continue running remaining cases after a child failure.

**Non-Goals:**

- Fixing the underlying compiler/parser undefined behavior that intermittently causes the CI crash.
- Changing test assertions, test data, production compiler behavior, or application architecture.
- Introducing a custom garbage collector or relying on `malloc_trim`/allocator-specific reclamation.
- Parallelizing test cases in this change; execution remains sequential and deterministic.

## Decisions

### 1. Fork one child process per test case in a custom POSIX test main

Replace doctest's `DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN` entry with a test runner entry point that initializes doctest, enumerates registered test cases, applies the requested filters once in the parent, and for each selected case:

1. Forks from the pristine parent.
2. In the child, runs only the selected test case through a doctest `Context` and exits normally so doctest, gcov, and sanitizer runtimes flush their outputs.
3. In the parent, waits for the child, records exit status/signal, forwards/retains diagnostic output on failure, and starts the next case only after the child is reaped.

Test bodies and all test heap allocations exist only in children. The parent starts from the pre-test process image and cannot observe or retain test-case allocations. A one-case child also prevents allocator metadata corruption from an earlier case from contaminating a later case.

**Alternatives considered:** calling `malloc_trim(0)` between cases is glibc-specific and only returns free heap pages; it cannot reclaim leaked objects or isolate corrupted allocator metadata. Running each case in a separately `exec`'d binary provides the same isolation but adds process image load cost per case; fork from the initialized parent is faster and keeps coverage flush behavior local. A custom doctest listener cannot guarantee reclamation because the process remains the same.

### 2. Preserve selection and reporting semantics at the runner boundary

The parent will honor existing CLI/doctest filters and query options before spawning children. For normal runs it will spawn only filtered, non-skipped test cases, using a stable test-case identity (source file, test name, and line/template identity) so duplicated names cannot select the wrong case. Child output will be captured or forwarded with clear case attribution; failures are printed with the test case identity, while successful runs provide a compact summary. The parent exits nonzero if any child fails, crashes, or reports an unexpected result.

**Alternatives considered:** parsing human-readable `--list-test-cases` output is fragile with duplicate names and colors; using doctest's filter/query API from the parent preserves the same selection semantics.

### 3. Keep an explicit in-process mode for mutation and non-POSIX hosts

Mutation testing relies on `mull-runner` observing test execution across the whole binary and has per-mutant timeouts; forking per case would add overhead and may interfere with mutation instrumentation/reporting. The runner will expose an explicit in-process mode, and the mutation target will pass it together with its existing slow-suite exclusion. Windows and other non-POSIX hosts retain the in-process path so the build remains portable; isolated execution is the default on POSIX, including Linux CI.

### 4. Preserve coverage and sanitizer workflows

Children exit through normal process teardown so libgcov/sanitizer runtimes flush their data. Coverage runs verify that merged gcovr totals and the 85% threshold remain valid; if per-child libgcov merging proves insufficient on a supported toolchain, the implementation will use a per-child coverage directory and merge step rather than disabling coverage. Sanitizer options remain as configured, and child sanitizer output is surfaced on failure.

## Risks / Trade-offs

- **[Risk] Fork-per-case increases wall-clock time** -> Mitigation: sequential fork avoids process image loading; measure the suite and keep enough parallelism/opt-out only if needed. Mutation testing uses in-process mode.
- **[Risk] Coverage counters from many children may not merge cleanly** -> Mitigation: validate `make test-coverage` on Linux CI; if needed, isolate `GCOV_PREFIX` per child and merge with `gcovr`/`gcov-tool` during the existing coverage target.
- **[Risk] Parent capture buffers can grow on verbose failing tests** -> Mitigation: stream/forward child output or cap capture with truncation markers; retain failure diagnostics until reported.
- **[Risk] Child selection by filters can be ambiguous for duplicate names** -> Mitigation: include source-file/line identity and add a runner self-test asserting every registered case runs exactly once.
- **[Risk] Fork is unsafe if the parent has active threads** -> Mitigation: the parent performs no test execution and creates no worker threads before forking; all test threads are confined to children.
- **[Risk] POSIX-only guarantee** -> Mitigation: document that Windows uses the in-process mode; Linux CI and supported POSIX hosts use isolated mode.
