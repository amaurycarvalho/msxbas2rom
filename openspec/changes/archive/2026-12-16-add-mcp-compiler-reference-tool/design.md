# Design

## Context

See `proposal.md` for motivation. The embedded MCP server registers tools in a
sorted registry in `src/cli/mcp/` and receives dependencies from the single
composition root in `src/cli/runner/runner.cpp`. The current MCP schema
validator supports a restricted JSON Schema subset, so new tools use flat
objects, enums, scalar bounds, and explicit handler-side checks rather than
`oneOf`/`anyOf`.

The compiler language surface is implemented by keyword-strategy factories and
strategies:

- parser statements: `src/application/parser/statements/factory/parser_statement_strategy_factory.cpp`
  and `src/application/parser/statements/strategies/`;
- compiler statements and special commands: `src/application/compiler/statements/factory/compiler_statement_strategy_factory.cpp`
  and `src/application/compiler/compiler/compiler_cmd_handler.cpp` plus
  `src/application/compiler/statements/strategies/cmd/`;
- functions: `src/application/compiler/functions/factory/compiler_function_strategy_factory.cpp`
  and `src/application/compiler/functions/strategies/`.

Statement/function syntax, parameter restrictions, aliases, and unsupported
forms are not currently exposed as data. README embeds the complete MCP tool
description and technical guidance, while the language reference lives in the
project wiki and the MSX2 Technical Handbook. Those references may be consulted
during authoring, but the MCP server must remain fully offline at runtime.

## Goals / Non-Goals

**Goals:**

- Provide one compact, deterministic, offline MCP tool,
  `get_compiler_reference`, backed by an immutable application-layer catalog
  compiled into the binary.
- Cover basic MSX-BASIC semantics, every supported statement, function, and
  special command, limitations/unsupported forms, data types, and ROM/symbol
  formats.
- Keep the catalog aligned with the C++ compiler implementation and add tests
  that fail when keywords or commands are undocumented.
- Move detailed MCP technical documentation into `doc/misc/mcp-server.md`
  while keeping README and CONTRIBUTING concise entry points.

**Non-Goals:**

- Changing compiler syntax, parser behavior, generated code, ROM output, or
  symbol export behavior.
- Generating documentation dynamically by introspecting or executing compiler
  strategies at runtime.
- Reading the wiki, MSX2 Technical Handbook, or any Markdown file at MCP
  runtime.
- Adding a network documentation service, external search, or a second MCP
  tool for the reference.
- Auto-updating documentation files when compiler code changes; coverage tests
  enforce synchronization instead.

## Decisions

### 1. Immutable application-layer catalog compiled into the binary

Create an application module under `src/application/reference/` containing:

- value types for a reference entry: canonical name, aliases, kind
  (`statement`, `function`, `specialCommand`), category, purpose, syntax,
  parameters, notes, and support status;
- a section model with stable identifiers and titles for `overview`,
  `msxBasic`, `statements`, `functions`, `specialCommands`, `dataTypes`,
  `limitations`, and `formats`;
- an immutable catalog with lookup by section and normalized name/alias;
- a small query facade used by the MCP handler.

Catalog content lives as checked-in structured C++ data (or raw string sections
plus entry tables) compiled into the executable, not loaded from disk. An
alternative of reading a Markdown file beside the binary was rejected because it
would break standalone distribution and the 100% offline requirement. Build-time
generation was also avoided to keep the C++11 Makefile build simple and make the
runtime source of truth directly inspectable and testable.

### 2. Compact tool contract: one tool with section and name query

Register `get_compiler_reference` as the 28th MCP tool with annotations
`readOnlyHint: true`, `destructiveHint: false`, `idempotentHint: true`, and
`openWorldHint: false`. Its strict input schema accepts only:

- `section`: optional enum of `overview`, `msxBasic`, `statements`,
  `functions`, `specialCommands`, `dataTypes`, `limitations`, `formats`;
- `name`: optional non-empty string for case-insensitive lookup by canonical
  name or alias (for example `?` for `PRINT` or `_` for `CALL`).

No arguments returns the `overview` section. Supplying `name` returns matching
entries; supplying both restricts matches to the selected section. Results are
structured and deterministic: `ok`, `section`, `title`, `summary`, optional
`markdown`/`content`, `entries`, `availableSections`, and section/entry counts.
Each command/function entry returns purpose, syntax, parameters, aliases, notes,
and support status. An unknown name returns a recoverable
`reference_not_found` error with `motivo`/`detalhe`/`dica`; unsupported sections
or unknown fields are rejected by schema validation with `isError: true`.

Sections are compact and individually addressable, avoiding an unbounded "all"
response. No pagination is required because each section is bounded and entry
lookup targets a single keyword; entries are sorted deterministically by
canonical name.

### 3. Content scope and implementation-derived syntax

The catalog covers:

