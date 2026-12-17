# Tasks

## 1. Embedded compiler reference catalog

- [x] 1.1 Expose read-only keyword lists from the parser statement, compiler statement, and compiler function strategy factories plus an explicit compiler `CMD` command list so documentation coverage can be compared against the implementation; verify with unit tests that registered keywords and special commands are visible without changing compilation behavior.
- [x] 1.2 Audit statement, function, and `CMD` strategy implementations (using the project wiki and MSX2 Technical Handbook only as supplementary authoring references) and add the immutable application-layer reference catalog with sections and entries for MSX-BASIC basics, supported statements/functions/special commands, purpose/syntax/parameters/aliases/notes/support status, data types, limitations/unsupported constructs, and ROM/symbol formats; verify catalog tests assert deterministic ordering, non-empty fields, and representative syntax accepted/rejected by the compiler.
- [x] 1.3 Add drift-prevention tests comparing the catalog with parser/compiler factory keywords and the `CMD` command list, including explicit alias/internal-key allowlists and missing-keyword diagnostics; verify `make test-unit` passes and a synthetic missing keyword makes the coverage test fail.

## 2. MCP compiler reference tool

- [x] 2.1 Register `get_compiler_reference` with a strict optional `section` enum and optional `name` lookup schema, read-only/idempotent/non-destructive/closed-world annotations, deterministic structured results, and recoverable unknown-reference errors; wire the catalog through MCP dependencies and the composition root without workspace, filesystem, or network access; verify MCP unit tests cover discovery/order/annotations, schema validation, default overview, every section, case-insensitive and alias lookup, unknown entries, and offline determinism.
- [x] 2.2 Update tool inventory expectations from 27 to 28 tools across unit tests and `tests/integration/cli/run_mcp_integration.py`; extend the MCP integration script to query overview, sections, and entry names through `get_compiler_reference` without a workspace dependency and verify `make test-unit` and `make -C tests/integration mcp-integration` pass.

## 3. MCP activation and technical documentation

- [x] 3.1 Create `doc/misc/mcp-server.md` containing the detailed technical content moved from README, manual activation and client configuration, instructions for directing a coding agent to activate/configure the server, full tool inventory including `get_compiler_reference`, and troubleshooting/offline reference workflow; verify the documented tool names and count match `tools/list` and tests.
- [x] 3.2 Reduce README's EMBEDDED MCP SERVER section to a concise statement that the embedded MCP server helps agents understand/use the compiler and can be activated manually or through agent guidance, with a link to `doc/misc/mcp-server.md`; add a reference to the same guide in CONTRIBUTING's developer documentation area; verify the links and sections exist and no full technical reference remains duplicated in README.

## 4. Integration and quality gates

- [x] 4.1 Run `openspec validate add-mcp-compiler-reference-tool --strict`, `make lint`, `make test-unit`, `make test-architecture`, and `make -C tests/integration mcp-integration`; verify all pass with 28 tools, no compiler behavior regressions, and no filesystem or network access in the reference tool path.

## Workflow follow-up

- Archive the change after the project's review requirements are satisfied.
- Verify the archived specs and active change list after archiving.
