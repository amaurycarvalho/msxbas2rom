# Design

## Context

See `proposal.md` for motivation and `specs/mcp-server/spec.md` for the
behavioral contract. The embedded MCP server already provides compilation
snapshots, workspace path confinement, line editing, secure search, strict
schema validation, a serialized worker queue, and structured result envelopes
in `src/cli/mcp/` and `src/application/mcp/`. Tool handlers only perform
workspace/compilation operations today; there is no process execution port, no
binary artifact read tool, and `McpDispatcher::toolResult()` emits only a
`text` content block.

The `msx-memory-debug` skill already implements deterministic openMSX capture
through:

- `.opencode/skills/msx-memory-debug-skill/scripts/debug-msx-memory.sh`
- `.opencode/skills/msx-memory-debug-skill/scripts/msx-memory-capture.tcl`
- `.opencode/skills/msx-memory-debug-skill/scripts/msx-memory-capture-procs.tcl`
- `.opencode/skills/msx-memory-debug-skill/scripts/xtest_key.py`

`tests/integration/regression/runner.py` invokes the shell launcher and parses
the deterministic artifacts (`*.ram-c000-ffff.bin`, `*.vram.bin`,
`*.vdp-regs.bin`, `*.screen.png`, `*.capture.txt`). These assets are the
behavioral baseline to preserve. `WorkspaceFileSystem` already exposes
`readBinary`, but only text line services use it today.

Constraints: C++11, Linux/macOS/Windows compatibility, inward dependencies,
explicit composition in `src/cli/runner/runner.cpp`, no global providers, and
headless unit tests with explicit file-adapter tests.

## Goals / Non-Goals

**Goals:**

- Expose capture, memory/register reading, and screenshot image retrieval only
  through MCP, with schema-driven safe inputs and no arbitrary Tcl/process
  authority delegated to the model.
- Make openMSX execution cancellable and bounded while keeping MCP stdout valid
  JSON-RPC and cleaning all temporary files.
- Preserve the skill's defaults, artifact names, timing semantics, breakpoint
  behavior, VRAM capture, input events, and acceleration/throttle precedence.
- Keep the capability usable without `.opencode/skills/` at runtime.
- Keep application logic testable through fake process/capture collaborators.

**Non-Goals:**

- Exposing arbitrary Tcl scripts, raw Tcl breakpoint conditions, interactive
  `debug cont` control, or kernel rebuild commands.
- Adding network transport, remote emulators, or a new daemon.
- Replacing or removing the existing skill and regression runner.
- Running multiple openMSX instances concurrently.

## Decisions

### 1. Tool contracts

- `capture_msx_memory` (mutating, destructive, non-idempotent, closed-world):
  inputs include `path`, `machine`, `delaySeconds`, `screenshot`,
  `screenshotMode`, `vram`, `breakpoints`, `input`, `accelerate`, `throttle`,
  `includeCpuRegisters`, and `timeoutSeconds`. Successful results return
  `captureId`, trigger, emulated time, machine, capture configuration, register
  values when requested, and artifact metadata (relative path, byte size,
  optional PNG dimensions, revision).
- `read_msx_memory` (read-only, idempotent): inputs are `captureId`, `region`
  (`ram`, `vram`, `vdpRegs`, `cpuRegs`), optional `address`, and optional
  `length` (default 256, maximum 4096). Regions define their own address space:
  RAM uses CPU addresses `0xC000..0xFFFF`, VRAM uses physical VRAM offsets
  adjusted by the captured range metadata, `vdpRegs` uses `0..63`, and
  `cpuRegs` returns named Z80 fields. Results include hex bytes, printable
  ASCII preview, region size, and relevant capture summary.
- `get_msx_screenshot` (read-only, idempotent): requires `captureId`; reads the
  PNG bytes and returns an MCP `image` content block (`mimeType: "image/png"`,
  base64 data) alongside the existing text block and structured metadata.
- Breakpoint conditions use a declarative object such as
  `{ "kind": "pcInSlot", "block": 2 }`. The adapter translates only this
  approved `kind` into the fixed Tcl condition `[pc_in_slot X X <block>]`
  after integer validation. Unknown kinds, raw condition strings, and custom
  scripts are rejected by the schema/handler.
- Input events are structured objects with `time` plus one of `type`, `key`,
  `joy`, or `button` variants. The supported keys and directions match the
  skill; `type` text is restricted to safe single-line text and is escaped when
  generating the Tcl schedule.
- Tool argument defaults match the skill: machine `Sharp_HB-8000_1.2`, delay
  `5`, screenshot enabled/scaled, VRAM off, acceleration off, fallback capture
  at the next VDP frame boundary.

### 2. Layering and composition

- Add an application capture workflow/service (for example
  `MsxDebugCaptureService`) that validates domain-level requests, resolves the
  ROM inside the workspace, derives deterministic artifact paths, invokes the
  emulator port, parses metadata, verifies artifact revisions, and registers a
  capture handle. It depends only on ports and DTOs, not JSON, process APIs, or
  filesystem APIs.
