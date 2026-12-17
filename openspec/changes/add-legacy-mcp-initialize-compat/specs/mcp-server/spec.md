# Spec Delta: mcp-server

## MODIFIED Requirements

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

### Requirement: Use structured result and error envelopes

In modern protocol mode, `tools/call` SHALL return `resultType: "complete"`
with `structuredContent` and a text content block containing readable text and
serialized JSON. Recoverable domain errors and agent-correctable validation
errors SHALL return `ok: false`, `motivo`, `detalhe`, and `dica` in
`structuredContent` without `isError`. Untreated internal failures SHALL return
`isError: true` with structured error content and SHALL leave the server serving
later requests.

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

## REMOVED Requirements

### Requirement: Negotiate protocol version and reject legacy initialize
**Reason**: Replaced by legacy client compatibility that accepts `initialize` on a new connection while preserving modern version negotiation.
**Migration**: Modern clients continue sending per-request `_meta` with protocol version `2026-07-28`; legacy clients use the `initialize` handshake and receive translated responses.

## ADDED Requirements

### Requirement: Negotiate modern and legacy protocol versions

The server SHALL implement modern protocol revision `2026-07-28`. A modern
request carrying another protocol version SHALL return JSON-RPC `-32022` with
`data.supported` and `data.requested`. The server SHALL accept a legacy
`initialize` request whose `protocolVersion` is `2024-11-05`, `2025-03-26`,
`2025-06-18`, or `2026-07-28`, and SHALL reject other versions with `-32022`
naming the supported versions without terminating the connection.

#### Scenario: Unsupported modern version lists supported versions
- **WHEN** a request with `_meta` declares a protocol version other than `2026-07-28`
- **THEN** the server SHALL return JSON-RPC `-32022`
- **AND** `error.data.supported` SHALL include `2026-07-28`
- **AND** `error.data.requested` SHALL contain the requested version

#### Scenario: Legacy initialize negotiates a supported version
- **WHEN** a client sends `initialize` with protocol version `2025-06-18` without `params._meta`
- **THEN** the server SHALL accept the handshake
- **AND** the result SHALL report the negotiated protocol version and tool capabilities

#### Scenario: Legacy initialize with unsupported version reports supported versions
- **WHEN** a client sends `initialize` with an unsupported protocol version
- **THEN** the server SHALL return JSON-RPC `-32022` naming `2026-07-28` and the supported legacy versions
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
