# Spec Delta

## MODIFIED Requirements

### Requirement: Return structured compilation results and snapshots

`compile_program` SHALL execute the core compilation workflow, write ROM and
requested symbol artifacts inside the workspace, and return `compilationId`,
success/exit status, ASCII8 retry flag, artifact metadata including
`entryAddress` from the cartridge header INIT field when available, statistics,
and diagnostics. A failed compilation SHALL also return a `compilationId` and
report `ok: false` with `motivo`, `detalhe`, and `dica` in structured content
without `isError`.

#### Scenario: Successful compilation returns artifacts and handle
- **WHEN** `compile_program` compiles a valid program
- **THEN** the result SHALL include `compilationId`, success status, exit status, artifact metadata, statistics, and diagnostics
- **AND** artifact metadata SHALL include `entryAddress` when the compiled ROM has a cartridge header INIT address
- **AND** the ROM and requested symbol files SHALL be written inside the workspace

#### Scenario: Failed compilation returns diagnostics with handle
- **WHEN** `compile_program` fails to compile a program
- **THEN** the result SHALL include a `compilationId`
- **AND** `structuredContent` SHALL contain `ok: false`, `motivo`, `detalhe`, and `dica`
- **AND** `isError` SHALL NOT be set for this recoverable domain error

### Requirement: Synchronize capture with program start

`capture_msx_memory` SHALL determine the program entry address from a cartridge
ROM header INIT field at any 16 KiB page offset or an explicit
`programStartAddress` override. When `waitForProgramStart` is enabled and an
entry address is known, the server SHALL arm an internal pre-boot program-start
breakpoint and start the capture delay only after that address executes.
`programStartTimeoutSeconds` SHALL bound program-start waiting separately from
the host wall-clock `timeoutSeconds`.

#### Scenario: Program start is detected from the ROM header
- **WHEN** a capture targets a cartridge ROM with an `AB` header and a valid INIT address
- **THEN** the server SHALL use that address as the program-start breakpoint
- **AND** the capture delay SHALL start only after execution reaches that address

#### Scenario: Program start header is detected at a later page
- **WHEN** a cartridge ROM has its `AB` header at page offset `0x4000` or another 16 KiB page
- **THEN** the server SHALL detect that INIT address automatically
- **AND** the capture SHALL wait for program start without requiring `programStartAddress`

#### Scenario: Short delay waits for a slow-booting machine
- **WHEN** `capture_msx_memory` runs a program on `Sharp_HB-8000_1.2` whose BIOS boot takes longer than the configured delay
- **THEN** the server SHALL wait for program start before starting the capture delay
- **AND** it SHALL capture after the program starts or return an explicit program-start timeout diagnostic

#### Scenario: Program-start timeout reports diagnostic context
- **WHEN** the entry address is not reached within `programStartTimeoutSeconds`
- **THEN** the server SHALL return a recoverable `program_start_timeout` error
- **AND** the error SHALL include emulated time, current PC, entry address, and guidance to raise the start timeout or adjust program-start settings

#### Scenario: Explicit program-start address overrides the header
- **WHEN** the caller supplies `programStartAddress`
- **THEN** the server SHALL use that address instead of the ROM header value
- **AND** invalid addresses SHALL be rejected before launching openMSX

#### Scenario: Unknown entry falls back with a warning
- **WHEN** no valid header entry or explicit address is available
- **THEN** the server SHALL use the power-on emulated delay
- **AND** the capture result SHALL report `programStart.status = "unavailable"` with a structured `program_start_unavailable` warning and guidance to set `programStartAddress`, use `delaySeconds >= 7`, or disable waiting

#### Scenario: Disabling program-start waiting preserves legacy timing
- **WHEN** `waitForProgramStart` is false
- **THEN** the capture delay SHALL be measured from power-on as before

#### Scenario: Explicit capture breakpoints remain unchanged
- **WHEN** the caller configures an explicit capture breakpoint
- **THEN** reaching that breakpoint SHALL still trigger capture immediately
- **AND** the internal program-start breakpoint SHALL NOT be reported as an explicit capture trigger