- Define an application port for capture execution (for example
  `EmulatorCaptureRunner`). Its request carries canonical ROM path, generated
  run directory, resolved options, and cancellation token; its result carries
  exit code, bounded diagnostics, metadata, and artifact inventory. Fake
  runners are used in unit tests.
- Define an application capture store (for example `DebugCaptureStore`) modeled
  after `CompilationSnapshotStore`: opaque random `captureId`, TTL of one hour,
  maximum of eight retained captures, and artifact path/revision records.
- Place the real process/script adapter under `src/infrastructure/emulator/`.
  It builds argv arrays without a shell, extracts/generated Tcl/Python assets
  into a temporary run directory beside the ROM, launches openMSX, polls with
  cancellation/deadline checks, captures stdout/stderr to files, terminates the
  process tree on timeout/cancel, and performs RAII cleanup.
- `src/cli/runner/runner.cpp` remains the composition root. It reads trusted
  launcher configuration from environment/startup configuration, constructs the
  process runner and capture service, injects them into `McpToolDependencies`,
  and wires handlers. MCP handlers remain thin JSON/schema/result adapters.

### 3. Shared capture assets and packaged binary

- The skill scripts remain the behavioral source of truth. A build-time
  generator embeds the Tcl/Python/helper script contents into the binary (for
  example as generated string constants in the infrastructure layer) and makes
  the build depend on those files. No binary at runtime reads
  `.opencode/skills/`.
- At capture time the adapter extracts the embedded assets into a unique
  temporary run directory beside the ROM so that sandboxed (Flatpak) openMSX
  builds can read them. The run directory and generated settings/input/config
  files are removed after every exit path (success, error, timeout, cancel).
- Deterministic user-visible artifact names remain unchanged and are written
  beside the ROM. Optional `.capture.txt` compatibility is preserved; a private
  temporary metadata file (or captured stdout) provides trigger/emulated time
  and VRAM range/physical-size metadata even when `.capture.txt` is not written.
- Tests verify embedded asset contents match the canonical script files so the
  binary and skill cannot silently drift.

### 4. Trusted launcher configuration and Tcl safety

- Only trusted startup configuration supplies openMSX executable, Flatpak
  application ID, extra openMSX arguments, and custom settings file path. Reuse
  the skill's environment names (`OPENMSX_EXECUTABLE`, `OPENMSX_ARGS`,
  `OPENMSX_FLATPAK_APP`, `MSX_DEBUG_SETTINGS`) read in the CLI composition
  root; extra arguments are parsed into argv without shell evaluation.
- Tool calls cannot choose executables, extra arguments, or arbitrary scripts.
  Startup configuration is not exposed through tool schemas; unknown fields are
  rejected by strict schemas.
- Never interpolate tool strings into openMSX `-command` expressions. Generate
  a run-local Tcl configuration file using proper Tcl quoting and load it from
  a static/fixed command, or pass values via environment/file data. Agent input
  is always data, never Tcl source.
- Validate machine names to a safe identifier form, reject control characters
  and path separators where inappropriate, and resolve ROM/input paths through
  `WorkspacePathResolver` so canonical paths remain inside the workspace.
- Breakpoints are installed before ROM execution using the same early
  `-command` mechanism as the skill, but with generated safe setup code. The
  only condition kind is `pcInSlot`; conditions with false results leave
  emulation running.

### 5. Capture artifacts, metadata, and handles

- RAM capture is a single bulk `debug read_block "Main RAM" 0xC000 0x4000` and
  writes exactly 16384 bytes. VRAM capture uses `debug read_block "physical
  VRAM"` over the full physical size or validated bounded range; VDP registers
  read 64 bytes from `VDP regs`. Screenshot uses openMSX `screenshot` with
  `raw`/scaled mode. CPU capture reads the 26-byte `CPU regs` block at the same
  capture point.
- Capture metadata records trigger, emulated time, machine, RAM/VRAM sizes,
  VRAM start/physical size, screenshot settings, CPU-register presence, and
  artifact revisions. VRAM range start must be recorded so `read_msx_memory`
  can map physical VRAM addresses correctly.
- After a successful run, artifact paths are canonicalized and must remain
  inside the workspace. Their revisions are recorded in the capture handle.
  Repeated captures overwrite deterministic files; a handle whose artifact
  revisions no longer match reports `capture_stale`. Missing/expired handles
  return recoverable errors with a hint to run `capture_msx_memory` again.
- Failed/cancelled/timed-out captures do not register a usable handle. Failure
  results include bounded openMSX log tails as recoverable errors rather than
  crashing the MCP server.

### 6. Process execution, cancellation, timeout, and stdio

- The process adapter uses platform process APIs (POSIX fork/exec + process
  group; Windows CreateProcess + job/process tree control) and redirects
  stdout/stderr to temporary log files or dedicated pipes drained by the
  adapter to avoid pipe deadlocks. It does not invoke a shell.
