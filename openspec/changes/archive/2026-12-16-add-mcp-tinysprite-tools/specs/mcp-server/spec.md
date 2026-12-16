# Spec Delta

## ADDED Requirements

### Requirement: Expose TinySprite authoring tools

The server SHALL expose `get_tiny_sprite`, `write_tiny_sprite`, and
`edit_tiny_sprite` in deterministic `tools/list` output with strict input
schemas and complete annotations. `get_tiny_sprite` SHALL be read-only and
idempotent; the write and edit tools SHALL be mutating.

#### Scenario: TinySprite tools are discoverable
- **WHEN** a client calls `tools/list`
- **THEN** the result SHALL include `get_tiny_sprite`, `write_tiny_sprite`, and `edit_tiny_sprite` in alphabetical order
- **AND** each tool SHALL declare its title, description, strict schema, and annotations

#### Scenario: Invalid TinySprite arguments are rejected
- **WHEN** a client calls a TinySprite tool with arguments that violate its input schema
- **THEN** the server SHALL return a structured validation error with `isError: true`
- **AND** the operation SHALL NOT execute

### Requirement: Read TinySprite text documents

`get_tiny_sprite` SHALL read a workspace `.spr` file and return its type
(`msx1` or `msx2`), 0-based slots with 16-by-16 color grids, colors used per
slot, content revision, and expanded hardware pattern count against the
64-pattern compiler limit. It SHALL support reading one slot or all slots and
SHALL NOT modify the file.

#### Scenario: Valid TinySprite is returned as structured data
- **WHEN** `get_tiny_sprite` receives a valid workspace `.spr` path
- **THEN** it SHALL return the type, slot count, rows, colors, revision, hardware pattern count, and pattern limit
- **AND** each row SHALL contain exactly 16 color cells

#### Scenario: One slot can be read selectively
- **WHEN** `get_tiny_sprite` receives a valid 0-based `slot` index
- **THEN** the result SHALL include that slot's grid and metadata
- **AND** it SHALL omit unrelated slot grids

#### Scenario: Invalid TinySprite syntax is reported
- **WHEN** `get_tiny_sprite` reads a `.spr` file with a missing type, unknown type, wrong grid dimensions, or invalid structure
- **THEN** the server SHALL return a recoverable domain error with diagnostic detail
- **AND** the file SHALL remain unchanged

#### Scenario: Pattern overflow is reported without truncating silently
- **WHEN** a readable TinySprite expands beyond the compiler's 64-pattern limit
- **THEN** the read result SHALL report the pattern count and an overflow warning
- **AND** the server SHALL NOT report the full grid as fitting the compiler limit

### Requirement: Create and replace TinySprite documents safely

`write_tiny_sprite` SHALL create or replace a workspace `.spr` file from a
declared type and ordered slots, writing canonical TinySprite text atomically.
Existing files SHALL require a matching `expectedRevision`; missing revisions
SHALL be refused without modifying the file.

#### Scenario: New TinySprite file is created
- **WHEN** `write_tiny_sprite` receives a non-existing `.spr` path inside the workspace, an `msx1` or `msx2` type, and at least one valid slot
- **THEN** the file SHALL be created atomically in canonical TinySprite text format
- **AND** the result SHALL return the path, new revision, type, slot count, and hardware pattern count

#### Scenario: Existing file requires the current revision
- **WHEN** `write_tiny_sprite` targets an existing file without `expectedRevision` or with a mismatched revision
- **THEN** the request SHALL return a recoverable `file_exists` or `revision_mismatch` error
- **AND** the file SHALL remain unchanged

#### Scenario: Paths and extensions are confined
- **WHEN** `write_tiny_sprite` receives a path outside the workspace or a path without a `.spr` extension
- **THEN** the server SHALL return a recoverable error
- **AND** no file SHALL be written

#### Scenario: Invalid grid or pattern budget is refused
- **WHEN** `write_tiny_sprite` receives rows that are not 16 characters by 16 rows, contain unsupported characters, or expand beyond 64 hardware patterns
- **THEN** the server SHALL return a recoverable validation error
- **AND** no file SHALL be created or modified

