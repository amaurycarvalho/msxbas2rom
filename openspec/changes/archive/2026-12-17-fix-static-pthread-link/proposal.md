# Proposal

## Why

The Launchpad PPA builds for Ubuntu Focal (glibc 2.31) and Bionic (glibc 2.27) fail during unit testing: the four test cases that construct `std::thread` crash with `SIGSEGV` while the release binary still compiles. On those releases `libpthread` is a separate static archive, and the selective archive linking used by the fully static test binary does not pull the pthread initialization objects, so thread creation crashes. Jammy, Noble, and Resolute (glibc >= 2.35, where libpthread is merged into libc) pass.

The fix must keep Linux binaries statically linked and must not depend on runtime or build-time glibc version detection.

## What Changes

- Link the complete static `libpthread` archive for Linux static executables by wrapping `-lpthread` with `-Wl,--whole-archive` / `-Wl,--no-whole-archive` in the release and default unit-test link flags.
- Keep the workaround unconditional on Linux static links so no glibc version probe is needed; on glibc >= 2.35 the `libpthread` archive is an empty compatibility stub, so the wrapping is a no-op.
- Leave dynamic builds (including `SANITIZE=1`) and non-Linux platforms unchanged.
- No source-code, API, CLI, or runtime behavior changes.

## Capabilities

### New Capabilities

- `static-linking`: Build-time guarantees for Linux statically linked executables, ensuring the static pthread runtime is fully linked so `std::thread` creation works on glibc releases with a separate `libpthread`.

### Modified Capabilities

<!-- None. -->

## Impact

- `Makefile`: release static link flags (`LDFLAGS_PLUS`) on Linux.
- `tests/unit/Makefile`: default static unit-test link flags on Linux; sanitizer/dynamic link flags remain untouched.
- Build artifacts: statically linked release binary and unit-test binary; size increase limited to the included pthread objects on old-glibc builds.
- No changes to application code, OpenSpec runtime specs, packaging metadata, or test assertions.
