# Tasks

## 1. Fix Tcl program-start scoping

- [x] 1.1 Fix `msx_debug_start` to read `msxDebugProgramStart` through `msx_debug_user_setting` (or explicit global access), audit the program-start callbacks for setting access, and update both canonical skill scripts and embedded debug assets in lockstep; verify with `make test-unit` including the canonical-asset parity test.
- [x] 1.2 Add a focused regression assertion in `tests/unit/src/test_debug_file_adapters.cpp` that rejects the unqualified `info exists msxDebugProgramStart` pattern and confirms the program-start wait branch is present; verify with `make test-unit`.

## 2. Live openMSX regression coverage

- [x] 2.1 Extend `tests/integration/cli/run_mcp_live_smoke.py` to verify short-delay capture waits for program start and reports `programStart.status = "started"`, and that an unreachable `programStartAddress` returns recoverable `program_start_timeout` with emulated time, PC, entry address, and hint; verify with `python3 -m py_compile` and `make -C tests/integration mcp-live-smoke` when openMSX/display are available.

## 3. Page-aligned header detection

- [x] 3.1 Scan cartridge ROM headers at 16 KiB page offsets in `readCartridgeInitAddress` and add unit coverage for a plain ROM header at `0x4000` with `INIT=0x4018`; verify with `make test-unit`.
- [x] 3.2 Update `doc/misc/mcp-server.md` for page-aligned header detection and verify the documented behavior matches the capture implementation.

## 4. Structured unavailable warning and compile entry address

- [x] 4.1 Return structured `program_start_unavailable` warning, `programStart.code`, and hint when waiting is enabled without an entry address; add MCP handler coverage and verify with `make test-unit`.
- [x] 4.2 Expose `artifact.entryAddress` from `compile_program` derived from the cartridge header INIT field, update docs and compilation/MCP tests, and verify with `make test-unit`.

## 5. Integration verification

- [x] 5.1 Run `make test-unit`, `make test-architecture`, `make test-integration`, `make -C tests/integration mcp-live-smoke` when openMSX/display are available, and `openspec validate fix-mcp-program-start-tcl-scope --strict`; verify all pass.

## Workflow follow-up

- Archive the change after review requirements are satisfied.
