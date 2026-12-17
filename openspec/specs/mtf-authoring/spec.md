# mtf-authoring Specification

## Purpose
Defines the MSX Tile Forge binary document model, validation, cross-file consistency, and mutation semantics so authored palette, tileset, supertile, and map resources remain compatible with the compiler's MTF readers and runtime commands.

## Requirements

### Requirement: Support MSX Tile Forge palette documents

The system SHALL model `.SC4Pal` documents as four reserved zero bytes followed by 16 RGB entries of three bytes each, with every channel in `0..7`. Authors may write the four reserved bytes as zero and SHALL NOT preserve arbitrary nonzero reserved data.

#### Scenario: Palette round-trips through the authoring codec
- **WHEN** a palette document with 16 valid RGB entries is serialized and parsed again
- **THEN** the resulting document SHALL contain the same 16 colors in the same order
- **AND** the serialized bytes SHALL be 52 bytes with the first four bytes zero

#### Scenario: Invalid palette data is rejected
- **WHEN** a palette document contains a channel outside `0..7` or does not contain exactly 16 colors
- **THEN** the system SHALL reject the document with a validation error
- **AND** no file SHALL be modified

### Requirement: Support MSX Tile Forge tileset documents

The system SHALL model `.SC4Tiles` documents with a five-byte header containing the tile count byte (`0` means 256), the project tile limit byte (`0` means 256), and three reserved zero bytes, followed by `N * 8` pattern bytes and `N * 8` color bytes. Each tile SHALL be exposed as eight rows with an 8-bit pattern (most significant bit leftmost) and foreground/background palette indices in `0..15`.

#### Scenario: Tileset survives a binary round-trip
- **WHEN** a tileset with valid tile patterns and row colors is serialized and parsed again
- **THEN** the header counts, pattern bytes, and color nibbles SHALL match the input
- **AND** reading and rewriting an unmodified canonical file SHALL be byte-identical

#### Scenario: Tile count and limit encoding handles 256
- **WHEN** a tileset contains 256 tiles and a 256-tile project limit
- **THEN** both header count bytes SHALL be written as `0`
- **AND** the file SHALL contain 256 pattern blocks and 256 color blocks

#### Scenario: Invalid tileset structure is rejected
- **WHEN** a tileset is truncated, has mismatched pattern/color block counts, exceeds 256 tiles, or uses a row color outside `0..15`
- **THEN** the system SHALL reject it with a validation error
- **AND** no file SHALL be modified

### Requirement: Support MSX Tile Forge supertile documents

The system SHALL model `.SC4Super` documents with a one-byte count for `1..255` or a three-byte count (`0` followed by little-endian 16-bit count) for `256..65535`, width and height bytes, a little-endian 16-bit project limit (`0xFFFF` means 65535), two reserved zero bytes, and `count * width * height` tile indices. Each supertile SHALL be exposed as a `height` by `width` grid of tile indices in `0..255`.

#### Scenario: Supertiles round-trip with single-byte and three-byte counts
- **WHEN** a supertile document with 17 supertiles is serialized and parsed again
- **THEN** the count SHALL be encoded as one byte and the grid dimensions SHALL be preserved
- **WHEN** a supertile document with 256 or more supertiles is serialized and parsed again
- **THEN** the count SHALL use the three-byte form and all supertile grids SHALL be preserved

#### Scenario: Invalid supertile structure is rejected
- **WHEN** a supertile document has zero count, dimensions outside `1..32`, a tile index outside `0..255`, or a size inconsistent with its header
- **THEN** the system SHALL reject it with a validation error
- **AND** no file SHALL be modified

### Requirement: Support MSX Tile Forge map documents with sibling supertiles

The system SHALL model `.SC4Map` documents with little-endian 16-bit width and height, four reserved zero bytes, and `width * height` supertile indices. Map indices SHALL use one byte when the sibling `.SC4Super` uses a one-byte count and two little-endian bytes when it uses a three-byte count. A map SHALL use the same workspace directory and basename as its sibling `.SC4Super`.

#### Scenario: Map uses the sibling supertile index width
- **WHEN** a map is authored beside a `.SC4Super` with 17 supertiles
- **THEN** map cells SHALL be serialized as one-byte supertile indices
- **WHEN** a map is authored beside a `.SC4Super` with 256 or more supertiles
- **THEN** map cells SHALL be serialized as two-byte little-endian supertile indices

#### Scenario: Map requires a valid sibling supertile document
- **WHEN** a map operation is requested without a readable same-basename `.SC4Super`
- **THEN** the system SHALL reject the operation with a sibling-missing error
- **AND** no map file SHALL be modified

