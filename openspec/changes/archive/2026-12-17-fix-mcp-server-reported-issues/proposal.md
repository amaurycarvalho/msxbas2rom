# Proposal

## Why

The embedded MCP server reports several contract and runtime failures: openMSX 22.0 (Flatpak, Tcl 9) cannot execute the generated capture script because it uses the removed `-encoding binary` option, legacy `initialize` requests do not receive the required protocol diagnostic, schema validation errors are marked as internal failures, NUL bytes can truncate workspace paths, `search_source` silently succeeds for explicit generated or binary files, `compile_program.outputPath` is undocumented as a directory, and write tools do not describe `expectedRevision` consistently. Fixing these makes the server conform to its MCP behavior contract and usable with current openMSX installations.

## What Changes

- Generate Tcl capture scripts compatible with Tcl 8 and Tcl 9 by using `-translation binary` instead of `-encoding binary`, in both the canonical skill script and the embedded asset.
- Handle legacy `initialize` before protocol metadata validation so it returns JSON-RPC `-32601` naming `2026-07-28`, while unsupported versioned requests still return `-32022`.
- Treat schema and semantic argument validation failures as recoverable tool errors (`ok: false`, `motivo`, `detalhe`, `dica`, without `isError`); reserve `isError` for untreated internal failures.
- Reject control characters (including NUL) in workspace paths with structured `invalid_path`.
- Return `generated_file`/`binary_file` structured errors when `search_source` targets an explicit generated or binary file, while keeping recursive directory search behavior.
- Require `compile_program.outputPath` to be an existing workspace directory and document it in tool/schema descriptions.
- Document `expectedRevision` in the write tool schemas and align tool descriptions and hints for replacing existing files.
- Update the `mcp-server` specification, documentation, and unit tests to match these contracts.

## Capabilities

### New Capabilities
- None.

### Modified Capabilities
- `mcp-server`: protocol metadata diagnostics, structured error envelopes, path confinement for control characters, search behavior for explicit generated/binary files, compile output directory validation, write-tool revision documentation, and Tcl 8/9-compatible capture asset generation.

## Impact

- `src/cli/mcp/mcp_dispatcher.cpp`, `src/cli/mcp/mcp_tool_handlers.cpp`
- `src/application/workspace/workspace_path_resolver.cpp`, `src/application/workspace/workspace_path_policy.cpp`
- `src/application/search/source_search_service.cpp`
- `src/application/mcp/compilation_options_mapper.cpp`
- `src/application/tinysprite/tiny_sprite_service.cpp`, `src/application/mtf/mtf_service.cpp`
- `.opencode/skills/msx-memory-debug-skill/scripts/msx-memory-capture-procs.tcl`, `src/infrastructure/emulator/embedded_debug_assets.h`
- `openspec/specs/mcp-server/spec.md`, `doc/misc/mcp-server.md`, and MCP/debug unit tests.
