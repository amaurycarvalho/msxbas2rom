# Spec Delta: mcp-server

## MODIFIED Requirements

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

## ADDED Requirements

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
