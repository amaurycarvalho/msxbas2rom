# Design

## Context

See `proposal.md` for motivation. The legacy compatibility bridge in
`src/cli/mcp/mcp_dispatcher.cpp` already accepts four protocol versions and
stores the negotiated version in connection-scoped `McpDispatcher` state. The
modern path remains stateless and validates per-request `_meta` against
`2026-07-28`.

## Goals / Non-Goals

**Goals:**

- Accept all released MCP protocol versions relevant to legacy clients,
  including `2025-11-25`.
- Follow MCP `initialize` version negotiation by returning a supported version
  result when the requested legacy version is unrecognized.
- Keep modern protocol behavior and legacy state isolation unchanged.

**Non-Goals:**

- Adding MCP 2025-11-25-only features such as tasks or elicitation.
- Accepting unreleased `draft` version identifiers.
- Echoing arbitrary unknown version strings as if the server implemented them.

## Decisions

- Add `2025-11-25` to the legacy allowlist and expose it as the preferred
  legacy negotiation version.
- When legacy `initialize` requests an unrecognized version, return a normal
  `initialize` result with `protocolVersion: "2025-11-25"` instead of `-32022`.
  Alternative considered: keep `-32022` for unknown versions, but that does not
  satisfy the MCP lifecycle version negotiation rule and can break future
  clients.
- Keep `2026-07-28` as the modern protocol revision and as a valid legacy
  `initialize` version, but do not use it as the fallback for legacy clients
  that may not understand the modern stateless contract.
- Preserve `-32022` for modern `_meta` requests and `-32601` for `initialize`
  after a connection has entered modern mode.

## Risks / Trade-offs

- A legacy client reporting an unrecognized future version receives
  `2025-11-25` and may disconnect → This follows the MCP negotiation contract
  and avoids falsely claiming support for features the server lacks.
- `2025-11-25` clients may rely on newer optional protocol features → The
  server advertises only tool capabilities and existing tools/list and
  tools/call behavior remains compatible with the legacy response shape.
