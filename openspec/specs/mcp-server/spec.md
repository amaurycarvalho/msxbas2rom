# mcp-server Specification

## Purpose

Defines the embedded MCP server available through `msxbas2rom --mcp`, including
stdio transport, protocol revision `2026-07-28`, stateless handles, workspace
confinement, compilation, inspection, editing, search, and structured results.

## Requirements

### Requirement: Start and stop the MCP server over stdio

The CLI SHALL start an embedded MCP server when invoked with `--mcp`. In MCP
mode the server SHALL read newline-delimited JSON-RPC messages from `stdin`,
write only valid MCP JSON-RPC messages to `stdout`, send logs and diagnostics to
`stderr`, and open no network ports. On `stdin` EOF the server SHALL process
already received messages, flush pending responses, and exit without error.

#### Scenario: Start and end cleanly on EOF
- **WHEN** `msxbas2rom --mcp` starts and its `stdin` is closed after messages are sent
- **THEN** the server SHALL process the received messages
- **AND** it SHALL exit with status code 0 without writing non-JSON-RPC data to `stdout`

#### Scenario: No network transport is opened
- **WHEN** the MCP server is started
- **THEN** it SHALL NOT open any network port

#### Scenario: Logs stay off stdout
- **WHEN** the server records diagnostics while handling requests
- **THEN** diagnostics SHALL be written to `stderr`
- **AND** `stdout` SHALL contain only valid JSON-RPC messages

### Requirement: Validate per-request protocol metadata

Every modern request SHALL carry `params._meta` containing
`io.modelcontextprotocol/protocolVersion` and
`io.modelcontextprotocol/clientCapabilities`. The server SHALL use only the
metadata supplied in each modern request and SHALL NOT rely on prior requests on
the same connection. Requests missing required metadata or with invalid metadata
types SHALL be rejected with JSON-RPC `-32602`.

#### Scenario: Valid request metadata is accepted
- **WHEN** a request carries the supported protocol version and a client capabilities object in `params._meta`
- **THEN** the server SHALL process the request using only that metadata

#### Scenario: Missing metadata is rejected
- **WHEN** a modern-mode request omits `io.modelcontextprotocol/protocolVersion` or `clientCapabilities` from `params._meta`
- **THEN** the server SHALL return JSON-RPC error `-32602`
- **AND** it SHALL NOT execute the requested operation

#### Scenario: Stateless request processing
- **WHEN** a second modern-mode request arrives on the same connection without its own required metadata
- **THEN** the server SHALL NOT reuse metadata from the previous request
- **AND** it SHALL reject the request with `-32602`

### Requirement: Negotiate modern and legacy protocol versions

The server SHALL implement modern protocol revision `2026-07-28`. Modern
requests with another version SHALL return JSON-RPC `-32022` with
`data.supported` and `data.requested`. Legacy `initialize` SHALL accept
`2024-11-05`, `2025-03-26`, `2025-06-18`, `2025-11-25`, or `2026-07-28`,
echoing the requested version, and SHALL negotiate any other legacy version to
`2025-11-25` with a valid result.

#### Scenario: Unsupported modern version lists supported versions
- **WHEN** a request with `_meta` declares a protocol version other than `2026-07-28`
- **THEN** the server SHALL return JSON-RPC `-32022`
- **AND** `error.data.supported` SHALL include `2026-07-28`
- **AND** `error.data.requested` SHALL contain the requested version

#### Scenario: Legacy initialize negotiates a supported version
- **WHEN** a client sends `initialize` with protocol version `2025-06-18` without `params._meta`
- **THEN** the server SHALL accept the handshake
- **AND** the result SHALL report the negotiated protocol version and tool capabilities

#### Scenario: Legacy initialize accepts 2025-11-25
- **WHEN** a client sends `initialize` with protocol version `2025-11-25` without `params._meta`
- **THEN** the server SHALL accept the handshake
- **AND** the result SHALL report `protocolVersion` `2025-11-25` and tool capabilities

#### Scenario: Legacy initialize with unsupported version reports supported versions
- **WHEN** a client sends `initialize` with an unrecognized protocol version without `params._meta`
- **THEN** the server SHALL return a valid initialization result with `protocolVersion` `2025-11-25`
- **AND** the server SHALL continue serving later messages

### Requirement: Support legacy initialize handshake compatibility

A legacy `initialize` request arriving before any modern metadata request on a
connection SHALL activate connection-scoped legacy compatibility mode. The
server SHALL return `protocolVersion`, `capabilities.tools`, `serverInfo`, and
instructions, and SHALL accept `notifications/initialized` without a response.

#### Scenario: Legacy client connects and lists tools
- **WHEN** a client sends `initialize` followed by `notifications/initialized` and `tools/list` without `_meta`
- **THEN** the `initialize` result SHALL include `protocolVersion`, `capabilities.tools`, and `serverInfo`
- **AND** `notifications/initialized` SHALL produce no response
- **AND** `tools/list` SHALL return all tools in deterministic order

#### Scenario: Legacy client calls tools without per-request metadata
- **WHEN** a legacy-mode client calls a supported tool such as `get_lines` or `compile_program` without `_meta`
- **THEN** the server SHALL execute the same tool behavior as in modern mode
- **AND** recoverable errors SHALL remain structured without `isError`

### Requirement: Translate legacy requests and responses through the core protocol

In legacy mode, the server SHALL translate supported requests into the modern
core by supplying internal per-request metadata with protocol version
`2026-07-28` and the negotiated client capabilities. Legacy responses SHALL omit
`resultType`, `ttlMs`, and `cacheScope` while preserving content, structured
content, and recoverable error envelopes.

#### Scenario: Legacy session supplies metadata without per-request metadata
- **WHEN** a legacy-mode connection sends a supported request without `params._meta`
- **THEN** the server SHALL process the request using the capabilities captured for that connection
- **AND** the legacy session state SHALL NOT be reused by another connection

