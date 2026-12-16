# Design

## Context

See `proposal.md` for motivation and `specs/` for behavioral requirements. The
current codebase already separates the compilation workflow
(`src/application/compilation/`), CLI parsing/composition
(`src/cli/runner/runner.cpp`, `src/cli/options/`), source resolution
(`SourceResolver`), resource reading (`ResourceContentSource`), symbol export
(`SymbolExportContext`), and diagnostics (`Logger`). The project is C++11 with
no network dependency and enforces clean architecture boundaries through
`scripts/check_clean_architecture.py`.

Gaps relevant to the MCP server:

- `CompilationResult` exposes text output, `Logger`, and `RomArtifact`, but not
  symbols, structured statistics, or dependency revisions; `SymbolExportContext`
  is discarded when `Compiler` is destroyed.
- `INCLUDE` resolution and resource resolution use different path rules today.
- No JSON parser/serializer, stdio JSON-RPC transport, or cancellation token
  exists.
- `runner.cpp` prints headers/help to `stdout` before compilation, which must
  not happen in MCP mode.

## Goals / Non-Goals

**Goals:**

- Expose a stateless `2026-07-28` MCP server over stdio with strict schemas,
  deterministic tools, opaque expiring handles, structured results, and
  cooperative cancellation.
- Reuse the existing compilation core as the single source of truth for
  compilation results, symbols, diagnostics, and statistics.
- Confine all workspace reads/writes to a canonical root and share path
  resolution between MCP and compilation.
- Keep MCP/protocol details out of `domain` and `application`.

**Non-Goals:**

- Streamable HTTP, `Origin`/auth headers, `Mcp-Session-Id`, SSE, roots,
  sampling, logging notifications, or MRTR/`input_required`.
- Specialized TinySprite or MSX Tile Forge editors; only the binary-safe
  workspace foundation is prepared for them.
- Changing CLI output or compilation behavior outside workspace/MCP mode.

## Decisions

### 1. Layering and composition

- `src/cli/mcp/`: stdio transport adapter, JSON-RPC framing, protocol
  validation, `_meta` checks, tool registry, schema validation, result/error
  serialization, and server loop.
- `src/application/`: workspace services (path policy, line editing, safe regex
  search, file classification/revisions), compilation snapshot/handle model, and
  structured compilation result extensions. These depend only on ports/DTOs, not
  on JSON or filesystem APIs.
- `src/infrastructure/fs/`: canonical path/atomic-write/revision file adapter
  implementing application ports.
- `src/infrastructure/mcp/` or `src/third_party/`: vendored `nlohmann/json`
  single header and its MIT license notice; only outer layers include it.
- `src/cli/runner/runner.cpp` remains the sole composition root. Tests compose
  in-memory stream/workspace adapters directly; no global providers or
  process-wide state.

### 2. Protocol revision and validation order

- Framing: one JSON object per UTF-8 line on stdio, no embedded newlines.
- Validate in order: JSON parse (`-32700`), JSON-RPC request shape (`-32600`),
  `params` object (`-32602`), required `_meta` fields and types (`-32602`),
  protocol version (`-32022` with `data.supported`/`data.requested`), method
  dispatch (`-32601`), then tool name/schema (`-32602` for unknown tool).
- `initialize` is treated as an unknown method and returns `-32601` naming
  `2026-07-28`.
- Every result includes `resultType: "complete"` and
  `_meta.io.modelcontextprotocol/serverInfo`; `server/discover` and `tools/list`
  include `ttlMs: 0` and `cacheScope: "private"` (static local server, no shared
  cache).
- `tools/list` is generated from a sorted static registry with `title`,
  `description`, strict `inputSchema` (`additionalProperties: false`), and all
  four annotations (`readOnlyHint`, `destructiveHint`, `idempotentHint`,
  `openWorldHint`). No `outputSchema` is declared initially so success,
  recoverable-domain, and `isError` structured variants remain valid; input
  schemas are still strictly validated before execution.
- Tool result text blocks contain readable text plus serialized JSON for older
  clients; `structuredContent` is the canonical result.

### 3. Stateless handles and snapshots

- `compile_program` returns a random opaque `compilationId` (128-bit
  random/UUID-like identifier). Snapshots live in an in-memory store keyed by
  the handle with a documented TTL (one hour) and bounded count (eight); no
  handle is tied to a connection.
- A snapshot stores: success/failure, exit code, retry flag, artifact metadata,
  structured diagnostics, statistics, symbols when successful, and a map of
  dependency path -> content revision (primary source, `INCLUDE` files, and
  resource/companion files read during compilation).
- `get_symbols` and `get_compilation_debug` require `compilationId`, verify all
  recorded file revisions against the current workspace before returning, and
  return `compilation_stale` if anything changed or disappeared. Unknown/expired
  handles return a recoverable error with a hint to call `compile_program`.
- The handle store and retention rule are local to the stdio process; after a
  restart old handles fail recoverably, consistent with stateless retry. No
  implicit “active program” or “last compilation” exists.

### 4. Workspace path policy and editing

- `--workspace <dir>` defines a canonical root at startup (default: current
  directory). A shared `WorkspacePathResolver` resolves a relative path against
  the referencing file’s directory, then the workspace root, canonicalizes
  symlinks and `..`, and verifies containment using path-boundary checks.
- Compilation references (`INCLUDE`, `FILE`, `BLOAD`, and companion resources
  such as MTF `.SC4Super`) use the same resolver/recording decorators. CLI mode
  supplies its existing `inputPath`/working-directory fallbacks so existing CLI
  resolution behavior remains compatible.
- Revisions are opaque tokens derived from deterministic content hashing (and
  length), recomputed on read; writes are atomic via same-directory temporary
  file replacement while preserving line endings and, where supported, file
  permissions.
