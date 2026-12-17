# Spec Delta

## ADDED Requirements

### Requirement: Expose MSX Tile Forge authoring tools

The server SHALL expose `get_mtf_palette`, `write_mtf_palette`, `edit_mtf_palette`, `get_mtf_tileset`, `write_mtf_tileset`, `edit_mtf_tileset`, `get_mtf_supertiles`, `write_mtf_supertiles`, `edit_mtf_supertiles`, `get_mtf_map`, `write_mtf_map`, and `edit_mtf_map` in deterministic `tools/list` output with strict input schemas and complete annotations. `get_mtf_*` tools SHALL be read-only and idempotent; `write_mtf_*` and `edit_mtf_*` tools SHALL be mutating, destructive, and non-idempotent.

#### Scenario: MTF tools are discoverable
- **WHEN** a client calls `tools/list`
- **THEN** the result SHALL include all twelve MTF tools in alphabetical order
- **AND** each tool SHALL declare its title, description, strict schema, and annotations
- **AND** only `get_mtf_*` tools SHALL be marked read-only and idempotent

#### Scenario: Invalid MTF arguments are rejected
- **WHEN** a client calls any MTF tool with arguments that violate its input schema
- **THEN** the server SHALL return a structured validation error with `isError: true`
- **AND** the operation SHALL NOT execute

### Requirement: Read MSX Tile Forge resources

`get_mtf_palette`, `get_mtf_tileset`, `get_mtf_supertiles`, and `get_mtf_map` SHALL require a workspace-relative path, return canonical structured document data, metadata, content revision, sibling information, and warnings, and SHALL NOT modify files. Supertile and map reads SHALL support bounded selection or pagination so large documents are not returned unbounded.

#### Scenario: Tileset read returns structured rows
- **WHEN** `get_mtf_tileset` receives a valid workspace `.SC4Tiles` path
- **THEN** it SHALL return tile count, tile limit, revision, and the requested tiles with eight rows containing pattern bits and foreground/background indices
- **AND** it SHALL report warnings without modifying the file

#### Scenario: Supertiles support selective and bounded reads
- **WHEN** `get_mtf_supertiles` receives a valid `.SC4Super` path with an index or page selection
- **THEN** it SHALL return grid dimensions, count, limit, revision, and the selected supertile grids
- **AND** it SHALL return a continuation cursor or offset when more supertiles remain

#### Scenario: Map read includes sibling supertile metadata
- **WHEN** `get_mtf_map` receives a valid `.SC4Map` path and a bounded window
- **THEN** it SHALL return map dimensions, map index width, expanded tile dimensions, revision, sibling supertile metadata, and the selected supertile index rows

#### Scenario: Invalid MTF read is recoverable
- **WHEN** a `get_mtf_*` tool receives a missing, escaping, wrong-extension, malformed, or truncated resource
- **THEN** the server SHALL return a recoverable domain error with `motivo`, `detalhe`, and `dica`
- **AND** the file SHALL remain unchanged

### Requirement: Create and replace MSX Tile Forge resources safely

`write_mtf_*` tools SHALL validate the complete document and sibling relationships, serialize canonical MTF bytes, and write atomically inside the workspace. Existing files SHALL require a matching `expectedRevision`. Results SHALL return path, new revision, metadata, and any updated sibling revisions.

#### Scenario: New MTF resources are created atomically
- **WHEN** `write_mtf_*` receives a non-existing workspace path with a canonical `.SC4Pal`, `.SC4Tiles`, `.SC4Super`, or `.SC4Map` extension and a valid document
- **THEN** the file SHALL be created atomically in the canonical MTF binary format
- **AND** the result SHALL return the path, new revision, and resource metadata

#### Scenario: Existing files require the current revision
- **WHEN** `write_mtf_*` targets an existing file without `expectedRevision` or with a mismatched revision
- **THEN** the request SHALL return a recoverable `file_exists` or `revision_mismatch` error
- **AND** the file SHALL remain unchanged

#### Scenario: Paths, extensions, and sibling references are validated
- **WHEN** `write_mtf_*` receives a path outside the workspace, a non-canonical or wrong extension, or a map without a valid same-basename `.SC4Super`
- **THEN** the server SHALL return a recoverable error
- **AND** no file SHALL be created or modified

#### Scenario: Sibling rewrite failure leaves no partial writes
- **WHEN** a write or edit requires rewriting a sibling map or supertile file whose relationship is invalid or whose atomic write fails
- **THEN** the server SHALL return a recoverable error identifying the sibling
- **AND** neither the primary file nor the sibling SHALL remain modified