#### Scenario: Legacy response omits modern-only result fields
- **WHEN** a legacy-mode client calls `tools/list` or `tools/call`
- **THEN** the response SHALL omit `resultType`, `ttlMs`, and `cacheScope`
- **AND** it SHALL preserve tool content, structured content, and recoverable error envelopes

### Requirement: Isolate legacy state and preserve modern initialize rejection

Legacy compatibility state SHALL be confined to the connection that completed
the handshake and SHALL NOT change tools or schemas. After a connection has
processed a modern metadata request, `initialize` SHALL return JSON-RPC `-32601`
naming `2026-07-28`.

#### Scenario: Modern connection still rejects initialize after metadata requests
- **WHEN** a connection sends a modern request with `_meta` and later sends `initialize`
- **THEN** the server SHALL return JSON-RPC `-32601`
- **AND** the error message SHALL name `2026-07-28`
- **AND** the server SHALL continue serving later requests

#### Scenario: Legacy state is confined to its connection
- **WHEN** a second connection starts without a legacy `initialize` handshake
- **THEN** requests without `params._meta` SHALL still be rejected with `-32602`

### Requirement: Implement server/discover and cacheable result metadata

`server/discover` SHALL return `resultType: "complete"`, `supportedVersions`
including `2026-07-28`, `capabilities`, `ttlMs`, `cacheScope`, and server
identity in `_meta.io.modelcontextprotocol/serverInfo`. Every result SHALL carry
`resultType` and server identity metadata, and cacheable discovery and tool list
results SHALL include `ttlMs` and `cacheScope`.

#### Scenario: server/discover responds
- **WHEN** a client sends `server/discover` with valid per-request metadata
- **THEN** the result SHALL contain `resultType: "complete"`
- **AND** `supportedVersions` SHALL include `2026-07-28`
- **AND** the result SHALL contain `capabilities`, `ttlMs`, `cacheScope`, and server identity

#### Scenario: Results identify the server
- **WHEN** the server returns any successful result
- **THEN** the result SHALL include `resultType: "complete"`
- **AND** the result `_meta` SHALL identify the server with `io.modelcontextprotocol/serverInfo`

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

### Requirement: Use stateless explicit handles across requests

The server SHALL NOT associate tool state with a connection or process identity.
`compile_program` SHALL return an opaque, randomly generated, expiring
`compilationId`, and inspection tools SHALL require that handle explicitly. No
tool SHALL use an implicit active program. Unknown or expired handles SHALL
return recoverable domain errors identifying the handle condition.

#### Scenario: Compilation handle is explicit
- **WHEN** a client calls `compile_program`
- **THEN** the result SHALL include an opaque `compilationId`
- **AND** later inspection calls SHALL require that identifier as an argument

#### Scenario: Unknown handle is recoverable
- **WHEN** a client calls an inspection tool with an unknown or expired `compilationId`
- **THEN** the server SHALL return a recoverable domain error with `motivo`, `detalhe`, and `dica`
- **AND** the server SHALL continue serving later messages

#### Scenario: Editing requires an explicit path
- **WHEN** a client calls a line editing tool without a workspace path
- **THEN** the request SHALL fail input schema validation
- **AND** no implicit active file SHALL be used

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

### Requirement: Return structured compilation results and snapshots

`compile_program` SHALL execute the core compilation workflow, write ROM and
requested symbol artifacts inside the workspace, and return `compilationId`,
success/exit status, ASCII8 retry flag, artifact metadata including
`entryAddress` from the cartridge header INIT field when available, statistics,
and diagnostics. A failed compilation SHALL also return a `compilationId` and
report `ok: false` with `motivo`, `detalhe`, and `dica` in structured content
without `isError`.

#### Scenario: Successful compilation returns artifacts and handle
- **WHEN** `compile_program` compiles a valid program
- **THEN** the result SHALL include `compilationId`, success status, exit status, artifact metadata, statistics, and diagnostics
- **AND** artifact metadata SHALL include `entryAddress` when the compiled ROM has a cartridge header INIT address
- **AND** the ROM and requested symbol files SHALL be written inside the workspace

#### Scenario: Failed compilation returns diagnostics with handle
- **WHEN** `compile_program` fails to compile a program
- **THEN** the result SHALL include a `compilationId`
- **AND** `structuredContent` SHALL contain `ok: false`, `motivo`, `detalhe`, and `dica`
- **AND** `isError` SHALL NOT be set for this recoverable domain error

### Requirement: Expose symbols and debug information from snapshots

`get_symbols` and `get_compilation_debug` SHALL require a `compilationId` and
expose data equivalent to the core compilation result: symbols with name, kind,
address, segment, size, and source line; `-d` log entries with severity,
message, file, line, column, and code; and ROM/RAM/code/kernel/resource
statistics. Both SHALL support filtering and cursor pagination, and changed
dependent files SHALL return recoverable `compilation_stale`.

#### Scenario: Symbols match the core result
- **WHEN** `get_symbols` is called with a valid `compilationId`
- **THEN** the returned symbols SHALL match the symbols collected by the compilation core
- **AND** the result SHALL support pagination with `nextCursor`

#### Scenario: Debug information exposes diagnostics and statistics
- **WHEN** `get_compilation_debug` is called with a valid `compilationId`
- **THEN** the result SHALL include structured diagnostic entries and compilation statistics

#### Scenario: Stale compilation is reported
- **WHEN** a source or dependent file changes after the referenced compilation
- **THEN** `get_symbols` and `get_compilation_debug` SHALL return a recoverable `compilation_stale` error
- **AND** `isError` SHALL NOT be set

### Requirement: Provide workspace line editing tools

