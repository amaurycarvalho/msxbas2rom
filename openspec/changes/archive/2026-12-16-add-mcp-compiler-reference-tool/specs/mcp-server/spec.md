# Spec Delta

## ADDED Requirements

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

`get_compiler_reference` SHALL accept an optional `section` selector and an optional case-insensitive `name` lookup supporting aliases. With no arguments it SHALL return the overview. Unknown entries SHALL return recoverable reference errors, while schema violations SHALL return structured validation errors.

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
- **THEN** schema validation SHALL return `isError: true`
- **AND** the request SHALL NOT produce reference data

### Requirement: Document MCP server activation for coding agents

The project SHALL provide `doc/misc/mcp-server.md` as the detailed guide for configuring and activating the MCP server manually or through agent guidance. README's EMBEDDED MCP SERVER section SHALL remain a concise entry point linking to that guide, and CONTRIBUTING's developer section SHALL reference the same guide.

#### Scenario: Agent setup guide is complete

- **WHEN** a developer or agent reads `doc/misc/mcp-server.md`
- **THEN** it SHALL explain manual activation, how to instruct an agent to activate and configure the server, protocol/workspace behavior, tool usage, and technical details moved from README
- **AND** it SHALL document `get_compiler_reference` and the offline compiler reference workflow

#### Scenario: README remains concise and linked

- **WHEN** a reader opens the EMBEDDED MCP SERVER section in README
- **THEN** it SHALL state that the embedded MCP server exists to help agents use and understand the compiler
- **AND** it SHALL describe manual or agent-guided activation and link to `doc/misc/mcp-server.md` without duplicating the full technical reference

#### Scenario: Developer guide links the MCP guide

- **WHEN** a developer reads the developer documentation area in CONTRIBUTING
- **THEN** it SHALL reference `doc/misc/mcp-server.md`
- **AND** the documented tool list SHALL match the server's registered tools
