# Proposal

## Why

CI runs on Ubuntu 26.04 intermittently abort in
`tests/unit/src/test_mutation_round6.cpp:149` with `free(): invalid size` or
`munmap_chunk(): invalid pointer`, while local GCC 13 runs and sanitized runs
pass. Investigation found two concrete process-wide risks that make heap and
test behavior harder to reason about: compiler/parser collaborators form
`shared_ptr` ownership cycles (retaining roughly 2.8 GB during the unit suite),
and the POSIX process executor forks while a cancellation thread is active and
lets the child inherit doctest signal handlers before `exec`. The workspace
file-system adapter also uses a manual `realpath`/`std::free` pair.

## What Changes

- Break `CompilerContext` and `ParserContext` ownership cycles by storing
  helper back-references as `std::weak_ptr` and locking them per operation
  with safe null handling, without changing helper constructor call sites.
- Harden `SystemProcessExecutor` POSIX child startup: prepare `argv` before
  `fork`, reset inherited doctest signal dispositions to `SIG_DFL` immediately
  in the child, and avoid C++ allocations or non-async-signal-safe work before
  `execvp`.
- Replace the `realpath(..., nullptr)` plus `std::free` pair in
  `FileWorkspaceFileSystem::resolveSymlinks` with an RAII buffer.
- Add regression tests for context expiration, pre-cancelled child processes,
  and unchanged workspace canonicalization behavior.
- Explicitly avoid a centralized `ObjectManager` or process-wide ownership
  registry; ownership stays with `Compiler`/`Parser` and their contexts.

## Capabilities

### New Capabilities

- `process-execution`: Defines safe child process creation behavior for
  inherited signal handlers, post-fork allocation avoidance, and process
  cancellation/timeout reporting.

### Modified Capabilities

- `architecture`: Requires non-owning observer references for compiler/parser
  helper back-references and RAII ownership for workspace path buffers instead
  of manual `malloc`/`free`.

## Impact

Affected code is limited to compiler/parser helper ownership headers and
sources, `src/infrastructure/emulator/process_executor.cpp`,
`src/infrastructure/fs/file_workspace_file_system.cpp`, and related unit tests.
No compiler output, ROM layout, CLI behavior, MCP protocol, or public process
execution API changes are intended. This change does not claim to prove the
root cause of the intermittent CI heap abort; it removes concrete lifecycle,
fork, and manual-allocation hazards while preserving existing behavior.
