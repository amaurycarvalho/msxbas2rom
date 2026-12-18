# Embedded MCP Server Guide

MSXBAS2ROM includes an embedded Model Context Protocol (MCP) server over stdio.
It lets AI coding agents compile and edit MSX-BASIC programs, inspect compiler
diagnostics and resources, author assets, capture emulator memory, and consult
an embedded offline reference for the compiler language. The server opens no
network ports and does not fetch external documentation.

## Manual activation

Start the server directly from a terminal or from an MCP client:

```bash
msxbas2rom --mcp --workspace /path/to/project [--mcp-config /path/to/config.json]
```

- `--workspace <dir>` selects the workspace root. It is optional and defaults
  to the current working directory. It is valid only together with `--mcp`.
- `--mcp-config <file>` optionally loads trusted startup JSON configuration
  once when the server starts. It is valid only together with `--mcp`; the
  server does not auto-discover configuration files in the workspace. Missing,
  malformed, schema-invalid, or conflicting files report an error on `stderr`
  and exit non-zero before serving requests.
- In MCP mode the process reads newline-delimited JSON-RPC 2.0 messages from
  `stdin`, writes only valid MCP JSON-RPC messages to `stdout`, sends logs and
  diagnostics to `stderr`, and exits with status 0 when `stdin` closes.
- Compile-only CLI options and positional source files are rejected in MCP
  mode. Start a separate MCP process per workspace.

## Configuring an MCP client manually

Configure your client to launch the binary as a stdio MCP server. The exact
configuration file depends on the client; the values are:

- command: absolute path to `msxbas2rom` (or `msxbas2rom` on `PATH`)
- arguments: `--mcp`, optionally `--workspace /path/to/your/project` and
  `--mcp-config /path/to/config.json`
- environment: none required; optional openMSX variables are described below
  and override matching JSON fields

Generic stdio configuration example:

```json
{
  "mcpServers": {
    "msxbas2rom": {
      "command": "/path/to/msxbas2rom",
      "args": ["--mcp", "--workspace", "/path/to/project"]
    }
  }
}
```

The server implements modern MCP protocol revision `2026-07-28` with stateless
per-request metadata: clients must send
`_meta.io.modelcontextprotocol/protocolVersion` and
`_meta.io.modelcontextprotocol/clientCapabilities` with every request, and use
`server/discover` and `tools/list` to verify the connection. For compatibility
with legacy stdio clients such as opencode, a connection that starts with the
legacy `initialize` handshake is also supported. Initialization accepts
protocol versions `2024-11-05`, `2025-03-26`, `2025-06-18`, `2025-11-25`, and
`2026-07-28`, echoing the requested version; any other legacy `initialize`
version negotiates to `2025-11-25` with a valid result. Legacy requests after
the handshake omit per-request `_meta`, and legacy responses omit the
modern-only `resultType`, `ttlMs`, and `cacheScope` fields. After a connection
has used modern per-request metadata, `initialize` is rejected with `-32601`.

## Having a coding agent configure and activate the server

An agent can configure and activate the server itself. Give it instructions
similar to the following and confirm the executable path and workspace root:

```text
Configure and activate the msxbas2rom embedded MCP server over stdio for this
project. Use the msxbas2rom executable and start it with:
  msxbas2rom --mcp --workspace <project-root>
Register that command in your MCP client configuration, restart/reconnect the
client if required, then verify server/discover and tools/list. Before writing
or editing MSX-BASIC source, call get_compiler_reference (overview, sections,
or name lookup) so you use only syntax supported by this compiler. Use
compile_program and get_compilation_debug to validate the program and find
resource indices.
```

Suggested agent checklist:

1. Locate the `msxbas2rom` binary and choose the project workspace directory.
2. Register or launch `msxbas2rom --mcp --workspace <project-root>` (optionally
   adding `--mcp-config <file>`) as a stdio MCP server; do not use HTTP/SSE or
   network transports.
