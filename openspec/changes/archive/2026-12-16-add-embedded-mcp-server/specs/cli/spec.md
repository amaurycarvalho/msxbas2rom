# Spec Delta

## ADDED Requirements

### Requirement: CLI can start the embedded MCP server

The CLI SHALL accept `--mcp` to start the embedded MCP server over stdio
without compiling a file. In this mode it SHALL accept `--workspace <dir>` to
select the workspace root (default current directory), reject compile-only
options and positional input files, keep stdout reserved for MCP JSON-RPC
messages, send diagnostics to stderr, and exit cleanly on stdin EOF. Help text
SHALL list `--mcp` and `--workspace`.

#### Scenario: MCP mode starts without normal CLI output
- **WHEN** `msxbas2rom --mcp` is executed
- **THEN** the embedded MCP server SHALL start
- **AND** no header, help, or compilation summary SHALL be printed to the JSON-RPC stdout stream

#### Scenario: Workspace option selects the root
- **WHEN** `msxbas2rom --mcp --workspace project` is executed
- **THEN** `project` SHALL be used as the canonical workspace root

#### Scenario: Incompatible arguments are rejected in MCP mode
- **WHEN** `msxbas2rom --mcp` receives compile options or a positional input file
- **THEN** the CLI SHALL report an invalid parameter error on stderr
- **AND** the process SHALL exit with a non-zero status

#### Scenario: Help lists MCP options
- **WHEN** `msxbas2rom --help` is executed
- **THEN** the help text SHALL list `--mcp` and `--workspace`