The server SHALL expose `get_line`, `get_lines`, `set_line`, `insert_line`, and
`delete_line` for workspace text files using workspace paths and 1-based
physical lines. Reads SHALL return text without terminators, line count, an
opaque revision, and cursor pagination for `get_lines`. Writes SHALL be atomic,
preserve line endings, accept optional `expectedRevision`, refuse binary or
generated files and lines exceeding the 254-byte compiler model, and invalidate
affected compilation snapshots.

#### Scenario: Read and update a line
- **WHEN** `set_line` updates a valid line with a matching revision
- **THEN** the file SHALL be updated atomically
- **AND** the result SHALL return the updated line, line count, and new revision

#### Scenario: Paginated line listing
- **WHEN** `get_lines` is called with a cursor
- **THEN** it SHALL continue from that cursor and return `nextCursor` when more lines remain

#### Scenario: Revision mismatch is rejected
- **WHEN** `set_line`, `insert_line`, or `delete_line` receives an `expectedRevision` that does not match the current file
- **THEN** the server SHALL return a recoverable `revision_mismatch` error
- **AND** the file SHALL remain unchanged

#### Scenario: Binary or generated file is refused
- **WHEN** a line editing tool targets a binary resource or generated artifact
- **THEN** the server SHALL return a recoverable error
- **AND** the file SHALL remain unchanged

#### Scenario: Invalid line position is rejected
- **WHEN** `get_line`, `set_line`, `insert_line`, or `delete_line` receives a line outside the valid range
- **THEN** the server SHALL return a recoverable error

#### Scenario: Compilation snapshot is invalidated by edits
- **WHEN** an edit changes a file used by an existing compilation snapshot
- **THEN** inspection tools SHALL report that snapshot as stale

### Requirement: Search workspace text deterministically with pagination

`search_source` SHALL search text files selected by a workspace-relative file
or directory `path`, recursively in deterministic path order while skipping
binary and generated files. It SHALL accept `pattern`, `ignoreCase`, `cursor`,
and `pageSize`, returning items with path, line, column, length, text, and match
plus `nextCursor` when more results exist. An existing directory containing no
searchable text files SHALL return a successful empty result.

#### Scenario: Search results are deterministic
- **WHEN** `search_source` searches a directory with valid arguments
- **THEN** matches SHALL be ordered by path, line, and column
- **AND** each match SHALL include path, line, column, length, text, and match

#### Scenario: Explicit generated or binary file is refused
- **WHEN** `search_source` targets a generated artifact or binary resource file explicitly
- **THEN** the server SHALL return a recoverable `generated_file` or `binary_file` error
- **AND** it SHALL NOT return an empty success

#### Scenario: Empty directory returns an empty success
- **WHEN** `search_source` targets an existing workspace directory with no searchable text files
- **THEN** the server SHALL return `ok: true`, an empty `matches` list, and `scannedFiles: 0`
- **AND** it SHALL NOT return an error

#### Scenario: Search pagination continues from cursor
- **WHEN** `search_source` is called with a valid `cursor`
- **THEN** it SHALL continue from that position and return `nextCursor` when more matches exist

#### Scenario: Invalid cursor is rejected
- **WHEN** `search_source` receives an invalid or expired cursor
- **THEN** the server SHALL return a recoverable error

### Requirement: Restrict regex dialect and bound search execution

Search SHALL use a restricted ECMAScript regex dialect rejecting backreferences,
lookarounds, named groups, nested or ambiguous quantifiers, patterns above 256
bytes, and excessive groups or quantifiers before scanning. It SHALL bound
scanned lines and bytes, default to 100 matches per page (maximum 500), use
deterministic non-overlapping zero-length handling, check cancellation between
lines, and return recoverable errors for invalid or unsafe patterns.

#### Scenario: Unsafe regex is refused before scanning
- **WHEN** `search_source` receives a pattern with a backreference, lookaround, named group, or nested quantifier
- **THEN** the server SHALL return a recoverable error
- **AND** no file SHALL be scanned

#### Scenario: Oversized pattern is refused
- **WHEN** `search_source` receives a pattern longer than 256 bytes
- **THEN** the server SHALL return a recoverable error

#### Scenario: Search limits bound work
- **WHEN** `search_source` would return more matches than the requested or maximum page size
- **THEN** it SHALL return at most the page limit
- **AND** it SHALL provide `nextCursor` for continuation

### Requirement: Use structured result and error envelopes

In modern protocol mode, `tools/call` SHALL return `resultType: "complete"`
with `structuredContent` and a text content block containing readable text and
serialized JSON. Recoverable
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

### Requirement: Report protocol errors as JSON-RPC errors

Protocol failures SHALL use JSON-RPC errors: malformed JSON `-32700`, invalid
request `-32600`, unknown method `-32601`, and invalid parameters, `_meta`, or
unknown tool `-32602`. Protocol errors SHALL NOT terminate the server.

#### Scenario: Unknown tool returns JSON-RPC error
- **WHEN** `tools/call` names a tool that does not exist
- **THEN** the server SHALL return JSON-RPC error `-32602`
- **AND** the server SHALL continue serving later messages

#### Scenario: Malformed request keeps the channel alive
- **WHEN** the client sends malformed JSON or an invalid JSON-RPC request
- **THEN** the server SHALL return the corresponding JSON-RPC error
- **AND** the server SHALL process subsequent valid messages

### Requirement: Support cancellation without corrupting stdio

The server SHALL support `notifications/cancelled` referencing an in-flight
request identifier. On cancellation it SHALL stop work as soon as practical,
drop queued canceled work, and SHALL NOT send further messages for the canceled
request while continuing to serve other requests without corrupting stdio
framing. Mutating and compilation operations SHALL be serialized.

#### Scenario: Cancelled request produces no further messages
- **WHEN** the client sends `notifications/cancelled` for an in-flight request
- **THEN** the server SHALL stop that work as soon as practical
- **AND** it SHALL NOT send a response or later notification for that request