3. Verify the connection with `server/discover` and `tools/list` (28 tools).
4. Call `get_compiler_reference` to inspect supported statements, functions,
   special `CMD` commands, data types, limitations, and output formats.
5. Edit workspace files through line/search tools (or specialized asset tools),
   compile with `compile_program`, and inspect diagnostics/symbols/resources.
6. Recompile after source or resource changes instead of relying on stale
   compilation handles.

### Configuring openMSX with a JSON file for `--mcp-config`

An agent can also configure the openMSX launcher through a JSON file passed to
`--mcp-config`. The running MCP server exposes the same guidance offline via
`get_compiler_reference` with `section: "openmsxSetup"`; `server/discover`
instructions and the `emulator_not_found` capture error hint point agents to
that section. Give an agent instructions similar to the following:

```text
Configure openMSX for the msxbas2rom embedded MCP server using a JSON file and
launch the server with --mcp-config.

1. Inspect this machine to detect the openMSX installation: look for a native
   openMSX executable on PATH (or in common install locations), or a Flatpak
   application such as org.openmsx.openMSX. Ask the user only when the choice
   or paths are ambiguous, and respect their preferences.
2. Create a JSON configuration file (for example .mcp-openmsx.json) with
   "version": 1 and a "tools.openmsx" object. Use either "executable" plus
   optional "args", or "flatpakApp", never both in the same file. Optionally
   add "settingsPath"; a relative path is resolved from the JSON file's
   directory, and "~" is not expanded. Example for a native executable:
   {
     "version": 1,
     "tools": {
       "openmsx": {
         "executable": "openmsx",
         "args": ["-ext", "fmpac"],
         "settingsPath": "settings.xml"
       }
     }
   }
   For a Flatpak installation use only "flatpakApp" (for example
   "flatpakApp": "org.openmsx.openMSX") and no "executable" or "args".
3. Validate the JSON syntax and schema before launching: required integer
   "version": 1, correct value types, no unknown fields, and no
   "flatpakApp" combined with "executable" or "args".
4. Register and launch the server as a stdio MCP server with:
     msxbas2rom --mcp --workspace <project-root> --mcp-config <config.json>
5. Verify the connection with server/discover and tools/list (expect 28 tools).
   Environment variables (OPENMSX_EXECUTABLE, OPENMSX_ARGS, OPENMSX_FLATPAK_APP,
   MSX_DEBUG_SETTINGS) override matching JSON fields per field. An invalid
   configuration prints a diagnostic on stderr and exits non-zero before the
   server serves MCP requests; fix the file and restart the server.
```

Native executable JSON example:

```json
{
  "version": 1,
  "tools": {
    "openmsx": {
      "executable": "openmsx",
      "args": ["-ext", "fmpac"],
      "settingsPath": "settings.xml"
    }
  }
}
```

Flatpak JSON example (do not combine `flatpakApp` with `executable` or `args`):

```json
{
  "version": 1,
  "tools": {
    "openmsx": {
      "flatpakApp": "org.openmsx.openMSX",
      "settingsPath": "settings.xml"
    }
  }
}
```

Launch example:

```bash
msxbas2rom --mcp --workspace <project-root> --mcp-config <config.json>
```

## Compiler reference tool (offline)

`get_compiler_reference` provides a compact reference embedded in the binary.

- No arguments returns the `overview` section, available sections, and counts.
- `section` selects `overview`, `msxBasic`, `statements`, `functions`,
  `specialCommands`, `dataTypes`, `limitations`, `formats`, or `openmsxSetup`.
- `openmsxSetup` returns embedded agent guidance for detecting openMSX,
  creating and validating a `--mcp-config` JSON file, launching the server,
  verifying the connection, and environment-variable precedence; it notes
  that configuration changes require restarting the server.
- `name` performs a case-insensitive lookup by statement/function/`CMD` name
  or alias (`?`, `_`, `SPACE$`/`SPC`, `USR0`-`USR9`, and `CMD MTF` style names).
- Command and function entries include purpose, syntax, parameters, aliases,
  notes, category, and support status.
