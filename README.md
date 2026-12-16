# MSXBAS2ROM — MSX-BASIC to ROM Compiler

> **Compile your MSX-BASIC programs into ROMs with ease — for use in emulators or real MSX hardware.**  
> Fast, flexible, and open source.

[![Spec-Driven Development](https://img.shields.io/badge/SDD-OpenSpec-yellow)](openspec/specs/governance/spec.md)

---

### 💡 WHAT IS MSXBAS2ROM?

_MSXBAS2ROM_ is a powerful, open-source, cross-platform compiler for MSX-BASIC, developed in C++ within the VSCode IDE.

Designed as a command-line tool (CLI), it offers seamless execution from the terminal and easy integration with any development environment, giving developers full control over compiling their MSX-BASIC programs into ROMs.

### 📥 INSTALL

On the [releases](https://github.com/amaurycarvalho/msxbas2rom/releases) project area you will find binaries and install packages for Linux, Windows (32 and 64 bits) and macOS.

Get a detailed How-To on the [Installation](https://github.com/amaurycarvalho/msxbas2rom/wiki/Install) project wiki page.

### ⚙️ USAGE

Use command below in a terminal to compile your MSX-BASIC program from plain text code into a ROM file.

```bash
msxbas2rom test.bas
```

To test your brand new MSX-BASIC ROM file, use an emulator like WebMSX or OpenMSX:

- [WebMSX](https://webmsx.org/);
- [OpenMSX](https://openmsx.org/).

Run it at command line to get more compiling options:

```bash
msxbas2rom
```

See more on the [Getting Started](https://github.com/amaurycarvalho/msxbas2rom/wiki/Gettingstarted) project wiki page.

### 🤖 EMBEDDED MCP SERVER

Start the embedded MCP server over stdio for AI agents:

```bash
msxbas2rom --mcp --workspace /path/to/project
```

`--workspace` is optional and defaults to the current directory. The server uses newline-delimited JSON-RPC 2.0 for protocol revision `2026-07-28`, writes only JSON-RPC messages to stdout, logs to stderr, and opens no network ports. It exits cleanly when stdin closes.

Workflow tools:

- `compile_program` compiles a workspace source with typed CLI options and returns an opaque `compilationId`, artifact metadata, statistics, and diagnostics. Snapshots are kept in memory for one hour with at most eight handles and are lost when the server restarts.
- `get_symbols` and `get_compilation_debug` read an explicit `compilationId`. They report `compilation_stale` after a dependency file changes; recompile to refresh the snapshot.
- `get_line`, `get_lines`, `set_line`, `insert_line`, and `delete_line` edit workspace text files with 1-based physical lines, atomic writes, preserved line endings, and optional `expectedRevision` checks.
- `search_source` uses a restricted safe ECMAScript regex: patterns are limited to 256 bytes, and backreferences, lookarounds, named groups, and nested or ambiguous quantifiers are rejected. Searches return at most 500 matches per page (default 100), with deterministic ordering and bounded scanned lines/bytes.
- `capture_msx_memory` runs a workspace ROM in openMSX and writes deterministic artifacts beside the ROM: `<base>.ram-c000-ffff.bin` (16 KiB, CPU addresses `0xC000..0xFFFF`), optional `<base>.screen.png`, VRAM/VDP register data, optional CPU registers, and optional `<base>.capture.txt`. It supports emulated-time fallback capture (default 5 seconds), declarative pre-boot breakpoints (`pcInSlot` conditions only), timed keyboard/joystick input events, acceleration/throttle precedence, and an explicit `captureId` retained for one hour (maximum eight handles). Raw Tcl conditions/scripts and custom kernel rebuild flows are not exposed.
- `read_msx_memory` reads bounded slices of `ram`, `vram`, `vdpRegs`, or `cpuRegs` from a `captureId` and returns hex/ASCII data plus named Z80 registers. Default slice length is 256 bytes (maximum 4096).
- `get_msx_screenshot` returns the screenshot as an MCP `image/png` content block plus path/size metadata.

The openMSX launcher is configured only at MCP server startup through trusted environment variables: `OPENMSX_EXECUTABLE` (default `openmsx`), `OPENMSX_ARGS` (shell-word list parsed without shell evaluation), `OPENMSX_FLATPAK_APP`, and `MSX_DEBUG_SETTINGS`. Tool calls cannot select an arbitrary executable or raw Tcl. Joystick input events require an X11 display and `python-xlib`; without them the tool reports `joystick_unavailable` instead of silently skipping the events.

An optional live openMSX smoke check is available (it skips cleanly when openMSX or a display is unavailable):

```bash
make -C tests/integration mcp-live-smoke
```

### 📚 VERSION HISTORY AND REFERENCE GUIDE

See the current version with command line below:

```bash
msxbas2rom -v
```

A [Reference Guide](https://github.com/amaurycarvalho/msxbas2rom/wiki/Documentation) can be listed too:

```bash
msxbas2rom --doc
```

### 🧠 WANT TO KNOW MORE?

See the [Main](https://github.com/amaurycarvalho/msxbas2rom/wiki) project wiki page for more information.

### 📐 SPECIFICATIONS

Project specifications, requirements, and architectural decisions are maintained in the `openspec/` directory using the OpenSpec format:

- `openspec/specs/<capability>/spec.md` — Capability specifications (lexer, parser, compiler, builder, CLI, ON statements, file handling, sprites handling, architecture, governance, glossary)
- `openspec/changes/` — Active and archived changes with proposal, design, and task artifacts

### 🧑‍💻 DEVELOPER ONBOARDING

Want to contribute as a developer? See [CONTRIBUTING.md](CONTRIBUTING.md) for the developer guide, architecture overview, local build and test workflow, commit conventions, and release process.

### ❤️ SUPPORT THE PROJECT!

Support us on Patreon, Catarse.me, PayPal or Brazilian PIX, so we can buy [AI coding agent token credits](https://api-docs.deepseek.com/quick_start/pricing/) and new resources (ex: msx related hardware) to help us to speed up in coding new functionalities and test bug fixes.

See the [Support](https://github.com/amaurycarvalho/msxbas2rom/wiki#%EF%B8%8F-support-the-project) project wiki page for more information.

Follow me on [LinkedIn](https://www.linkedin.com/comm/mynetwork/discovery-see-all?usecase=PEOPLE_FOLLOWS&followMember=amaurycarvalho).

### 🚀 SUPPORTERS SPECIAL THANKS

- Luciano Cadari ([iPlay](http://www.iplay.com.br));
- Mario Cavalcanti ([ClubeMSX](http://www.clubemsx.com.br));
- Pedro de Medeiros;
- Claudio Pinheiro;
- Diogo Patrao;
- Paulo Goncalves;
- Gilberto Taborda;
- Ronaldo Prado;
- Julio Berrincha.

---

_MSXBAS2ROM_ — Create a ROM file from your old MSX-BASIC code!
