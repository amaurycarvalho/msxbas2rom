#ifndef WORKSPACE_PATH_RESOLVER_H_INCLUDED
#define WORKSPACE_PATH_RESOLVER_H_INCLUDED

#include <memory>
#include <string>

#include "workspace_error.h"
#include "workspace_file_system.h"

class WorkspacePathResolver {
 private:
  std::shared_ptr<WorkspaceFileSystem> fs;
  std::string rootPath;

  bool resolveCandidate(const std::string& input,
                        const std::string& referencingFile,
                        bool& exists, std::string& canonical,
                        WorkspaceError& error) const;

 public:
  explicit WorkspacePathResolver(std::shared_ptr<WorkspaceFileSystem> fileSystem);

  bool initialize(const std::string& rootInput, WorkspaceError& error);

  const std::string& root() const { return rootPath; }

  bool resolvePath(const std::string& input,
                   const std::string& referencingFile, std::string& resolved,
                   WorkspaceError& error) const;

  bool isInside(const std::string& canonical) const;
  std::string relativePath(const std::string& canonical) const;
};

#endif  // WORKSPACE_PATH_RESOLVER_H_INCLUDED
