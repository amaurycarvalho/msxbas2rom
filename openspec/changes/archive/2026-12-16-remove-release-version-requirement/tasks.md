# Tasks

## 1. Verify governance delta

- [x] 1.1 Run `openspec validate remove-release-version-requirement --strict` and verify the change validates with the governance requirement removal.
- [x] 1.2 Search active docs, skills, and `openspec/specs/` for the release-version association rule and verify only the governance spec and historical archived changes reference it.

## Workflow follow-up

- Archive the change after review so `openspec/specs/governance/spec.md` drops the removed requirement.
- Confirm the release-please and `ci-cd` specifications remain the release-versioning source of truth.
