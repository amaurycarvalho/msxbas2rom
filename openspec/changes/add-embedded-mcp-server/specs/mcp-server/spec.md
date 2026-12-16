# Spec Delta

## Purpose

Defines the embedded MCP server available through `msxbas2rom --mcp`, including
stdio transport, protocol revision `2026-07-28`, stateless handles, workspace
confinement, compilation, inspection, editing, search, and structured results.

## ADDED Requirements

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

Every request SHALL carry `params._meta` containing
`io.modelcontextprotocol/protocolVersion` and
`io.modelcontextprotocol/clientCapabilities`. The server SHALL use only the
metadata supplied in each request and SHALL NOT rely on prior requests on the
same connection. Requests missing required metadata or with invalid metadata
types SHALL be rejected with JSON-RPC `-32602`.

#### Scenario: Valid request metadata is accepted
- **WHEN** a request carries the supported protocol version and a client capabilities object in `params._meta`
- **THEN** the server SHALL process the request using only that metadata

#### Scenario: Missing metadata is rejected
- **WHEN** a request omits `io.modelcontextprotocol/protocolVersion` or `clientCapabilities` from `params._meta`
- **THEN** the server SHALL return JSON-RPC error `-32602`
- **AND** it SHALL NOT execute the requested operation

#### Scenario: Stateless request processing
- **WHEN** a second request arrives on the same connection without its own required metadata
- **THEN** the server SHALL NOT reuse metadata from the previous request
- **AND** it SHALL reject the request with `-32602`

### Requirement: Negotiate protocol version and reject legacy initialize

The server SHALL implement protocol revision `2026-07-28`. A request carrying
another protocol version SHALL return `UnsupportedProtocolVersionError` with
JSON-RPC code `-32022` and `data.supported` and `data.requested`. The server
SHALL NOT implement an `initialize` handshake; an `initialize` request SHALL
return JSON-RPC `-32601` with a message naming `2026-07-28` as supported.

#### Scenario: Unsupported version lists supported versions
- **WHEN** a request declares a protocol version other than `2026-07-28`
- **THEN** the server SHALL return JSON-RPC `-32022`
- **AND** `error.data.supported` SHALL include `2026-07-28`
- **AND** `error.data.requested` SHALL contain the requested version

#### Scenario: Legacy initialize receives diagnostic
- **WHEN** a client sends `initialize`
- **THEN** the server SHALL return JSON-RPC `-32601`
- **AND** the error message SHALL name `2026-07-28` as a supported version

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

#### Scenario: Unknown RPC method is reported
- **WHEN** a client sends an unknown JSON-RPC method
- **THEN** the server SHALL return JSON-RPC `-32601`
- **AND** the server SHALL continue serving later messages

### Requirement: Use stateless explicit handles across requests

The server SHALL NOT associate state with a connection or process identity.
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
- **THEN** the server SHALL return a structured validation error with `isError: true`
- **AND** compilation SHALL NOT execute

#### Scenario: Output path is confined to the workspace
- **WHEN** `compile_program` receives an `outputPath` whose resolved target is outside the workspace
- **THEN** the server SHALL return a recoverable error
- **AND** no artifact SHALL be written

### Requirement: Return structured compilation results and snapshots

`compile_program` SHALL execute the core compilation workflow, write ROM and
requested symbol artifacts inside the workspace, and return `compilationId`,
success/exit status, ASCII8 retry flag, artifact metadata, statistics, and
diagnostics. A failed compilation SHALL also return a `compilationId` and report
`ok: false` with `motivo`, `detalhe`, and `dica` in structured content without
`isError`.

#### Scenario: Successful compilation returns artifacts and handle
- **WHEN** `compile_program` compiles a valid program
- **THEN** the result SHALL include `compilationId`, success status, exit status, artifact metadata, statistics, and diagnostics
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
plus `nextCursor` when more results exist.

#### Scenario: Search results are deterministic
- **WHEN** `search_source` searches a directory with valid arguments
- **THEN** matches SHALL be ordered by path, line, and column
- **AND** each match SHALL include path, line, column, length, text, and match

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

`tools/call` SHALL return `resultType: "complete"` with `structuredContent` and
a text content block containing readable text and serialized JSON. Recoverable
domain errors SHALL return `ok: false`, `motivo`, `detalhe`, and `dica` in
`structuredContent` without `isError`. Schema validation failures and untreated
internal failures SHALL return `isError: true` with structured error content,
and internal failures SHALL leave the server serving later requests.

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
- **THEN** the server SHALL return a structured validation error with `isError: true`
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
