# Spec Delta

## ADDED Requirements

### Requirement: Collaborator back-references do not own compiler or parser contexts
Compiler and parser contexts SHALL own their collaborators without creating `shared_ptr` ownership cycles; collaborator back-references SHALL be non-owning and SHALL obtain a temporary strong reference or fail safely when the context is unavailable.

#### Scenario: Releasing compiler or parser releases context graph
- **WHEN** the last owner of a compiler or parser context is released
- **THEN** the context and its owned collaborators SHALL be destroyed
- **AND** no collaborator back-reference SHALL keep the context alive

#### Scenario: Expired collaborator reference is handled safely
- **WHEN** a collaborator operation observes that its context is no longer available
- **THEN** the operation SHALL return safely without dereferencing an invalid context
- **AND** no global ownership registry or service locator SHALL be introduced

### Requirement: Workspace path canonicalization uses RAII storage
Workspace path canonicalization SHALL manage platform path buffers with RAII storage instead of pairing manual allocation with explicit `free`, while preserving canonical path, symlink, and error behavior.

#### Scenario: Symlink resolution remains unchanged
- **WHEN** the workspace file-system adapter canonicalizes existing paths, symlinks, and nonexistent suffixes
- **THEN** it SHALL return the same canonical paths and errors as before
- **AND** temporary path buffers SHALL be released automatically on every return path

#### Scenario: Manual free is absent
- **WHEN** workspace canonicalization source is inspected
- **THEN** it SHALL not call `std::free` on platform-allocated path memory
