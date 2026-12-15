# Tasks

## 1. Version metadata and release-please configuration

- [x] 1.1 Pre-clean version strings to 3-segment `1.4.3` in `src/cli/appinfo.h` (`app_version`) and `debian/msxbas2rom.1`; verify with `rg` that no `1.4.3.0` remains in those files.
- [x] 1.2 Add `release-please-config.json` with root package using `release-type: "go"`, `include-component-in-tag: false`, `include-v-in-tag: true`, Keep a Changelog `changelog-sections`, `extra-files` for `src/cli/appinfo.h` and `debian/msxbas2rom.1`, and `pull-request-footer` with `Assisted-by: release-please`; verify valid JSON and expected keys.
- [x] 1.3 Add `.release-please-manifest.json` with `{".": "1.4.3"}` and set `bootstrap-sha` in config to the current `master` commit before enabling the workflow; verify manifest parses and bootstrap SHA exists in `git cat-file -t`.
- [x] 1.4 Annotate `app_version` in `src/cli/appinfo.h` with `// x-release-please-version` and add roff comment block markers with `x-release-please-version-date` around the man page `.TH` line; verify annotations are present and roff ignores them.
- [x] 1.5 Replace `info_history` in `src/cli/appinfo.h` with fixed indicative text whose URL is composed from the `app_version` macro; verify with a small compile check or grep that the string concatenation is valid and contains no per-release summary.
- [x] 1.6 Migrate `CHANGELOG.md` by retaining historical release entries and removing the stale OpenSpec-driven `Unreleased` list; verify the header remains Keep a Changelog and no active OpenSpec change names remain under `Unreleased`.

## 2. Packaging metadata generation

- [x] 2.1 Add a deterministic script (`scripts/generate_packaging_metadata.py`) that reads the latest `## [X.Y.Z] - YYYY-MM-DD` entry from `CHANGELOG.md`, validates it against `app_version`, and generates the single-entry Debian changelog, RPM `Version`/`%changelog`, and versioned CHANGELOG URLs with RFC 2822 and `Day Mon DD YYYY` UTC dates; verify script with fixture input.
- [x] 2.2 Add unit tests under `scripts/tests/` for the generator covering Debian format, RPM format, URL composition, single-entry replacement, and version mismatch failure; verify with `python3 -m unittest discover -s scripts/tests`.
- [x] 2.3 Wire the generator into `make debian` and `make rpm` before `debuild`/`rpmbuild`, preserving the rest of the RPM spec while replacing only `Version` and `%changelog`; verify generated output is accepted by `dpkg-parsechangelog -l debian/changelog` and `rpmspec -P rpmbuild/SPECS/msxbas2rom.spec`.

## 3. CI/CD workflows and security controls

- [x] 3.1 Rework `.github/workflows/ci.yml` so non-protected branch pushes (excluding `master` and `release-please--branches--master`, tags, and deletions) run `make lint` plus `make test-unit` with per-ref concurrency cancellation; verify workflow triggers contain the exclusions and concurrency settings.
- [x] 3.2 Configure the pull-request workflow for `master` to run commit-lint and the full quality gate without duplicated jobs; verify triggers and jobs cover commit-lint, lint, architecture, coverage, kernel, integration, and sanitize.
- [x] 3.3 Add commit-lint configuration and trailer-policy validation enforcing Conventional Commits, `Co-authored-by` only for human coauthors, and `Assisted-by` for tools/agents; verify with valid and invalid fixture messages.
- [x] 3.4 Add release-please workflow triggered on `push` to `master`, using a GitHub App installation token, explicit `::add-mask::` token masking, `permissions: {}` at top-level, and minimal per-job permissions; verify no PAT reference exists.
- [x] 3.5 Add release build workflow triggered by `release: types: [published]` that calls the build matrix once and uploads artifacts with `gh release upload "$TAG" dist/*` using `GH_TOKEN: ${{ github.token }}`; remove the tag-triggered CI re-run from `cd.yml` and remove `softprops/action-gh-release`.
- [x] 3.6 Pin all external GitHub Actions in `.github/workflows/*.yml` to full 40-character commit SHAs; verify every `uses:` line except local reusable workflows contains a 40-character SHA and there is no `write-all` permission.

## 4. Removal of manual release flow and documentation

- [x] 4.1 Delete `.opencode/skills/release-version/`, `.opencode/skills/release-push/`, and `.opencode/skills/changelog/`; verify the directories no longer exist.
- [x] 4.2 Update `src/cli/appinfo.h` comments, `CONTRIBUTING.md`, `doc/PRD.md`, and `.agents/skills/git-branch-pr-lifecycle/SKILL.md` to document release-please, `master`, SemVer `X.Y.Z`, PR-only linear history, and no manual release skills; verify no stale references to removed skills or `main` in the branch lifecycle skill.
- [x] 4.3 Document required repository settings: GitHub App installation/permissions/secrets and `master` branch protection requiring PRs, checks, linear history, blocked force pushes/direct pushes, and `required_approving_review_count: 0` for a single maintainer; verify documentation lists each setting and the required checks.

## 5. Integration verification

- [x] 5.1 Run `openspec validate adopt-release-please-ci-cd --strict` and verify the change validates.
- [x] 5.2 Run `python3 -m unittest discover -s scripts/tests` and verify all script tests pass.
- [x] 5.3 Run `make test-architecture` and verify architecture checks pass.
- [ ] 5.4 Open a test pull request on the implementation branch and verify branch checks, commit-lint, and the full quality gate behave as specified; verify no release workflow runs before a release exists.
- [ ] 5.5 Verify release-please with a dry run or test release PR that the first proposed version is `1.5.0`, the tag pattern is `vX.Y.Z`, and `CHANGELOG.md` receives Keep a Changelog sections.

## Workflow follow-up

- Configure the GitHub App secrets and `master` branch protection in the repository settings before enabling the release-please workflow.
- After merge, observe the first release-please PR and confirm the generated Debian/RPM metadata and `info_history` URL point to the correct `v1.5.0` release.
- Archive this OpenSpec change after implementation and verification are complete.
