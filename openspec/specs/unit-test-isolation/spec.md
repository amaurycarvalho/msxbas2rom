# unit-test-isolation Specification

## Purpose

Defines process isolation for unit test execution so heap allocations, allocator state, and process-wide residue from one test case are reclaimed before the next case starts.

## Requirements

### Requirement: Each unit test case runs in a fresh process on POSIX hosts
On POSIX unit-test runs, the unit-test runner SHALL execute every selected doctest test case in a separate child process from a pristine parent process, wait for that child to exit, and reclaim all child memory through normal operating-system process teardown before starting the next test case.

#### Scenario: Heap state does not cross test case boundaries
- **WHEN** one unit test case allocates memory and retains or leaks it until the child exits
- **THEN** the next test case SHALL run in a different child process
- **AND** the next case SHALL NOT observe the previous case's heap allocations, static mutations, or leaked objects
- **AND** memory retained by the completed case SHALL be released by the operating system

#### Scenario: Parent process stays free of test execution allocations
- **WHEN** the isolated runner executes the full unit suite
- **THEN** test bodies SHALL execute only in child processes
- **AND** parent resident memory SHALL NOT grow with the number or size of executed test cases

### Requirement: Child failures are attributed and reported without aborting remaining cases
When a test child exits with a nonzero status or terminates by signal, the runner SHALL report the failing test case's identity and outcome, continue running remaining selected cases, and finish with a nonzero exit status while retaining diagnostic output for the failed case.

#### Scenario: Test case crashes with a signal
- **WHEN** a selected test case child terminates with `SIGSEGV` or another fatal signal
- **THEN** the runner SHALL identify the test case that crashed
- **AND** the runner SHALL continue executing the remaining selected test cases
- **AND** the runner SHALL exit with a nonzero status after reporting the failure

#### Scenario: Failing assertion does not hide other cases
- **WHEN** a selected test case child reports a failed assertion and exits unsuccessfully
- **THEN** the runner SHALL report that failure
- **AND** remaining selected test cases SHALL still execute
- **AND** aggregate pass, failure, crash, and skip results SHALL account for every selected case exactly once

### Requirement: Existing unit-test filters and execution modes remain compatible
The isolated runner SHALL preserve doctest filtering and special execution modes, including test-suite, test-case, source-file, exclude, slow-suite exclusion, list/query options, coverage runs, sanitizer runs, and mutation testing.

#### Scenario: Filtered run selects only matching cases
- **WHEN** the unit-test binary is invoked with doctest filters or exclusions
- **THEN** only matching test cases SHALL be spawned in child processes
- **AND** nonmatching cases SHALL NOT execute
- **AND** list/count query options SHALL return the same selection as before

#### Scenario: Coverage and sanitizer runs remain valid
- **WHEN** the unit suite runs with coverage instrumentation or ASan/UBSan
- **THEN** child process coverage SHALL aggregate into the same gcovr coverage report and threshold checks
- **AND** a sanitizer failure in a child SHALL fail the suite with its diagnostic output retained

#### Scenario: Mutation testing uses an explicit in-process mode
- **WHEN** the mutation runner executes the unit-test binary
- **THEN** it SHALL select the explicit in-process execution mode so mutation instrumentation and suite exclusion remain compatible
- **AND** mutation scoring behavior SHALL remain unchanged

### Requirement: Isolation behavior is verified automatically
The unit-test harness SHALL include automated regression coverage proving process separation, fresh process-wide state per case, complete test inventory, and crash/failure reporting.

#### Scenario: Isolation self-test observes fresh process state
- **WHEN** the isolation regression test executes its paired test cases
- **THEN** the paired cases SHALL observe distinct child process identities and fresh process-local state
- **AND** the runner SHALL report both cases without losing the existing test inventory
