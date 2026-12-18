# Design

## Context

See `proposal.md` for motivation. `msx_debug_start` declares only
`global msxDebugDelay` and checks `[info exists msxDebugProgramStart]`, which
always resolves in local scope. The capture runner currently reads only four
bytes at ROM file offset `0`, but plain ROMs with a resource page before the
kernel have the header at offset `0x4000` (`INIT=0x4018` for the current
kernel). The existing `mcp-server` capture specification already requires
program-start synchronization and timeout diagnostics; warning and compile
artifact metadata are the two observable additions.

## Goals / Non-Goals

**Goals:**

- Make the Tcl wait branch execute reliably and keep timeout/fallback setting
  reads scoped correctly.
- Detect `AB` cartridge headers at every 16 KiB page boundary.
- Return an explicit structured warning for unresolved program-start addresses.
- Expose a 16-bit `entryAddress` in `compile_program` artifact metadata.

**Non-Goals:**

- Exposing raw `START_PGM` symbol addresses from MegaROM segments, which include
  segment bits beyond the 16-bit capture contract.
- Changing explicit breakpoint or input timing semantics.
- Modifying the standalone `debug-msx-memory.sh` wrapper.

## Decisions

- Use `msx_debug_user_setting` for configuration reads in `msx_debug_start` and
  the program-start callbacks; keep `global` for mutable state only.
- Scan ROM files at `0x4000` page offsets and read the 4-byte `AB`/INIT header.
  Prefer a page whose header also contains `MSXB2R` at offset `+10`, otherwise
  accept the first valid `AB` header with INIT in `0x4000..0x7FFF`.
- When detection fails and waiting is enabled, keep power-on timing but return
  `programStart.status = "unavailable"`, `programStart.code =
  "program_start_unavailable"`, a hint, and a `warnings` array entry. This is
  explicit without breaking capture of non-standard ROMs.
- Derive `compile_program` `artifact.entryAddress` from the cartridge header
  INIT page in `CompilationArtifactMetadata`; do not derive it from raw
  `START_PGM`, whose MegaROM symbol address may exceed 16 bits.
- Keep canonical scripts and embedded assets identical; extend the asset parity
  and live smoke tests.

## Risks / Trade-offs

- [Resource data could accidentally look like an `AB` header] → Prefer the
  `MSXB2R` signature and only accept valid INIT page addresses.
- [Nonstandard ROMs have no `AB` header] → Return a structured warning and keep
  `waitForProgramStart: false` as an explicit opt-out.
- [Live smoke tests skip without openMSX/display] → Keep unit assertions for
  page-offset detection and metadata in the normal suite.
