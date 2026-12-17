# Design

## Context

See `proposal.md` and the `mcp-server` delta spec for the required behavior. The MCP server centralizes tool dispatch, validation, workspace path resolution, search, compilation option mapping, and specialized TinySprite/MTF services. Capture Tcl scripts are maintained under `.opencode/skills/msx-memory-debug-skill/scripts/` and embedded into `src/infrastructure/emulator/embedded_debug_assets.h` at build time.

## Goals / Non-Goals

**Goals:**
- Keep path confinement, error envelopes, and capture asset compatibility enforced at shared boundaries.
- Preserve existing directory search and existing `outputPath` field name to avoid breaking clients.
- Keep tests architecture-compliant and headless.

**Non-Goals:**
- Renaming `outputPath` to `outputDirectory`.
- Auto-creating compile output directories.
- Detecting openMSX/Tcl versions at runtime or adding fast-fail log parsing.
- Rejecting directory paths in `search_source`.

## Decisions

- **Tcl synchronization**: edit the canonical script and regenerate the embedded header via `scripts/embed_debug_assets.py`. Alternative: patch only the header, rejected because the asset parity test enforces equality.
- **Legacy initialize ordering**: check `initialize` before per-request `_meta` validation in `McpDispatcher::handleLine`, after request/id/method validation. Alternative: keep metadata validation first, rejected because legacy clients omit `_meta` and must receive `-32601` naming `2026-07-28`.
- **Validation envelope unification**: schema validation in the dispatcher and `validationOutcome` in handlers both produce recoverable structured errors without `isError`. Alternative: only change schema validation, rejected to follow the approved rule that `isError` is reserved for untreated internal failures.
- **Path control-character policy**: add a small policy helper and call it at the start of `WorkspacePathResolver::resolvePath`, before normalization/canonicalization. Alternative: validate in each service, rejected because every path tool already funnels through the resolver.
- **Search explicit file handling**: classify an explicit regular file before scanning and return the same `generated_file`/`binary_file` errors as workspace line tools; keep recursive directory scanning with skipping. Alternative: reject directories, rejected because the spec requires recursive directory search.
- **Compile output directory validation**: reject non-existing or non-directory `outputPath` in the mapper with `invalid_output_path` and document the field. Alternative: create directories implicitly, rejected to match CLI behavior and avoid implicit writes.
- **Write tool revision documentation**: add schema property descriptions and align write-tool descriptions/hints. Alternative: only rely on error hints, rejected because agents inspect schemas before calling.

## Risks / Trade-offs

- [Clients relying on `isError` for schema failures] -> Docs/spec updated to make recoverable validation envelopes explicit; internal failures still set `isError`.
- [Tcl byte fidelity when removing `-encoding binary`] -> Use `-translation binary` as recommended by openMSX/Tcl and verify binary artifact tests.
- [Existing tests assert old contracts] -> Update assertions for validation errors, explicit binary search, and output directory validation; keep domain/internal distinctions covered.
