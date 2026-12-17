# Tasks

## 1. Binary workspace foundation

- [x] 1.1 Add `writeBinaryAtomic` to `WorkspaceFileSystem` and implement it in `FileWorkspaceFileSystem` and `InMemoryWorkspaceFileSystem`, using a same-directory temporary file plus rename and cleanup on failure; verify with unit and `// test-inventory: file-adapter` tests in `tests/unit/src/test_file_adapters.cpp` and `make test-unit`.
- [x] 1.2 Classify lowercase `.sc4pal`, `.sc4tiles`, `.sc4super`, and `.sc4map` as binary in `WorkspaceFileClassifier` while keeping `.sc4` binary; verify generic line/search tools refuse these files with unit tests and `make test-unit`.

## 2. MTF application model and service

- [x] 2.1 Create `src/application/mtf/` DTOs, shared limits, and palette codec for `.SC4Pal` (4 reserved zero bytes plus 16 RGB entries `0..7`); verify exact-byte serialization, fixture round-trip, invalid color/size rejection, and zeroed reserved bytes with unit tests.
- [x] 2.2 Implement the tileset codec for `.SC4Tiles` (5-byte header with `0` meaning 256, pattern bytes, FG/BG nibble colors) and the eight-row `{bits, fg, bg}` model; verify fixture round-trip, 256-tile encoding, exact bytes, and truncated/invalid row rejection with unit tests.
- [x] 2.3 Implement the supertile codec for `.SC4Super` (one-byte or three-byte count, width/height, 16-bit limit, reserved bytes, tile-index grids); verify fixture round-trip, 17-supertile single-byte count, 256-supertile three-byte count, bounds checks, and malformed rejection with unit tests.
- [x] 2.4 Implement the map codec for `.SC4Map` (width/height, reserved bytes, one/two-byte supertile indices derived from sibling `.SC4Super`, bounds against sibling count, and compiler header/line block size limits); verify fixture round-trip, 255/256 index-width behavior, missing-sibling errors, oversized-map errors, and malformed rejection with unit tests.
- [x] 2.5 Implement `MtfService` with workspace path confinement, canonical extension checks, content revisions, `expectedRevision`, atomic binary writes, bounded reads/pagination/windows, and palette/tileset/supertile/map write and semantic edit operations including coordinated sibling reference shifts, 255-boundary rewrites, deletion refusal without replacement, rollback on sibling write failure, and `relatedFiles` reporting; verify all operations and failure paths with headless service tests.

## 3. MCP MTF tools

- [x] 3.1 Register `get_mtf_palette`, `write_mtf_palette`, `edit_mtf_palette`, `get_mtf_tileset`, `write_mtf_tileset`, and `edit_mtf_tileset` with strict flat schemas, annotations, structured results, recoverable errors, and constructor wiring in `src/cli/runner/runner.cpp` and `tests/unit/src/test_mcp_support.h`; verify discovery order/count, schema validation, palette/tileset read/write/edit behavior, revisions, path confinement, and error envelopes with MCP unit tests.
- [x] 3.2 Register `get_mtf_supertiles`, `write_mtf_supertiles`, `edit_mtf_supertiles`, `get_mtf_map`, `write_mtf_map`, and `edit_mtf_map` with bounded selection/window reads, annotations, and `relatedFiles` results; verify supertile/map operations, sibling updates, 255-boundary behavior, referenced deletion refusal, revision mismatch, invalid schema arguments, and malformed/escaping paths with MCP unit tests.
- [x] 3.3 Update the MCP tool inventory expectations and integration tool list (15 to 27 tools) in `tests/unit/src/test_mcp_tools.cpp` and `tests/integration/cli/run_mcp_integration.py`; verify `make test-unit` and the MCP integration script tool-list checks pass.
- [x] 3.4 Document all twelve MTF tools, canonical extensions, sibling `.SC4Super` requirement, and the `FILE`/`CMD MTF`/`get_compilation_debug` incorporation workflow in `README.md`; verify every documented tool name and file extension matches the registered tools and tests.

## 4. Compiler compatibility and integration

- [x] 4.1 Add compatibility tests that load authored `.SC4Pal`, `.SC4Tiles`, `.SC4Super`, and `.SC4Map` files through `ResourceFactory`/`ResourceMtf*` readers and compare map expansion, color/palette payloads, and existing fixture bytes; verify with `make test-unit`.
- [x] 4.2 Add compilation tests through `CompilationHarness` for a BASIC program using authored MTF files with `FILE` directives and `CMD MTF`, checking that `.SC4Super` is not listed as a separate resource and that `FILE` resources appear in resource order; verify with `make test-unit`.
- [x] 4.3 Add MCP workflow coverage that writes all four MTF files, edits a resource after compilation, and verifies `get_compilation_debug` resource indices for `CMD MTF` and `compilation_stale` after edits; verify with `make test-unit`.
- [x] 4.4 Extend `tests/integration/cli/run_mcp_integration.py` with a write/read/edit MTF resource flow and a compile/resource-map flow; verify the script passes against the built CLI.

## 5. Validation

- [x] 5.1 Run `openspec validate add-mcp-mtf-tools --strict` and resolve any schema, requirement-length, or scenario warnings.
- [x] 5.2 Run `make lint`, `make test-unit`, `make test-architecture`, and the MCP integration test; verify all checks pass without regressions.

## Workflow follow-up

- Archive the change after implementation and review requirements are satisfied.
- Verify the archived specs and refresh any generated MCP documentation.