- The catalog is compiled into the server: it requires no workspace files,
  external documents, internet access, or network requests.
- Browse sections for general guidance and use `name` when editing a specific
  statement or function; unknown names return a recoverable
  `reference_not_found` error.

## Protocol, results, and errors

- In modern protocol mode, every result carries `resultType: "complete"` and
  `_meta.io.modelcontextprotocol/serverInfo`; `server/discover` and
  `tools/list` include `ttlMs` and `cacheScope`. Legacy-mode responses omit
  `resultType`, `ttlMs`, and `cacheScope` while preserving content, structured
  content, and error envelopes.
- `tools/list` returns all 28 tools in deterministic alphabetical order with
  title, description, strict input schema (`additionalProperties: false`), and
  annotations (`readOnlyHint`, `destructiveHint`, `idempotentHint`,
  `openWorldHint`).
- Modern requests with unsupported protocol versions return JSON-RPC `-32022`
  with `data.supported` and `data.requested`. A first-request legacy
  `initialize` handshake echoes a supported version and negotiates any
  unrecognized version to `2025-11-25`; on a connection that has already used
  modern metadata, `initialize` and unknown methods return `-32601`, with
  `initialize` diagnostics naming `2026-07-28`. Invalid tool arguments return
  a structured recoverable validation error without `isError`.
- Recoverable domain errors and agent-correctable validation errors use
  `structuredContent` with `ok: false`, `motivo`, `detalhe`, and `dica`;
  `isError` is not set for them and is reserved for untreated internal
  failures.
- Requests can be cancelled with `notifications/cancelled`; stdout remains
  valid JSON-RPC only and diagnostics stay on stderr.

## Workspace path and editing rules

- Tool paths are workspace-relative. Relative paths resolve against the
  referencing file directory first and then the workspace root, are
  canonicalized (including symlinks and `..`), and must stay within the
  workspace. Escaping paths and paths containing control characters such as
  NUL bytes are rejected with a recoverable `invalid_path` error.
- Compilation references (`INCLUDE`, `FILE`, `BLOAD`, and companion resources)
  follow the same workspace policy. Compilation output paths are also confined
  to the workspace.
- Text line tools use 1-based physical lines, preserve line endings, validate
  optional `expectedRevision` values, refuse binary/generated files, and reject
  lines exceeding the 254-byte compiler source model.
- Writes are atomic through same-directory temporary files. Workspace and
  specialized resource tools return content revisions; stale revisions fail
  recoverably without modifying files.
- Generated artifacts (`.rom`, `.noi`, `.omds`, `.cdb`, `.symbol`, `.elf`) and
  binary resources are refused by generic line tools. Use specialized tools for
  TinySprite and MSX Tile Forge formats.

## Compilation and snapshots

- `compile_program` requires a workspace `path` and accepts typed options:
  `compileMode` (`plain`, `ascii8`, `ascii16`, `ascii16x`, `konami4`,
  `konamiSCC`), `auto`, `inputPath`, `outputPath`, `pinGameGraphics`,
  `forceOverflowModules`, `symbols` (`none`, `noi`, `omds`, `symbol`, `cdb`,
  `elf`), `lineNumbers`, `debug`, and `quiet`. `outputPath` must be an
  existing directory inside the workspace; missing or non-directory paths
  return `invalid_output_path`. Deprecated options such as `pcode`, `turbo`,
  and `noStripRemLines` are rejected.
- Successful compilation returns a `compilationId`, artifact metadata,
  statistics, diagnostics, and symbol metadata. Artifact metadata includes
  `entryAddress` from the cartridge header INIT field when available, suitable
  for passing as `programStartAddress` to `capture_msx_memory`. Failed
  compilation also returns a `compilationId` with `ok: false` and recoverable
  diagnostics.
- Snapshots are held in memory for one hour with at most eight handles and are
  lost when the server restarts. No implicit active program exists; inspection
  tools require the explicit `compilationId`.
- `get_symbols` and `get_compilation_debug` report `compilation_stale` if any
  recorded dependency changed after compilation. Recompile to refresh.
