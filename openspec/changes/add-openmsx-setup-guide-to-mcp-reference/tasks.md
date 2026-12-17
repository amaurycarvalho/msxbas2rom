# Tasks

## 1. Embedded openMSX setup section

- [x] 1.1 Add the `openmsxSetup` section with complete configuration guidance to `CompilerReferenceCatalog`, update the overview and unknown-section hint, and verify reference catalog unit tests cover the section content.
- [x] 1.2 Expose `openmsxSetup` in the `get_compiler_reference` input schema and description; add/update MCP reference tests for available sections and schema enum, and verify they pass.

## 2. Discovery and capture pointers

- [x] 2.1 Update `server/discover` instructions to point to `get_compiler_reference` section `openmsxSetup`; add protocol test coverage and verify it passes.
- [x] 2.2 Update the `emulator_not_found` capture hint to include the setup reference pointer; add debug capture test coverage and verify it passes.

## 3. Documentation

- [x] 3.1 Update `doc/misc/mcp-server.md` compiler reference and openMSX configuration sections to document `openmsxSetup` and the server-provided guidance; verify documented sections match implemented behavior.

## 4. Verification

- [x] 4.1 Run affected unit suites, `make test-architecture`, `make lint`, and `openspec validate add-openmsx-setup-guide-to-mcp-reference --strict`; verify all pass.
