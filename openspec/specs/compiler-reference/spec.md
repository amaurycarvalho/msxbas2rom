# compiler-reference Specification

## Purpose
Defines the embedded offline compiler language reference catalog so coding agents can inspect MSX-BASIC and compiler-specific syntax without external documentation or network access.

## Requirements

### Requirement: Embed the compiler reference offline

The system SHALL embed the compiler reference catalog in the compiler binary and serve it without reading workspace files, external documents, or network resources.

#### Scenario: Reference works without workspace or network

- **WHEN** the reference is requested with no workspace files available and no network access
- **THEN** the requested embedded documentation SHALL be returned
- **AND** no filesystem read or network request SHALL occur

#### Scenario: Reference is self-contained

- **WHEN** the compiler is distributed as a standalone binary
- **THEN** the complete reference catalog SHALL be available from that binary
- **AND** it SHALL NOT require the project wiki, MSX2 Technical Handbook, or any external file at runtime

### Requirement: Cover language, limitations, types, and formats

The reference catalog SHALL include basic MSX-BASIC information, supported commands and functions, compiler special commands, compiler limitations and unsupported constructs, data types, and ROM and symbol export formats.

#### Scenario: Overview exposes all required reference areas

- **WHEN** the reference overview is requested
- **THEN** it SHALL list sections for MSX-BASIC basics, statements, functions, special commands, data types, limitations, and ROM and symbol formats
- **AND** it SHALL report stable section identifiers and entry counts

#### Scenario: Limitations and formats are documented

- **WHEN** the limitations or formats section is requested
- **THEN** limitations SHALL describe unsupported commands, unsupported variants, and compiler constraints
- **AND** formats SHALL describe the selectable ROM formats and exported symbol formats

### Requirement: Align syntax with the compiler implementation

Every statement, function, and compiler special command recognized by the compiler SHALL have a reference entry containing its purpose, syntax, parameters, aliases, notes, and support status derived from the C++ implementation.

#### Scenario: Supported keywords have complete entries

- **WHEN** the reference catalog is compared with the parser and compiler keyword registries
- **THEN** every registered statement and function SHALL be represented by a catalog entry or an explicit documented alias
- **AND** every entry SHALL include non-empty purpose, syntax, and parameter information

#### Scenario: Special commands and variants are documented

- **WHEN** a compiler special command or syntax variant is supported by the implementation
- **THEN** its entry SHALL document the accepted form, arguments, and restrictions
- **AND** representative accepted and rejected syntax SHALL be covered by compatibility tests

#### Scenario: Reference drift is detected

- **WHEN** a new statement, function, or special command is registered in the compiler without a corresponding reference entry
- **THEN** the reference coverage tests SHALL fail
- **AND** the omission SHALL be reported with the undocumented keyword
