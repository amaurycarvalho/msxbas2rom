# Spec Delta: mcp-server

## MODIFIED Requirements

### Requirement: Negotiate protocol version and reject legacy initialize

The server SHALL implement protocol revision `2026-07-28`. A request carrying
another protocol version SHALL return `UnsupportedProtocolVersionError` with
JSON-RPC code `-32022` and `data.supported` and `data.requested`. The server
SHALL NOT implement an `initialize` handshake; an `initialize` request SHALL
return JSON-RPC `-32601` with a message naming `2026-07-28` as supported, even
when the request omits the per-request protocol metadata.

#### Scenario: Unsupported version lists supported versions
- **WHEN** a request declares a protocol version other than `2026-07-28`
- **THEN** the server SHALL return JSON-RPC `-32022`
- **AND** `error.data.supported` SHALL include `2026-07-28`
- **AND** `error.data.requested` SHALL contain the requested version

#### Scenario: Legacy initialize receives diagnostic
- **WHEN** a client sends legacy `initialize` without `params._meta`
- **THEN** the server SHALL return JSON-RPC `-32601`
- **AND** the error message SHALL name `2026-07-28` as a supported version

### Requirement: List tools deterministically with strict schemas

`tools/list` SHALL return the complete tool set in alphabetical order,
independent of connection state, with each tool defining `name`, `title`,
`description`, strict `inputSchema`, and complete annotations. The result SHALL
include `resultType`, `ttlMs`, and `cacheScope`, and MAY include `nextCursor`.

#### Scenario: Tool listing is deterministic
- **WHEN** a client sends `tools/list`
- **THEN** the result SHALL list all tools in alphabetical order
- **AND** each tool SHALL have a `title`, strict object `inputSchema`, and complete annotations
- **AND** the result SHALL include `ttlMs` and `cacheScope`

#### Scenario: Write tool revision requirements are documented
- **WHEN** a client lists the TinySprite and MTF write tools
- **THEN** each description and `expectedRevision` schema property SHALL explain that replacing an existing file requires a matching expected revision

#### Scenario: Unknown RPC method is reported
- **WHEN** a client sends an unknown JSON-RPC method
- **THEN** the server SHALL return JSON-RPC `-32601`
- **AND** the server SHALL continue serving later messages

### Requirement: Resolve and confine workspace paths

Tools SHALL accept workspace-relative paths and resolve relative paths first
against the referencing file directory and then the workspace root. Paths SHALL
be canonicalized, including symlinks and `..`, and paths escaping the workspace
root SHALL be rejected. `--workspace <dir>` SHALL select the root (default:
current directory), and compilation references (`INCLUDE`, `FILE`, `BLOAD`, and
companion resources) SHALL follow the same policy.

#### Scenario: Relative path resolves against referencing file
- **WHEN** a source file in a subdirectory references a path relative to that subdirectory
- **THEN** the reference SHALL resolve against the referencing file directory

#### Scenario: Relative path falls back to workspace root
- **WHEN** a relative path does not exist beside the referencing file
- **THEN** the reference SHALL resolve against the workspace root

#### Scenario: Path outside workspace is rejected
- **WHEN** a tool receives a path whose canonical target is outside the workspace root
- **THEN** the server SHALL return a recoverable error
- **AND** the operation SHALL NOT execute

#### Scenario: Default workspace root is current directory
- **WHEN** `msxbas2rom --mcp` starts without `--workspace`
- **THEN** the current working directory SHALL be the workspace root

### Requirement: Compile programs with typed CLI options

`compile_program` SHALL require a workspace `path` and accept typed options for
valid CLI compilation parameters: `compileMode` (`plain`, `ascii8`, `ascii16`,
`ascii16x`, `konami4`, `konamiSCC`), `auto`, `inputPath`, `outputPath`,
`pinGameGraphics`, `forceOverflowModules`, `symbols` (`none`, `noi`, `omds`,
`symbol`, `cdb`, `elf`), `lineNumbers`, `debug`, and `quiet`. Unknown or
deprecated fields SHALL be rejected without compiling, and output paths outside
the workspace SHALL be rejected.

#### Scenario: Valid options map to the compilation core
- **WHEN** `compile_program` receives valid typed options
- **THEN** it SHALL configure and run the same compilation core used by the CLI

