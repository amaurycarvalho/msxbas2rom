# Design

## Context

See `proposal.md` for motivation. The governance capability currently contains a
requirement that forces every change to declare a target release version. The
`ci-cd`, `governance`, and `changelog-format` specs already define release
automation through release-please and Conventional Commits, so version selection
is owned by CI/CD rather than by individual changes.

## Goals / Non-Goals

**Goals:**
- Remove the release-version planning requirement from the governance spec.
- Keep a single source of truth for release automation.

**Non-Goals:**
- Changing release-please configuration, workflows, or version metadata.
- Editing historical archived changes.

## Decisions

- Remove the requirement entirely instead of weakening it: a partial rule
  ("capture a version only sometimes") would preserve the coupling this change
  removes. Versioning remains covered by the existing `ci-cd` and
  `changelog-format` requirements.

## Risks / Trade-offs

- A change could omit release context that reviewers might want; mitigation is
  that Conventional Commit types/titles determine the next release version
  automatically and the release-please PR remains reviewable before release.
