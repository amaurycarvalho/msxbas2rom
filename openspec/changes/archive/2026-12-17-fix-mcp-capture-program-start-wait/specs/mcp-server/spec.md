# Spec Delta

## MODIFIED Requirements

### Requirement: Configure capture timing and throttling

The capture delay SHALL be a non-negative number of emulated seconds defaulting
to 5, with fallback capture at the next VDP frame boundary. When program-start
waiting applies, the delay SHALL start after program start; otherwise it SHALL
start after power-on. Acceleration SHALL disable throttling only when no input
is configured; explicit throttle SHALL win, and with input events real-time
throttling SHALL remain enabled. Invalid values SHALL be rejected before launch.

#### Scenario: Default and custom emulated delay
- **WHEN** no delay is supplied or a non-negative delay is supplied
- **THEN** fallback capture SHALL occur after the default or configured emulated time from the selected timing reference
- **AND** a capture without breakpoints SHALL occur at the next VDP frame boundary

#### Scenario: Acceleration respects input and explicit throttle
- **WHEN** acceleration is enabled without input
- **THEN** throttling SHALL be disabled
- **WHEN** input events are configured
- **THEN** real-time throttling SHALL remain enabled unless an explicit throttle value is provided

#### Scenario: Invalid timing or throttle is rejected
- **WHEN** a negative delay, unsupported throttle value, or invalid enum value is supplied
- **THEN** the server SHALL return a validation error
- **AND** openMSX SHALL NOT start

### Requirement: Return explicit capture handles and metadata

`capture_msx_memory` SHALL return an opaque `captureId`, trigger, emulated
capture time, machine, program-start status, and artifact metadata with
workspace-relative paths. Handles SHALL be bounded and expire; overwritten or
changed artifacts SHALL be reported as `capture_stale` and unknown handles as
recoverable errors.

#### Scenario: Successful capture returns a handle
- **WHEN** a capture succeeds
- **THEN** the result SHALL include `captureId`, trigger, emulated time, machine, program-start status, and artifact metadata

#### Scenario: Unknown capture handle is recoverable
- **WHEN** a read or screenshot tool receives an unknown or expired `captureId`
- **THEN** the server SHALL return a recoverable error with `motivo`, `detalhe`, and `dica`
- **AND** the server SHALL continue serving later requests

#### Scenario: Overwritten capture artifacts are stale
- **WHEN** an artifact belonging to a capture is changed or removed after the capture
- **THEN** the read or screenshot tool SHALL return a recoverable `capture_stale` error

#### Scenario: Failed capture reports diagnostics
- **WHEN** openMSX exits unsuccessfully or fails after launch
- **THEN** the result SHALL return a recoverable error with bounded emulator diagnostics
- **AND** the server SHALL continue serving later requests

## ADDED Requirements

### Requirement: Synchronize capture with program start

`capture_msx_memory` SHALL determine the program entry address from the
cartridge ROM header INIT field or an explicit `programStartAddress` override.
When `waitForProgramStart` is enabled and an entry address is known, the server
SHALL arm an internal pre-boot program-start breakpoint and start the capture
delay only after that address executes. `programStartTimeoutSeconds` SHALL bound
program-start waiting separately from the host wall-clock `timeoutSeconds`.

#### Scenario: Program start is detected from the ROM header
- **WHEN** a capture targets a cartridge ROM with an `AB` header and a valid INIT address
- **THEN** the server SHALL use that address as the program-start breakpoint
- **AND** the capture delay SHALL start only after execution reaches that address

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
- **AND** the capture result SHALL report that program-start synchronization was unavailable

#### Scenario: Disabling program-start waiting preserves legacy timing
- **WHEN** `waitForProgramStart` is false
- **THEN** the capture delay SHALL be measured from power-on as before

#### Scenario: Explicit capture breakpoints remain unchanged
- **WHEN** the caller configures an explicit capture breakpoint
- **THEN** reaching that breakpoint SHALL still trigger capture immediately
- **AND** the internal program-start breakpoint SHALL NOT be reported as an explicit capture trigger