#### Scenario: Unknown or deprecated option is rejected
- **WHEN** `compile_program` receives an unknown field or a deprecated option such as `pcode`, `turbo`, or `noStripRemLines`
- **THEN** the server SHALL return a structured validation error without `isError`
- **AND** compilation SHALL NOT execute

#### Scenario: Output path is confined to the workspace
- **WHEN** `compile_program` receives an `outputPath` whose resolved target is outside the workspace
- **THEN** the server SHALL return a recoverable error
- **AND** no artifact SHALL be written

#### Scenario: Output path must be an existing directory
- **WHEN** `compile_program` receives an `outputPath` that does not exist or is not a directory
- **THEN** the server SHALL return a recoverable `invalid_output_path` error
- **AND** no artifact SHALL be written

### Requirement: Search workspace text deterministically with pagination

`search_source` SHALL search text files selected by a workspace-relative file
or directory `path`, recursively in deterministic path order while skipping
binary and generated files. It SHALL accept `pattern`, `ignoreCase`, `cursor`,
and `pageSize`, returning items with path, line, column, length, text, and match
plus `nextCursor` when more results exist.

#### Scenario: Search results are deterministic
- **WHEN** `search_source` searches a directory with valid arguments
- **THEN** matches SHALL be ordered by path, line, and column
- **AND** each match SHALL include path, line, column, length, text, and match

#### Scenario: Explicit generated or binary file is refused
- **WHEN** `search_source` targets a generated artifact or binary resource file explicitly
- **THEN** the server SHALL return a recoverable `generated_file` or `binary_file` error
- **AND** it SHALL NOT return an empty success

#### Scenario: Search pagination continues from cursor
- **WHEN** `search_source` is called with a valid `cursor`
- **THEN** it SHALL continue from that position and return `nextCursor` when more matches exist

#### Scenario: Invalid cursor is rejected
- **WHEN** `search_source` receives an invalid or expired cursor
- **THEN** the server SHALL return a recoverable error

### Requirement: Use structured result and error envelopes

`tools/call` SHALL return `resultType: "complete"` with `structuredContent` and
a text content block containing readable text and serialized JSON. Recoverable
domain errors and agent-correctable validation errors SHALL return `ok: false`,
`motivo`, `detalhe`, and `dica` in `structuredContent` without `isError`.
Untreated internal failures SHALL return `isError: true` with structured error
content and SHALL leave the server serving later requests.

#### Scenario: Valid tool call returns deterministic structured content
- **WHEN** `tools/call` executes a valid tool operation
- **THEN** `structuredContent` SHALL match the result produced by the application core for that operation
- **AND** `resultType` SHALL be `"complete"`

#### Scenario: Recoverable domain error is not an internal failure
- **WHEN** a tool returns a recoverable domain error
- **THEN** `structuredContent` SHALL contain `ok: false`, `motivo`, `detalhe`, and `dica`
- **AND** `isError` SHALL NOT be set
- **AND** the server SHALL continue serving later messages

#### Scenario: Invalid tool arguments are refused
- **WHEN** a tool call supplies arguments that violate the tool input schema
- **THEN** the server SHALL return a structured validation error without `isError`
- **AND** the operation SHALL NOT execute

#### Scenario: Internal failure preserves the server
- **WHEN** an untreated internal failure occurs while executing a tool
- **THEN** the response SHALL set `isError: true`
- **AND** the server SHALL continue serving later messages

### Requirement: Expose MSX memory debug tools

The server SHALL expose `capture_msx_memory`, `read_msx_memory`, and
`get_msx_screenshot` in deterministic `tools/list` output with strict input
schemas and complete annotations. `capture_msx_memory` SHALL be mutating, while
the memory and screenshot readers SHALL be read-only and idempotent.

#### Scenario: Debug tools are discoverable
- **WHEN** a client calls `tools/list`
- **THEN** the result SHALL include the three debug tools in alphabetical order
- **AND** each tool SHALL declare its title, description, strict schema, and annotations

