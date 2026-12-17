# Design

## Context

See `proposal.md` for motivation. `capture_msx_memory` currently arms explicit
breakpoints from `config.tcl` and starts its emulated-time fallback in
`msx-memory-capture.tcl` about 0.1 emulated seconds after openMSX starts. The
program is already inserted by `-cart`, but on `Sharp_HB-8000_1.2` the Hotbit
BIOS needs roughly 5.5 emulated seconds before calling the cartridge INIT
address. Input event times remain relative to the existing power-on schedule,
and explicit breakpoints currently capture immediately when hit.

## Goals / Non-Goals

**Goals:**

- Resolve a program-start breakpoint automatically from the standard MSX
  cartridge header (`AB` at offset 0 and INIT address at offsets 2-3), with an
  explicit 16-bit `programStartAddress` override.
- Wait for program start before measuring `delaySeconds`, while preserving
  explicit user breakpoint behavior.
- Distinguish program-start waiting from the host wall-clock process timeout
  and return structured diagnostics on start timeout.

**Non-Goals:**

- Changing input event timing semantics or joystick behavior.
- Adding symbol-file parsing for `START_PGM` in this change; the cartridge INIT
  header is available directly in every generated ROM and avoids sidecar lookup.
- Changing the `debug-msx-memory.sh` wrapper or regression runner; the canonical
  skill Tcl scripts are updated in lockstep with the embedded assets because the
  asset parity test requires identical content.

## Decisions

- Add `waitForProgramStart` (default `true`), `programStartAddress` (optional
  integer `0..65535`), and `programStartTimeoutSeconds` (emulated seconds,
  default 30) to `capture_msx_memory`.
- Resolve the entry address in the capture runner before building Tcl: use the
  explicit override when present, otherwise read the ROM's `AB` header INIT
  word. A header entry is valid only when it lies in cartridge page 1
  (`0x4000..0x7FFF`). Resolution lives in infrastructure alongside the ROM path
  and openMSX launch instead of exposing binary-reading details to the
  application layer.
- If wait is enabled but no entry is known, keep the power-on delay and return
  `programStart.status = "unavailable"` in the capture result instead of
  silently pretending a post-start capture occurred. When wait is disabled,
  return `programStart.status = "disabled"` and retain power-on timing.
- When wait is enabled with a known entry, install an internal pre-boot
  breakpoint at that address. Its callback records the emulated start time and
  schedules the fallback capture after `delaySeconds`; it does not trigger
  capture itself. Explicit user breakpoints remain separate and trigger capture
  immediately when reached, even if program start has not fired.
- Keep `timeoutSeconds` as the existing host wall-clock bound on the openMSX
  process. Schedule a separate emulated `programStartTimeoutSeconds` timer before
  program start. If it expires first, the script writes metadata with trigger
  `program_start_timeout`, emulated time, current PC, and entry address, then
  exits cleanly so the runner can map it to a recoverable
  `program_start_timeout` error with diagnostic `detalhe` and `dica`.
- Extend capture metadata and structured output with program-start information
  (`status`, entry address, and start emulated time when reached). Keep the
  existing fallback trigger value for compatibility while exposing the
  program-start fields separately.
- Validate `programStartAddress` and `programStartTimeoutSeconds` with the other
  capture options before launching openMSX.

## Risks / Trade-offs

- [Extra emulated wait increases host wall-clock capture time while throttling
  is enabled] → Keep acceleration/throttle behavior unchanged; the wait is
  necessary for correct state and bounded by both the emulated start timeout and
  host timeout.
- [Nonstandard cartridges without a valid `AB` header] → Support
  `programStartAddress`; otherwise fall back to power-on timing with an explicit
  `unavailable` status instead of a silent claim of program execution.
- [An explicit capture breakpoint may fire before program start] → Preserve the
  existing explicit-breakpoint trigger semantics as required; program-start
  fields show whether start was observed.
- [The internal breakpoint might be mistaken for a user breakpoint] → Give it a
  distinct internal callback and never report it as `breakpoint:...` capture
  trigger.
