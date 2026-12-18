# Proposal

## Why

Program-start synchronization has three remaining gaps:

1. `msx_debug_start` checks the global user setting `msxDebugProgramStart`
   without a global declaration or `::` prefix, so the wait branch never runs.
2. `readCartridgeInitAddress` only reads the ROM at file offset `0`; plain ROMs
   with a resource page before the kernel page carry the `AB` header at offset
   `0x4000`, so automatic detection fails and capture silently returns the boot
   screen with power-on timing.
3. `compile_program` does not expose the compiled entry address, and an
   unavailable entry reports no explicit warning.

## What Changes

- Fix Tcl global-setting access in `msx_debug_start` and normalize setting reads
  in the program-start callbacks; update canonical scripts and embedded assets
  in lockstep.
- Scan cartridge headers at 16 KiB page offsets (`0`, `0x4000`, ...), preferring
  a header carrying the `MSXB2R` signature, and use its INIT address for capture
  synchronization.
- Return a structured `program_start_unavailable` warning with a hint when
  `waitForProgramStart` is enabled but no entry address can be determined.
- Expose `artifact.entryAddress` from `compile_program`, derived from the
  compiled cartridge header INIT field, so clients can pass it directly as
  `programStartAddress`.
- Update docs, specification, unit tests, integration tests, and live openMSX
  smoke coverage.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `mcp-server`: compilation artifact metadata includes `entryAddress`; capture
  header detection covers page-aligned headers and unavailable program start
  returns a structured warning.

## Impact

Affected files: canonical Tcl scripts, embedded debug assets,
`src/infrastructure/emulator/openmsx_capture_runner.cpp`,
`src/cli/mcp/mcp_tool_handlers.cpp`,
`src/application/compilation/compilation_artifact_metadata.h`,
`src/application/compilation/compilation_use_case.cpp`, unit/integration/live
tests, documentation, and the `mcp-server` specification.
