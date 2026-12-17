# Proposal

## Why

The MCP server's optional openMSX launcher currently depends only on inherited
environment variables, which is awkward to manage per project or client and
offers no structured configuration file for future optional tool integrations.
A versioned startup JSON configuration gives users an explicit, predictable
alternative without weakening the trusted-configuration boundary.

## What Changes

- Add an optional `--mcp-config <file>` CLI option, valid only with `--mcp`, to
  load trusted startup configuration in MCP mode; no automatic workspace
  discovery is introduced.
- Define versioned JSON configuration (`version: 1`) with a `tools.openmsx`
  section supporting `executable`, `args`, `flatpakApp`, and `settingsPath`.
- Merge configuration with precedence defaults < JSON < environment variables
  on a per-field basis; preserve existing environment parsing and launcher
  behavior.
- Reject missing or malformed files, invalid schemas, unknown fields, empty
  strings, wrong types, and internal `flatpakApp` + `executable`/`args`
  conflicts at startup before serving requests.
- Document the JSON configuration and its precedence in
  `doc/misc/mcp-server.md`.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `mcp-server`: startup configuration for optional tool settings, including
  JSON schema, explicit file loading, environment precedence, Flatpak conflict
  handling, path resolution, and startup validation errors.

## Impact

- CLI startup option parsing and MCP composition-root wiring.
- New read-only startup configuration loader and launcher configuration merge.
- openMSX launcher startup configuration; tool schemas and the 28-tool catalog
  remain unchanged.
- MCP documentation (`doc/misc/mcp-server.md`).
- Unit tests for parsing, validation, precedence, path resolution, and startup
  errors; integration coverage for launching the MCP server with a config file.
