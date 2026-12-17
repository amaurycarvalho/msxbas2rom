# Tasks

## 1. Legacy protocol version negotiation

- [x] 1.1 Add `2025-11-25` to the supported legacy versions and implement the `2025-11-25` fallback for unrecognized legacy `initialize` versions in `src/cli/mcp/mcp_dispatcher.cpp`, then verify the project compiles.
- [x] 1.2 Add regression tests for `2025-11-25` handshake, unknown-version fallback, preserved modern `-32022` rejection, and legacy state isolation in `tests/unit/src/test_mcp_protocol.cpp`; verify with `make test-unit`.
- [x] 1.3 Document `2025-11-25` negotiation and fallback behavior in `doc/misc/mcp-server.md`; verify the documented version list matches the implementation.

## 2. Integration verification

- [x] 2.1 Run `make lint-all`, `make test-architecture`, `make test-unit`, and `openspec validate fix-legacy-mcp-version-negotiation --strict`; verify all pass.

## Workflow follow-up

- Archive the change after review requirements are satisfied.
