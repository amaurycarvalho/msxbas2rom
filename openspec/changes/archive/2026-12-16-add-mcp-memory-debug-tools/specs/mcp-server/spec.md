# Spec Delta

## ADDED Requirements

### Requirement: Expose MSX memory debug tools

The server SHALL expose `capture_msx_memory`, `read_msx_memory`, and
`get_msx_screenshot` in deterministic `tools/list` output with strict input
schemas and complete annotations. `capture_msx_memory` SHALL be mutating, while
the memory and screenshot readers SHALL be read-only and idempotent.

#### Scenario: Debug tools are discoverable
- **WHEN** a client calls `tools/list`
- **THEN** the result SHALL include the three debug tools in alphabetical order
- **AND** each tool SHALL declare its title, description, strict schema, and annotations

#### Scenario: Invalid debug arguments are rejected
- **WHEN** a client calls any debug tool with arguments that violate its input schema
- **THEN** the server SHALL return a structured validation error with `isError: true`
- **AND** the operation SHALL NOT execute

### Requirement: Capture a workspace ROM with openMSX

`capture_msx_memory` SHALL require a workspace-relative path to an existing
regular ROM file, reject missing or out-of-workspace paths before launching
openMSX, and run openMSX non-interactively with the ROM inserted as a cartridge.

#### Scenario: Valid ROM is captured
- **WHEN** `capture_msx_memory` receives an existing ROM path inside the workspace
- **THEN** openMSX SHALL start with that ROM inserted as a cartridge
- **AND** no interactive user input SHALL be required

#### Scenario: Missing ROM is rejected before launch
- **WHEN** `capture_msx_memory` receives a path that does not exist
- **THEN** the server SHALL return a recoverable error
- **AND** openMSX SHALL NOT start

#### Scenario: Path outside workspace is rejected
- **WHEN** `capture_msx_memory` receives a ROM path whose canonical target escapes the workspace
- **THEN** the server SHALL return a recoverable error
- **AND** openMSX SHALL NOT start

### Requirement: Isolate openMSX settings and select the machine

The capture launcher SHALL NOT load the user's interactive settings file
implicitly. It SHALL use an isolated minimal settings file beside the ROM,
remove it after the run, boot the Sharp HB-8000 1.2 machine by default, and
allow a validated machine override and a trusted startup-configured settings
file.

#### Scenario: Default machine and isolated settings are used
- **WHEN** a capture runs without a machine override
- **THEN** openMSX SHALL boot `Sharp_HB-8000_1.2`
- **AND** the generated settings file SHALL be removed when the capture finishes

#### Scenario: Machine override is honored
- **WHEN** `capture_msx_memory` receives `machine: "Panasonic_FS-A1WX"`
- **THEN** openMSX SHALL boot the specified machine instead of the default

#### Scenario: Custom settings file is supplied at startup
- **WHEN** the server starts with a configured custom settings file
- **THEN** the capture SHALL load that file instead of generating one

### Requirement: Write deterministic capture artifacts beside the ROM

A successful capture SHALL write artifacts in the ROM's directory using names
derived from the ROM base name: 16384-byte Main RAM for `0xC000..0xFFFF`, an
optional PNG screenshot, optional VRAM and VDP register files, and optional
capture metadata. Byte zero of the RAM artifact SHALL correspond to `0xC000`.

#### Scenario: RAM artifact has the expected size and mapping
- **WHEN** a capture completes successfully
- **THEN** `<base>.ram-c000-ffff.bin` SHALL exist beside the ROM with exactly 16384 bytes
- **AND** offset `0x0000` SHALL map to CPU address `0xC000` and offset `0x3FFF` to `0xFFFF`

#### Scenario: Screenshot mode and omission are honored
- **WHEN** a capture requests `screenshot: true` with `screenshotMode: "raw"`
- **THEN** `<base>.screen.png` SHALL be written in raw mode
- **AND** when `screenshot: false` is requested, no screenshot artifact SHALL be written

#### Scenario: Optional VRAM and VDP register artifacts are written
- **WHEN** VRAM capture is requested for a full or bounded range
- **THEN** `<base>.vram.bin` SHALL contain exactly the requested range
- **AND** `<base>.vdp-regs.bin` SHALL contain the 64-byte VDP register block

### Requirement: Configure capture timing and throttling

