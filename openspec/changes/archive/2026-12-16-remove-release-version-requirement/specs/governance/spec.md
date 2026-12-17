# Spec Delta

## REMOVED Requirements

### Requirement: Every change must be associated with a release
**Reason**: Release versioning is derived automatically from Conventional Commits by release-please in CI/CD, so requiring each OpenSpec change to declare a target release version is redundant and couples change planning to an automated release decision.
**Migration**: Do not ask for or record a target release version in change planning artifacts; rely on the existing release-please and Conventional Commits specifications to determine versions and publish releases.
