# Proposal

## Why

Agents using the embedded MCP server can compile and inspect MSX-BASIC programs,
but they cannot run a compiled ROM in openMSX to inspect runtime RAM, VRAM,
registers, or the screen. The repository already provides a deterministic
`msx-memory-debug` skill with openMSX capture scripts, but it is only usable
through shell/Tcl tooling, not through MCP tools. Exposing the same capability
over MCP lets an agent debug runtime behavior using only the MCP server.

## What Changes

- Add three MCP tools:
  - `capture_msx_memory`: runs a workspace ROM in openMSX through an isolated
    launcher, supports emulated-time fallback capture, declarative pre-boot
    breakpoints, timed keyboard/joystick input, optional VRAM and CPU-register
    capture, and screenshot capture; writes deterministic artifacts beside the
    ROM and returns an explicit `captureId`.
  - `read_msx_memory`: reads bounded slices of RAM (`0xC000..0xFFFF`), VRAM,
    VDP registers, or CPU registers from a capture, returning hex/ASCII and
    structured register names.
  - `get_msx_screenshot`: returns the captured PNG as an MCP `image/png`
    content block plus artifact metadata.
- Make breakpoint conditions declarative and safe (`pcInSlot`), without
  accepting arbitrary Tcl expressions or custom scripts.
- Confine ROM and artifact paths to the workspace; read openMSX executable,
  Flatpak, extra arguments, and custom settings only from trusted server
  startup configuration.
- Execute openMSX through an application port and infrastructure process
  adapter with process-tree termination, host timeout, cancellation, and
  guaranteed temporary settings cleanup.
- Extend MCP tool results to carry an additional `image` content block while
  preserving the existing text and `structuredContent` envelope.
- Reuse/share the skill's Tcl/Python capture assets from the binary instead of
  depending on repository files at runtime.
- Out of scope: arbitrary Tcl scripts, interactive `debug cont` workflows, and
  kernel source rebuilds.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `mcp-server`: Adds MSX memory-debug capture, memory/register inspection,
  screenshot image content, declarative breakpoint conditions, capture handles
  and staleness, openMSX process lifecycle/cancellation, and workspace-confined
  artifacts.

## Impact

- CLI/MCP: `src/cli/mcp/` tool handlers, dispatcher content serialization, and
  `src/cli/runner/runner.cpp` trusted launcher composition.
- Application: new debug-capture service, capture handle store, memory slicing
  and artifact metadata/cursor logic behind ports.
- Infrastructure: openMSX process adapter for Linux/macOS/Windows, embedded or
  generated Tcl/Python capture assets, and workspace binary artifact access.
- Tests: headless unit tests with fake capture runner, explicit file-adapter
  tests for process/scripts, and MCP stdio integration tests with a stub
  openMSX executable; live openMSX smoke coverage remains optional/environment
  gated.
- Docs/specs: MCP tool documentation and `mcp-server` specification delta.
