# Tasks

## 1. Capture Tcl compatibility

- [x] 1.1 Replace `-encoding binary` with Tcl 8/9-compatible binary channel configuration in `.opencode/skills/msx-memory-debug-skill/scripts/msx-memory-capture-procs.tcl` and regenerate `src/infrastructure/emulator/embedded_debug_assets.h`; verify asset parity test passes.
- [x] 1.2 Add unit coverage asserting capture Tcl assets do not use `-encoding binary`; verify debug adapter tests pass.

## 2. Legacy initialize diagnostic

- [x] 2.1 Handle `initialize` before per-request metadata validation in `McpDispatcher` so it returns `-32601` naming `2026-07-28`; add test for legacy `initialize` without `_meta` and verify protocol tests pass.
- [x] 2.2 Update `doc/misc/mcp-server.md` protocol section for the legacy initialize diagnostic; verify documentation matches behavior.

## 3. Recoverable validation envelopes

- [x] 3.1 Make schema validation outcomes in `McpDispatcher` and `validationOutcome` in `mcp_tool_handlers.cpp` recoverable without `isError`, keeping `isError` for internal failures; update MCP tests to assert absence of `isError` on validation errors and presence on internal failures.
- [x] 3.2 Update `doc/misc/mcp-server.md` and `openspec/specs/mcp-server/spec.md` error-envelope documentation; verify `openspec validate fix-mcp-server-reported-issues --strict` succeeds.

## 4. Workspace path control-character rejection

- [x] 4.1 Add control-character validation to the workspace path policy/resolver and return recoverable `invalid_path`; add resolver and MCP tool tests including NUL paths for line, search, compile, and TinySprite tools.
- [x] 4.2 Document control-character rejection in `doc/misc/mcp-server.md`; verify docs path rules mention the behavior.

## 5. Explicit generated/binary search errors

- [x] 5.1 Make `SourceSearchService` return `generated_file`/`binary_file` for explicit generated/binary file paths while preserving recursive directory search; update and add search tool tests.
- [x] 5.2 Update `doc/misc/mcp-server.md` search tool description; verify documentation matches behavior.

## 6. Compile output directory validation

- [x] 6.1 Validate `compile_program.outputPath` as an existing workspace directory with recoverable `invalid_output_path`, and document it in tool/schema descriptions; add mapper and tool tests.
- [x] 6.2 Update `doc/misc/mcp-server.md` compilation options text; verify docs describe `outputPath` as a directory.

## 7. Write tool revision documentation

- [x] 7.1 Add schema descriptions for `expectedRevision` and align all TinySprite/MTF write tool descriptions and hints; add tool-listing test covering revision documentation.
- [x] 7.2 Update `doc/misc/mcp-server.md` write-tool notes; verify documentation states existing files require matching `expectedRevision`.

## 8. Integration verification

- [x] 8.1 Run `make test-architecture`, unit tests, and `openspec validate fix-mcp-server-reported-issues --strict`; verify all pass.
