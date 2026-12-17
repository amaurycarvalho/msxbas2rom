# Proposal

## Why

`capture_msx_memory` starts counting `delaySeconds` from machine power-on, so on
slow-booting machines such as `Sharp_HB-8000_1.2` short delays capture the BIOS
boot screen before the cartridge program starts. The tool still returns
`ok: true`, making a legitimate boot screen look like a frozen program.

## What Changes

- Detect the program entry address from the cartridge ROM header (`AB` header and
  INIT address at bytes 2-3) or an explicit `programStartAddress` override.
- Add `waitForProgramStart` (default `true` when an entry address is known):
  install an internal program-start breakpoint, and measure `delaySeconds` from
  the first execution of that entry instead of from power-on.
- Add a separate emulated `programStartTimeoutSeconds` (default 30) for waiting
  for program start; keep existing `timeoutSeconds` as the host wall-clock bound.
- If the program does not start before the emulated start timeout, return a
  recoverable `program_start_timeout` diagnostic containing emulated time,
  current PC, entry address, and guidance instead of a silent boot-screen
  capture.
- If no entry address can be determined and no override is supplied, preserve
  the legacy power-on delay behavior while reporting an explicit structured
  program-start status/warning.
- Keep explicit user breakpoints and their immediate capture trigger behavior
  unchanged.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `mcp-server`: `capture_msx_memory` synchronizes fallback capture with program
  start and reports explicit diagnostics when boot does not reach the program.

## Impact

Affected code: `src/application/mcp/debug_capture_types.h`,
`src/application/mcp/msx_debug_capture_service.cpp`,
`src/infrastructure/emulator/openmsx_capture_runner.cpp`,
`src/infrastructure/emulator/embedded_debug_assets.h`,
`src/cli/mcp/mcp_tool_handlers.cpp`, canonical Tcl scripts under
`.opencode/skills/msx-memory-debug-skill/scripts/` (kept in parity with the
embedded assets), MCP debug tests, `doc/misc/mcp-server.md`, and the
`mcp-server` specification.
