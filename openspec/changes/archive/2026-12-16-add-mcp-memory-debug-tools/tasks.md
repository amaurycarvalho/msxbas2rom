# Tasks

## 1. Application capture service and handles

- [x] 1.1 Define application debug-capture DTOs and ports for capture execution, capture storage, artifact metadata, memory regions, and register values under the application layer; verify the unit build and architecture boundary check compile without application-to-CLI or process-API dependencies.
- [x] 1.2 Implement the debug-capture service with workspace ROM validation, deterministic artifact naming, option defaults/precedence, metadata parsing, artifact revision capture, and structured error mapping; verify with headless unit tests using in-memory workspace and fake runner collaborators.
- [x] 1.3 Implement the bounded capture handle store with opaque IDs, injectable ID generation/time, one-hour TTL, maximum of eight entries, and stale-artifact detection; verify unit tests cover success, unknown/expired handles, eviction, and changed/deleted artifacts.
- [x] 1.4 Implement the memory-region reader for RAM (`0xC000..0xFFFF`), VRAM ranges, VDP registers, and CPU registers, including address mapping, 256-byte default/4096-byte maximum slices, hex/ASCII output, named CPU fields, and missing-artifact errors; verify headless unit tests cover every region, bounds, and errors.

## 2. Shared capture assets and metadata

- [x] 2.1 Add a build-time generator that embeds the canonical skill Tcl/Python/helper scripts into a generated C++ header and wire Makefile dependencies for release and unit builds; verify a clean build succeeds and an automated check confirms embedded bytes match the source files.
- [x] 2.2 Extend the canonical capture scripts with optional CPU-register capture and complete machine-readable metadata (trigger, emulated time, VRAM start/physical size, artifact sizes) while preserving existing skill artifact names/defaults and `.capture.txt` behavior; verify script-level compatibility tests or the existing skill/regression contract remains green.
- [x] 2.3 Add run-directory asset extraction and temporary settings/input/config cleanup with the embedded assets, including cleanup on success, failure, timeout, and cancellation; verify with explicit file-adapter tests marked `// test-inventory: file-adapter` using an OS temporary directory.

## 3. OpenMSX process adapter and trusted launcher configuration

- [x] 3.1 Implement the platform process adapter with argv-only launch (no shell), redirected/drained stdout and stderr, process-group/tree termination, polling for deadline and cancellation, and child reaping on Linux/macOS/Windows; verify adapter tests with a stub process cover normal exit, nonzero exit, timeout, cancellation, and log capture.
- [x] 3.2 Implement the openMSX capture runner: build deterministic argv from trusted startup configuration, generate safely quoted Tcl/input/config files, install declarative pre-boot breakpoints, run openMSX, parse metadata and artifact inventory, and return bounded diagnostics; verify explicit file-adapter tests with a stub openMSX executable cover valid runs, Tcl-metacharacter safety, cleanup, and launch failure.
- [x] 3.3 Read trusted launcher configuration (`OPENMSX_EXECUTABLE`, `OPENMSX_ARGS`, `OPENMSX_FLATPAK_APP`, `MSX_DEBUG_SETTINGS`) in the CLI composition root without shell evaluation, validate safe machine/path values, and keep launcher options out of tool schemas; verify composition-root tests/architecture checks and rejection tests for unsupported per-call executable/argument fields.

## 4. MCP tool contracts, content blocks, and documentation

- [x] 4.1 Extend MCP tool outcomes and result serialization to carry additional non-text content blocks while preserving the existing text block, `structuredContent`, `isError`, and `resultType` behavior; verify protocol/dispatcher unit tests for existing tools and image content blocks over stdio JSON-RPC.
- [x] 4.2 Implement and register `capture_msx_memory` with strict schema validation for ROM path, machine, delay, screenshot/VRAM settings, declarative `pcInSlot` breakpoints, structured timed input events, acceleration/throttle, CPU registers, and timeout; verify unit tests cover defaults, invalid arguments, unknown fields, raw-Tcl rejection, joystick limitation reporting, recoverable errors, and cancellation wiring.
- [x] 4.3 Implement and register `read_msx_memory` and `get_msx_screenshot` handlers with capture-handle checks, region slicing, stale/missing artifact errors, and PNG image content/base64 metadata; verify unit tests cover valid requests, every region, bounds, missing/stale handles, and screenshot image serialization.
- [x] 4.4 Wire the capture service, store, memory reader, and process runner through `McpToolDependencies` and `src/cli/runner/runner.cpp` using the existing composition root; update MCP discovery instructions and `README.md` MCP documentation with tool workflows, trusted environment configuration, limits, and exclusions; verify `tools/list` determinism, help/docs references, and architecture checks.

## 5. Integration and quality gates

- [x] 5.1 Extend `tests/integration/cli/run_mcp_integration.py` with a stub openMSX executable configured at server startup to exercise `capture_msx_memory`, `read_msx_memory`, `get_msx_screenshot`, process cleanup, JSON-RPC stdout purity, and EOF exit 0; verify `make -C tests/integration mcp-integration` passes.
- [x] 5.2 Add an optional live openMSX smoke check gated by openMSX availability that captures a small ROM and reads RAM/screenshot; document how to run it and verify it skips cleanly when openMSX is unavailable.
- [x] 5.3 Run `make lint`, `make test-architecture`, `make -C tests/unit run`, the MCP and CLI integration targets, and `openspec validate add-mcp-memory-debug-tools --strict`; fix failures and confirm existing MCP tools and skill/regression behavior remain compatible.

## Workflow follow-up

- After implementation and review requirements are satisfied, archive the change and verify the synced `mcp-server` main spec.
- Do not open, push, or update a pull request without explicit user approval.
