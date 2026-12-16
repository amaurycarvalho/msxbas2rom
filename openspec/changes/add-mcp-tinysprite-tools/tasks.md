# Tasks

## 1. TinySprite document codec and expansion semantics

- [ ] 1.1 Add the application TinySprite document model and text codec that parses `!type`/`msx1|msx2`/`#Slot`/16x16 grids, validates rows and characters, reports slot/row diagnostics, and emits canonical text; verify with unit tests covering MSX1/MSX2 round trips, color cells, non-canonical input, and malformed files.
- [ ] 1.2 Add the compiler-compatible MSX1/MSX2 hardware-pattern expansion calculator, preserving the reader's 64-pattern truncation behavior while exposing requested/emitted counts and overflow; verify existing `ResourceSprReader` byte tests plus new parity tests for multi-color slots, quadrants, and legacy overflow files.

## 2. TinySprite workspace service and MCP tools

- [ ] 2.1 Add the TinySprite workspace service with `.spr` validation, workspace confinement, revision checks, atomic writes, create/replace behavior, and `setType`/`setSlot`/`insertSlot`/`deleteSlot` operations; verify in-memory unit tests for paths, `file_exists`, `revision_mismatch`, last-slot deletion, pattern overflow, line-ending preservation, and compilation snapshot invalidation.
- [ ] 2.2 Register `get_tiny_sprite`, `write_tiny_sprite`, and `edit_tiny_sprite` with strict schemas, complete annotations, readable/structured result envelopes, and recoverable error mapping; compose the service in `src/cli/runner/runner.cpp`; verify protocol tests for alphabetical 15-tool listing, schemas, annotations, invalid arguments, and handler behavior.
- [ ] 2.3 Extend MCP stdio integration coverage for creating, reading, and editing a TinySprite file, including error/revision/overflow cases; verify with `make -C tests/integration mcp-integration` and the new unit tests.
- [ ] 2.4 Document the TinySprite tools, canonical format expectations, and revision/pattern-limit rules in README and MCP discovery descriptions; verify the documented tool names and workflows match `tools/list` and integration behavior.

## 3. Compiled resource map

- [ ] 3.1 Capture ordered compiled resource entries (0-based index, workspace-relative path, packed flag, packed/unpacked sizes) from the compiler resource manager into `CompilationResult` and snapshots using the existing resource/path recording mechanism; verify unit tests for resource order, paths, sizes, and unchanged compilation behavior.
- [ ] 3.2 Expose the snapshot resource map as `resources` in `get_compilation_debug` while preserving `compilation_stale` checks for modified `.spr` and other dependent files; verify protocol/unit integration tests for the map and staleness.
- [ ] 3.3 Document the resource map and the agent incorporation workflow (`FILE` plus `SPRITE LOAD` index discovery) in README and MCP guidance; verify the documented fields match `get_compilation_debug` output.

## 4. End-to-end integration and quality gates

- [ ] 4.1 Add an integration scenario that creates/edits a `.spr` through MCP, adds it as a `FILE` resource in a BASIC program, compiles it, retrieves the resource index from `get_compilation_debug`, and confirms the authored TinySprite remains compiler-compatible; verify with the integration test suite and existing TinySprite compilation tests.
- [ ] 4.2 Run `make lint`, `make test-architecture`, `make -C tests/unit run`, `make -C tests/integration cli-characterization`, `make -C tests/integration mcp-integration`, and `openspec validate add-mcp-tinysprite-tools --strict`; verify all pass with no new architecture or strict-spec violations.

## Workflow follow-up

- Archive the change after the project's review requirements are satisfied.
- Verify the archived specs and active change list after archiving.