#### Scenario: Invalid debug arguments are rejected
- **WHEN** a client calls any debug tool with arguments that violate its input schema
- **THEN** the server SHALL return a structured validation error without `isError`
- **AND** the operation SHALL NOT execute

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
- **THEN** the server SHALL return a structured validation error without `isError`
- **AND** the operation SHALL NOT execute

### Requirement: Expose MSX Tile Forge authoring tools

The server SHALL expose `get_mtf_palette`, `write_mtf_palette`, `edit_mtf_palette`, `get_mtf_tileset`, `write_mtf_tileset`, `edit_mtf_tileset`, `get_mtf_supertiles`, `write_mtf_supertiles`, `edit_mtf_supertiles`, `get_mtf_map`, `write_mtf_map`, and `edit_mtf_map` in deterministic `tools/list` output with strict input schemas and complete annotations. `get_mtf_*` tools SHALL be read-only and idempotent; `write_mtf_*` and `edit_mtf_*` tools SHALL be mutating, destructive, and non-idempotent.

#### Scenario: MTF tools are discoverable
- **WHEN** a client calls `tools/list`
- **THEN** the result SHALL include all twelve MTF tools in alphabetical order
- **AND** each tool SHALL declare its title, description, strict schema, and annotations
- **AND** only `get_mtf_*` tools SHALL be marked read-only and idempotent

#### Scenario: Invalid MTF arguments are rejected
- **WHEN** a client calls any MTF tool with arguments that violate its input schema
- **THEN** the server SHALL return a structured validation error without `isError`
- **AND** the operation SHALL NOT execute

### Requirement: Query the reference by section or entry name

`get_compiler_reference` SHALL accept an optional `section` selector and an optional case-insensitive `name` lookup supporting aliases. With no arguments it SHALL return the overview. Unknown entries SHALL return recoverable reference errors, while schema violations SHALL return recoverable structured validation errors without `isError`.

#### Scenario: Overview is returned by default

- **WHEN** `get_compiler_reference` is called without arguments
- **THEN** it SHALL return the overview section with available sections and entry counts
- **AND** the result SHALL be deterministic and compact

#### Scenario: Sections return targeted documentation

- **WHEN** `get_compiler_reference` receives a valid `section` such as `statements`, `functions`, `specialCommands`, `dataTypes`, `limitations`, or `formats`
- **THEN** it SHALL return that section's documentation and entries
- **AND** command and function entries SHALL include purpose, syntax, and parameters

#### Scenario: Entry lookup is case-insensitive and alias-aware

- **WHEN** `get_compiler_reference` receives `name` using any letter case or a registered alias
- **THEN** it SHALL return the matching command or function entry with canonical name, aliases, syntax, and parameters
- **AND** an unknown name SHALL return a recoverable error using `motivo`, `detalhe`, and `dica`

#### Scenario: Invalid reference arguments are rejected

- **WHEN** `get_compiler_reference` receives an unsupported section, empty name, or unknown field
- **THEN** the server SHALL return a recoverable structured validation error without `isError`
- **AND** the request SHALL NOT produce reference data

## ADDED Requirements

### Requirement: Reject control characters in workspace paths

Workspace path resolution SHALL reject paths containing control characters,
including NUL bytes, before canonicalization or filesystem access.

#### Scenario: Control characters in paths are rejected
- **WHEN** a tool receives a path containing a NUL byte or another control character
- **THEN** the server SHALL return a recoverable `invalid_path` error
- **AND** no filesystem operation SHALL act on a truncated path

### Requirement: Generate Tcl capture scripts compatible with Tcl 8 and Tcl 9

Generated openMSX capture Tcl scripts SHALL avoid Tcl-8-only encoding options
and SHALL configure binary artifact channels in a way supported by both Tcl 8.x
and Tcl 9.x emulator builds.

#### Scenario: Capture runs with Tcl 9 openMSX
- **WHEN** `capture_msx_memory` runs with an openMSX build using Tcl 9 and writes binary artifacts
- **THEN** the generated Tcl SHALL configure binary channel translation without the removed `-encoding binary` option
- **AND** the capture SHALL complete without an encoding error or timeout

#### Scenario: Capture runs with Tcl 8 openMSX
- **WHEN** `capture_msx_memory` runs with an openMSX build using Tcl 8
- **THEN** the capture SHALL complete with byte-exact RAM and optional VRAM artifacts
