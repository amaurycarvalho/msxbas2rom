# Proposal

## Why

opencode 1.19.6 sends `initialize` with MCP protocol version `2025-11-25`, which
is a released MCP version but is missing from the legacy compatibility
allowlist. The server answers `-32022 Unsupported protocol version`, so the
client aborts the connection. In addition, legacy `initialize` currently
rejects unknown versions instead of following the MCP version negotiation rule
of responding with another supported version.

## What Changes

- Accept legacy `initialize` protocol version `2025-11-25` and echo it in the
  handshake result.
- For any other unrecognized legacy `initialize` version, return a valid
  initialization result negotiated to `2025-11-25` instead of JSON-RPC
  `-32022`, leaving the client to decide whether to disconnect.
- Keep modern `2026-07-28` per-request metadata behavior, `-32022` for
  unsupported modern versions, and `-32601` for `initialize` after modern mode
  unchanged.
- Update MCP server documentation, specification, and regression tests,
  including an openCode-compatible `initialize` with `2025-11-25`.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `mcp-server`: legacy version negotiation accepts `2025-11-25` and falls back
  to a supported legacy version for unrecognized `initialize` requests.

## Impact

Affected code: `src/cli/mcp/mcp_dispatcher.cpp`,
`src/cli/mcp/mcp_dispatcher.h`, MCP protocol tests, MCP server documentation,
and the `mcp-server` specification.
