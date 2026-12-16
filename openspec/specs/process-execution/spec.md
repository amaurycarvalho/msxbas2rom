# process-execution Specification

## Purpose

Defines safe child-process creation and cancellation behavior for the POSIX process executor used by emulator-backed tools and tests.

## Requirements

### Requirement: POSIX child startup isolates inherited signal handlers
The system SHALL reset inherited host/test signal dispositions to their default action in a forked child before redirection, working-directory changes, or executable replacement, so cancellation or timeout signals delivered before `exec` terminate only the child without invoking host test handlers.

#### Scenario: Signal arrives before exec
- **WHEN** a parent process with installed test signal handlers launches a POSIX child and sends `SIGTERM` before the child calls `exec`
- **THEN** the child SHALL have default dispositions for inherited abort and termination signals
- **AND** the child SHALL terminate without emitting host test-runner crash diagnostics
- **AND** the parent SHALL continue normally

#### Scenario: Child launch avoids post-fork heap work
- **WHEN** the process executor prepares command arguments before `fork`
- **THEN** the child SHALL use the prebuilt argument storage and async-signal-safe POSIX operations until `exec`
- **AND** the child SHALL NOT create C++ containers or strings after `fork`

### Requirement: Process results preserve existing lifecycle behavior
The process executor SHALL preserve existing success, nonzero exit, missing executable, timeout, cancellation, log capture, and process-group termination semantics after child startup hardening.

#### Scenario: Existing process controls still work
- **WHEN** a process succeeds, fails, times out, or is cancelled
- **THEN** the executor SHALL report the same exit status, log text, timeout, and cancellation outcomes as before
- **AND** timed-out or cancelled process groups SHALL be terminated without leaving descendants running
