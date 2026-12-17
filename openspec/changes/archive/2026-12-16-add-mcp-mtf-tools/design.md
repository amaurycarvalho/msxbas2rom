# Design

## Context

See `proposal.md` for motivation. The compiler currently reads MTF files through `ResourceMtfPaletteReader`, `ResourceMtfTilesetReader`, and `ResourceMtfMapReader` (`src/application/builder/resources/strategies/mtf/`). Important constraints from those readers and the runtime are:

- `.SC4Pal` is four reserved bytes plus 48 color bytes; the palette reader prepends a resource type byte and the kernel skips the four reserved bytes after it.
- `.SC4Tiles` is a 5-byte header (`num_tiles`, project limit, 3 reserved bytes) plus `N * 8` pattern bytes and `N * 8` color bytes. The tileset reader prepends a resource type byte and the kernel copies all patterns and colors to banks 0-2.
- `.SC4Super` stores a one-byte count for `1..255` or a three-byte count when the first byte is zero, width/height bytes, a 16-bit little-endian limit, two reserved bytes, and `count * width * height` tile indices.
- `.SC4Map` stores 16-bit little-endian width/height, four reserved bytes, and `width * height` supertile indices. The map reader derives a same-basename `.SC4Super` by removing the last three characters (`Map`) and appending `Super`, sets one-byte or two-byte map indices from the supertile count encoding, and expands the map into linked tile rows with 31 duplicated trailing tiles per line for scrolling.
- `CMD MTF` uses compiled resource indices; `get_compilation_debug` already exposes the ordered `resources` array, so no new compiler resource-map API is needed.
- The MCP server follows the TinySprite authoring pattern (`TinySpriteService`, revisions, `expectedRevision`, atomic writes, recoverable `motivo`/`detalhe`/`dica` errors). Its schema validator supports a JSON Schema subset without `oneOf`/`anyOf`. `WorkspaceFileSystem` currently has only `writeTextAtomic`, and `WorkspaceFileClassifier` treats `.sc4` as binary but does not explicitly list `.sc4pal`, `.sc4tiles`, `.sc4super`, or `.sc4map`.

## Goals / Non-Goals

**Goals:**

- Add an application-layer MTF authoring model, strict binary codecs, validation, and a workspace-backed service for all four MTF component files.
- Expose twelve MCP tools with per-resource `get_*`, `write_*`, and `edit_*` contracts, semantic operations, revisions, annotations, and structured errors.
- Keep palette, tileset, supertiles, and map consistent across sibling files, including index shifts and the 255-supertile index-width boundary.
- Ensure authored files are accepted by the existing compiler readers and preserve existing MTF runtime/resource behavior.
- Add binary atomic workspace writes and binary file classification without weakening generic text tool safety.

**Non-Goals:**

- Changing `ResourceMtf*` binary layouts, `CMD MTF` kernel behavior, or compiler resource numbering.
- Image import/export, automatic palette generation, visual editors, compression, or animation features.
- A generic binary file writing/editing tool for arbitrary formats.
- Automatically rewriting BASIC `FILE`/`CMD MTF` lines; existing line tools plus `get_compilation_debug.resources` cover integration.
- Supporting the single-image `.SC4` screen resource reader in this change.

## Decisions

### 1. Put MTF document logic in a dedicated application module

Add `src/application/mtf/` containing:

- DTOs for `MtfPalette`, `MtfTileset`, `MtfSupertiles`, and `MtfMap`, using 0-based indices and semantic rows/grids.
- Per-format codecs that parse bytes, validate structure and bounds, and serialize canonical bytes with reserved bytes written as zero.
- Shared limits/validation helpers and an `MtfService` that resolves workspace paths, checks sibling files, enforces revisions, coordinates multi-file mutations, rolls back on failure, and writes through `WorkspaceFileSystem`.

MCP handlers stay thin adapters that validate JSON arguments, invoke the service, and build the existing result/error envelopes. The service receives `WorkspaceFileSystem` and `WorkspacePathResolver` through its constructor and is wired in `src/cli/runner/runner.cpp`.

**Alternative considered:** parse and write MTF bytes directly in `mcp_tool_handlers.cpp`. Rejected because it would scatter cross-file rules and binary layouts in the outer layer and make unit testing and compiler parity harder.

### 2. Keep compiler readers unchanged and prove parity with tests

The compiler readers remain the runtime compatibility oracle. The authoring codecs implement the same layouts independently in the application layer, with tests that:

