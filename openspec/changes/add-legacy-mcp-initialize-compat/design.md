# Design

## Context

See `proposal.md` for motivation and the `mcp-server` delta spec for required behavior. `McpDispatcher::handleLine` currently validates required per-request `_meta` for every non-notification request and rejects `initialize` before metadata validation. `McpServer` owns one dispatcher per stdio connection and processes queued requests on a single worker thread, so connection-scoped protocol state can live on the dispatcher without additional locking or disk persistence. The 28 tools and their handlers depend only on explicit arguments and handles and do not need changes.

## Goals / Non-Goals

**Goals:**
- Accept legacy `initialize`/`notifications/initialized` clients without duplicating tool implementations.
- Keep modern `2026-07-28` discovery, metadata validation, and error contracts unchanged.
- Keep legacy state limited to protocol negotiation on a single connection.
- Make empty-directory `search_source` behavior an explicit, tested contract.

**Non-Goals:**
- Supporting legacy clients over a transport other than stdio.
- Changing tool names, schemas, handlers, workspace behavior, or compilation behavior.
- Stripping legacy-incompatible fields from modern responses.
- Changing `search_source` to reject empty directories.

## Decisions

- **Compatibility layer placement**: add a small protocol-compatibility helper owned by `McpDispatcher` (inside `src/cli/mcp/`, either as a dedicated module or private dispatcher helpers) that handles mode detection, `initialize`, metadata injection, and legacy response adaptation before/after the existing core dispatch. Alternative: create a second tool dispatcher/server, rejected because it would duplicate routing and drift from the 28 tools.
- **Mode detection**: keep a per-connection mode of undecided, legacy, or modern. An `initialize` request while undecided enters legacy mode; a non-initialize request carrying a `params._meta` object marks the connection modern. Requests without metadata while undecided remain on the modern validation path (`-32602`). Once modern, `initialize` keeps returning `-32601` naming `2026-07-28`.
- **Legacy version negotiation**: allow `2024-11-05`, `2025-03-26`, `2025-06-18`, and `2026-07-28` in `initialize`; echo the accepted version in `protocolVersion` and return `capabilities.tools`, `serverInfo`, and the existing instructions. Reject other versions with `-32022` and `data.supported` listing all supported versions. Alternative: accept only `2025-06-18`, rejected to keep common legacy clients working without another protocol change.
- **Internal metadata injection**: in legacy mode, copy the request and synthesize/overwrite `params._meta` with `protocolVersion: "2026-07-28"` (core protocol version, not the negotiated legacy version) and the `clientCapabilities` captured at `initialize` (or an object supplied on the request). This lets the core dispatcher stay stateless and unchanged.
- **Legacy response adaptation**: legacy-mode responses retain `content`, `structuredContent`, `isError`, `tools`, and error envelopes, and omit modern-only `resultType`, `ttlMs`, and `cacheScope`. Notifications such as `notifications/initialized` continue to produce no response.
- **Supported translated methods**: translate `tools/list`, `tools/call`, and `server/discover`; optionally answer `ping` with an empty result. Unknown methods remain `-32601`. Alternative: only translate tools methods, rejected because `server/discover` is already a supported server method and harmless to adapt.
- **Empty-directory search contract**: keep the current success result for an existing directory with no searchable text files and add explicit spec/documentation/test coverage instead of introducing an error. Alternative: return `file_not_found`/empty-directory error, rejected because valid recursive directory searches may legitimately yield zero files and the spec already treats directories as valid roots.

## Risks / Trade-offs

- [Existing tests expect legacy `initialize` to return `-32601`] -> Update protocol tests to assert handshake success in legacy mode and `-32601` only after a modern request on the same connection.
- [First-request `initialize` now succeeds for any client] -> Document the connection-mode rule; modern clients that use `_meta` are unaffected and discovery/version checks remain unchanged.
- [Legacy clients may reject unknown response fields] -> Strip modern-only fields in legacy responses while preserving structured content and error envelopes.
- [Legacy session state could leak across connections] -> Keep state inside the dispatcher instance owned by one stdio connection and never persist or expose it to tools.
- [Version allowlist may need extension for future legacy clients] -> Centralize the allowlist and supported-version error data so adding a version is a one-line change with test coverage.