- Lines are 1-based physical lines split on `\n` with optional trailing `\r`;
  edits preserve the detected newline convention and final-newline state.
  Edits are rejected if they produce lines the existing 254-byte
  `splitSourceLines()` model would split.
- File classification distinguishes text source/resource files, binary resources,
  and generated artifacts (`.rom`, `.noi`, `.omds`, `.cdb`, `.symbol`, `.elf`).
  Generic line tools refuse binary/generated files with a recoverable error and
  a future-specialized-tool hint. TinySprite `.SPR` remains editable as text;
  binary MTF files are blocked for generic edits.
- `get_lines` and search cursors are opaque and bound to path/query and file
  revision; changed revisions invalidate cursors recoverably.

### 5. Structured compilation result

- Extend the application `CompilationResult` with structured fields while
  keeping existing text output for CLI compatibility:
  - diagnostics entries mapped from `Logger::LogEntry` (`severity`, `message`,
    `file`, `line`, `column`, `code`);
  - symbols captured from `SymbolExportContext` before `Compiler` destruction
    (`kind`, `name`, `address`, `segment`, `size`, `isCode`, `lineNumber`, type
    metadata);
  - statistics computed during compilation/building (compiled code size, RAM
    size/percent, ROM size/shares, resource count/sizes/packed rate, included
    font/AKM/TinySprite flags, MegaROM flag, resource map info);
  - artifact metadata and dependency revisions.
- Dependency revisions are captured through decorators around `SourceResolver`
  and `ResourceContentSource` in the composed compilation request, so every
  actual read (including includes and companion files) is recorded without
  changing compiler internals.
- `compile_program` maps its typed schema directly to `BuildOptions` using the
  same validation/semantics as the CLI; deprecated CLI options are not in the
  schema and unknown fields are rejected. Output paths are canonicalized and
  confined to the workspace before any write.
- Symbol/debug payloads serialize deterministically from the snapshot; the CLI
  continues printing its existing output.

### 6. Safe regex search

- A pattern validator scans the restricted ECMAScript subset before
  constructing `std::regex`: reject backreferences, lookarounds, named groups,
  nested/ambiguous quantifiers, patterns over 256 bytes, and excessive
  group/quantifier/alternation counts. Catch `std::regex_error` and allocation
  failures as recoverable `unsupported_regex` errors.
- Scan workspace text files in sorted path order, skipping binary/generated
  files; inspect lines using the compiler’s 254-byte line model; use
  non-overlapping matches and deterministic zero-length advancement; return
  path/line/column/length/text/match with cursor pagination (default 100, max
  500), bounded scanned lines/bytes, and cancellation checks between lines.
- Residual catastrophic-backtracking risk is accepted as a bounded mitigation
  (restricted dialect + input line/byte limits + complexity limits); it is not a
  formal linear-time guarantee. If a stronger guarantee is later required, the
  search service can be swapped for a linear-time engine without changing tool
  schemas.

### 7. Concurrency, cancellation, and stdio lifecycle

- A reader thread parses stdin lines, validates requests, and immediately
  handles `notifications/cancelled`; a single worker thread executes tool calls
  from a serial queue so workspace mutations, compilations, and snapshots never
  race. Responses are written through a synchronized stdout writer; ordering is
  by request completion.
- `CompilationRequest` gains a cancellation-token port checked cooperatively in
  lexer/parser/compiler/ROM/resource loops and line/search loops. Cancellation
  marks the request abandoned, removes queued work, suppresses all further
  messages for that request, and keeps the channel healthy.
- On stdin EOF the reader closes the queue, the worker drains already received
  requests, flushes stdout, and the process exits 0. On Windows, stdin/stdout are
  switched to binary mode to preserve newline-delimited JSON framing.
- CLI integration: add `--mcp` and `--workspace <dir>` to option parsing/help;
  in MCP mode `runner.cpp` bypasses header/help/compilation output, validates
  that compile-only options/positional files are absent, and starts the server.

### 8. Testing seams

- Transport reads/writes are behind stream ports, workspace file access behind
  a workspace port, and time/handle generation injectable for deterministic
  unit tests.
- Unit tests cover protocol validation/envelopes, path resolution/confinement,
  line editing/revisions, search limits, stale handles, and structured
  compilation results using in-memory adapters. The real stdio adapter has an
  explicit `// test-inventory: file-adapter` test; an integration test spawns
  `msxbas2rom --mcp`, sends JSON-RPC lines, closes stdin, asserts exit 0 and
  stdout contains only valid JSON-RPC.

## Risks / Trade-offs

- `std::regex` residual backtracking risk -> restricted dialect, pattern
  complexity limits, 254-byte line model, scan/match limits, and cancellation
  between lines; document limits in tool description.
- Vendored JSON header increases compile time/size -> include only in
  transport/infrastructure translation units and record license/version.
- In-memory snapshot handles are lost on process restart and are bounded ->
  documented TTL/count rules and recoverable errors that tell the model to
  recompile; no protocol session is assumed.
- Shared path resolution could alter legacy CLI lookups -> preserve existing
  CLI fallbacks while applying the workspace policy in MCP mode; add regression
  tests for `INCLUDE` and resource resolution.
- C++11 threading/stdio portability -> isolate reader/worker/writer behind
  interfaces, set Windows binary mode, and cover EOF/cancel behavior with
  integration tests.

## Migration Plan

The feature is additive: no persistent data or schema migration is required.
Introduce the JSON dependency and application services, wire MCP mode behind
`--mcp`, and leave default CLI behavior unchanged. Rollback removes the MCP
module/vendor header and the `--mcp`/`--workspace` options; no user data needs
conversion.
