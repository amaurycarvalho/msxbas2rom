# Proposal

## Why

AI agents that edit MSX-BASIC programs cannot currently use the compiler through
a stable, machine-readable interface: they must shell out to the CLI, inspect
text output, and read/write source files without structured feedback. An
embedded MCP server over stdio exposes compilation, diagnostics, symbols, line
editing, and safe source search directly to agents without increasing the
compiler surface or opening a network port.

## What Changes

- Add an embedded MCP server started by `msxbas2rom --mcp`, with an explicit
  workspace root selected by `--workspace <dir>` (default: current directory).
- Implement protocol revision `2026-07-28` over newline-delimited JSON-RPC on
  stdio: per-request `_meta`, `server/discover`, stateless request handling,
  explicit opaque compilation handles, required result metadata/caching fields,
  structured errors, and cancellation via `notifications/cancelled`.
- Expose tools:
  - `compile_program` with typed compilation options mirroring the valid CLI
    compilation parameters (deprecated options excluded), writing ROM/symbol
    artifacts inside the workspace and returning a `compilationId`.
  - `get_symbols` and `get_compilation_debug` reading an explicit
    `compilationId` snapshot, with staleness detection and pagination.
  - `get_line`, `set_line`, `get_lines`, `insert_line`, and `delete_line` for
    workspace text files, with physical line addressing, atomic writes, and
    optimistic revision checks.
  - `search_source` with a restricted safe regex dialect, bounded execution,
    deterministic ordering, and pagination.
- Add a workspace path policy shared with compilation: paths are workspace
  relative, resolved against the referencing file with fallback to the
  workspace root, canonicalized, and confined to the workspace.
- Enforce stdout integrity in MCP mode (JSON-RPC only; diagnostics on stderr),
  no network ports, serialization of mutations/compilation, cooperative
  cancellation, and structured recoverable/internal error envelopes.
- Extend structured compilation metadata (symbols, diagnostics, statistics)
  available from the application compilation workflow without CLI dependence.
- Vendor `nlohmann/json` as the isolated JSON dependency for the MCP transport.

## Capabilities

### New Capabilities

- `mcp-server`: Defines the embedded MCP server behavior: stdio transport and
  stdout integrity, protocol revision `2026-07-28` discovery/metadata/errors,
  stateless handles, tool schemas and results, workspace confinement, editing
  and search behavior, cancellation, and observability.

### Modified Capabilities

- `cli`: Add `--mcp` and `--workspace <dir>` options, including validation and
  informational help behavior when starting the MCP server instead of compiling
  a file.
- `testable-compilation-boundaries`: Require the application compilation
  workflow to expose structured symbols, diagnostics, statistics, and artifact
  metadata independently of CLI presentation so the compiler core is the single
  source of truth for MCP results.

## Impact

- CLI: `src/cli/` composition root, option parsing, MCP stdio transport,
  JSON-RPC framing/dispatch, and help text.
- Application/domain: workspace path policy and services, line editing/search,
  compilation snapshots/handles, structured compilation result, cancellation
  hooks, and safe regex search.
- Infrastructure: file-backed workspace adapter, atomic writes, JSON dependency
  integration, and stdio stream handling.
- Dependencies: vendored `nlohmann/json` single header; no network library.
- Tests: in-memory unit tests for protocol/tools/workspace, a marked stdio
  file-adapter test, and an integration test spawning `msxbas2rom --mcp`.
- Documentation/specs: MCP protocol/tool behavior, CLI flags, and compilation
  boundary contract.
