# Design

## Context

See `proposal.md` for motivation. The compiler and parser contexts own their
collaborators as `shared_ptr`, while those collaborators also hold
`shared_ptr` back to the context, creating ownership cycles that retain large
context graphs and `CpuWorkspaceContext::code` buffers. The POSIX process
executor forks while a cancellation thread is active and performs C++ vector
allocation in the child before `execvp`. `FileWorkspaceFileSystem` canonicalizes
symlinks with `realpath(..., nullptr)` followed by explicit `std::free`.

## Goals / Non-Goals

**Goals:**

- Eliminate compiler/parser `shared_ptr` ownership cycles with minimal call-site
  churn while keeping explicit, safe ownership.
- Prevent forked children from invoking inherited doctest signal handlers before
  `exec` and avoid post-fork C++ allocations.
- Remove manual `free` from workspace canonicalization without changing path
  semantics.
- Verify lifecycle release, fork cancellation behavior, and unchanged path
  canonicalization with focused tests.

**Non-Goals:**

- Introducing a global or injected `ObjectManager`/object registry.
- Changing compiler output, ROM layout, parser semantics, process API, or MCP
  behavior.
- Claiming a proven root-cause fix for the intermittent CI heap abort; this
  change addresses concrete lifecycle, fork, and allocation hazards found while
  investigating it.
- Replacing `fork`/`execvp` with `posix_spawn` on all platforms.

## Decisions

### 1. Use `weak_ptr` back-references with one local lock per helper operation

Helpers keep constructor signatures accepting `shared_ptr<Context>` for
compatibility, but store `std::weak_ptr<Context> contextRef`. Each helper method
that uses the context acquires a local `auto context = contextRef.lock();` and
returns safely if it is empty, leaving existing `context->...` code unchanged.
Ownership remains `Compiler -> CompilerContext -> helpers` and
`Parser -> ParserContext -> helpers`.

**Alternative considered:** non-owning raw `Context*` observer has the smallest
diff and zero lock overhead, but `weak_ptr` makes expiration explicit and
matches the user's preference for shared ownership primitives. A centralized
`ObjectManager` with `std::vector<std::shared_ptr<Object>>` was rejected because
it does not break cycles, adds generic type erasure and mutable central state,
and conflicts with explicit composition rules.

### 2. Harden POSIX child startup in the existing fork path

Before `fork`, build the null-terminated `std::vector<char*> argv` from
`request.argv`. Immediately in the child, install `SIG_DFL` for the signals
captured by doctest (`SIGABRT`, `SIGFPE`, `SIGILL`, `SIGINT`, `SIGSEGV`,
`SIGTERM`) and clear the inherited signal mask with `sigprocmask`. Only then
perform file-descriptor redirection, `chdir`, and `execvp`, using preallocated
pointers and POSIX calls without creating C++ containers or strings. Parent-side
process-group and timeout/cancellation behavior remains unchanged.

**Alternative considered:** `posix_spawn`/`posix_spawnp` avoids executing C++ in
the child, but working-directory actions require non-portable helpers and
would expand platform-specific scope. Resetting handlers and prebuilding argv
addresses the observed doctest false-fatal window with a small local change.

### 3. Use RAII storage for `realpath`

Replace `realpath(prefix.c_str(), nullptr)` and `std::free(resolved)` with
`realpath` writing into a `std::vector<char>` or fixed RAII buffer sized for
`PATH_MAX` (or the established 4096-byte path limit). The resolved buffer is
released automatically on all returns; canonical path normalization and symlink
behavior remain identical.

## Risks / Trade-offs

- **[Risk] `weak_ptr::lock()` adds atomic refcount overhead in hot compiler
  paths** -> Mitigation: lock once per helper method entry and measure/retain
  existing generated output tests.
- **[Risk] Helper behavior changes if context expires** -> Mitigation: return
  safe defaults/failures and test that normal context ownership keeps operations
  working; add weak-expiry regression tests.
- **[Risk] Child signal reset could affect deliberate inherited signal
  defaults** -> Mitigation: reset only to `SIG_DFL` and preserve parent
  process-group termination semantics.
- **[Risk] `PATH_MAX` portability** -> Mitigation: use the existing 4096-byte
  buffer convention or a platform guard.
- **[Risk] CI heap abort remains unexplained** -> Mitigation: document this
  change as hardening, keep existing sanitizer/unit/integration gates, and
  continue independent root-cause investigation if it recurs.
