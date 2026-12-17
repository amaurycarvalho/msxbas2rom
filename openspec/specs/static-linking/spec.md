# static-linking Specification

## Purpose

Defines the link-time requirements for Linux statically linked executables so thread support is complete across glibc versions, including releases where libpthread is a separate static archive.

## Requirements

### Requirement: Linux static executables include the complete pthread archive
Every Linux statically linked executable built by the project SHALL wrap the static `-lpthread` archive with the linker's whole-archive mode so all pthread runtime objects, including initialization objects not directly referenced, are included in the final binary.

#### Scenario: Static unit-test binary links all pthread objects
- **WHEN** the default non-sanitizer Linux unit-test binary is linked
- **THEN** the link command SHALL include `-Wl,--whole-archive -lpthread -Wl,--no-whole-archive`
- **AND** the resulting binary SHALL remain statically linked

#### Scenario: Release binary links all pthread objects
- **WHEN** the Linux release binary is linked
- **THEN** the link command SHALL include `-Wl,--whole-archive -lpthread -Wl,--no-whole-archive`
- **AND** the resulting binary SHALL remain statically linked

### Requirement: Static thread runtime works without glibc version detection
The static link configuration SHALL NOT require a build-time or runtime glibc version check; the whole-archive wrapping SHALL be applied unconditionally on Linux static links and remain compatible with glibc versions that merge libpthread into libc.

#### Scenario: glibc without separate libpthread
- **WHEN** the project is built on a Linux distribution whose glibc merges libpthread into libc
- **THEN** no glibc version probe SHALL run
- **AND** static linking SHALL still succeed with the whole-archive flags

#### Scenario: glibc with separate libpthread
- **WHEN** the project is built on a Linux distribution whose glibc provides libpthread as a separate static archive
- **THEN** the link SHALL include the complete pthread archive
- **AND** test cases that construct `std::thread` SHALL execute without a segmentation fault

### Requirement: Dynamic and non-Linux builds remain unchanged
The whole-archive static pthread flags SHALL apply only to Linux static links; sanitizer or other dynamic links and Windows/macOS builds SHALL retain their existing link configuration.

#### Scenario: Sanitizer build stays dynamic
- **WHEN** the unit suite is built with the sanitizer configuration
- **THEN** the whole-archive pthread flags SHALL NOT be added
- **AND** the sanitizer binary SHALL remain dynamically linked

#### Scenario: Non-Linux build unchanged
- **WHEN** the project is built on Windows or macOS
- **THEN** the whole-archive pthread flags SHALL NOT be added
- **AND** the existing platform-specific link configuration SHALL remain in effect
