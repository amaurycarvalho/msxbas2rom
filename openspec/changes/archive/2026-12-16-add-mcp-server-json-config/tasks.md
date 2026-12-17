# Tasks

## 1. Configuration parser and file loader

- [x] 1.1 Implement version 1 JSON parsing and strict validation for `tools.openmsx` (`executable`, string-array `args`, `flatpakApp`, `settingsPath`), rejecting unknown fields/tool names, wrong types, empty strings, missing/unsupported versions, and internal `flatpakApp` + `executable`/`args` conflicts; verify with unit tests covering valid, minimal, unknown/mistyped, and conflicting documents.
- [x] 1.2 Implement `settingsPath` resolution so absolute paths stay unchanged and relative paths resolve against the configuration file directory without tilde expansion, while preserving `MSX_DEBUG_SETTINGS` passthrough semantics; verify with unit tests for absolute, relative, tilde, and config-directory location cases.
- [x] 1.3 Add the trusted file adapter that reads the config file once and returns typed configuration or a field-qualified diagnostic for missing, unreadable, malformed, and schema-invalid files; verify with file-adapter tests marked `// test-inventory: file-adapter` using OS temporary directories.

## 2. CLI option and launcher merge

- [x] 2.1 Add the `--mcp-config <file>` CLI option and help text, and reject it when `--mcp` is absent; verify with CLI/options tests and an invocation showing a non-zero error outside MCP mode.
- [x] 2.2 Wire startup loading in the MCP composition root and merge defaults < JSON < non-empty environment variables per field, preserving `OPENMSX_ARGS` shell-word parsing, existing Flatpak-wins behavior across sources, and non-zero startup failure for invalid configuration; verify with unit tests for precedence, per-field override, Flatpak cross-source conflict, and legacy environment-only behavior.
- [x] 2.3 Confirm JSON configuration does not alter registered MCP tools, input schemas, annotations, or the 28-tool `tools/list` count, and that tool calls cannot supply launcher settings; verify existing protocol/tools/reference tests pass and document the verified tool count.

## 3. Documentation and integration coverage

- [x] 3.1 Update `doc/misc/mcp-server.md` with the `--mcp-config` option, version 1 schema example, precedence rules, Flatpak conflict behavior, `settingsPath` resolution, startup error behavior, and environment-variable alternative; verify the guide's tool catalog still matches the 28 registered tools and documented command/example is valid.
- [x] 3.2 Extend the MCP integration test to launch the server with a valid `--mcp-config` file and to verify an invalid config exits non-zero with stderr diagnostics; verify `make -C tests/integration mcp-integration` passes.

## 4. Final verification

- [x] 4.1 Run `openspec validate add-mcp-server-json-config --strict`, `make lint`, `make test-unit`, `make test-architecture`, `make release`, and `make -C tests/integration mcp-integration`; verify all pass before moving to archive.

## Workflow follow-up

- Archive the change after review and approval.
- Verify the archived change and synchronized `mcp-server` specification.
