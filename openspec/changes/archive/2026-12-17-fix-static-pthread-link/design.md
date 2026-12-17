# Design

## Context

See `proposal.md` for motivation. The project builds two Linux static executables that may create `std::thread` instances: the release CLI binary (embedded MCP server) and the default unit-test binary. Both use `-static` with `-static-libstdc++ -static-libgcc`; the unit-test binary also uses `--coverage`.

On Ubuntu Bionic (glibc 2.27) and Focal (glibc 2.31), `libpthread` is a separate static archive and the linker's selective archive extraction omits pthread initialization objects, so the first `std::thread` construction crashes with `SIGSEGV`. On Jammy, Noble, and Resolute (glibc >= 2.35), libpthread is merged into libc and the existing link works.

## Goals / Non-Goals

**Goals:**

- Keep Linux release and unit-test binaries fully statically linked.
- Ensure the complete static pthread runtime is included on all Linux static builds.
- Avoid any glibc version detection in the build.
- Keep dynamic sanitizer builds and Windows/macOS builds untouched.

**Non-Goals:**

- Changing application code, thread abstractions, or MCP behavior.
- Introducing dynamic linking on old distributions.
- Removing `--coverage` or changing test isolation.
- Changing non-Linux toolchain behavior.

## Decisions

### 1. Wrap `-lpthread` with `--whole-archive` on Linux static links

Add `-Wl,--whole-archive -lpthread -Wl,--no-whole-archive` to:

- `Makefile` Linux release flags (`LDFLAGS_PLUS`), which are used only by the static release link.
- `tests/unit/Makefile` Linux static unit-test flags, excluding `SANITIZE=1`.

The `--no-whole-archive` companion is placed immediately after `-lpthread` so subsequent implicit libraries (`libc`, `libgcc`) retain normal selective extraction.

The flag forces every object member of `libpthread.a` into the binary, including initialization objects not referenced by any currently pending symbol. This removes the link-order dependency without needing to know internal glibc symbol names or group composition.

### 2. Apply unconditionally on Linux static links without glibc detection

No version probe is added. On glibc >= 2.35, `libpthread` is merged into libc and `-lpthread` resolves to a compatibility stub/empty archive, so wrapping it with whole-archive has no practical effect. Keeping the flag unconditional keeps the Makefiles simple, covers any distribution with a separate `libpthread` (including Debian 11), and avoids fragile version parsing.

**Alternatives considered:**

- **Conditional on `__GLIBC_MINOR__ < 35`:** rejected by the requested scope; adds a build-time probe and platform/header assumptions for no benefit on modern glibc.
- **`--start-group -lpthread -lc --end-group`:** smaller binary, but depends on GCC driver archive ordering and group composition across GCC 7/9; harder to reason about and validate.
- **`-u <internal glibc symbol>`:** pulls one object only, but couples the build to private glibc symbol names that may differ across versions and architectures.
- **Replacing `std::thread` with raw pthread calls or disabling thread tests:** source-invasive and may not fix the underlying runtime inclusion problem; also leaves MCP behavior at risk.

### 3. Fix both release and unit-test binaries, leave dynamic builds alone

The release binary also creates `std::thread` in `mcp_server.cpp`, so fixing only the test binary would leave the packaged MCP server potentially broken on Bionic/Focal. Both static Linux link paths receive the flag. Dynamic sanitizer builds do not use the static archive path and keep their existing flags.

## Risks / Trade-offs

- **Larger binaries on old glibc:** whole-archive includes all `libpthread.a` objects. Mitigation: impact is limited to old-glibc static builds; modern glibc archives are compatibility stubs.
- **Unused or duplicate symbols:** forcing all archive members could surface duplicate definitions if another library defines the same symbol. Mitigation: validate link on Focal and Bionic amd64/i386; the project links no conflicting pthread implementation.
- **Sanitizer regression:** accidentally applying static flags to ASan/UBSan builds would break dynamic sanitizer linking. Mitigation: task explicitly gates the test flag to the static `SANITIZE=0` Linux configuration and verifies the sanitizer link command.
- **No local old-glibc environment:** this workspace runs a newer glibc. Mitigation: validate through Launchpad PPA rebuilds for Focal and Bionic and confirm Jammy/Noble/Resolute remain successful.

## Migration Plan

Pure build-flag change. Land on a feature branch, run local static and sanitizer builds, then rebuild the Launchpad PPA for Focal and Bionic. Rollback consists of removing the whole-archive flag from the two Makefiles.
