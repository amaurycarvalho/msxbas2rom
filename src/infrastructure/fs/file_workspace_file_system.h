#ifndef FILE_WORKSPACE_FILE_SYSTEM_H_INCLUDED
#define FILE_WORKSPACE_FILE_SYSTEM_H_INCLUDED

#include <string>
#include <vector>

#include "workspace_file_system.h"

class FileWorkspaceFileSystem : public WorkspaceFileSystem {
 public:
  FileWorkspaceFileSystem();

  bool canonicalize(const std::string& path, std::string& canonical,
                    std::string& error) override;
  bool exists(const std::string& path) override;
  bool isRegularFile(const std::string& path) override;
  bool isDirectory(const std::string& path) override;
  bool readText(const std::string& path, std::string& content,
                std::string& error) override;
  bool readBinary(const std::string& path,
                  std::vector<unsigned char>& content,
                  std::string& error) override;
  bool writeTextAtomic(const std::string& path, const std::string& content,
                       std::string& error) override;
  bool writeBinaryAtomic(const std::string& path,
                         const std::vector<unsigned char>& content,
                         std::string& error) override;
  bool listDirectory(const std::string& path, std::vector<std::string>& names,
                     std::string& error) override;
};

#endif  // FILE_WORKSPACE_FILE_SYSTEM_H_INCLUDED
