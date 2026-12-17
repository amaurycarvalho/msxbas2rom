# Proposal

## Why

The compiler recognizes MSX Tile Forge screen resources (`.SC4Pal`, `.SC4Tiles`, `.SC4Super`, `.SC4Map`) and loads them with `CMD MTF`, but the MCP server can only manipulate them as opaque binary files. Generic line and search tools refuse binary content, and authoring requires following strict binary layouts and cross-file rules: the `.SC4Map` reader derives and loads a same-basename `.SC4Super`, map indices switch from one to two bytes when supertile count exceeds 255, and tile or supertile index changes must preserve references in sibling files. This makes autonomous creation, editing, and incorporation of screen assets error-prone even though `get_compilation_debug` now exposes the compiled resource map for `FILE`/`CMD MTF` integration.

## What Changes

- Add MCP authoring tools for MSX Tile Forge screen resources, following the existing TinySprite `get_*`, `write_*`, and `edit_*` pattern:
  - `get_mtf_palette`, `write_mtf_palette`, `edit_mtf_palette`
  - `get_mtf_tileset`, `write_mtf_tileset`, `edit_mtf_tileset`
  - `get_mtf_supertiles`, `write_mtf_supertiles`, `edit_mtf_supertiles`
  - `get_mtf_map`, `write_mtf_map`, `edit_mtf_map`
- Add compiler-compatible binary codecs and strict validation for `.SC4Pal`, `.SC4Tiles`, `.SC4Super`, and `.SC4Map`, including canonical extension and same-basename sibling rules, tile/supertile/map bounds, reserved header bytes, and map index-width consistency.
- Enforce cross-file integrity: map reads and writes validate the sibling `.SC4Super`; tile and supertile mutations that shift indices or cross the 255-supertile index-width boundary update or refuse to break sibling `.SC4Super`/`.SC4Map` files and report affected revisions.
- Use workspace confinement, content revisions, `expectedRevision` checks, optimistic conflict handling, and atomic binary writes; classify the four MTF extensions as binary so generic text tools continue to reject them.
- Support agent-driven incorporation through existing tools: write the MTF component files, add `FILE` directives and `CMD MTF` calls with existing line tools, compile with `compile_program`, and read resource indices from `get_compilation_debug`'s `resources` array. The `.SC4Super` sibling must exist beside `.SC4Map` and is not added as a `FILE` resource.
- Preserve the compiler's existing MTF resource layouts and runtime `CMD MTF` behavior; do not auto-edit BASIC source or add visual editor features.
- Add unit, codec-parity, compilation-compatibility, MCP schema/protocol, and integration coverage plus MCP documentation and OpenSpec specs.

## Capabilities

### New Capabilities

- `mtf-authoring`: Defines the MSX Tile Forge binary document model, validation, canonical serialization, sibling consistency rules, and mutation semantics for palette, tileset, supertile, and map resources.

### Modified Capabilities

- `mcp-server`: Adds MCP tools for reading, creating/replacing, and semantically editing MSX Tile Forge screen resources with strict schemas, annotations, workspace confinement, revisions, and recoverable error envelopes.

## Impact

Affected code includes a new `src/application/mtf/` module, `src/application/workspace/` (binary atomic writes and file classification), `src/cli/mcp/` tool registration/handlers, composition wiring in `src/cli/runner/runner.cpp`, and related unit/integration tests and README MCP documentation. The MCP protocol revision and existing tools remain compatible; `tools/list` grows from 15 to 27 tools. No new runtime dependency, network transport, compiler binary layout change, or MSX runtime behavior change is introduced.
