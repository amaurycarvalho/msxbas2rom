# Design

## Context

See `proposal.md` — Why. The current openMSX launcher configuration is built in
`src/cli/runner/runner.cpp` directly from four environment variables and passed
as an immutable `OpenMsxLauncherConfig` to `OpenMsxCaptureRunner`. The MCP tool
catalog is registered unconditionally, and TinySprite/MTF services are
constructed without startup configuration. The project's architecture keeps
concrete composition and file I/O outside the application layer; production
adapters are constructed only in the CLI composition root.

## Goals / Non-Goals

**Goals:**

- Add an explicit, trusted startup JSON file for optional tool configuration,
  initially `tools.openmsx` only.
- Preserve existing environment-variable behavior and defaults when no file is
  supplied.
- Keep all validation deterministic, testable without real filesystem I/O in
  the parser/merge layer, and report errors before serving MCP requests.
- Leave MCP tool discovery, schemas, annotations, and the 28-tool count
  unchanged.

**Non-Goals:**

- Auto-discovering configuration files in the workspace or user home.
- Enabling/disabling tool groups or changing `tools/list`.
- Adding configuration for TinySprite or MSX Tile Forge before a concrete
  setting exists.
- Accepting executable paths, arguments, or settings overrides from tool calls.
- Changing openMSX capture behavior, Tcl generation, artifact formats, or
  environment-only shell-word parsing.

## Decisions

### Explicit startup option and loader boundary

Add `--mcp-config <file>` to the CLI option parser, accepted only together with
`--mcp` (the same gate as `--workspace`). In the MCP branch of
`src/cli/runner/runner.cpp`, load the file once before constructing
`OpenMsxCaptureRunner`. Missing/unreadable files, malformed JSON, schema
errors, and internal conflicts write a diagnostic to stderr and return non-zero
before the MCP server loop starts.

Implementation shape:

- A file adapter reads the trusted JSON document and resolves relative paths.
- A testable parser/validator converts JSON text into a typed openMSX config
  overlay and reports field-qualified errors.
- The composition root merges defaults, the JSON overlay, and environment
  values into the existing `OpenMsxLauncherConfig`.
- No application-layer filesystem or environment access is added. The loader
  belongs to infrastructure/CLI startup wiring, and the existing
  `OpenMsxCaptureRunner` remains the consumer of the resolved launcher config.

Alternative considered: putting the loader inside `OpenMsxCaptureRunner`. That
would couple startup validation to capture execution and make configuration
errors appear only on the first tool call; startup loading gives immediate,
deterministic failure.

### Versioned strict schema

The file is a JSON object:

```json
{
  "version": 1,
  "tools": {
    "openmsx": {
      "executable": "openmsx",
      "args": ["-ext", "fmpac"],
      "settingsPath": "settings.xml"
    }
  }
}
```

- `version` is mandatory and must be the integer `1`. Future versions require
  an explicit schema update rather than silent best-effort parsing.
- `tools` is optional; if present it must be an object. In version 1 only
  `openmsx` is accepted under `tools`.
- `tools.openmsx` is optional and all four fields are optional. Unknown fields,
  wrong types, non-string array elements, and empty strings are rejected.
- `args` is an array of strings; no shell-word parsing is applied to JSON
  values. The strings are passed directly as argv elements.
- `flatpakApp` together with `executable` or `args` in the same JSON file is a
  startup error. This catches contradictory file content instead of silently
  ignoring fields.

Alternative considered: reusing a single flat object without per-tool
sections. A `tools` map keeps the document extensible for future tool sections
and gives clear error paths such as `tools.openmsx.args[0]`.

### Precedence and merging

Resolution order is defaults < JSON < non-empty environment variables, on a
per-field basis:

| JSON field | Default | Environment override |
|---|---|---|
| `tools.openmsx.executable` | `openmsx` | `OPENMSX_EXECUTABLE` |
| `tools.openmsx.args` | empty | `OPENMSX_ARGS` (shell-word parsing unchanged) |
| `tools.openmsx.flatpakApp` | empty | `OPENMSX_FLATPAK_APP` |
| `tools.openmsx.settingsPath` | unset | `MSX_DEBUG_SETTINGS` |

Empty environment variables behave as unset, matching the current runner.
Environment values override only their corresponding field, so a JSON
`executable` can be combined with environment `OPENMSX_ARGS`. After merging,
if `flatpakApp` is non-empty, the launcher uses Flatpak mode and ignores
`executable`/`args`, preserving current `OpenMsxCaptureRunner` behavior and
documented environment semantics. The internal JSON conflict rule is checked
before merging, so only cross-source combinations can reach Flatpak-wins
handling.

Alternative considered: letting the JSON file override the environment. That
would make the file stronger than CI/client overrides and would be harder to
use as a per-launch escape hatch. Precedence defaults < JSON < environment
keeps the JSON as the normal persistent configuration while retaining
environment overrides.

### Path resolution and validation timing

For JSON `settingsPath`, absolute paths are used as-is. Relative paths are
resolved against the directory containing the configuration file at load time,
using the project's existing portable path helpers (no C++17 filesystem
dependency). `~` is not expanded. `MSX_DEBUG_SETTINGS` continues to pass
through as today, so its relative paths remain relative to the process working
directory.

Schema and structural validation happen at startup. The settings file's
existence remains checked when a capture runs, preserving the current
`emulator_not_configured` behavior and avoiding requiring local emulator setup
just to start the server. JSON parsing uses the already available JSON library;
diagnostics identify the offending field without dumping the full document.

Alternative considered: resolving relative JSON paths against the workspace
root or process cwd. The config file directory is stable when the file is
moved and independent of how an MCP client launches the process; cwd resolution
is already retained only for the legacy environment variable.

## Risks / Trade-offs

- **[Flatpak and env override ambiguity]** A JSON `flatpakApp` cannot be
  disabled by setting only `OPENMSX_EXECUTABLE` because cross-source Flatpak
  wins. Mitigation: document the rule explicitly and test it; users remove the
  JSON Flatpak field or override the Flatpak app to switch modes.
- **[Config file inside workspace can be edited later]** A workspace tool could
  modify a config file stored in the workspace, but the server reads it once at
  startup. Mitigation: document that changes require restarting the MCP server;
  no tool call can alter live launcher settings.
- **[Two relative-path rules]** JSON `settingsPath` is relative to the config
  directory while `MSX_DEBUG_SETTINGS` remains relative to cwd. Mitigation:
  document and test both rules; field-source-aware resolution happens in the
  merge layer.
- **[Strict schema rejects future/unknown keys]** Users cannot add comments or
  experimental tool sections. Mitigation: versioned schema and explicit
  extension when a real setting is introduced; errors identify the rejected
  path.
- **[Untrusted workspace file risk]** Explicit `--mcp-config` means a cloned
  repository cannot silently configure an arbitrary executable unless the user
  or client passes that file. Mitigation: keep discovery disabled and keep the
  file in the trusted startup boundary alongside environment variables.

## Migration Plan

The change is additive and backward compatible. Existing invocations without
`--mcp-config` keep using defaults and environment variables. Update
`doc/misc/mcp-server.md` with the option, schema, precedence, conflict rules,
path resolution, and error behavior. Rollback consists of removing the CLI
option, loader, merge wiring, documentation, and tests; no persisted data or
workspace format changes are involved.
