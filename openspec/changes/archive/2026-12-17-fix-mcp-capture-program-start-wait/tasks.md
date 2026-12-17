# Tasks

## 1. Program-start options and entry resolution

- [x] 1.1 Extend capture options, metadata, and validation for `waitForProgramStart`, `programStartAddress`, and `programStartTimeoutSeconds`; resolve the entry from the override or the ROM `AB` header INIT word and add unit coverage for detected, overridden, unavailable, and invalid cases; verify with `make test-unit`.
- [x] 1.2 Parse the new options in `capture_msx_memory`, expose program-start status/entry metadata in successful results, and document the options and fallback behavior in `doc/misc/mcp-server.md`; verify with MCP debug unit tests via `make test-unit`.

## 2. Emulator synchronization and diagnostics

- [x] 2.1 Update the canonical Tcl scripts and embedded debug assets to install the internal program-start breakpoint, start `delaySeconds` after it fires, enforce `programStartTimeoutSeconds`, and preserve explicit breakpoint triggers; verify the canonical-asset parity test and generated-script assertions via `make test-unit`.
- [x] 2.2 Map program-start timeout metadata to the recoverable `program_start_timeout` error with emulated time, PC, entry address, and hint; add unit and MCP integration coverage for slow boot wait, timeout diagnostics, and explicit-breakpoint behavior; document the diagnostics in `doc/misc/mcp-server.md` and verify with `make test-unit`.

## 3. Integration verification

- [x] 3.1 Run `make test-unit`, `make test-architecture`, `make test-integration`, and `openspec validate fix-mcp-capture-program-start-wait --strict`; verify all pass.

## Workflow follow-up

- Archive the change after review requirements are satisfied.
