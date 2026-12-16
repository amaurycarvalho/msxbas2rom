# Design

## Context

See `proposal.md` for motivation. The current TinySprite implementation is
`src/application/builder/resources/strategies/sprite/resource_spr_reader.cpp`:
it parses the plain-text `!type` / `msx1|msx2` / `#Slot` / 16x16 color grid
format and expands it into the compiler's binary resource layout. The current
expansion has two important properties that the authoring tools must model:

- `msx1` emits one 32-byte pattern plus a one-byte color attribute per color
  used in a slot; `msx2` repacks scanline colors into patterns with 16-byte
  per-line attributes.
- The compiler caps the resource table at 64 hardware patterns and silently
  stops once that limit is reached.

The existing MCP workspace layer (`src/application/workspace/`) already provides
canonical path confinement, text classification, content revisions, and atomic
writes, and `.spr` is classified as text. Existing line tools can edit an
existing `.spr`, but no MCP tool creates files and no tool understands slots,
grid validation, or pattern expansion. The MCP schema validator in
`src/cli/mcp/mcp_schema.cpp` supports a limited JSON Schema subset (types,
enums, required/additionalProperties, array bounds, string length, and numeric
bounds); it does not support `oneOf`/`anyOf`.

Compilation already collects symbols, diagnostics, and statistics into
`CompilationResult` and stores them in a `CompilationSnapshot`, but it does not
retain the ordered `ResourceManager` resource entries. The MCP server currently
has 12 tools and one tool (`get_compilation_debug`) for snapshot diagnostics and
statistics.

## Goals / Non-Goals

**Goals:**

- Add a compiler-compatible TinySprite document model, parser, canonical
  serializer, and expansion calculator in the application layer.
- Expose `get_tiny_sprite`, `write_tiny_sprite`, and `edit_tiny_sprite` with
  workspace confinement, revision checks, atomic writes, strict validation, and
  existing recoverable error envelopes.
- Capture and expose the ordered compiled resource map through
  `get_compilation_debug` so an agent can determine the resource index for
  `SPRITE LOAD`.
- Preserve existing TinySprite binary output, resource ordering, snapshot
  staleness, and MCP protocol behavior.

**Non-Goals:**

- A visual sprite editor, palette editor, or image import/export feature.
- Binary `.spr` files or pre-compressed `.spr.plet5` assets; these tools author
  only the TinySprite text format recognized by the compiler.
- Changing `ResourceSprReader`'s binary layout, MSX1/MSX2 sprite semantics, or
  runtime `SPRITE LOAD` behavior.
- Adding generic file deletion or arbitrary binary editing tools.
- Automatically rewriting BASIC `FILE`/`SPRITE LOAD` statements; the resource
  map makes that integration reliable while existing line tools perform source
  edits.
- Extending the MCP schema validator to support a full JSON Schema `oneOf`
  implementation unless needed by the selected tool schema.

## Decisions

### 1. Put TinySprite document logic in the application layer

Add a cohesive TinySprite module under `src/application/tinysprite/` (or an
equivalent application namespace) containing:

- a `TinySpriteDocument` DTO with type (`msx1`/`msx2`) and ordered slots, each
  slot holding 16 rows of 16 color cells;
- a codec that parses TinySprite text, serializes canonical text, validates
  structure/characters, and computes compiler hardware-pattern expansion
  including the 64-pattern cap;
- a `TinySpriteService` that resolves workspace paths, enforces `.spr`
  extension and text eligibility, checks revisions, and performs atomic writes
  through the existing `WorkspaceFileSystem` port.

This keeps parsing and validation independent of JSON, filesystem APIs, and MCP
framing. MCP handlers remain thin adapters that validate JSON arguments, call
the service, and serialize result/error envelopes.

**Alternative considered:** implement validation inside `mcp_tool_handlers.cpp`.
That would duplicate TinySprite rules in the outer layer and make it harder to
test and keep in sync with the compiler reader.

### 2. Share expansion semantics with `ResourceSprReader` without changing its output

Extract the expansion algorithm into a reusable component used by both the
authoring codec and `ResourceSprReader`, or keep the reader as the oracle and
add exact byte-parity tests against the codec's expected output. The expansion
result must distinguish emitted patterns from requested patterns so that:

- `ResourceSprReader` continues its existing behavior for legacy files over the
  64-pattern cap (emit the first 64 patterns, matching current fixtures);
- authoring tools report overflow and reject new writes/edits that would exceed
  64 patterns.

Existing exact-byte tests for MSX1, MSX2, uppercase/lowercase hex, quadrants,
and the 64-pattern fixture must continue to pass. If a shared extraction cannot
be made behavior-identical, keep the existing reader unchanged and enforce
parity with a dedicated compatibility test suite rather than risking a compiler
regression.

### 3. Canonical text and strict authoring validation

The parser accepts the TinySprite text structure recognized by the compiler:
case-insensitive `!type`, `msx1`/`msx2`, slot headers beginning with `#`, and
16 non-empty 16-character grid rows per slot. Unlike the current permissive
reader, authoring validation rejects malformed row lengths, unknown characters,
and missing rows with slot/row diagnostics instead of silently treating bad
cells as transparent.

