# Tasks

## 1. Legacy protocol compatibility layer

- [ ] 1.1 Add connection-scoped protocol mode detection and legacy `initialize` negotiation to the MCP compatibility layer, supporting `2024-11-05`, `2025-03-26`, `2025-06-18`, and `2026-07-28` and rejecting other versions with `-32022` listing supported versions; verify with new protocol unit tests.
- [ ] 1.2 Implement legacy request translation that synthesizes internal `_meta` with protocol version `2026-07-28` and captured client capabilities for `tools/list`, `tools/call`, `server/discover`, and optional `ping`, and omits `resultType`, `ttlMs`, and `cacheScope` from legacy responses; verify with unit tests covering tool calls and tool listing without per-request `_meta`.
- [ ] 1.3 Preserve modern-mode behavior: require per-request `_meta`, return `-32022` for unsupported modern versions, and return `-32601` naming `2026-07-28` for `initialize` after a modern metadata request; verify existing and new protocol tests pass.
- [ ] 1.4 Update `doc/misc/mcp-server.md` to document modern `_meta` mode, legacy `initialize` compatibility mode, supported legacy versions, and empty-directory `search_source` behavior; verify the documented connection examples match implemented behavior.

## 2. Regression tests and empty-directory search contract

- [ ] 2.1 Update `tests/unit/src/test_mcp_protocol.cpp` for legacy handshake success, `notifications/initialized` silence, version negotiation/rejection, translated tool calls, stripped legacy result fields, modern-mode rejection of `initialize`, and connection-isolated state; verify the MCP protocol tests pass with `make test-unit`.
- [ ] 2.2 Add a `search_source` test asserting an existing directory with no searchable text files returns `ok: true`, empty `matches`, and `scannedFiles: 0`; verify the MCP search tool tests pass with `make test-unit`.

## 3. Verification

- [ ] 3.1 Run `make test-unit` and `make test-architecture` and confirm all tests pass without new warnings or temporary workspace files.
- [ ] 3.2 Run `openspec validate add-legacy-mcp-initialize-compat --strict` and relevant lint checks (`make lint-all` or project-equivalent) and confirm they pass.

## Workflow follow-up

- Archive the change after implementation and review are complete.
- Confirm the archived `mcp-server` specification contains the legacy handshake, response-envelope, and empty-directory search requirements.