The capture delay SHALL be a non-negative number of emulated seconds defaulting
to 5, with fallback capture at the next VDP frame boundary. Acceleration SHALL
disable throttling only when no input is configured; explicit throttle SHALL
win, and with input events real-time throttling SHALL remain enabled. Invalid
values SHALL be rejected before launch.

#### Scenario: Default and custom emulated delay
- **WHEN** no delay is supplied or a non-negative delay is supplied
- **THEN** fallback capture SHALL occur after the default or configured emulated-time delay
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

### Requirement: Install declarative pre-boot breakpoints

`capture_msx_memory` SHALL accept breakpoints with optional labels, integer
addresses, and optional declarative `pcInSlot` conditions. Breakpoints SHALL be
installed before ROM execution; the first satisfied breakpoint SHALL trigger
capture, and if none fires the emulated-time fallback SHALL run. Raw Tcl
conditions or custom Tcl scripts SHALL NOT be accepted.

#### Scenario: Breakpoint fires before fallback
- **WHEN** a breakpoint address is reached before the fallback delay
- **THEN** capture SHALL occur at that breakpoint with trigger metadata naming the label and address
- **AND** emulation SHALL not wait for the full fallback delay

#### Scenario: Conditional breakpoint uses the selected mapper block
- **WHEN** a breakpoint declares a `pcInSlot` condition with block `N`
- **THEN** capture SHALL occur only when execution reaches the address with block `N` selected
- **AND** the condition SHALL be installed before the ROM starts

#### Scenario: Breakpoint never fires
- **WHEN** no configured breakpoint is satisfied before the fallback delay
- **THEN** fallback capture SHALL occur after the configured emulated-time delay

#### Scenario: Arbitrary Tcl condition is rejected
- **WHEN** a breakpoint requests a condition outside the declarative schema such as a Tcl expression
- **THEN** the server SHALL return a validation error
- **AND** openMSX SHALL NOT start

### Requirement: Inject structured timed input events

`capture_msx_memory` SHALL accept timed input events for typing text, pressing
MSX keys, and joystick direction or button state. Keyboard events SHALL use the
MSX keyboard matrix or typing input; joystick events SHALL report an explicit
warning or recoverable error when the host lacks an X display or the XTEST
helper dependency.

#### Scenario: Keyboard input is injected
- **WHEN** the input list contains `type` or `key` events at non-negative times
- **THEN** the events SHALL be injected at the configured emulated times
- **AND** key presses SHALL be released after their configured duration

#### Scenario: Joystick input is injected when supported
- **WHEN** the input list contains `joy` or `button` events on a supported X11 host
- **THEN** the configured joystick directions and buttons SHALL be applied at the configured times
- **AND** held host keys SHALL be released at capture end

#### Scenario: Joystick dependency is unavailable
- **WHEN** joystick events are requested without an X display or XTEST support
- **THEN** the result SHALL report the joystick limitation explicitly
- **AND** the server SHALL NOT silently pretend the joystick events were injected

### Requirement: Optionally capture CPU registers

When `includeCpuRegisters` is enabled, the capture SHALL read the 26-byte
openMSX `CPU regs` block at the same capture point and persist it. The memory
reader SHALL expose the named Z80 register fields, and requests for absent CPU
register capture SHALL return a recoverable domain error.

#### Scenario: CPU registers are captured and read
- **WHEN** `includeCpuRegisters: true` is used for a capture
- **THEN** the CPU registers SHALL be captured at the same point as RAM
- **AND** `read_msx_memory` for `cpuRegs` SHALL return named register fields

#### Scenario: CPU registers were not requested
- **WHEN** `read_msx_memory` requests `cpuRegs` for a capture without CPU register data
- **THEN** the server SHALL return a recoverable `artifact_not_found` error
- **AND** no artifact read SHALL occur

### Requirement: Return explicit capture handles and metadata

`capture_msx_memory` SHALL return an opaque `captureId`, trigger, emulated
capture time, machine, and artifact metadata with workspace-relative paths.
Handles SHALL be bounded and expire; overwritten or changed artifacts SHALL be
reported as `capture_stale` and unknown handles as recoverable errors.

#### Scenario: Successful capture returns a handle
- **WHEN** a capture succeeds
- **THEN** the result SHALL include `captureId`, trigger, emulated time, machine, and artifact metadata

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

### Requirement: Read captured memory slices

`read_msx_memory` SHALL require a `captureId` and a region in `ram`, `vram`,
`vdpRegs`, or `cpuRegs`. It SHALL accept a bounded address and length,
validate them against the region size, and return hex bytes, a printable ASCII
preview, and total region size.

