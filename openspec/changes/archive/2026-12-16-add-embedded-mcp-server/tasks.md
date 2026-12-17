# Tasks

## 1. Dependencies and boundaries

- [x] 1.1 Vendor the `nlohmann/json` single header and its MIT license under an outer-layer path; verify a C++11 compile check succeeds and no `domain` or `application` source includes it.
- [x] 1.2 Add MCP stream/workspace/snapshot/cancellation ports and module scaffolding, composing production adapters only in `src/cli/runner/runner.cpp`; verify `make test-architecture` and changed-file compilation pass.

## 2. Workspace model and path policy

- [x] 2.1 Implement canonical workspace root selection and `WorkspacePathResolver` (referencing-file directory, then workspace root, symlink/`..` containment); verify unit tests cover resolution order, default root, and escape rejection.
- [x] 2.2 Implement file classification, content revisions, and atomic file writes preserving line-ending conventions; verify unit tests cover text/binary/generated classification, LF/CRLF preservation, and revision changes.
- [x] 2.3 Implement `get_line`, `get_lines`, `set_line`, `insert_line`, and `delete_line` application services with 1-based physical lines, 254-byte line-model validation, `expectedRevision`, and cursor pagination; verify unit tests cover read/write/insert/delete, out-of-range lines, revision mismatch, invalid long lines, and pagination.

## 3. Safe regex search

- [x] 3.1 Implement the restricted regex validator and `std::regex` wrapper rejecting backreferences, lookarounds, named groups, nested/ambiguous quantifiers, oversized patterns, and excessive complexity; verify unit tests cover each rejection plus invalid-regex handling.
- [x] 3.2 Implement workspace search with deterministic path/line/column ordering, recursive directory traversal, binary/generated skipping, non-overlapping and zero-length handling, scan/page limits, cancellation checks between lines, and cursor pagination; verify unit tests cover all behaviors.

## 4. Structured compilation and snapshots

- [x] 4.1 Extend `CompilationResult` with structured diagnostics entries, symbols, statistics, artifact metadata, and dependency revisions captured through source/resource read decorators; verify in-memory unit tests expose the data without filesystem or stdout.
- [x] 4.2 Add a cancellation-token port and cooperative cancellation checks in lexer, parser, compiler, ROM/resource loops, and search loops; verify tests show canceled operations stop promptly.
- [x] 4.3 Implement the opaque expiring `compilationId` snapshot store with TTL/count retention, success/failure snapshots, and dependency-revision staleness checks; verify unit tests cover success/failure retrieval, unknown/expired handles, and stale snapshots.
- [x] 4.4 Map the typed MCP compilation options to `BuildOptions` with shared validation semantics, deprecated/unknown-field rejection, and workspace-confined output paths; verify unit tests cover every valid option and rejection path.

## 5. MCP protocol and tools

- [x] 5.1 Implement the stdio JSON-RPC line transport with synchronized writer, stdout-only MCP messages, stderr diagnostics, binary-mode setup on Windows, and an explicit `// test-inventory: file-adapter` adapter test.
- [x] 5.2 Implement JSON-RPC request validation, required `_meta` checks, `-32022` version errors, legacy `initialize` rejection, `server/discover`, and deterministic cached `tools/list` metadata/results; verify unit tests cover all protocol scenarios.
- [x] 5.3 Implement the tool registry with strict JSON Schema 2020-12 `inputSchema` validation and structured result/recoverable/validation/internal/protocol error envelopes; verify unit tests cover deterministic structured content, recoverable errors without `isError`, schema rejection, internal failure survival, and unknown tool handling.
- [x] 5.4 Register and implement `compile_program`, `get_symbols`, and `get_compilation_debug`, including filters, cursor pagination, artifact metadata, and snapshot staleness errors; verify unit tests cover success, compile failure, symbol/debug equivalence with the core, and pagination.
- [x] 5.5 Register and implement the line editing and `search_source` tools using workspace services and workspace-relative paths; verify unit tests cover path confinement, binary/generated refusal, line operations, regex rejection, and search pagination.
- [x] 5.6 Implement the reader thread, serialized worker queue, cancellation notification handling, no-response-after-cancel rule, and stdin EOF drain/flush/exit behavior; verify unit tests cover cancellation and EOF shutdown semantics.

## 6. CLI integration

- [x] 6.1 Add `--mcp` and `--workspace <dir>` parsing, help text, MCP-mode validation (no compile options or positional files), and early runner dispatch before any header/stdout output; verify option unit tests cover valid/invalid combinations and help output.
- [x] 6.2 Add an integration test that spawns `msxbas2rom --mcp`, exercises discovery/tools/compile/edit/search, verifies stdout contains only valid JSON-RPC lines, confirms EOF exits cleanly with status 0, and checks no network listener is opened.

## 7. Verification and documentation

- [x] 7.1 Document MCP usage, `--mcp`/`--workspace`, tool workflow, handle retention, and safe-search limits in the project help/documentation; verify documented commands match the implemented flags.
- [x] 7.2 Run `openspec validate add-embedded-mcp-server --strict`, `make test-architecture`, `make lint`, targeted unit tests, and the MCP integration test; verify all pass.