#### Scenario: Cancellation does not break later requests
- **WHEN** a cancellation is processed while other requests are pending
- **THEN** the server SHALL continue serving subsequent valid requests over stdio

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

### Requirement: Capture a workspace ROM with openMSX

`capture_msx_memory` SHALL require a workspace-relative path to an existing
regular ROM file, reject missing or out-of-workspace paths before launching
openMSX, and run openMSX non-interactively with the ROM inserted as a cartridge.

#### Scenario: Valid ROM is captured
- **WHEN** `capture_msx_memory` receives an existing ROM path inside the workspace
- **THEN** openMSX SHALL start with that ROM inserted as a cartridge
- **AND** no interactive user input SHALL be required

#### Scenario: Missing ROM is rejected before launch
- **WHEN** `capture_msx_memory` receives a path that does not exist
- **THEN** the server SHALL return a recoverable error
- **AND** openMSX SHALL NOT start

#### Scenario: Path outside workspace is rejected
- **WHEN** `capture_msx_memory` receives a ROM path whose canonical target escapes the workspace
- **THEN** the server SHALL return a recoverable error
- **AND** openMSX SHALL NOT start

### Requirement: Isolate openMSX settings and select the machine

The capture launcher SHALL NOT load the user's interactive settings file
implicitly. It SHALL use an isolated minimal settings file beside the ROM,
remove it after the run, boot the Sharp HB-8000 1.2 machine by default, and
allow a validated machine override and a trusted startup-configured settings
file.

#### Scenario: Default machine and isolated settings are used
- **WHEN** a capture runs without a machine override
- **THEN** openMSX SHALL boot `Sharp_HB-8000_1.2`
- **AND** the generated settings file SHALL be removed when the capture finishes

#### Scenario: Machine override is honored
- **WHEN** `capture_msx_memory` receives `machine: "Panasonic_FS-A1WX"`
- **THEN** openMSX SHALL boot the specified machine instead of the default

#### Scenario: Custom settings file is supplied at startup
- **WHEN** the server starts with a configured custom settings file
- **THEN** the capture SHALL load that file instead of generating one

### Requirement: Write deterministic capture artifacts beside the ROM

A successful capture SHALL write artifacts in the ROM's directory using names
derived from the ROM base name: 16384-byte Main RAM for `0xC000..0xFFFF`, an
optional PNG screenshot, optional VRAM and VDP register files, and optional
capture metadata. Byte zero of the RAM artifact SHALL correspond to `0xC000`.

#### Scenario: RAM artifact has the expected size and mapping
- **WHEN** a capture completes successfully
- **THEN** `<base>.ram-c000-ffff.bin` SHALL exist beside the ROM with exactly 16384 bytes
- **AND** offset `0x0000` SHALL map to CPU address `0xC000` and offset `0x3FFF` to `0xFFFF`

#### Scenario: Screenshot mode and omission are honored
- **WHEN** a capture requests `screenshot: true` with `screenshotMode: "raw"`
- **THEN** `<base>.screen.png` SHALL be written in raw mode
- **AND** when `screenshot: false` is requested, no screenshot artifact SHALL be written

#### Scenario: Optional VRAM and VDP register artifacts are written
- **WHEN** VRAM capture is requested for a full or bounded range
- **THEN** `<base>.vram.bin` SHALL contain exactly the requested range
- **AND** `<base>.vdp-regs.bin` SHALL contain the 64-byte VDP register block

### Requirement: Configure capture timing and throttling

The capture delay SHALL be a non-negative number of emulated seconds defaulting
to 5, with fallback capture at the next VDP frame boundary. When program-start
waiting applies, the delay SHALL start after program start; otherwise it SHALL
start after power-on. Acceleration SHALL disable throttling only when no input
is configured; explicit throttle SHALL win, and with input events real-time
throttling SHALL remain enabled. Invalid values SHALL be rejected before launch.

#### Scenario: Default and custom emulated delay
- **WHEN** no delay is supplied or a non-negative delay is supplied
- **THEN** fallback capture SHALL occur after the default or configured emulated time from the selected timing reference
- **AND** a capture without breakpoints SHALL occur at the next VDP frame boundary

#### Scenario: Acceleration respects input and explicit throttle
- **WHEN** acceleration is enabled without input
- **THEN** throttling SHALL be disabled
- **WHEN** input events are configured
- **THEN** real-time throttling SHALL remain enabled unless an explicit throttle value is provided

#### Scenario: Invalid timing or throttle is rejected
- **WHEN** a negative delay, unsupported throttle value, or invalid enum value is supplied
- **THEN** the server SHALL return a validation error
- **AND** openMSX SHALL NOT start

### Requirement: Synchronize capture with program start

`capture_msx_memory` SHALL determine the program entry address from a cartridge
ROM header INIT field at any 16 KiB page offset or an explicit
`programStartAddress` override. When `waitForProgramStart` is enabled and an
entry address is known, the server SHALL arm an internal pre-boot program-start
breakpoint and start the capture delay only after that address executes.
`programStartTimeoutSeconds` SHALL bound program-start waiting separately from
the host wall-clock `timeoutSeconds`.

#### Scenario: Program start is detected from the ROM header
- **WHEN** a capture targets a cartridge ROM with an `AB` header and a valid INIT address
- **THEN** the server SHALL use that address as the program-start breakpoint
- **AND** the capture delay SHALL start only after execution reaches that address

#### Scenario: Program start header is detected at a later page
- **WHEN** a cartridge ROM has its `AB` header at page offset `0x4000` or another 16 KiB page
- **THEN** the server SHALL detect that INIT address automatically
- **AND** the capture SHALL wait for program start without requiring `programStartAddress`

#### Scenario: Short delay waits for a slow-booting machine
- **WHEN** `capture_msx_memory` runs a program on `Sharp_HB-8000_1.2` whose BIOS boot takes longer than the configured delay
- **THEN** the server SHALL wait for program start before starting the capture delay
- **AND** it SHALL capture after the program starts or return an explicit program-start timeout diagnostic

