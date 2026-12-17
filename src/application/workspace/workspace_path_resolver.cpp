#include "workspace_path_resolver.h"

#include "workspace_path_policy.h"

WorkspacePathResolver::WorkspacePathResolver(
    std::shared_ptr<WorkspaceFileSystem> fileSystem)
    : fs(fileSystem) {}

bool WorkspacePathResolver::initialize(const std::string& rootInput,
                                       WorkspaceError& error) {
  if (!fs) {
    error = WorkspaceError("invalid_workspace",
                           "Workspace filesystem is not configured");
    return false;
  }

  std::string input = rootInput.empty() ? "." : rootInput;
  std::string canonical;
  std::string fsError;
  if (!fs->canonicalize(input, canonical, fsError)) {
    error = WorkspaceError(
        "invalid_workspace",
        fsError.empty() ? "Cannot resolve workspace root" : fsError,
        "Pass --workspace with an existing directory.");
    return false;
  }

  canonical = workspace_path::lexicallyNormalize(canonical);
  if (!fs->isDirectory(canonical)) {
    error = WorkspaceError("invalid_workspace",
                           "Workspace root is not a directory: " + canonical,
                           "Pass --workspace with an existing directory.");
    return false;
  }

  rootPath = canonical;
  error = WorkspaceError();
  return true;
}

bool WorkspacePathResolver::isInside(const std::string& canonical) const {
  return workspace_path::isWithin(
      rootPath, workspace_path::lexicallyNormalize(canonical));
}

std::string WorkspacePathResolver::relativePath(
    const std::string& canonical) const {
  return workspace_path::relativeTo(
      rootPath, workspace_path::lexicallyNormalize(canonical));
}

bool WorkspacePathResolver::resolveCandidate(const std::string& input,
                                             const std::string& referencingFile,
                                             bool& exists,
                                             std::string& canonical,
                                             WorkspaceError& error) const {
  exists = false;
  if (workspace_path::hasControlCharacters(input)) {
    error = WorkspaceError(
        "invalid_path", "Path contains control characters",
        "Provide a workspace-relative path without control characters.");
    return false;
  }
  std::string candidate = workspace_path::normalizeSeparators(input);
  if (!workspace_path::isAbsolute(candidate)) {
    if (!referencingFile.empty()) {
      std::string ref = workspace_path::normalizeSeparators(referencingFile);
      std::string refDir;
      if (workspace_path::isAbsolute(ref)) {
        refDir = workspace_path::parent(workspace_path::lexicallyNormalize(ref));
      } else {
        std::string normalizedRef = workspace_path::lexicallyNormalize(ref);
        std::string relativeDir = workspace_path::parent(normalizedRef);
        refDir = relativeDir.empty()
                     ? rootPath
                     : workspace_path::join(rootPath, relativeDir);
      }
      candidate = workspace_path::join(refDir, candidate);
    } else {
      candidate = workspace_path::join(rootPath, candidate);
    }
  }

  std::string fsError;
  if (!fs->canonicalize(candidate, canonical, fsError)) {
    error = WorkspaceError(
        "invalid_path",
        fsError.empty() ? "Cannot resolve workspace path" : fsError,
        "Use a path inside the workspace root.");
    return false;
  }
  canonical = workspace_path::lexicallyNormalize(canonical);
  if (!isInside(canonical)) {
    error = WorkspaceError(
        "path_outside_workspace",
        "Path escapes the workspace root: " + input,
        "Use a path inside the workspace root.");
    return false;
  }
  exists = fs->exists(canonical);
  return true;
}

bool WorkspacePathResolver::resolvePath(const std::string& input,
                                        const std::string& referencingFile,
                                        std::string& resolved,
                                        WorkspaceError& error) const {
  if (rootPath.empty()) {
    error = WorkspaceError("invalid_workspace",
                           "Workspace root is not initialized");
    return false;
  }
  if (input.empty()) {
    error = WorkspaceError("invalid_path", "Path must not be empty",
                           "Provide a workspace-relative path.");
    return false;
  }
  if (workspace_path::hasControlCharacters(input)) {
    error = WorkspaceError(
        "invalid_path", "Path contains control characters",
        "Provide a workspace-relative path without control characters.");
    return false;
  }

  std::string normalizedInput = workspace_path::normalizeSeparators(input);
  if (workspace_path::isAbsolute(normalizedInput)) {
    bool exists = false;
    if (!resolveCandidate(normalizedInput, "", exists, resolved, error)) {
      return false;
    }
    error = WorkspaceError();
    return true;
  }

  if (!referencingFile.empty()) {
    std::string siblingResolved;
    bool siblingExists = false;
    WorkspaceError siblingError;
    if (!resolveCandidate(normalizedInput, referencingFile, siblingExists,
                          siblingResolved, siblingError)) {
      error = siblingError;
      return false;
    }
    if (siblingExists) {
      resolved = siblingResolved;
      error = WorkspaceError();
      return true;
    }
  }

  bool rootExists = false;
  if (!resolveCandidate(normalizedInput, "", rootExists, resolved, error)) {
    return false;
  }
  error = WorkspaceError();
  return true;
}