- A host wall-clock timeout (`timeoutSeconds`, default 120) bounds the run
  independently of the emulated delay. The adapter polls child status while
  checking the `CancellationToken` and deadline; on expiry/cancel it terminates
  the whole process tree (including any XTEST helper) and waits/reaps children.
- Cancellation is propagated from the existing MCP reader thread through the
  worker's token. The dispatcher already suppresses responses for cancelled
  requests; the adapter's cleanup must finish before releasing the worker.
- Because openMSX output is captured to logs or sent to `stderr`, MCP `stdout`
  remains strictly JSON-RPC. The existing serial worker queue means one capture
  runs at a time; no parallel emulator queue is introduced.

### 7. MCP content extension

- Extend `McpToolOutcome` with an optional additional-content representation
  for non-text content blocks, while keeping `structuredContent`, readable text,
  and `isError` semantics unchanged.
- `McpDispatcher::toolResult()` emits the existing text block plus any extra
  blocks. For screenshots it emits a standard MCP `image` block with
  `mimeType: "image/png"` and base64 data. Base64 encoding stays in the CLI/MCP
  layer; the application layer returns PNG bytes and metadata.
- Existing tools continue returning exactly a text block plus structured
  content. Tests cover serialization, protocol framing, and image metadata
  size/path behavior.

### 8. Error model

Follow the existing envelope: schema violations return `isError: true` with
`invalid_arguments`; recoverable domain errors return `ok: false` with
`motivo`, `detalhe`, and `dica` without `isError`. New recoverable codes
include: `emulator_not_configured`, `emulator_not_found`, `emulator_failed`,
`capture_timeout`, `capture_not_found`, `capture_stale`, `artifact_not_found`,
`invalid_memory_range`, `invalid_breakpoint_condition`,
`unsupported_input_key`, and `joystick_unavailable` (or warning metadata when
capture otherwise succeeds, following the explicit capability decision).
OpenMSX log diagnostics are bounded and never trusted as protocol output.

### 9. Testing seams

- Unit tests use in-memory workspace bytes/artifacts, a fake capture runner,
  injectable clock/id generator, and in-memory capture store to cover schema
  mapping, defaults/precedence, path confinement, artifact naming, metadata
  parsing, handle expiry/staleness, memory slicing, register parsing, image
  content serialization, and error envelopes.
- Explicit adapter tests marked `// test-inventory: file-adapter` cover
  process execution/cancellation/timeout, embedded asset extraction, temp
  settings/run-directory cleanup, and script safety; use an OS temp directory.
- Add an MCP stdio integration test using a stub openMSX executable/fixture
  that creates deterministic artifact files and asserts argv/env/cleanup,
  invalid-Tcl injection rejection, stdout JSON-RPC purity, EOF exit 0, and
  screenshot content blocks. A live openMSX smoke test is optional/environment
  gated because openMSX/display availability varies by host.
- Preserve and run the existing skill/regression compatibility tests where
  practical; shared asset checks ensure embedded scripts match the skill files.

## Risks / Trade-offs

- **[OpenMSX/display availability differs across hosts]** -> Treat missing
  executable/display/X11 joystick support as recoverable capability errors;
  keep unit/integration tests deterministic with a stub runner/executable.
- **[Cross-platform process-tree control is complex]** -> Isolate behind one
  infrastructure port/adapters; use process groups on POSIX and job/process
  tree control on Windows; add platform-aware adapter tests and cancellation
  tests.
- **[Tcl injection through paths/labels/input/machine]** -> No raw Tcl tool
  input; strict schemas; generated run-local config with safe quoting; test
  metacharacter inputs; trusted launcher configuration only.
- **[Large screenshot image blocks inflate JSON-RPC lines]** -> Return the PNG
  only through the dedicated screenshot tool, include bounded metadata in
  structured content, and test realistic sizes; clients may ignore image blocks
  while still reading metadata.
- **[Single worker blocks other MCP calls during a capture]** -> Accepted due
  to existing serialization model; enforce short configurable timeout and
  prompt process-tree cancellation; revisit a separate capture worker later if
  needed.
- **[Repeated deterministic captures overwrite artifacts]** -> Record artifact
  revisions in handles and report `capture_stale`; callers can recapture or
  copy artifacts if longer retention is needed.
- **[Script drift between skill and embedded binary]** -> Keep skill scripts
  canonical, generate embedded assets during build, and verify byte equality in
  tests.
- **[`OPENMSX_ARGS` parsing can hide shell behavior]** -> Parse into argv
  without executing a shell; reject malformed quoting/config at server startup
  or capture start with a clear diagnostic.

## Migration Plan

1. Introduce the capture application port/service/store, memory reader, and
   embedded asset generation with headless tests.
2. Add the infrastructure process adapter and MCP handlers for the three tools,
   plus image content serialization in the dispatcher.
3. Wire trusted environment/startup configuration in `runner.cpp`, update MCP
   integration tests and documentation, and verify existing MCP tools remain
   unchanged.
4. Rollback is additive: remove the three tools, debug capture service/store,
   process adapter, embedded assets, and image content support; existing MCP
   compilation/editing/search behavior and the shell skill remain functional.