#### Scenario: Program-start timeout reports diagnostic context
- **WHEN** the entry address is not reached within `programStartTimeoutSeconds`
- **THEN** the server SHALL return a recoverable `program_start_timeout` error
- **AND** the error SHALL include emulated time, current PC, entry address, and guidance to raise the start timeout or adjust program-start settings

#### Scenario: Explicit program-start address overrides the header
- **WHEN** the caller supplies `programStartAddress`
- **THEN** the server SHALL use that address instead of the ROM header value
- **AND** invalid addresses SHALL be rejected before launching openMSX

#### Scenario: Unknown entry falls back with a warning
- **WHEN** no valid header entry or explicit address is available
- **THEN** the server SHALL use the power-on emulated delay
- **AND** the capture result SHALL report `programStart.status = "unavailable"` with a structured `program_start_unavailable` warning and guidance to set `programStartAddress`, use `delaySeconds >= 7`, or disable waiting

#### Scenario: Disabling program-start waiting preserves legacy timing
- **WHEN** `waitForProgramStart` is false
- **THEN** the capture delay SHALL be measured from power-on as before

#### Scenario: Explicit capture breakpoints remain unchanged
- **WHEN** the caller configures an explicit capture breakpoint
- **THEN** reaching that breakpoint SHALL still trigger capture immediately
- **AND** the internal program-start breakpoint SHALL NOT be reported as an explicit capture trigger

### Requirement: Install declarative pre-boot breakpoints

`capture_msx_memory` SHALL accept breakpoints with optional labels, integer
addresses, and optional declarative `pcInSlot` conditions. Breakpoints SHALL be
installed before ROM execution; the first satisfied breakpoint SHALL trigger
capture, and if none fires the emulated-time fallback SHALL run. Raw Tcl
conditions or custom Tcl scripts SHALL NOT be accepted.

#### Scenario: Breakpoint fires before fallback
- **WHEN** a breakpoint address is reached before the fallback delay
- **THEN** capture SHALL occur at that breakpoint with trigger metadata naming the label and address
- **AND** emulation SHALL not wait for the full fallback delay

#### Scenario: Conditional breakpoint uses the selected mapper block
- **WHEN** a breakpoint declares a `pcInSlot` condition with block `N`
- **THEN** capture SHALL occur only when execution reaches the address with block `N` selected
- **AND** the condition SHALL be installed before the ROM starts

#### Scenario: Breakpoint never fires
- **WHEN** no configured breakpoint is satisfied before the fallback delay
- **THEN** fallback capture SHALL occur after the configured emulated-time delay

#### Scenario: Arbitrary Tcl condition is rejected
- **WHEN** a breakpoint requests a condition outside the declarative schema such as a Tcl expression
- **THEN** the server SHALL return a validation error
- **AND** openMSX SHALL NOT start

### Requirement: Inject structured timed input events

`capture_msx_memory` SHALL accept timed input events for typing text, pressing
MSX keys, and joystick direction or button state. Keyboard events SHALL use the
MSX keyboard matrix or typing input; joystick events SHALL report an explicit
warning or recoverable error when the host lacks an X display or the XTEST
helper dependency.

#### Scenario: Keyboard input is injected
- **WHEN** the input list contains `type` or `key` events at non-negative times
- **THEN** the events SHALL be injected at the configured emulated times
- **AND** key presses SHALL be released after their configured duration

#### Scenario: Joystick input is injected when supported
- **WHEN** the input list contains `joy` or `button` events on a supported X11 host
- **THEN** the configured joystick directions and buttons SHALL be applied at the configured times
- **AND** held host keys SHALL be released at capture end

#### Scenario: Joystick dependency is unavailable
- **WHEN** joystick events are requested without an X display or XTEST support
- **THEN** the result SHALL report the joystick limitation explicitly
- **AND** the server SHALL NOT silently pretend the joystick events were injected

### Requirement: Optionally capture CPU registers

When `includeCpuRegisters` is enabled, the capture SHALL read the 26-byte
openMSX `CPU regs` block at the same capture point and persist it. The memory
reader SHALL expose the named Z80 register fields, and requests for absent CPU
register capture SHALL return a recoverable domain error.

#### Scenario: CPU registers are captured and read
- **WHEN** `includeCpuRegisters: true` is used for a capture
- **THEN** the CPU registers SHALL be captured at the same point as RAM
- **AND** `read_msx_memory` for `cpuRegs` SHALL return named register fields

#### Scenario: CPU registers were not requested
- **WHEN** `read_msx_memory` requests `cpuRegs` for a capture without CPU register data
- **THEN** the server SHALL return a recoverable `artifact_not_found` error
- **AND** no artifact read SHALL occur

### Requirement: Return explicit capture handles and metadata

`capture_msx_memory` SHALL return an opaque `captureId`, trigger, emulated
capture time, machine, program-start status, and artifact metadata with
workspace-relative paths. Handles SHALL be bounded and expire; overwritten or
changed artifacts SHALL be reported as `capture_stale` and unknown handles as
recoverable errors.

#### Scenario: Successful capture returns a handle
- **WHEN** a capture succeeds
- **THEN** the result SHALL include `captureId`, trigger, emulated time, machine, program-start status, and artifact metadata

#### Scenario: Unknown capture handle is recoverable
- **WHEN** a read or screenshot tool receives an unknown or expired `captureId`
- **THEN** the server SHALL return a recoverable error with `motivo`, `detalhe`, and `dica`
- **AND** the server SHALL continue serving later requests

#### Scenario: Overwritten capture artifacts are stale
- **WHEN** an artifact belonging to a capture is changed or removed after the capture
- **THEN** the read or screenshot tool SHALL return a recoverable `capture_stale` error