- round-trip existing fixtures in `tests/integration/MTF/mtf.SC4*`;
- feed authored files to `ResourceFactory` / `ResourceMtf*` readers and compare expanded output with expected rules;
- compile a BASIC program referencing authored `.SC4Pal`, `.SC4Tiles`, and `.SC4Map` files and assert the resource map and compilation result.

**Alternative considered:** extracting shared codecs from `ResourceMtfMapReader` immediately. Rejected as higher regression risk for existing map remapping logic; if duplication becomes painful later, layout constants can be shared without changing reader behavior. Parity tests guard against drift now.

### 3. Expose one tool trio per resource type with flat operations

Register twelve tools in alphabetical order through the existing registry:

- `get_mtf_palette`, `write_mtf_palette`, `edit_mtf_palette`
- `get_mtf_tileset`, `write_mtf_tileset`, `edit_mtf_tileset`
- `get_mtf_supertiles`, `write_mtf_supertiles`, `edit_mtf_supertiles`
- `get_mtf_map`, `write_mtf_map`, `edit_mtf_map`

`get_*` tools are read-only, non-destructive, idempotent, closed-world tools. `write_*` and `edit_*` tools are mutating, destructive, non-idempotent, closed-world tools. This mirrors the TinySprite precedent and keeps discovery and per-resource schemas readable.

Because the schema validator lacks `oneOf`, `edit_mtf_*` takes a required flat `operation` object with a `kind` enum and optional fields; the handler performs operation-specific required-field checks and returns `isError: true` validation errors for malformed argument combinations. Domain errors remain recoverable envelopes with `motivo`, `detalhe`, and `dica`.

**Alternative considered:** a generic `get_mtf_resource`/`write_mtf_resource`/`edit_mtf_resource` family with a `type` discriminator. Rejected because the operation union would become large and error-prone without `oneOf`, and fewer dedicated schemas reduce discoverability for agents.

### 4. Use semantic authoring representations

- Palette: 16 entries `{r, g, b}` with channels `0..7`.
- Tileset: metadata `tileCount`, `tileLimit`, `revision`; each tile has `rows` of eight entries `{bits, fg, bg}` where `bits` is an 8-character `0`/`1` string (leftmost pixel first) and `fg`/`bg` are `0..15`. The serializer packs the MSB-leftmost pattern byte and the high-nibble-FG / low-nibble-BG color byte per row.
- Supertiles: metadata `count`, `gridWidth`, `gridHeight`, `limit`, `revision`; each supertile is a `height` by `width` grid of tile indices.
- Map: metadata `width`, `height`, `indexByteSize`, expanded `tileWidth`/`tileHeight`, sibling supertile summary, `revision`; cells are supertile-index rows.

`get_mtf_tileset` can return all tiles (bounded at 256) or a selected tile. `get_mtf_supertiles` supports an index or bounded page with continuation metadata; `get_mtf_map` supports a bounded supertile-coordinate window and row pagination so 1024x1024 maps are not returned unbounded. Writes accept complete canonical documents; reads report warnings such as missing optional sibling tilesets when validating references.

**Alternative considered:** exposing raw packed pattern/color bytes or hexadecimal strings. Rejected because per-row `{bits, fg, bg}` is easier for an agent to author and validate while still mapping one-to-one to the binary format.

### 5. Enforce canonical extensions and cross-file sibling rules

MTF paths must be workspace-relative and end with the canonical extension case: `.SC4Pal`, `.SC4Tiles`, `.SC4Super`, `.SC4Map`. This avoids the map reader's literal suffix replacement producing an unusable sibling name on case-sensitive filesystems. All four files in a project use the same directory and basename.

Cross-file rules:

- Any map read/write/edit requires a readable same-basename `.SC4Super`; its encoded count determines one- or two-byte map indices, and its width/height determine expanded tile dimensions.
- Map values are validated against the sibling supertile count. Supertile tile indices are validated against the sibling `.SC4Tiles` count when that sibling exists; a missing tileset is reported as a warning rather than blocking standalone supertile authoring.
- Supertile write/edit operations that change indices or count validate and coordinate the sibling map. Tile insert/delete shift sibling supertile references; deletions of referenced items require a replacement index. Supertile insert/delete shift sibling map references; crossing the 255/256 boundary rewrites the sibling map header width and cell encoding.
- The sibling `.SC4Super` remains a compilation dependency read by the map reader and is never implicitly added to the resource table.

