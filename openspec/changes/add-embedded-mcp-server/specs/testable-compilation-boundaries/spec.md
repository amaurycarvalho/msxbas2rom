# Spec Delta

## ADDED Requirements

### Requirement: Compilation workflow exposes structured inspection metadata

The application compilation workflow SHALL expose, independently of CLI
formatting, structured symbols (name, kind, address, segment, size, source
line), diagnostics entries (severity, message, file, line, column, code),
compilation statistics (ROM/RAM/code/kernel/resource metrics), artifact
metadata, and revisions of source and dependency files read. Failures SHALL
expose diagnostics and failure context; successes SHALL expose symbols and
artifact metadata.

#### Scenario: Structured metadata is available in memory
- **WHEN** a program is compiled using in-memory adapters
- **THEN** the compilation result SHALL expose symbols, diagnostics entries, statistics, artifact metadata, and file revisions
- **AND** observing this metadata SHALL NOT require filesystem persistence or stdout capture

#### Scenario: Dependency revisions are captured
- **WHEN** compilation reads an included source file or resource file
- **THEN** the result SHALL record the revisions of those files
- **AND** later changes to those files SHALL be detectable as compilation staleness

#### Scenario: Failed attempt exposes diagnostics
- **WHEN** compilation fails during lexing, parsing, semantic analysis, or ROM building
- **THEN** the result SHALL expose structured diagnostics and failure context without symbols
