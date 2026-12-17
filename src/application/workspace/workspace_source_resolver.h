#ifndef WORKSPACE_SOURCE_RESOLVER_H_INCLUDED
#define WORKSPACE_SOURCE_RESOLVER_H_INCLUDED

#include <memory>
#include <string>

#include "source_resolver.h"
#include "workspace_file_system.h"
#include "workspace_path_resolver.h"

class WorkspaceSourceResolver : public SourceResolver {
 private:
  std::shared_ptr<WorkspaceFileSystem> fs;
  std::shared_ptr<WorkspacePathResolver> resolver;
  std::string error;

  bool validateHeader(const std::string& name,
                      const std::string& content);

 public:
  WorkspaceSourceResolver(std::shared_ptr<WorkspaceFileSystem> fileSystem,
                          std::shared_ptr<WorkspacePathResolver> pathResolver);

  bool resolve(const std::string& name, SourceDocument& document) override;
  bool resolveFrom(const std::string& referencingFile,
                   const std::string& name,
                   SourceDocument& document) override;
  std::string lastError() const override;
};

#endif  // WORKSPACE_SOURCE_RESOLVER_H_INCLUDED
