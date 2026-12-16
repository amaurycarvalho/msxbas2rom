#include "workspace_resource_content_source.h"

WorkspaceResourceContentSource::WorkspaceResourceContentSource(
    std::shared_ptr<WorkspaceFileSystem> fileSystem,
    std::shared_ptr<WorkspacePathResolver> pathResolver)
    : fs(fileSystem), resolver(pathResolver) {}

void WorkspaceResourceContentSource::setReferencingFile(
    const std::string& file) {
  referencingFile = file;
}

bool WorkspaceResourceContentSource::resolveFilename(
    const std::string& filename, std::string& canonical,
    std::string& error) const {
  if (!fs || !resolver) {
    error = "Workspace resource source is not configured";
    return false;
  }
  WorkspaceError pathError;
  if (!resolver->resolvePath(filename, referencingFile, canonical,
                             pathError)) {
    error = pathError.message.empty() ? "Cannot resolve resource file"
                                      : pathError.message;
    return false;
  }
  return true;
}

bool WorkspaceResourceContentSource::readBinary(
    const std::string& filename, std::vector<unsigned char>& content,
    std::string& error) {
  std::string canonical;
  if (!resolveFilename(filename, canonical, error)) return false;
  if (!fs->isRegularFile(canonical)) {
    error = "Resource file not found: " + filename;
    return false;
  }
  if (!fs->readBinary(canonical, content, error)) {
    if (content.empty() && error.empty()) {
      error = "Resource is empty: " + filename;
    }
    return false;
  }
  if (content.empty()) {
    error = "Resource is empty: " + filename;
    return false;
  }
  error.clear();
  return true;
}

bool WorkspaceResourceContentSource::readText(const std::string& filename,
                                              std::string& content,
                                              std::string& error) {
  std::string canonical;
  if (!resolveFilename(filename, canonical, error)) return false;
  if (!fs->isRegularFile(canonical)) {
    error = "Resource file not found: " + filename;
    return false;
  }
  if (!fs->readText(canonical, content, error)) return false;
  error.clear();
  return true;
}

bool WorkspaceResourceContentSource::exists(
    const std::string& filename) const {
  std::string canonical;
  std::string error;
  if (!resolveFilename(filename, canonical, error)) return false;
  return fs->exists(canonical) && fs->isRegularFile(canonical);
}

std::string WorkspaceResourceContentSource::resourcePath(
    const std::string& filename) const {
  std::string canonical;
  std::string error;
  if (!resolveFilename(filename, canonical, error)) return filename;
  std::string relative = resolver ? resolver->relativePath(canonical) : "";
  return relative.empty() ? canonical : relative;
}