#### Scenario: RAM slice uses CPU addresses
- **WHEN** `read_msx_memory` requests a RAM address in `0xC000..0xFFFF` with a valid length
- **THEN** the returned bytes SHALL correspond to `address - 0xC000` in the RAM artifact
- **AND** the response SHALL include hex, ASCII preview, and region size

#### Scenario: Slice exceeds region or limit
- **WHEN** the requested address and length exceed the region bounds or maximum page length
- **THEN** the server SHALL return a recoverable error
- **AND** no out-of-bounds data SHALL be returned

#### Scenario: Requested optional region was not captured
- **WHEN** `read_msx_memory` requests VRAM or VDP registers for a capture without those artifacts
- **THEN** the server SHALL return a recoverable `artifact_not_found` error

### Requirement: Return the screenshot as MCP image content

`get_msx_screenshot` SHALL require a `captureId` with an available screenshot
and return an MCP `image` content block with `mimeType: "image/png"` and
base64 data, plus structured metadata and the existing text content block.

#### Scenario: Screenshot is returned as image content
- **WHEN** `get_msx_screenshot` is called for a capture with a screenshot
- **THEN** the tool result SHALL contain a content block with type `image` and `mimeType: "image/png"`
- **AND** the structured content SHALL include the artifact path and size
- **AND** the result SHALL remain valid MCP JSON-RPC on stdout

#### Scenario: Screenshot was disabled or missing
- **WHEN** `get_msx_screenshot` is called for a capture without a screenshot artifact
- **THEN** the server SHALL return a recoverable `artifact_not_found` error

### Requirement: Bound openMSX execution and support cancellation

A capture SHALL be bounded by a configurable host wall-clock timeout. A
cancellation notification for an in-flight capture SHALL terminate the openMSX
process tree, clean temporary files, and suppress further responses for that
request. Emulator output SHALL never be written to the MCP JSON-RPC stdout
stream.

#### Scenario: Capture times out
- **WHEN** openMSX does not finish within the configured timeout
- **THEN** the server SHALL terminate the process tree
- **AND** the request SHALL return a recoverable timeout error with diagnostic context

#### Scenario: In-flight capture is cancelled
- **WHEN** the client sends `notifications/cancelled` for a running capture
- **THEN** the server SHALL terminate the openMSX process tree and remove temporary settings
- **AND** it SHALL NOT send a response for the cancelled request
- **AND** later requests SHALL continue to work

#### Scenario: Emulator output stays off MCP stdout
- **WHEN** openMSX emits logs or diagnostics during capture
- **THEN** the output SHALL be captured or sent to stderr
- **AND** MCP stdout SHALL contain only valid JSON-RPC messages

### Requirement: Keep launcher authority and Tcl generation trusted

The openMSX executable, Flatpak application, extra openMSX arguments, and
custom settings SHALL come only from trusted server startup configuration, not
from tool arguments. Tool-supplied values SHALL be validated and safely encoded
into generated Tcl/config files without direct interpolation into openMSX
`-command` expressions.

#### Scenario: Agent cannot choose an arbitrary executable
- **WHEN** a tool call includes an unsupported field such as `openmsxExecutable`
- **THEN** input schema validation SHALL reject the call
- **AND** no process SHALL be launched

#### Scenario: Untrusted values cannot inject Tcl
- **WHEN** a tool call supplies strings containing Tcl metacharacters in labels, paths, machine names, or input text
- **THEN** the launcher SHALL encode them safely as data
- **AND** no extra Tcl command or host process SHALL execute

### Requirement: Work without repository skill files installed

The built `msxbas2rom` binary SHALL contain or generate the capture assets it
needs so MCP memory-debug capture does not depend on `.opencode/skills/`
existing at runtime. Capture artifacts and defaults SHALL remain compatible with
the `msx-memory-debug` skill.

#### Scenario: Capture runs outside the repository checkout
- **WHEN** the installed binary serves an MCP capture request from a workspace that is not the project checkout
- **THEN** openMSX capture SHALL still run using packaged/embedded assets
- **AND** no repository skill path SHALL be required

#### Scenario: Default skill behavior is preserved
- **WHEN** a capture uses defaults compatible with the skill
- **THEN** the default machine, delay, artifact names, and RAM mapping SHALL match the skill contract
