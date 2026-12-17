# Spec Delta

## MODIFIED Requirements

### Requirement: Negotiate modern and legacy protocol versions

The server SHALL implement modern protocol revision `2026-07-28`. Modern
requests with another version SHALL return JSON-RPC `-32022` with
`data.supported` and `data.requested`. Legacy `initialize` SHALL accept
`2024-11-05`, `2025-03-26`, `2025-06-18`, `2025-11-25`, or `2026-07-28`,
echoing the requested version, and SHALL negotiate any other legacy version to
`2025-11-25` with a valid result.

#### Scenario: Unsupported modern version lists supported versions
- **WHEN** a request with `_meta` declares a protocol version other than `2026-07-28`
- **THEN** the server SHALL return JSON-RPC `-32022`
- **AND** `error.data.supported` SHALL include `2026-07-28`
- **AND** `error.data.requested` SHALL contain the requested version

#### Scenario: Legacy initialize negotiates a supported version
- **WHEN** a client sends `initialize` with protocol version `2025-06-18` without `params._meta`
- **THEN** the server SHALL accept the handshake
- **AND** the result SHALL report the negotiated protocol version and tool capabilities

#### Scenario: Legacy initialize accepts 2025-11-25
- **WHEN** a client sends `initialize` with protocol version `2025-11-25` without `params._meta`
- **THEN** the server SHALL accept the handshake
- **AND** the result SHALL report `protocolVersion` `2025-11-25` and tool capabilities

#### Scenario: Legacy initialize with unsupported version reports supported versions
- **WHEN** a client sends `initialize` with an unrecognized protocol version without `params._meta`
- **THEN** the server SHALL return a valid initialization result with `protocolVersion` `2025-11-25`
- **AND** the server SHALL continue serving later messages
