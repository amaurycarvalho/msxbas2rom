# Proposal

## Why

When a user asks a coding agent to configure openMSX for the msxbas2rom MCP server, the agent needs an authoritative, offline guide from the server itself rather than relying only on repository documentation or external knowledge. Exposure should work while the server is running, including before a valid openMSX configuration exists.

## What Changes

- Add an `openmsxSetup` section to the embedded `get_compiler_reference` catalog containing step-by-step guidance for detecting openMSX, creating `.mcp-openmsx.json`, validating schema and conflicts, launching with `--mcp-config`, verifying `server/discover`/`tools/list`, and environment-variable precedence.
- Expose the new section in the `get_compiler_reference` input schema, description, overview, and unknown-section hint.
- Point agents to `get_compiler_reference` section `openmsxSetup` from `server/discover.instructions` and from the `emulator_not_found` capture error hint.
- Clearly state in the guide that a running server cannot modify its startup configuration or restart itself; the agent must write the JSON file and restart/reconnect the MCP server.
- Update `doc/misc/mcp-server.md` and unit tests for the new section, pointer, and error hint.

## Capabilities

### New Capabilities
- None.

### Modified Capabilities
- `mcp-server`: embedded compiler reference sections and openMSX setup guidance, discovery instructions pointer, and capture `emulator_not_found` guidance.

## Impact

- `src/application/reference/compiler_reference_catalog.cpp`
- `src/cli/mcp/mcp_tool_handlers.cpp`
- `src/cli/mcp/mcp_dispatcher.cpp`
- `src/infrastructure/emulator/openmsx_capture_runner.cpp`
- `doc/misc/mcp-server.md`
- Unit tests for compiler reference, protocol/tools, and debug capture.
