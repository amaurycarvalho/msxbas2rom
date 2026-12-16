# Tasks

## 1. Non-owning helper back-references

- [ ] 1.1 Change compiler helper context back-references from `shared_ptr` to `weak_ptr`, lock once per operation with safe expiration handling, and verify existing compiler/optimizer tests pass.
- [ ] 1.2 Change parser helper context back-references from `shared_ptr` to `weak_ptr`, lock once per operation with safe expiration handling, and verify parser tests pass.
- [ ] 1.3 Add lifecycle regression tests asserting `CompilerContext` and `ParserContext` expire after their owners are released, and verify the full unit suite's memory use drops without behavior changes.

## 2. POSIX process child hardening

- [ ] 2.1 Prebuild `argv` before `fork`, reset inherited test signal dispositions and signal mask immediately in the child, remove post-fork C++ allocations, and verify existing process executor timeout/cancellation/log/exit-code tests pass.
- [ ] 2.2 Add a pre-cancelled child regression test exercising `SIGTERM` before `exec` and verify the parent completes without host doctest diagnostics and the child is terminated.

## 3. Workspace canonicalization RAII

- [ ] 3.1 Replace `realpath(..., nullptr)` plus `std::free` with RAII path-buffer storage in the workspace file-system adapter and verify existing file-adapter canonicalization/symlink tests pass.

## 4. Quality gates

- [ ] 4.1 Run `make lint`, `make test-architecture`, `make -C tests/unit run`, `make -C tests/integration cli-characterization`, `make -C tests/integration mcp-integration`, and `openspec validate harden-memory-lifecycle-and-process-safety --strict`; verify all pass.

## Workflow follow-up

- Archive the change after the project's review requirements are satisfied.
- Verify the archived specs and active change list after archiving.