- `get_compilation_debug` includes a `resources` array in compiler resource
  order with each entry's 0-based `index`, workspace-relative `path`, `packed`
  flag, `packedSize`, and `unpackedSize`. Use these indices for `CMD MTF` and
  `SPRITE LOAD`; stale snapshots do not return a refreshed resource map.

## Complete tool catalog (28 tools)

Compilation and inspection:

- `compile_program` — compile a workspace MSX-BASIC source with typed CLI
  options; returns a `compilationId`, artifact metadata, statistics, and
  diagnostics.
- `get_symbols` — paginated/filterable symbols from a compilation snapshot.
- `get_compilation_debug` — diagnostics, statistics, and ordered resource map
  from a compilation snapshot.
- `get_compiler_reference` — read the embedded offline compiler language
  reference and command/function/`CMD` documentation.

Text editing and search:

- `get_line`, `get_lines` — read physical lines with revision and pagination.
- `set_line`, `insert_line`, `delete_line` — atomic line edits with optional
  `expectedRevision`.
- `search_source` — bounded deterministic regex search over workspace text,
  recursively for directory paths while skipping generated and binary files.
  An existing directory with no searchable text files returns `ok: true` with an
  empty `matches` list and `scannedFiles: 0`. An explicit generated or binary
  file path returns a recoverable `generated_file` or `binary_file` error
  instead of an empty success.
  Patterns are limited to 256 bytes; backreferences, lookarounds, named groups,
  and nested or ambiguous quantifiers are rejected. Results are capped at 500
  matches per page (default 100) with bounded scanned lines/bytes.

TinySprite authoring:

- `get_tiny_sprite` — read a workspace `.spr` TinySprite document: `msx1`/`msx2`
  type, 0-based 16x16 slot grids, colors used per slot, content revision,
  hardware pattern count, and 64-pattern limit. Pass `slot` for one slot;
  overflow is reported in `warnings` without modifying the file.
- `write_tiny_sprite` — create/replace a `.spr` from declared type and 1-64
  slots using canonical text; replacing an existing file requires the current
  `expectedRevision` (documented in the tool description and schema; missing
  revisions return `file_exists`); invalid grids, wrong/escaping paths, and
  documents over 64 patterns are refused.
- `edit_tiny_sprite` — semantic `setType`, `setSlot`, `insertSlot`, or
  `deleteSlot` edits preserving untouched slots and line endings; deleting the
  last slot, stale revisions, and overflow are refused.
- Canonical text starts with `!type`, then `msx1` or `msx2`, sequential
  `#Slot N` headers, and 16 rows of 16 `.`/hex cells per slot. New files use
  LF; edits preserve existing newline/final-newline conventions.
- Incorporate a sprite with `FILE "sprite.spr"`, compile, read its 0-based
  resource index from `get_compilation_debug`'s `resources`, and use it with
  `SPRITE LOAD`. Edits make compilation snapshots report `compilation_stale`.

MSX Tile Forge (MTF) authoring:

- `get_mtf_palette`, `write_mtf_palette`, `edit_mtf_palette` — read,
  create/replace, and semantically edit `.SC4Pal` palettes (4 reserved zero
  bytes plus 16 RGB entries with channels `0..7`). Palette edits support
  `setColor` and `setColors` and preserve untouched entries.
- `get_mtf_tileset`, `write_mtf_tileset`, `edit_mtf_tileset` — read,
  create/replace, and semantically edit `.SC4Tiles` tilesets with eight-row
  `{bits, fg, bg}` tiles. Edits support `setTile`, `insertTile`, `deleteTile`,
  and `setTileLimit`; tile index changes keep sibling `.SC4Super` references
  valid, referenced deletions require a replacement index, and updated sibling
  revisions appear in `relatedFiles`.
