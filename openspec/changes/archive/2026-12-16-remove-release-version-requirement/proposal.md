# Proposal

## Why

Release versioning is now derived automatically from Conventional Commits by
release-please in CI/CD, so requiring every OpenSpec change to declare a target
release version creates redundant manual work and couples planning artifacts to
a decision the automation already owns.

## What Changes

- Remove the governance requirement that every change be associated with a
  target release version and its planning scenario.
- Keep release versioning governed solely by the existing release-please and
  Conventional Commits specifications.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `governance`: Remove the requirement "Every change must be associated with a
  release" and its scenario.

## Impact

- Specification: `openspec/specs/governance/spec.md`.
- No source code, workflow, CLI, or packaging changes.
