#ifndef WORKSPACE_FILE_SYSTEM_H_INCLUDED
#define WORKSPACE_FILE_SYSTEM_H_INCLUDED

#include <string>
#include <vector>

class WorkspaceFileSystem {
 public:
  virtual ~WorkspaceFileSystem() {}

  virtual bool canonicalize(const std::string& path, std::string& canonical,
                            std::string& error) = 0;
  virtual bool exists(const std::string& path) = 0;
  virtual bool isRegularFile(const std::string& path) = 0;
  virtual bool isDirectory(const std::string& path) = 0;
  virtual bool readText(const std::string& path, std::string& content,
                        std::string& error) = 0;
  virtual bool readBinary(const std::string& path,
                          std::vector<unsigned char>& content,
                          std::string& error) = 0;
  virtual bool writeTextAtomic(const std::string& path,
                               const std::string& content,
                               std::string& error) = 0;
  virtual bool writeBinaryAtomic(const std::string& path,
                                 const std::vector<unsigned char>& content,
                                 std::string& error) = 0;
  virtual bool listDirectory(const std::string& path,
                             std::vector<std::string>& names,
                             std::string& error) = 0;
};

#endif  // WORKSPACE_FILE_SYSTEM_H_INCLUDED
