#include "workspace_source_resolver.h"

#include <cstdio>

WorkspaceSourceResolver::WorkspaceSourceResolver(
    std::shared_ptr<WorkspaceFileSystem> fileSystem,
    std::shared_ptr<WorkspacePathResolver> pathResolver)
    : fs(fileSystem), resolver(pathResolver) {}

bool WorkspaceSourceResolver::validateHeader(const std::string& name,
                                             const std::string& content) {
  if (content.empty()) {
    error = "Empty file";
    return false;
  }
  unsigned char header[3] = {0, 0, 0};
  std::size_t headerSize = content.size() < 3 ? content.size() : 3;
  for (std::size_t i = 0; i < headerSize; i++) {
    header[i] = static_cast<unsigned char>(content[i]);
  }
  if (header[0] < 0x20 || header[0] > 126) {
    if (header[0] == 0xFF && header[2] == 0x80) {
      char message[512];
      std::snprintf(message, sizeof(message),
                    "Tokenized MSX-BASIC source code file detected\n"
                    "Save it as a plain text to use it with MSXBAS2ROM:\n"
                    "SAVE \"%s\",A",
                    name.c_str());
      error = message;
      return false;
    }
    if (header[0] != 0x0D && header[0] != 0x0A && header[0] != 0x0C) {
      error = "This is not a MSX-BASIC source code file.";
      return false;
    }
  }
  return true;
}

bool WorkspaceSourceResolver::resolve(const std::string& name,
                                      SourceDocument& document) {
  return resolveFrom("", name, document);
}

bool WorkspaceSourceResolver::resolveFrom(const std::string& referencingFile,
                                          const std::string& name,
                                          SourceDocument& document) {
  if (!fs || !resolver) {
    error = "Workspace source resolver is not configured";
    return false;
  }

  std::string canonical;
  WorkspaceError pathError;
  if (!resolver->resolvePath(name, referencingFile, canonical, pathError)) {
    error = pathError.message.empty() ? "Cannot resolve source file"
                                      : pathError.message;
    return false;
  }
  if (!fs->exists(canonical)) {
    error = "File doesn't exist";
    return false;
  }
  if (!fs->isRegularFile(canonical)) {
    error = "Source path is not a file";
    return false;
  }

  std::string content;
  std::string readError;
  if (!fs->readText(canonical, content, readError)) {
    error = readError.empty() ? "Cannot read source file" : readError;
    return false;
  }
  if (!validateHeader(canonical, content)) return false;

  document.logicalName = canonical;
  document.content = content;
  error.clear();
  return true;
}

std::string WorkspaceSourceResolver::lastError() const { return error; }