### Requirement: Edit MTF palette and tileset documents semantically

`edit_mtf_palette` SHALL support semantic color operations and `edit_mtf_tileset` SHALL support `setTile`, `insertTile`, `deleteTile`, and `setTileLimit` operations. Edits SHALL preserve untouched entries, enforce `expectedRevision`, validate resulting limits and references, and report updated sibling revisions when tile indices change.

#### Scenario: Palette colors can be updated without changing other colors
- **WHEN** `edit_mtf_palette` executes `setColor` or `setColors` with valid indices and RGB values
- **THEN** only the targeted palette entries SHALL change
- **AND** the result SHALL return the updated revision

#### Scenario: Tile edits preserve untouched tiles
- **WHEN** `edit_mtf_tileset` executes `setTile` with valid rows
- **THEN** only the targeted tile SHALL change
- **AND** the result SHALL return the updated revision and tile metadata

#### Scenario: Tile insertion and deletion keep sibling references valid
- **WHEN** `edit_mtf_tileset` inserts a tile or deletes an unreferenced tile
- **THEN** remaining tiles SHALL be preserved and sibling `.SC4Super` references SHALL be shifted when required
- **AND** the result SHALL report the updated sibling revision
- **WHEN** deleting a referenced tile without a replacement is requested
- **THEN** the server SHALL return a recoverable referenced-item error and leave files unchanged

#### Scenario: Invalid tileset edit is refused
- **WHEN** a tileset edit would exceed 256 tiles, use invalid row data, violate the tile limit, or receives a stale revision
- **THEN** the server SHALL return a recoverable error
- **AND** no file SHALL be modified

### Requirement: Edit MTF supertile and map documents semantically

`edit_mtf_supertiles` SHALL support `setSupertile`, `insertSupertile`, `deleteSupertile`, and `setLimit` operations; `edit_mtf_map` SHALL support `setCell`, `fillRect`, `setCells`, and `resize` operations. Edits SHALL preserve untouched data, enforce `expectedRevision`, validate bounds and sibling references, and keep supertile and map index widths consistent.

#### Scenario: Supertile edit preserves other supertiles
- **WHEN** `edit_mtf_supertiles` executes `setSupertile` with valid tile indices
- **THEN** only the targeted supertile SHALL change
- **AND** the result SHALL return the updated revision and supertile metadata

#### Scenario: Supertile insertion updates sibling map references
- **WHEN** `edit_mtf_supertiles` inserts a supertile and a sibling `.SC4Map` exists
- **THEN** map references at or above the inserted index SHALL be shifted
- **AND** if the count crosses the `255` boundary the sibling map index width SHALL be updated consistently or the edit SHALL be refused without modifying either file
- **AND** the result SHALL report the updated sibling map revision

#### Scenario: Map edits update bounded regions
- **WHEN** `edit_mtf_map` executes `setCell`, `fillRect`, `setCells`, or `resize` with valid bounds and supertile indices
- **THEN** only the specified map region or dimensions SHALL change
- **AND** the result SHALL return the updated revision and map metadata

#### Scenario: Invalid or referenced edit is refused
- **WHEN** a supertile deletion targets a referenced supertile without a replacement, a map edit uses an out-of-range supertile index or dimension, or the revision is stale
- **THEN** the server SHALL return a recoverable error
- **AND** all affected files SHALL remain unchanged

### Requirement: Integrate authored MTF resources with compilation snapshots

Authored MTF files SHALL use the binary layouts accepted by the compiler's MTF readers so an agent can incorporate them with `FILE` directives, `CMD MTF`, and `compile_program`. The sibling `.SC4Super` SHALL be required beside `.SC4Map` but SHALL NOT itself be added as a `FILE` resource. Editing an MTF file used by a compilation SHALL make that snapshot report `compilation_stale`.

#### Scenario: Authored MTF project compiles and resources are discoverable
- **WHEN** an agent writes an MTF palette, tileset, supertile, and map, adds `FILE` directives for the palette, tileset, and map, compiles the program, and calls `get_compilation_debug`
- **THEN** compilation SHALL succeed using the existing MTF resource readers
- **AND** the `resources` array SHALL expose the 0-based indices for the palette, tileset, and map that are used by `CMD MTF`
- **AND** the `.SC4Super` sibling SHALL not appear as a separate resource unless explicitly added by a `FILE` directive

#### Scenario: Editing authored MTF invalidates compilation snapshots
- **WHEN** a resource referenced by an existing compilation is changed through an MTF tool
- **THEN** inspection tools SHALL report that compilation snapshot as `compilation_stale`
- **AND** the edit result SHALL return the new content revision