#### Scenario: Map values are validated against the sibling supertiles
- **WHEN** a map write or edit contains a supertile index outside the sibling supertile count
- **THEN** the system SHALL reject the operation with an index-out-of-range error
- **AND** no map file SHALL be modified

### Requirement: Validate MTF documents against authoring and compiler limits

The system SHALL validate palette, tileset, supertile, and map inputs before writing, including counts, dimensions, index ranges, reserved bytes, and sibling metadata. Dimensions SHALL be within palette channels `0..7`, tile counts and limits `1..256`, supertile counts and limits `1..65535`, supertile grid dimensions `1..32`, and map dimensions `1..1024`. Documents whose expanded map resource cannot fit the compiler's block limit SHALL be refused with a compiler-compatibility error.

#### Scenario: Out-of-range dimensions are refused before writing
- **WHEN** a write or edit requests a supertile grid larger than `32`, a map dimension larger than `1024`, or a tile limit outside `1..256`
- **THEN** the system SHALL return a recoverable validation error
- **AND** no file SHALL be modified

#### Scenario: Oversized expanded map is refused
- **WHEN** a map's tile-expanded width would make a compiled map line exceed the compiler resource block limit
- **THEN** the system SHALL refuse the mutation with a compiler-compatibility error
- **AND** no file SHALL be modified

### Requirement: Keep sibling references consistent across MTF mutations

The system SHALL keep sibling references consistent when tiles or supertiles are inserted, deleted, or cross the 255-supertile index-width boundary. Referenced deletions SHALL require an explicit replacement, and ambiguous sibling rewrites SHALL be refused without partial changes.

#### Scenario: Inserting a tile updates sibling supertile references
- **WHEN** a tile is inserted at index `2` and a sibling `.SC4Super` references tile `2` or higher
- **THEN** those tile references SHALL be incremented by one
- **AND** the result SHALL report the updated sibling `.SC4Super` path and revision

#### Scenario: Deleting a referenced tile is refused without replacement
- **WHEN** a tile referenced by a sibling `.SC4Super` is deleted without a replacement tile
- **THEN** the system SHALL return a referenced-item error
- **AND** neither file SHALL be modified

#### Scenario: Supertile insertion shifts sibling map references
- **WHEN** a supertile is inserted at index `N` and a sibling `.SC4Map` references supertile `N` or higher
- **THEN** those map references SHALL be incremented by one
- **AND** the result SHALL report the updated sibling `.SC4Map` path and revision

#### Scenario: Deleting a referenced supertile requires replacement
- **WHEN** a supertile referenced by a sibling `.SC4Map` is deleted without a replacement supertile
- **THEN** the system SHALL return a referenced-item error
- **AND** neither file SHALL be modified

#### Scenario: Crossing the supertile index-width boundary keeps the map valid
- **WHEN** inserting a supertile changes the count from 255 to 256
- **THEN** the sibling map SHALL be rewritten with two-byte supertile indices and shifted references
- **OR** the operation SHALL be refused without modifying either file
- **AND** a successful result SHALL report the updated sibling map revision

### Requirement: Preserve compiler compatibility for authored MTF resources

Authored `.SC4Pal`, `.SC4Tiles`, `.SC4Super`, and `.SC4Map` files SHALL use the same binary layouts and semantics accepted by the compiler's existing resource readers for `CMD MTF`, without changing runtime resource behavior. Existing valid fixtures SHALL remain readable and byte-compatible.

#### Scenario: Authored resources compile like equivalent fixtures
- **WHEN** a palette, tileset, supertile, and map authored through the model are referenced by `FILE` directives in a program using `CMD MTF`
- **THEN** compilation SHALL accept all three `FILE` resources and load the sibling `.SC4Super` through the map reader
- **AND** the resulting compiled resource layout SHALL match the compiler's existing MTF semantics

#### Scenario: Authored map expansion matches the compiler reader
- **WHEN** an authored map with supertiles and multiple rows is loaded by the compiler map reader
- **THEN** the expanded tile rows, line links, and width/height header SHALL match the reader's existing expansion rules

#### Scenario: Existing MTF fixtures remain valid
- **WHEN** existing `.SC4Pal`, `.SC4Tiles`, `.SC4Super`, and `.SC4Map` fixtures are read through the authoring model
- **THEN** they SHALL parse successfully
- **AND** reserializing unmodified canonical fixtures SHALL produce the same bytes
