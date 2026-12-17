# Tasks

## 1. Release Static Link

- [x] 1.1 In `Makefile`, add `LDFLAGS_PLUS += -Wl,--whole-archive -lpthread -Wl,--no-whole-archive` to the Linux branch so only the static release link receives it; verify with `make -n release` that the release link command contains the wrapped `-lpthread` and that the Windows/macOS branches remain unchanged.
- [x] 1.2 Build the release binary with `make release` and verify `bin/Release/msxbas2rom` is still statically linked (for example through `ldd bin/Release/msxbas2rom` reporting a non-dynamic executable).

## 2. Unit-Test Static Link

- [x] 2.1 In `tests/unit/Makefile`, add `-Wl,--whole-archive -lpthread -Wl,--no-whole-archive` to the Linux static configuration only, ensuring `SANITIZE=1` does not receive the flag; verify by inspecting the link commands from `make -C tests/unit -n build` and `make -C tests/unit SANITIZE=1 -n build`.
- [x] 2.2 Run `make test-unit` and verify all unit test cases, including the `std::thread` process-executor and MCP-server cases, pass.
- [x] 2.3 Run `make test-sanitize` and verify the sanitizer build remains dynamically linked and passes with its existing flags unchanged.

## 3. Cross-Distribution Verification

- [x] 3.1 Trigger Launchpad PPA builds for Focal (glibc 2.31, amd64) and Bionic (glibc 2.27, amd64 and i386) and verify the unit-test `std::thread` cases no longer crash and the builds complete successfully.
- [x] 3.2 Verify Jammy, Noble, and Resolute PPA builds still succeed with the unconditional whole-archive flag, confirming no regression on glibc versions with merged libpthread.
- [x] 3.3 On Focal or Bionic, smoke-test the packaged release binary's MCP mode (`msxbas2rom --mcp` startup/handshake) to confirm `std::thread` creation succeeds in the static release binary.
- [x] 3.4 Run `openspec validate fix-static-pthread-link --strict` and verify the change validates without warnings.