#### Scenario: Failed capture reports diagnostics
- **WHEN** openMSX exits unsuccessfully or fails after launch
- **THEN** the result SHALL return a recoverable error with bounded emulator diagnostics
- **AND** the server SHALL continue serving later requests

### Requirement: Read captured memory slices

`read_msx_memory` SHALL require a `captureId` and a region in `ram`, `vram`,
`vdpRegs`, or `cpuRegs`. It SHALL accept a bounded address and length,
validate them against the region size, and return hex bytes, a printable ASCII
preview, and total region size.

#### Scenario: RAM slice uses CPU addresses
- **WHEN** `read_msx_memory` requests a RAM address in `0xC000..0xFFFF` with a valid length
- **THEN** the returned bytes SHALL correspond to `address - 0xC000` in the RAM artifact
- **AND** the response SHALL include hex, ASCII preview, and region size

#### Scenario: Slice exceeds region or limit
- **WHEN** the requested address and length exceed the region bounds or maximum page length
- **THEN** the server SHALL return a recoverable error
- **AND** no out-of-bounds data SHALL be returned

#### Scenario: Requested optional region was not captured
- **WHEN** `read_msx_memory` requests VRAM or VDP registers for a capture without those artifacts
- **THEN** the server SHALL return a recoverable `artifact_not_found` error

### Requirement: Return the screenshot as MCP image content

`get_msx_screenshot` SHALL require a `captureId` with an available screenshot
and return an MCP `image` content block with `mimeType: "image/png"` and
base64 data, plus structured metadata and the existing text content block.

#### Scenario: Screenshot is returned as image content
- **WHEN** `get_msx_screenshot` is called for a capture with a screenshot
- **THEN** the tool result SHALL contain a content block with type `image` and `mimeType: "image/png"`
- **AND** the structured content SHALL include the artifact path and size
- **AND** the result SHALL remain valid MCP JSON-RPC on stdout

#### Scenario: Screenshot was disabled or missing
- **WHEN** `get_msx_screenshot` is called for a capture without a screenshot artifact
- **THEN** the server SHALL return a recoverable `artifact_not_found` error

### Requirement: Bound openMSX execution and support cancellation

A capture SHALL be bounded by a configurable host wall-clock timeout. A
cancellation notification for an in-flight capture SHALL terminate the openMSX
process tree, clean temporary files, and suppress further responses for that
request. Emulator output SHALL never be written to the MCP JSON-RPC stdout
stream.

#### Scenario: Capture times out
- **WHEN** openMSX does not finish within the configured timeout
- **THEN** the server SHALL terminate the process tree
- **AND** the request SHALL return a recoverable timeout error with diagnostic context

#### Scenario: In-flight capture is cancelled
- **WHEN** the client sends `notifications/cancelled` for a running capture
- **THEN** the server SHALL terminate the openMSX process tree and remove temporary settings
- **AND** it SHALL NOT send a response for the cancelled request
- **AND** later requests SHALL continue to work

#### Scenario: Emulator output stays off MCP stdout
- **WHEN** openMSX emits logs or diagnostics during capture
- **THEN** the output SHALL be captured or sent to stderr
- **AND** MCP stdout SHALL contain only valid JSON-RPC messages

### Requirement: Keep launcher authority and Tcl generation trusted

The openMSX executable, Flatpak application, extra openMSX arguments, and
custom settings SHALL come only from trusted server startup configuration, not
from tool arguments. Tool-supplied values SHALL be validated and safely encoded
into generated Tcl/config files without direct interpolation into openMSX
`-command` expressions.

#### Scenario: Agent cannot choose an arbitrary executable
- **WHEN** a tool call includes an unsupported field such as `openmsxExecutable`
- **THEN** input schema validation SHALL reject the call
- **AND** no process SHALL be launched

#### Scenario: Untrusted values cannot inject Tcl
- **WHEN** a tool call supplies strings containing Tcl metacharacters in labels, paths, machine names, or input text
- **THEN** the launcher SHALL encode them safely as data
- **AND** no extra Tcl command or host process SHALL execute

### Requirement: Work without repository skill files installed

The built `msxbas2rom` binary SHALL contain or generate the capture assets it
needs so MCP memory-debug capture does not depend on `.opencode/skills/`
existing at runtime. Capture artifacts and defaults SHALL remain compatible with
the `msx-memory-debug` skill.

#### Scenario: Capture runs outside the repository checkout
- **WHEN** the installed binary serves an MCP capture request from a workspace that is not the project checkout
- **THEN** openMSX capture SHALL still run using packaged/embedded assets
- **AND** no repository skill path SHALL be required

#### Scenario: Default skill behavior is preserved
- **WHEN** a capture uses defaults compatible with the skill
- **THEN** the default machine, delay, artifact names, and RAM mapping SHALL match the skill contract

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

### Requirement: Expose the compiler reference tool

The server SHALL expose `get_compiler_reference` in deterministic `tools/list` output with a strict input schema and complete annotations. The tool SHALL be read-only, non-destructive, idempotent, and closed-world, and SHALL work without a workspace path or external access.

#### Scenario: Compiler reference tool is discoverable

- **WHEN** a client calls `tools/list`
- **THEN** the result SHALL include `get_compiler_reference` in alphabetical order
- **AND** the tool SHALL declare its title, description, strict schema, and annotations
- **AND** it SHALL be marked read-only and idempotent, non-destructive, and closed-world

#### Scenario: Compiler reference tool ignores workspace state

- **WHEN** a client calls `get_compiler_reference` before any workspace file exists or after workspace files change
- **THEN** the tool SHALL return identical embedded reference data
- **AND** it SHALL NOT read or modify workspace files

### Requirement: Query the reference by section or entry name

