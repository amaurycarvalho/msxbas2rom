# Proposal

## Why

Legacy MCP clients such as opencode start every connection with the standard `initialize`/`notifications/initialized` handshake and then send requests without the per-request `_meta` required by protocol revision `2026-07-28`. The server currently rejects `initialize` with JSON-RPC `-32601`, so these clients show a connection error and cannot use any of the 28 tools, even though direct stdio calls with `_meta` work. In addition, the contract for `search_source` on an existing directory with no searchable files is not explicit in the specification, leaving the retest's E5 outcome ambiguous.

## What Changes

- Accept the legacy `initialize` handshake on a stdio connection and activate a connection-scoped compatibility bridge, while keeping the modern `2026-07-28` stateless protocol unchanged.
- Negotiate legacy protocol versions against a supported allowlist (`2024-11-05`, `2025-03-26`, `2025-06-18`, and `2026-07-28`), returning a valid `initialize` result or a structured `-32022` error naming supported versions without terminating the server.
- Accept `notifications/initialized` without a response and translate legacy `tools/list`, `tools/call`, and other supported methods into the existing core protocol by supplying internal per-request `_meta` with the captured client capabilities.
- Emit legacy-compatible response envelopes in legacy mode by omitting `2026-07-28`-only result fields while preserving `content`, `structuredContent`, and structured recoverable errors without `isError`.
- Preserve modern behavior when the connection has used request metadata: `server/discover`, required `_meta` validation, `-32022`, `-32602` for missing metadata, and `-32601` for `initialize` after a modern request.
- Update the `mcp-server` specification, documentation, and unit tests for both protocol modes.
- Explicitly specify and test that `search_source` on an existing directory with no searchable text files returns a successful empty result (`ok: true`, empty `matches`, `scannedFiles: 0`), without changing runtime behavior.

## Capabilities

### New Capabilities
- None.

### Modified Capabilities
- `mcp-server`: support legacy `initialize` handshake clients through a connection-scoped compatibility bridge, clarify protocol metadata statefulness, and explicitly define empty-directory `search_source` results.

## Impact

- `src/cli/mcp/mcp_dispatcher.h`, `src/cli/mcp/mcp_dispatcher.cpp`, and a possible protocol-compatibility helper module under `src/cli/mcp/`
- `tests/unit/src/test_mcp_protocol.cpp`, `tests/unit/src/test_mcp_search.cpp`, and `tests/unit/src/test_mcp_tools.cpp`
- `openspec/specs/mcp-server/spec.md`, the change delta spec, and `doc/misc/mcp-server.md`
- No changes to tool names, schemas, workspace services, or compilation/emulator behavior.