- `get_mtf_supertiles`, `write_mtf_supertiles`, `edit_mtf_supertiles` — read
  with bounded index/page selection, create/replace, and semantically edit
  `.SC4Super` files with one-byte (`1..255`) or three-byte (`256..65535`) count
  headers. Edits support `setSupertile`, `insertSupertile`, `deleteSupertile`,
  and `setLimit`; sibling `.SC4Map` references shift on insert/delete,
  crossing `255` rewrites map index width, referenced deletions require a
  replacement index, and updated map revisions appear in `relatedFiles`.
- `get_mtf_map`, `write_mtf_map`, `edit_mtf_map` — read bounded
  supertile-coordinate windows, create/replace, and semantically edit `.SC4Map`
  files with `setCell`, `fillRect`, `setCells`, and `resize`. A readable
  same-basename `.SC4Super` is required; its count determines one- or two-byte
  map indices and its grid determines expanded tile dimensions. Values are
  validated against sibling count and compiler block limits before atomic
  writes.
- MTF paths must be workspace-relative and use canonical mixed-case suffixes
  `.SC4Pal`, `.SC4Tiles`, `.SC4Super`, and `.SC4Map`; replacing an existing
  file with any `write_mtf_*` tool requires the current `expectedRevision`
  (documented in each tool description and schema; missing revisions return
  `file_exists`). All four files share directory and basename.
  `.SC4Super` is a compilation dependency loaded by the map reader, not a
  separate `FILE` resource.
- Incorporate MTF resources by writing the four components, adding `FILE`
  directives for palette, tileset, and map, compiling, and reading their
  0-based indices from `get_compilation_debug` for `CMD MTF`. Do not add the
  sibling `.SC4Super` as a `FILE`; edits to any MTF file make snapshots report
  `compilation_stale`.

MSX memory debug tools:

- `capture_msx_memory` runs a workspace ROM in openMSX and writes deterministic
  artifacts beside the ROM: `<base>.ram-c000-ffff.bin` (16 KiB, CPU addresses
  `0xC000..0xFFFF`), optional `<base>.screen.png`, VRAM/VDP register data,
  optional CPU registers, and optional `<base>.capture.txt`. It supports
  emulated-time fallback capture (default 5 seconds), program-start
  synchronization, declarative pre-boot breakpoints (`pcInSlot` conditions
  only), timed keyboard/joystick input events, acceleration/throttle
  precedence, and an explicit `captureId` retained for one hour (maximum eight
  handles). Program-start waiting defaults to `waitForProgramStart: true` and
  uses the cartridge ROM `AB` header INIT address (searched at 16 KiB page
  offsets) or an explicit `programStartAddress`; `delaySeconds` is then counted
  after program start and `programStartTimeoutSeconds` (default 30 emulated
  seconds) bounds the wait. When no entry is known, the power-on delay is used
  and `programStart.status` reports `unavailable` with a structured
  `program_start_unavailable` warning and hint to set `programStartAddress`,
  use `delaySeconds >= 7`, or disable waiting; setting
  `waitForProgramStart: false` forces `disabled` without that warning. If
  program start is not reached in time, the capture returns a recoverable
  `program_start_timeout` error with emulated time, current PC, entry address,
  and guidance instead of a successful boot-screen snapshot. Raw Tcl
  conditions/scripts and custom kernel rebuild flows are not exposed.
  Generated capture Tcl is compatible with openMSX builds using Tcl 8 or Tcl 9
  (including Flatpak 22.0).
- `read_msx_memory` reads bounded slices of `ram`, `vram`, `vdpRegs`, or
  `cpuRegs` from a `captureId` and returns hex/ASCII data plus named Z80
  registers. Default slice length is 256 bytes (maximum 4096).
- `get_msx_screenshot` returns the screenshot as an MCP `image/png` content
  block plus path/size metadata.

### Startup JSON configuration

The optional `--mcp-config <file>` file provides a versioned alternative to
openMSX environment variables. It is read once at MCP startup and leaves the
28-tool catalog and tool schemas unchanged:

```json
{
  "version": 1,
  "tools": {
    "openmsx": {
      "executable": "openmsx",
      "args": ["-ext", "fmpac"],
      "settingsPath": "settings.xml"
    }
  }
}
```

