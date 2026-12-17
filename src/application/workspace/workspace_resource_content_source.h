#ifndef WORKSPACE_RESOURCE_CONTENT_SOURCE_H_INCLUDED
#define WORKSPACE_RESOURCE_CONTENT_SOURCE_H_INCLUDED

#include <memory>
#include <string>
#include <vector>

#include "resource_content_source.h"
#include "workspace_file_system.h"
#include "workspace_path_resolver.h"

class WorkspaceResourceContentSource : public ResourceContentSource {
 private:
  std::shared_ptr<WorkspaceFileSystem> fs;
  std::shared_ptr<WorkspacePathResolver> resolver;
  std::string referencingFile;

  bool resolveFilename(const std::string& filename, std::string& canonical,
                       std::string& error) const;

 public:
  WorkspaceResourceContentSource(
      std::shared_ptr<WorkspaceFileSystem> fileSystem,
      std::shared_ptr<WorkspacePathResolver> pathResolver);

  bool readBinary(const std::string& filename,
                  std::vector<unsigned char>& content,
                  std::string& error) override;
  bool readText(const std::string& filename, std::string& content,
                std::string& error) override;
  bool exists(const std::string& filename) const override;
  void setReferencingFile(const std::string& file) override;
  std::string resourcePath(const std::string& filename) const override;
};

#endif  // WORKSPACE_RESOURCE_CONTENT_SOURCE_H_INCLUDED