### Requirement: Edit TinySprite documents semantically

`edit_tiny_sprite` SHALL modify an existing valid `.spr` document using
semantic operations `setType`, `setSlot`, `insertSlot`, and `deleteSlot`. It
SHALL preserve untouched slots, enforce the same validation and revision rules
as `write_tiny_sprite`, and refuse deleting the last slot.

#### Scenario: A slot can be replaced without changing other slots
- **WHEN** `edit_tiny_sprite` performs `setSlot` with valid rows and a valid index
- **THEN** only the targeted slot SHALL change
- **AND** the result SHALL return the updated revision and recalculated hardware pattern count

#### Scenario: Slots can be inserted and deleted
- **WHEN** `edit_tiny_sprite` performs `insertSlot` or `deleteSlot` with a valid index
- **THEN** the slot order SHALL change according to the operation
- **AND** remaining slot grids SHALL be preserved

#### Scenario: Deleting the last slot is refused
- **WHEN** `edit_tiny_sprite` attempts to delete the only remaining slot
- **THEN** the server SHALL return a recoverable error
- **AND** the file SHALL remain unchanged

#### Scenario: Revision mismatch prevents edits
- **WHEN** `edit_tiny_sprite` receives an `expectedRevision` that does not match the current file
- **THEN** the server SHALL return a recoverable `revision_mismatch` error
- **AND** the file SHALL remain unchanged

#### Scenario: Pattern overflow prevents edits
- **WHEN** an edit would make the document exceed the compiler's 64-pattern limit
- **THEN** the server SHALL return a recoverable error identifying the overflow
- **AND** the file SHALL remain unchanged

### Requirement: Keep authored TinySprite compiler-compatible

TinySprite documents created or edited through MCP SHALL use the same text
structure and expansion semantics accepted by the compiler's TinySprite
resource reader for `msx1` and `msx2`, without changing existing compiled
sprite behavior or binary layout.

#### Scenario: Authored file compiles like an equivalent TinySprite
- **WHEN** a sprite document written through MCP has the same type and slots as an equivalent valid TinySprite file
- **THEN** compilation SHALL accept it as a `.spr` resource
- **AND** its expanded pattern and attribute layout SHALL match the compiler's existing TinySprite semantics

#### Scenario: Multi-color and MSX2 expansion is counted correctly
- **WHEN** a slot uses multiple colors or the document type is `msx2`
- **THEN** the reported hardware pattern count SHALL include all patterns emitted by the compiler expansion
- **AND** writing SHALL account for all emitted patterns against the 64-pattern limit

#### Scenario: Existing sprite behavior is unchanged
- **WHEN** existing TinySprite fixtures are compiled after this change
- **THEN** their generated sprite resources and runtime behavior SHALL remain unchanged

### Requirement: Expose compiled resource map

Compilation results and snapshots SHALL retain the ordered resources produced
by the compiler's resource manager, and `get_compilation_debug` SHALL expose
them as a `resources` array with each entry's 0-based index, workspace-relative
path, packing flag, packed size, and unpacked size.

#### Scenario: Resource map reports compiler order and indices
- **WHEN** a program using `FILE` resource directives is compiled and `get_compilation_debug` is called with its `compilationId`
- **THEN** the result SHALL include a `resources` array in compiler resource order
- **AND** each entry SHALL include `index`, `path`, `packed`, `packedSize`, and `unpackedSize`

#### Scenario: Sprite resource index matches SPRITE LOAD usage
- **WHEN** a TinySprite file is added as a `FILE` resource and the program is compiled
- **THEN** the resource map SHALL identify that sprite's 0-based resource index
- **AND** the index SHALL correspond to the order used by the compiler's resource table for `SPRITE LOAD`

#### Scenario: Resource map goes stale after resource edits
- **WHEN** a compiled program's `.spr` file is modified after compilation
- **THEN** `get_compilation_debug` SHALL report the snapshot as `compilation_stale`
- **AND** it SHALL NOT return a refreshed resource map for the stale snapshot
