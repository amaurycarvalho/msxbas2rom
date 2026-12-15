# Governance

## Purpose

Defines project governance rules: common mistakes and confusion points, dependency policy, security, ADR/RFC consultation, changelog automation, and asynchronous builds.

## Requirements

### Requirement: Document common mistakes and confusion points
The role of this file is to describe common mistakes and confusion points that agents might encounter as they work in this project. If any agent encounters something in the project that surprises them, they SHALL alert the developer working with them and propose a change to this file to help prevent future agents from having the same issue. These principles are not optional.

#### Scenario: Surprising behavior is documented
- **WHEN** an agent encounters unexpected behavior in the project
- **THEN** the agent SHALL alert the developer
- **AND** propose a change to the governance document to prevent future issues

### Requirement: Prohibit poorly understood third-party dependencies
The system SHALL NOT use poorly understood, unprofessionally unvalidated, or unmaintained third-party frameworks, SDKs, libraries, components, or services.

#### Scenario: Dependency is evaluated before use
- **WHEN** a new third-party dependency is proposed
- **THEN** its maintenance status, professional validation, and community trust SHALL be evaluated before adoption

### Requirement: Prohibit the `friend` keyword
The system SHALL NOT use the `friend` keyword in any C++ code (classes, functions, or anything else).

#### Scenario: Code review rejects friend keyword
- **WHEN** C++ code is reviewed
- **THEN** no occurrence of the `friend` keyword SHALL be present

### Requirement: Security by design with vulnerability alerts
The system SHALL follow security by design principles, alerting on known vulnerabilities (OWASP, CISA) and proposing mitigation. Unused code SHALL be proposed for removal.

#### Scenario: Security vulnerabilities are flagged
- **WHEN** known vulnerabilities are identified in dependencies or code patterns
- **THEN** the system SHALL alert and propose mitigation

### Requirement: Consult ADRs for current architectural decisions
The system SHALL consult `openspec/specs/architecture/spec.md` for current architectural decisions.

#### Scenario: ADRs are consulted for architectural context
- **WHEN** making architectural decisions
- **THEN** the architecture spec SHALL be consulted for context and precedent

### Requirement: RFCs follow the PROBE structure
RFCs under `doc/rfc/` SHALL follow the PROBE structure with the sections: **Problem**, **Root cause**, **Options**, **Best solution**, **Evaluation**. RFCs are used for feature proposals; ADRs (`doc/adr/`) are used for architectural decisions.

The existing `doc/rfc/RFC-001 Sprite Collision Hitbox Margins.md` is exempt from this format requirement and SHALL remain unchanged.

#### Scenario: New RFC follows PROBE structure
- **WHEN** a new RFC is created under `doc/rfc/`
- **THEN** it SHALL contain the PROBE sections: Problem, Root cause, Options, Best solution, and Evaluation

#### Scenario: RFC and ADR responsibilities are separated
- **WHEN** a new document is proposed for a feature proposal
- **THEN** it SHALL be written as an RFC under `doc/rfc/`
- **AND** architectural decisions SHALL be recorded as ADRs under `doc/adr/`

#### Scenario: RFC-001 is exempt
- **WHEN** the RFC format is evaluated
- **THEN** `doc/rfc/RFC-001 Sprite Collision Hitbox Margins.md` SHALL be exempt from the PROBE requirement and SHALL remain unchanged

### Requirement: Consult capability specs for project requirements
The system SHALL consult `openspec/specs/` for capability specifications and project requirements.

#### Scenario: Capability specs are consulted
- **WHEN** implementing a new feature
- **THEN** the relevant capability spec in `openspec/specs/` SHALL be consulted for requirements

### Requirement: Maintain project discoveries
Agents SHALL consult and maintain project discoveries, using the insights captured in this project's change history as a memory bank of discoveries about this project.

#### Scenario: Discoveries are recorded
- **WHEN** an agent discovers unexpected behavior or non-obvious patterns
- **THEN** the agent SHALL record the discovery in the relevant change's artifacts or propose a new insight for the governance/architecture specs

### Requirement: Consult changes for roadmap and tasks
The system SHALL consult `openspec/changes/` for the project roadmap and current/archived changes.

#### Scenario: Changes are consulted for planning context
- **WHEN** planning new work
- **THEN** active changes in `openspec/changes/` SHALL be consulted for current sprint items
- **AND** archived changes in `openspec/changes/archive/` SHALL be consulted for completed work

### Requirement: Every change must be associated with a release
Every change SHALL be associated with a target release version (e.g., `1.5.0`). The release MUST be captured during the explore or propose phase — if the user does not specify it, the agent SHALL ask.

#### Scenario: Release is captured during planning
- **WHEN** exploring or proposing a new change
- **THEN** the agent SHALL confirm the target release version with the user
- **AND** if the user does not provide it, the agent SHALL ask before proceeding

### Requirement: Release documentation is automated by release-please
Release documentation SHALL be automated by release-please from Conventional Commits. The manual skills `release-version`, `release-push`, and `changelog` SHALL be removed and SHALL NOT be used for versioning or release creation. No agent SHALL manually edit `CHANGELOG.md` for release history.

#### Scenario: Manual release skills are not used
- **WHEN** a release is prepared or published
- **THEN** release-please SHALL create the release pull request, tag, and GitHub Release
- **AND** `release-version`, `release-push`, and `changelog` SHALL NOT be invoked

#### Scenario: Agent does not manually edit release history
- **WHEN** an agent needs to update release history
- **THEN** it SHALL rely on release-please generated `CHANGELOG.md`
- **AND** it SHALL NOT manually edit `CHANGELOG.md` for release entries

### Requirement: Packaging release metadata is build-generated
Debian and RPM changelog metadata and `info_history` SHALL be generated according to the `changelog-format` specification rather than maintained as manual release history. The build SHALL format dates and compose release URLs deterministically.

#### Scenario: Packaging metadata is generated
- **WHEN** a Debian or RPM package is built
- **THEN** the packaging target SHALL generate the single changelog entry from the latest `CHANGELOG.md` release
- **AND** `info_history` SHALL compose its release URL from `app_version`

### Requirement: Run builds and tests asynchronously
The project has **278 `.cpp` source files** and a full build (`make release` or `make debug`) can take **several minutes**. To avoid timeouts and blocking the agent, all compilation and test commands SHALL be run asynchronously via the Task tool or in background processes. Direct synchronous compilation of the full tree SHALL be avoided.

#### Scenario: Large compilation tasks are delegated
- **WHEN** a full build or test run is needed (e.g., `make release`, `make test-unit`)
- **THEN** the agent SHALL delegate the command to a background task or sub-agent
- **AND** SHALL NOT wait synchronously for the result
- **AND** SHALL verify compilation of only the changed files synchronously when possible (using `g++ -c` with proper include paths)

#### Scenario: Changed files are verified individually
- **WHEN** only a subset of files have been modified
- **THEN** the agent SHALL prefer compiling only the changed `.cpp` files with `g++ -c <file> -o <output>` using the same flags as the Makefile
- **AND** SHALL use the full project include tree (`$(shell find src -type f \( -name "*.h" -o -name "*.hpp" \) -exec dirname {} + | sort -u | sed 's/^/-I /')`)
- **AND** only fall back to `make release` or `make test-unit` as a final integration verification, run asynchronously
