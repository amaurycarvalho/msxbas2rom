# Proposal

## Why

MCP clients can currently edit `.spr` files only as generic text lines, and
there is no MCP tool to create a new TinySprite file. The compiler's TinySprite
reader has strict structural and pattern-budget rules that generic line editing
does not validate, and incorporating a sprite into a program requires knowing
its compiled resource index, which today depends on manually counting resource
directives. This makes agent-driven sprite authoring error-prone and prevents
the agent from reliably creating, editing, and incorporating TinySprite assets
on its own.

## What Changes

- Add MCP tools to read, create/replace, and semantically edit TinySprite `.spr`
  text documents: `get_tiny_sprite`, `write_tiny_sprite`, and
  `edit_tiny_sprite`.
- Validate TinySprite syntax and dimensions strictly, normalize output to the
  canonical text format accepted by the compiler, and report the expanded
  hardware pattern count and the 64-pattern limit before writing.
- Use workspace-confined paths, atomic writes, content revisions, and
  `expectedRevision` checks so sprite edits preserve existing safety guarantees
  and invalidate affected compilation snapshots.
- Preserve the existing compiler binary layout and sprite behavior while
  sharing or parity-testing TinySprite parsing/expansion semantics with
  `ResourceSprReader`.
- Capture the ordered compiled resource list in compilation results/snapshots
  and expose it through `get_compilation_debug` so agents can obtain the exact
  resource index for `FILE`/`SPRITE LOAD` incorporation rather than counting
  directives manually.
- Add unit, MCP integration, and schema/spec coverage for sprite tools, resource
  map exposure, error envelopes, revisions, workspace confinement, and
  compiler compatibility.

## Capabilities

### New Capabilities

### Modified Capabilities

- `mcp-server`: Adds TinySprite authoring tools (`get_tiny_sprite`,
  `write_tiny_sprite`, `edit_tiny_sprite`) and exposes the compiled resource map
  with resource indices through `get_compilation_debug`.

## Impact

Affected code includes `src/application/mcp/`, `src/application/workspace/`,
`src/application/builder/resources/`, `src/application/compilation/`,
`src/cli/mcp/`, and composition wiring in `src/cli/runner/runner.cpp`, plus
related unit/integration tests and MCP documentation. The MCP protocol revision
and existing 12 tools remain compatible; the tool list grows to 15 tools.
`ResourceSprReader` output must remain byte-compatible for existing TinySprite
fixtures. No new runtime dependency or network transport is introduced.
