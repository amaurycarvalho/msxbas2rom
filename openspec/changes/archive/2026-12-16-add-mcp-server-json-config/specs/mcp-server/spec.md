# Spec Delta

## ADDED Requirements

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
