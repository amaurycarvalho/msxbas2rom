# Design

## Context

See `proposal.md` and the `mcp-server` delta spec. `get_compiler_reference` reads from `CompilerReferenceCatalog`, which is embedded, deterministic, and workspace-independent. `server/discover` returns static `instructions`, and the capture runner reports `emulator_not_found` with a hint built in `OpenMsxCaptureRunner`.

## Goals / Non-Goals

**Goals:**
- Keep the 28-tool catalog unchanged.
- Make openMSX setup guidance available from the running server and discoverable by agents through multiple entry points.
- Keep guidance self-contained and consistent with the existing startup configuration behavior.

**Non-Goals:**
- Adding a new MCP tool or resource.
- Allowing the server to rewrite its own startup configuration or restart itself.
- Auto-discovering or editing configuration files in the workspace.

## Decisions

- **Reuse `get_compiler_reference`**: add an `openmsxSetup` section to the existing catalog rather than adding a 29th tool. Alternative: a dedicated setup tool, rejected to keep the tool catalog and schemas stable.
- **Section content**: store the setup guide as static section content in the catalog, matching the existing `msxBasic`/`dataTypes` content pattern. Scenario-facing checks focus on required topics rather than exact prose.
- **Discoverability**: update the `get_compiler_reference` description/schema/overview and `server/discover.instructions` to mention `openmsxSetup`. Alternative: rely only on tool lookup, rejected because an agent asked to configure openMSX may not inspect compiler reference sections first.
- **Capture error hint**: append the reference pointer to the existing `emulator_not_found` hint in `OpenMsxCaptureRunner`, preserving `motivo` and existing environment variable guidance.

## Risks / Trade-offs

- [Guide text drift between docs and embedded catalog] -> Keep topic coverage aligned and assert key topics in unit tests.
- [Instruction or description length] -> Keep `server/discover.instructions` pointer concise and put full steps in the section content.
