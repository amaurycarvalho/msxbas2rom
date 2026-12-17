#ifndef IN_MEMORY_WORKSPACE_FILE_SYSTEM_H_INCLUDED
#define IN_MEMORY_WORKSPACE_FILE_SYSTEM_H_INCLUDED

#include <map>
#include <set>
#include <string>
#include <vector>

#include "workspace_file_system.h"

class InMemoryWorkspaceFileSystem : public WorkspaceFileSystem {
 private:
  std::map<std::string, std::string> files;
  std::set<std::string> directories;
  std::map<std::string, std::string> symlinks;
  std::string workingDirectory;
  int canonicalizeDepth;

 public:
  InMemoryWorkspaceFileSystem();

  void setWorkingDirectory(const std::string& directory);
  void addDirectory(const std::string& path);
  void addTextFile(const std::string& path, const std::string& content);
  void addBinaryFile(const std::string& path,
                     const std::vector<unsigned char>& content);
  void addSymlink(const std::string& link, const std::string& target);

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

#endif  // IN_MEMORY_WORKSPACE_FILE_SYSTEM_H_INCLUDED