- **MSX-BASIC basics**: program line structure, comments, literals, variables,
  expressions, operators, control flow, arrays, I/O, graphics, sound, traps,
  file/resource statements, and general conventions accepted by the compiler.
- **Statements**: every supported BASIC statement with purpose, syntax,
  parameters, accepted variants, aliases, and notes/limitations.
- **Functions**: every supported BASIC and compiler-specific function with
  return type/behavior, syntax, parameters, and notes.
- **Special commands**: `CMD` subcommands and compiler-specific directives such
  as resource/font/sprite/tile/MTF/player/Turbo commands, with accepted forms
  and argument constraints.
- **Data types**: integer, single/double precision numeric behavior, strings,
  arrays, default type declarations, conversions, ranges, and memory/layout
  constraints as implemented.
- **Limitations**: unsupported statements/functions and unsupported parameter
  variants discovered in compiler strategies (for example `RESUME`, restricted
  graphics parameter forms, deprecated `PCODE`, and machine-specific caveats),
  plus compiler limits such as line length, resources, block sizes, and memory.
- **Formats**: ROM modes (`plain`, `ascii8`, `ascii16`, `ascii16x`, `konami4`,
  `konamiSCC`) and output artifacts; symbol formats (`noi`, `cdb`, `elf`,
  `omds`, `symbol`) and their purpose/options.

Wording is based primarily on the C++ strategies and existing tests; the project
wiki and MSX2 Technical Handbook pages referenced by the request are used only
as supplementary authoring references. No external content is fetched by the
server or required at runtime.

### 4. Drift prevention against compiler registries

Add read-only keyword-list accessors to the parser statement, compiler
statement, and compiler function strategy factories (or an equivalent
application-level registry) so unit tests can compare registered keywords with
catalog entries. Tests normalize known aliases (`?`, `_`, `OPEN_GRP`,
internal/no-op keys) through an explicit allowlist and fail with the missing
keyword when a registry entry has no catalog coverage. Special `CMD` commands
are covered by an explicit command registry/list and tests against the compiler
command handlers/parser recognition. Each entry is validated to have non-empty
purpose, syntax, and parameter fields; representative complex syntax variants
are exercised through compilation or parser tests so documented accepted and
rejected forms stay aligned with the implementation.

### 5. MCP wiring and safety

Expose the catalog through the existing MCP tool registration in
`src/cli/mcp/mcp_tool_handlers.cpp`, injecting the reference dependency through
`McpToolDependencies` from `src/cli/runner/runner.cpp` and test support. The
handler does no path resolution, filesystem access, workspace mutation, or
network work. Invalid arguments are rejected by schema validation before the
handler runs. Existing tool ordering remains alphabetical and snapshot
rev/default handling is unchanged.

### 6. Documentation split and agent guidance

Create `doc/misc/mcp-server.md` containing the detailed technical content
currently under README's EMBEDDED MCP SERVER section, plus:

- manual activation (`msxbas2rom --mcp --workspace <dir>`), client
  configuration, stdio/protocol expectations, and troubleshooting;
- instructions an agent can follow to activate/configure the server itself;
- the complete tool list including `get_compiler_reference` and examples for
  using the offline compiler reference before editing/compiling BASIC;
- workspace, openMSX environment, integration test, and safety details moved
  from README.

README's EMBEDDED MCP SERVER section becomes a short overview stating that the
embedded MCP server helps agents understand and use the compiler, can be
activated manually or by instructing an agent, and links to
`doc/misc/mcp-server.md`. CONTRIBUTING's developer/documentation section links
the same guide. Tool inventory expectations in unit and integration tests update
from 27 to 28 tools and include `get_compiler_reference`.

## Risks / Trade-offs

- **[Risk] Large or stale reference content** -> Keep sections compact and
  individually queryable; enforce non-empty fields and factory coverage tests so
  new keywords cannot silently go undocumented.
- **[Risk] Documentation drifts from implementation details** -> Author syntax
  by auditing parser/compiler/CMD strategies and back it with representative
  compile/parser tests; coverage tests catch missing keywords.
- **[Risk] Tool output is too large for an agent context** -> Default to a
  compact overview, require explicit section or entry name lookup, and avoid an
  unbounded all-in-one response.
- **[Risk] Moving README content breaks references** -> Preserve all technical
  details in `doc/misc/mcp-server.md`, update README and CONTRIBUTING links, and
  verify documented tool names/counts against tests.
- **[Risk] Adding keyword accessors changes public internals** -> Limit them to
  read-only const accessors used by application/tests, with no behavior change
  to existing strategy lookup.

## Migration Plan

No data migration is required. The new tool is additive and read-only; existing
MCP protocol revision, tools, workspace behavior, and compiler output remain
unchanged. Rollback removes the reference catalog/tool registration, restores
the existing README MCP section content, and reverts CONTRIBUTING/doc changes
without affecting compiled programs or workspace files.