Multi-file mutations snapshot original bytes, validate the full transaction, write atomically, and restore already-written originals if a later write fails. Results include `relatedFiles` entries with workspace-relative path, role, and new revision. Mutating MCP calls are serialized by the server; external concurrent edits remain subject to revision checks on the primary file and best-effort validation of siblings.

### 6. Validate authoring and compiler limits before writing

Authoring validation enforces:

- palette channels `0..7` and exactly 16 entries;
- tile count and tile limit `1..256` with `tileCount <= tileLimit`; header bytes zero for 256;
- supertile count and limit `1..65535` with `count <= limit`; grid dimensions `1..32`; tile indices `0..255`;
- map dimensions `1..1024`; supertile indices within the sibling supertile count;
- exact file sizes and header consistency for binary inputs, rejecting truncated or trailing inconsistent data rather than letting the compiler readers read out of bounds;
- canonical reserved bytes as zero.

Compiler resource block limits are checked using the map reader's expansion: the header block size `5 + 3 * (mapHeight * superHeight)` and every map line block size `(mapWidth * superWidth) + 31 + 3` must not exceed `0x4000`. Violations return a recoverable compiler-compatibility error. Results may include warnings for large expanded resources, but errors are reserved for documents the compiler cannot build.

### 7. Add binary atomic writes and binary classification to the workspace layer

Extend `WorkspaceFileSystem` with `writeBinaryAtomic(path, bytes, error)` and implement it in both `FileWorkspaceFileSystem` and `InMemoryWorkspaceFileSystem`. The file-backed implementation mirrors the existing text atomic write behavior using a temporary file in the destination directory and a rename; failures clean up the temporary file. Revisions use the existing `contentRevision(const std::vector<unsigned char>&)`.

Add lowercase `.sc4pal`, `.sc4tiles`, `.sc4super`, and `.sc4map` to binary extension classification (retaining `.sc4` for the separate screen reader). Generic line/search tools continue to refuse these files, while MTF tools read and write them through the binary APIs.

### 8. Integration relies on existing compile and resource map tools

The tools do not edit BASIC source. The integration flow is: create/edit MTF files, add `FILE` directives with workspace line tools, compile with `compile_program`, and read `get_compilation_debug.resources` for the real 0-based indices used by `CMD MTF`. Because MTF writes change file content revisions, existing compilation dependency tracking automatically marks affected snapshots `compilation_stale`.

## Risks / Trade-offs

- **[Risk] Authoring codecs diverge from compiler readers** -> Mitigate with fixture round-trip tests, exact-byte tests for authored files, and tests that load generated files through `ResourceFactory`/`ResourceMtf*` and compile a `CMD MTF` program.
- **[Risk] Multi-file rollback is best-effort if the host fails mid-write** -> Mitigate by validating and snapshotting all affected files first, writing through atomic renames, restoring originals on the first failure, and reporting clear errors. A crash between renames can still leave transient inconsistency; primary file revisions and sibling validation detect it on the next read/edit.
- **[Risk] Strict validation rejects files the compiler currently accepts loosely** -> Mitigate by matching documented layouts and existing fixtures, returning precise diagnostics, and leaving generic file reading available only through dedicated tools; existing runtime reader behavior is unchanged.
- **[Risk] Large maps/supertiles produce huge MCP payloads** -> Mitigate with bounded pages/windows, selection filters, and explicit continuation metadata; writes accept complete documents but validate size limits first.
- **[Risk] Extension casing causes sibling lookup failures on Linux** -> Mitigate by requiring canonical mixed-case suffixes and returning an actionable hint when a path uses different casing.
- **[Risk] Cross-file mutations surprise callers by touching sibling files** -> Mitigate by pre-validating, refusing ambiguous deletions without explicit replacements, and returning every changed sibling path and revision in `relatedFiles`.
- **[Risk] C++11 build/architecture boundaries** -> Keep new modules in `src/application/mtf/` with constructor-injected collaborators, no service locators, and headless tests through `McpTestFixture`/`CompilationHarness` plus explicit file-adapter tests.

## Migration Plan

No data migration is required. Existing `.SC4Pal`, `.SC4Tiles`, `.SC4Super`, and `.SC4Map` files remain compatible with the unchanged compiler readers and runtime. The tools are additive to MCP discovery, and the workspace binary write method/classification are additive. If rollback is needed, remove the twelve tool registrations/handlers and the MTF module, and revert the binary workspace and classifier additions without changing stored MTF files or the MCP protocol revision.