- `version` is required and must be the integer `1`.
- `tools` and `tools.openmsx` are optional. In version 1 the only accepted tool
  is `openmsx`, with optional `executable`, `args` (array of non-empty strings
  passed without shell parsing), `flatpakApp`, and `settingsPath`.
- Unknown fields or tool names, wrong types, and empty strings are rejected.
- `flatpakApp` cannot be combined with `executable` or `args` within the same
  JSON file. When values come from different sources (JSON plus environment),
  `flatpakApp` wins and `executable`/`args` are ignored, matching existing
  Flatpak behavior.
- Precedence is defaults < JSON file < non-empty environment variables, per
  field. Environment mapping: `OPENMSX_EXECUTABLE` -> `executable`,
  `OPENMSX_ARGS` -> `args` (shell-word parsed without shell evaluation),
  `OPENMSX_FLATPAK_APP` -> `flatpakApp`, and `MSX_DEBUG_SETTINGS` ->
  `settingsPath`.
- A JSON `settingsPath` may be absolute or relative to the directory containing
  the configuration file; `~` is not expanded. `MSX_DEBUG_SETTINGS` keeps its
  existing process-working-directory relative behavior.
- Invalid JSON, schema violations, unknown fields, and Flatpak conflicts print
  a diagnostic to `stderr` and exit non-zero before serving MCP requests.
- Configuration changes require restarting the MCP server; tool calls cannot
  modify startup settings.

### openMSX launcher configuration and optional live check

The openMSX launcher is configured at MCP server startup through the optional
JSON file and/or trusted environment variables: `OPENMSX_EXECUTABLE` (default
`openmsx`), `OPENMSX_ARGS` (shell-word list parsed without shell evaluation),
`OPENMSX_FLATPAK_APP`, and `MSX_DEBUG_SETTINGS`. Environment variables override
matching JSON fields. Tool calls cannot select an arbitrary executable or raw
Tcl. Joystick input events require an X11 display and `python-xlib`; without
them the tool reports `joystick_unavailable` instead of silently skipping
events.

An optional live openMSX smoke check is available (it skips cleanly when
openMSX or a display is unavailable):

```bash
make -C tests/integration mcp-live-smoke
```

## Troubleshooting

- **No response or connection failure**: confirm the client launches
  `msxbas2rom --mcp --workspace <dir>` over stdio and that `--workspace` and
  `--mcp-config` are not used without `--mcp`.
- **MCP configuration startup failure**: check `--mcp-config` points to a
  readable file with `version: 1`, valid types, no unknown fields, and no
  `flatpakApp` plus `executable`/`args` conflict; errors are reported on
  `stderr` with a non-zero exit before the server starts.
- **Protocol error `-32022`**: use protocol revision `2026-07-28` for modern
  `_meta` requests. Legacy `initialize` accepts `2024-11-05`, `2025-03-26`,
  `2025-06-18`, `2025-11-25`, and `2026-07-28`, and negotiates unrecognized
  versions to `2025-11-25`.
- **`invalid_arguments`**: check the tool's strict `inputSchema`; unknown or
  deprecated fields are rejected without executing the operation.
- **`compilation_stale`**: recompile the program after source or dependency
  edits and use the fresh `compilationId` and resource map.
- **`path_outside_workspace`**: use workspace-relative paths confined to the
  configured root.
- **`joystick_unavailable`/openMSX failures**: verify `OPENMSX_EXECUTABLE` or
  the JSON `tools.openmsx.executable`, display availability, and the live smoke
  command above.
- **Tool errors**: inspect `motivo`, `detalhe`, and `dica` in
  `structuredContent`; recoverable errors leave files unchanged.

## Offline and security guarantees

The compiler reference catalog is embedded in the binary. No MCP tool fetches
the project wiki, MSX2 Technical Handbook, or any network resource. No network
listener is opened. The openMSX launcher accepts only startup-configured
trusted executable/settings values, whether from `--mcp-config` or environment
variables, and never accepts raw Tcl from tool calls.
