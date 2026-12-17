# Proposal

## Why

Coding agents using the embedded MCP server can edit and compile MSX-BASIC
files, but they have no offline, objective reference describing what the
compiler accepts. Today that knowledge is scattered across the C++ parser and
compiler strategies, the project wiki, and the MSX2 Technical Handbook, so
agents either guess syntax, write unsupported constructs, or need external
documentation and internet access. In addition, the MCP server documentation in
README has grown into a long technical reference that makes activation and
daily agent use harder to find.

## What Changes

- Add one read-only MCP tool, `get_compiler_reference`, that returns a compact,
  deterministic reference for the MSX-BASIC language accepted by msxbas2rom.
- Embed the entire reference catalog in the compiler binary so it works 100%
  offline, without workspace files, external documents, or network requests.
- Document every supported statement, function, and compiler special command
  with objective purpose, syntax, parameters, aliases, notes, and support
  status derived from the C++ parser/compiler implementations.
- Include sections for basic MSX-BASIC structure and semantics, supported
  commands and functions, compiler limitations and unsupported constructs,
  data types, and ROM and symbol export formats.
- Support compact section queries and case-insensitive command/function/alias
  lookup so agents can retrieve only the documentation they need.
- Add coverage tests that fail when a parser/compiler keyword or special
  command is missing from the reference, plus MCP tool/schema/integration tests
  for offline behavior and deterministic results.
- Move the detailed MCP server usage and technical guidance from README into
  `doc/misc/mcp-server.md`, covering both manual activation and agent-guided
  configuration; leave a concise EMBEDDED MCP SERVER summary in README with a
  link to that document, and reference the same guide from CONTRIBUTING's
  developer section.

## Capabilities

### New Capabilities

- `compiler-reference`: Defines the embedded offline compiler language
  reference catalog, its content coverage, source-of-truth alignment with the
  compiler implementation, and compact/queryable section model.

### Modified Capabilities

- `mcp-server`: Adds the `get_compiler_reference` tool contract and documents
  the agent-facing MCP setup guide and README/CONTRIBUTING linking behavior.

## Impact

Affected areas include a new application reference catalog under
`src/application/reference/`, MCP tool registration and dependency wiring in
`src/cli/mcp/` and `src/cli/runner/runner.cpp`, unit/integration test inventory
expectations (27 to 28 tools), and documentation files `README.md`,
`CONTRIBUTING.md`, and `doc/misc/mcp-server.md`. The compiler output, runtime
behavior, MCP protocol revision, and existing tools remain compatible. No new
runtime dependency, filesystem read, or network access is introduced.