Writers emit canonical text:

- `!type` followed by lowercase `msx1` or `msx2`;
- sequential `#Slot 0`, `#Slot 1`, ... headers;
- 16 rows per slot, each exactly 16 characters;
- `.` for transparent/color 0 and uppercase hex digits for colors 1-15;
- new files use LF line endings; edits/replacements preserve the existing
  document's detected newline convention and final-newline state when possible.

Slot indexes are 0-based in tool inputs and results. Reading an existing
non-canonical but structurally valid file is allowed and reports warnings when
useful; writing normalizes it.

### 4. Tool contracts use flat, strict schemas compatible with the current validator

Because the MCP schema validator does not implement `oneOf`, `edit_tiny_sprite`
uses a strict `operation` object with a `kind` enum and optional fields, then
performs operation-specific required-field checks in the application handler.
This follows the existing `breakpoints`/`input` schema pattern.

Proposed schemas:

- `get_tiny_sprite`: required `path`; optional 0-based `slot`. Returns `ok`,
  `path`, `revision`, `type`, `slotCount`, `hardwarePatterns`,
  `patternLimit` (64), `slots` (each with `index`, `rows`, `colors`,
  `hardwarePatterns`), and `warnings`.
- `write_tiny_sprite`: required `path`, `type` (`msx1`/`msx2`), and `slots`
  (1-64 entries, each `{rows}` with 16 strings); optional `expectedRevision`.
  Existing files require a matching revision; a missing revision returns
  recoverable `file_exists` without writing.
- `edit_tiny_sprite`: required `path` and `operation`; optional
  `expectedRevision`. Operations are `setType`, `setSlot`, `insertSlot`, and
  `deleteSlot`, with 0-based slot positions and 16-row grids for slot writes.

Annotations: `get_tiny_sprite` is read-only, non-destructive, idempotent;
`write_tiny_sprite` and `edit_tiny_sprite` are non-read-only, destructive, and
non-idempotent. All are closed-world (`openWorldHint: false`). Semantic errors
use the existing recoverable `motivo`/`detalhe`/`dica` envelope; schema
violations remain `isError: true`.

### 5. Reuse workspace services for safety and invalidation

Paths go through `WorkspacePathResolver`, writes use
`WorkspaceFileSystem::writeTextAtomic`, and revisions use the existing
`contentRevision` model. `.spr` must be a regular text file with the `.spr`
extension (case-insensitive). Binary/generated classification and escaping
paths are refused before any read or write. Because writes change the file
content revision, existing compilation snapshot staleness checks automatically
mark compilations that used the edited `.spr` as `compilation_stale`.

### 6. Capture resource metadata from the compiler resource manager

Add a `CompilationResourceEntry` DTO (`index`, workspace-relative `path`,
`packed`, `packedSize`, `unpackedSize`) to the application compilation result
and snapshot. Populate entries from `ResourceManager::resources` in registration
order after the resource build, using the existing resource recording/path
resolution mechanism to obtain workspace-relative paths rather than reparsing
BASIC directives. `get_compilation_debug` returns these entries as `resources`.
This exposes the compiler's actual resource-table index, including `FILE`,
`TEXT`, `BLOAD`, and `INCLUDE`-provided resources, without duplicating parser
logic.

Existing snapshot staleness checks remain the authority for changed resource
files; the resource map is read from the snapshot only when fresh.

## Risks / Trade-offs

- **[Risk] Authoring expansion diverges from the compiler reader** -> Mitigate
  with shared expansion code where practical and byte-parity tests for both
  MSX1 and MSX2 multi-color layouts, including the 64-pattern cap. Keep reader
  output unchanged for legacy fixtures.
- **[Risk] Rejecting writes over 64 patterns differs from the reader's silent
  truncation** -> Mitigate by reporting overflow on reads with warnings and
  rejecting only new mutations with a recoverable error that names the limit;
  preserve reader truncation for compatibility.
- **[Risk] Tool output can be large for a 64-slot document** -> Mitigate with
  the optional `slot` filter, bounded slot count, and canonical compact rows;
  clients can page by slot if needed.
- **[Risk] Resource index can change when resource directives are inserted
  before an existing sprite** -> Mitigate by exposing the recompiled map after
  source edits and documenting that the map is snapshot-based and stale-checked;
  agents must use the index from the fresh compilation.
- **[Risk] Strict parser rejects a file the compiler would accept accidentally**
  -> Mitigate by accepting the documented TinySprite grammar and reporting
  precise diagnostics; existing line tools remain available for raw inspection
  or manual repair.
- **[Risk] C++11 build and clean architecture checks** -> Keep new modules in
  application/infrastructure boundaries, inject collaborators through
  constructors/`CompilationRequest`, and add architecture/file-adapter test
  coverage alongside headless unit tests.

## Migration Plan

No data migration is required. Existing `.spr` and `.spr.plet5` resources keep
working through the unchanged compiler path. The new tools are additive to the
MCP tool list, and the existing `get_compilation_debug` result gains an
additive `resources` field. If rollback is required, remove the three tool
registrations/handlers and the resource map field without changing stored
sprite files or the MCP protocol version.