`get_compiler_reference` SHALL accept an optional `section` selector and an optional case-insensitive `name` lookup supporting aliases. With no arguments it SHALL return the overview. Unknown entries SHALL return recoverable reference errors, while schema violations SHALL return recoverable structured validation errors without `isError`.

#### Scenario: Overview is returned by default

- **WHEN** `get_compiler_reference` is called without arguments
- **THEN** it SHALL return the overview section with available sections and entry counts
- **AND** the result SHALL be deterministic and compact

#### Scenario: Sections return targeted documentation

- **WHEN** `get_compiler_reference` receives a valid `section` such as `statements`, `functions`, `specialCommands`, `dataTypes`, `limitations`, `formats`, or `openmsxSetup`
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

### Requirement: Document MCP server activation for coding agents

The project SHALL provide `doc/misc/mcp-server.md` as the detailed guide for configuring and activating the MCP server manually or through agent guidance. README's EMBEDDED MCP SERVER section SHALL remain a concise entry point linking to that guide, and CONTRIBUTING's developer section SHALL reference the same guide.

#### Scenario: Agent setup guide is complete

- **WHEN** a developer or agent reads `doc/misc/mcp-server.md`
- **THEN** it SHALL explain manual activation, how to instruct an agent to activate and configure the server, protocol/workspace behavior, tool usage, and technical details moved from README
- **AND** it SHALL document `get_compiler_reference` and the offline compiler reference workflow

#### Scenario: openMSX setup guidance is documented

- **WHEN** a developer or agent reads `doc/misc/mcp-server.md`
- **THEN** it SHALL document the `openmsxSetup` reference section and that the server exposes the openMSX configuration guide through `get_compiler_reference`
- **AND** the guide SHALL cover JSON configuration, validation, `--mcp-config` launch, verification, and environment-variable precedence

#### Scenario: README remains concise and linked

- **WHEN** a reader opens the EMBEDDED MCP SERVER section in README
- **THEN** it SHALL state that the embedded MCP server exists to help agents use and understand the compiler
- **AND** it SHALL describe manual or agent-guided activation and link to `doc/misc/mcp-server.md` without duplicating the full technical reference

#### Scenario: Developer guide links the MCP guide

- **WHEN** a developer reads the developer documentation area in CONTRIBUTING
- **THEN** it SHALL reference `doc/misc/mcp-server.md`
- **AND** the documented tool list SHALL match the server's registered tools

### Requirement: Load an optional explicit MCP configuration file

The MCP server SHALL accept `--mcp-config <file>` only together with `--mcp` and read that trusted file once at startup. It SHALL NOT auto-discover configuration files in the workspace. Missing, unreadable, malformed, schema-invalid, or conflicting configuration SHALL report a clear error on stderr and exit non-zero before serving requests.

#### Scenario: Valid configuration is loaded at startup

- **WHEN** the server starts with `--mcp --workspace <dir> --mcp-config <file>` and the file is valid
- **THEN** the configured openMSX launcher settings SHALL be used by subsequent captures
- **AND** no configuration file read SHALL occur per tool call

#### Scenario: Configuration option is rejected outside MCP mode

- **WHEN** `--mcp-config <file>` is supplied without `--mcp`
- **THEN** the CLI SHALL report an invalid parameter error
- **AND** it SHALL exit non-zero

#### Scenario: Workspace configuration is not auto-discovered

- **WHEN** the server starts without `--mcp-config` while a configuration-named JSON file exists in the workspace
- **THEN** that file SHALL be ignored
- **AND** defaults and environment variables SHALL apply as before

#### Scenario: Invalid configuration stops startup

- **WHEN** the configuration file is missing, unreadable, malformed JSON, schema-invalid, or internally conflicting
- **THEN** the server SHALL write a diagnostic to stderr
- **AND** it SHALL exit non-zero without serving MCP requests

### Requirement: Define the versioned JSON configuration schema

The JSON file SHALL be an object with a mandatory integer `version` equal to `1` and an optional `tools` object. `tools` SHALL accept only an optional `openmsx` object with optional `executable`, `args`, `flatpakApp`, and `settingsPath` fields. Unknown fields or tool names, wrong types, and empty strings SHALL fail startup validation.

#### Scenario: Valid openMSX configuration is accepted

- **WHEN** the file contains `version: 1` and a `tools.openmsx` object with supported fields of the correct types
- **THEN** startup validation SHALL succeed
- **AND** the configured values SHALL participate in launcher configuration merging

#### Scenario: Minimal configuration is accepted

- **WHEN** the file contains only `version: 1` with no `tools` object or with an empty `tools` object
- **THEN** startup validation SHALL succeed
- **AND** launcher behavior SHALL fall back to defaults and environment variables

#### Scenario: Unknown or mistyped fields are rejected

- **WHEN** the file contains an unknown version, unknown tool or field, wrong value type, or an empty string
- **THEN** startup validation SHALL fail with a diagnostic naming the offending field
- **AND** no MCP request SHALL be served

#### Scenario: Arguments are a string array without shell parsing

- **WHEN** the file specifies `args`
- **THEN** it SHALL be accepted only as an array of non-empty strings
- **AND** those strings SHALL be passed as separate launcher arguments without shell evaluation

### Requirement: Keep the MCP tool catalog independent of JSON configuration

JSON configuration SHALL provide startup settings for optional tool integrations only. It SHALL NOT enable, disable, rename, or alter `tools/list`, tool input schemas, or the registered tool count.

#### Scenario: Tool catalog remains fixed

- **WHEN** the server starts with or without `--mcp-config`
- **THEN** `tools/list` SHALL return the same deterministic set of 28 tools
- **AND** tool schemas and annotations SHALL remain unchanged

#### Scenario: Tool calls cannot override startup tool settings

- **WHEN** a tool call attempts to supply launcher settings such as an executable or arguments
- **THEN** input schema validation SHALL reject the call
- **AND** the startup configuration SHALL remain unchanged

### Requirement: Merge JSON settings with environment variables by field

The server SHALL resolve openMSX launcher settings with precedence defaults < JSON configuration < non-empty environment variables on a per-field basis. `OPENMSX_EXECUTABLE`, `OPENMSX_ARGS`, `OPENMSX_FLATPAK_APP`, and `MSX_DEBUG_SETTINGS` SHALL map to `executable`, `args`, `flatpakApp`, and `settingsPath`, respectively.

#### Scenario: JSON supplies settings when environment is absent

- **WHEN** the JSON file defines openMSX settings and the corresponding environment variables are unset or empty
- **THEN** the JSON values SHALL be used
- **AND** fields absent from both sources SHALL use their defaults

#### Scenario: Environment overrides only specified fields

- **WHEN** the JSON defines `executable` and `args` and the environment defines only `OPENMSX_ARGS`
- **THEN** the environment `OPENMSX_ARGS` value SHALL override `args`
- **AND** the JSON `executable` SHALL remain effective

#### Scenario: Environment-only behavior is preserved

- **WHEN** no `--mcp-config` file is supplied
- **THEN** existing openMSX environment variable behavior and defaults SHALL remain unchanged
- **AND** `OPENMSX_ARGS` SHALL retain shell-word parsing without shell evaluation

### Requirement: Handle Flatpak and executable setting conflicts

Within one JSON file, `flatpakApp` SHALL NOT coexist with `executable` or `args`; that combination SHALL fail startup. When `flatpakApp` and `executable` or `args` arise from different sources during JSON-environment merging, `flatpakApp` SHALL win and the executable/arguments SHALL be ignored as in existing environment behavior.

#### Scenario: Internal JSON conflict fails startup

- **WHEN** one JSON file defines `flatpakApp` together with `executable` or `args`
- **THEN** startup validation SHALL fail with a diagnostic
- **AND** no openMSX process SHALL be launched

#### Scenario: Cross-source conflict favors Flatpak

- **WHEN** JSON defines `flatpakApp` and the environment defines `OPENMSX_ARGS`, or JSON defines `executable`/`args` and the environment defines `OPENMSX_FLATPAK_APP`
- **THEN** the effective launcher SHALL use the `flatpakApp` mode
- **AND** the executable and extra arguments SHALL be ignored

### Requirement: Resolve JSON settings paths relative to the configuration file

A JSON `settingsPath` SHALL be accepted as an absolute path or resolved relative to the directory containing the configuration file. Tilde expansion SHALL NOT be performed. The `MSX_DEBUG_SETTINGS` environment variable SHALL retain its existing relative-to-process-working-directory behavior.

#### Scenario: Relative settings path uses config directory

- **WHEN** JSON specifies a relative `settingsPath`
- **THEN** it SHALL resolve against the configuration file directory rather than the process working directory or workspace root

#### Scenario: Absolute settings path is used as-is

- **WHEN** JSON specifies an absolute `settingsPath`
- **THEN** that path SHALL be used without rebasing

#### Scenario: Tilde is not expanded

- **WHEN** JSON specifies a `settingsPath` beginning with `~`
- **THEN** it SHALL be treated as a literal path segment rather than expanded to the user home directory

#### Scenario: Environment settings path keeps legacy behavior

- **WHEN** `MSX_DEBUG_SETTINGS` overrides a JSON `settingsPath`
- **THEN** the environment value SHALL resolve as it does today relative to the process working directory

### Requirement: Document JSON startup configuration for MCP users

`doc/misc/mcp-server.md` SHALL document `--mcp-config`, the version 1 schema, precedence over environment variables, Flatpak conflict rules, `settingsPath` resolution, and startup error behavior. It SHALL describe the file as an alternative to openMSX environment variables that leaves the 28-tool catalog unchanged.

#### Scenario: User can configure MCP tools from the guide

- **WHEN** a user reads the MCP server guide
- **THEN** the guide SHALL show a valid JSON example and the `--mcp-config` invocation
- **AND** it SHALL explain how environment variables interact with the file

#### Scenario: Startup errors are discoverable in documentation

- **WHEN** a user encounters a configuration startup failure
- **THEN** the guide SHALL identify invalid JSON, schema violations, unknown fields, and Flatpak conflicts as error cases
- **AND** it SHALL state that errors are reported on stderr with a non-zero exit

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

### Requirement: Expose embedded openMSX setup guidance to agents

The server SHALL expose an embedded `openmsxSetup` section from
`get_compiler_reference` that guides agents through detecting openMSX, creating
and validating a `--mcp-config` JSON file, launching the server, and verifying
the connection. `server/discover` instructions and the `emulator_not_found`
capture error hint SHALL point agents to that section. The guidance SHALL state
that a running server cannot modify its own startup configuration or restart
itself.

#### Scenario: openMSX setup section is available offline

- **WHEN** a client calls `get_compiler_reference` with `section: "openmsxSetup"`
- **THEN** it SHALL return deterministic embedded guidance without reading workspace files or external resources
- **AND** the guidance SHALL cover native and Flatpak openMSX detection, `version: 1`, `tools.openmsx`, the `flatpakApp` conflict, `settingsPath` resolution, `--mcp-config` launch, `server/discover`/`tools/list` verification, and environment-variable precedence
- **AND** it SHALL explain that the configuration is read only at startup and requires restarting the MCP server

#### Scenario: Discovery instructions point to setup guidance

- **WHEN** a client calls `server/discover`
- **THEN** the result instructions SHALL mention `get_compiler_reference` with section `openmsxSetup` for configuring openMSX

#### Scenario: Missing openMSX executable points to setup guidance

- **WHEN** `capture_msx_memory` fails because the openMSX executable cannot be launched
- **THEN** the recoverable error SHALL retain `motivo: "emulator_not_found"` and SHALL include a hint pointing to `get_compiler_reference` section `openmsxSetup`
