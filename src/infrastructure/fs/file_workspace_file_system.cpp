#include "file_workspace_file_system.h"

#include <cstdio>
#include <fstream>

#ifdef _WIN32
#include <direct.h>
#include <io.h>
#include <sys/stat.h>
#include <windows.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#endif

#include "workspace_path_policy.h"

namespace {

bool statPath(const std::string& path, bool& exists, bool& isDir,
              bool& isFile) {
  exists = false;
  isDir = false;
  isFile = false;
#ifdef _WIN32
  struct _stat info;
  if (_stat(path.c_str(), &info) != 0) return false;
  exists = true;
  isDir = (info.st_mode & _S_IFDIR) != 0;
  isFile = (info.st_mode & _S_IFREG) != 0;
#else
  struct stat info;
  if (stat(path.c_str(), &info) != 0) return false;
  exists = true;
  isDir = S_ISDIR(info.st_mode);
  isFile = S_ISREG(info.st_mode);
#endif
  return true;
}

std::string currentDirectory() {
  char buffer[4096];
#ifdef _WIN32
  if (_getcwd(buffer, sizeof(buffer)) != nullptr) return buffer;
#else
  if (getcwd(buffer, sizeof(buffer)) != nullptr) return buffer;
#endif
  return ".";
}

std::string resolveSymlinks(const std::string& absolutePath) {
  std::string path = workspace_path::lexicallyNormalize(absolutePath);
#ifndef _WIN32
  std::string prefix = path;
  std::string suffix;
  while (!prefix.empty()) {
    char resolved[4096];
    char* resolvedPath = realpath(prefix.c_str(), resolved);
    if (resolvedPath) {
      std::string result = workspace_path::normalizeSeparators(resolvedPath);
      if (!suffix.empty()) {
        if (result.size() == 1 && result[0] == '/') {
          result += suffix;
        } else {
          result += "/" + suffix;
        }
      }
      return workspace_path::lexicallyNormalize(result);
    }
    std::string parent = workspace_path::parent(prefix);
    if (parent.empty() || parent == prefix) break;
    std::string leaf = workspace_path::filename(prefix);
    suffix = suffix.empty() ? leaf : leaf + "/" + suffix;
    prefix = parent;
  }
#endif
  return path;
}

}  // namespace

FileWorkspaceFileSystem::FileWorkspaceFileSystem() {}

bool FileWorkspaceFileSystem::canonicalize(const std::string& path,
                                           std::string& canonical,
                                           std::string& error) {
  if (path.empty()) {
    error = "Path is empty";
    return false;
  }
  std::string absolute = workspace_path::normalizeSeparators(path);
  if (!workspace_path::isAbsolute(absolute)) {
    absolute = workspace_path::join(currentDirectory(), absolute);
  }
  canonical = resolveSymlinks(absolute);
  error.clear();
  return true;
}

bool FileWorkspaceFileSystem::exists(const std::string& path) {
  std::string canonical, error;
  if (!canonicalize(path, canonical, error)) return false;
  bool exists = false, isDir = false, isFile = false;
  statPath(canonical, exists, isDir, isFile);
  return exists;
}

bool FileWorkspaceFileSystem::isRegularFile(const std::string& path) {
  std::string canonical, error;
  if (!canonicalize(path, canonical, error)) return false;
  bool exists = false, isDir = false, isFile = false;
  statPath(canonical, exists, isDir, isFile);
  return exists && isFile;
}

bool FileWorkspaceFileSystem::isDirectory(const std::string& path) {
  std::string canonical, error;
  if (!canonicalize(path, canonical, error)) return false;
  bool exists = false, isDir = false, isFile = false;
  statPath(canonical, exists, isDir, isFile);
  return exists && isDir;
}

bool FileWorkspaceFileSystem::readText(const std::string& path,
                                       std::string& content,
                                       std::string& error) {
  std::string canonical;
  if (!canonicalize(path, canonical, error)) return false;
  std::ifstream file(canonical.c_str(), std::ios::binary);
  if (!file) {
    error = "File not found: " + path;
    return false;
  }
  content.assign((std::istreambuf_iterator<char>(file)),
                 std::istreambuf_iterator<char>());
  if (!file.good() && !file.eof()) {
    error = "Cannot read file: " + path;
    return false;
  }
  error.clear();
  return true;
}

bool FileWorkspaceFileSystem::readBinary(
    const std::string& path, std::vector<unsigned char>& content,
    std::string& error) {
  std::string bytes;
  if (!readText(path, bytes, error)) return false;
  content.assign(bytes.begin(), bytes.end());
  error.clear();
  return true;
}

bool FileWorkspaceFileSystem::writeTextAtomic(const std::string& path,
                                              const std::string& content,
                                              std::string& error) {
  std::string canonical;
  if (!canonicalize(path, canonical, error)) return false;

  bool exists = false, isDir = false, isFile = false;
  statPath(canonical, exists, isDir, isFile);
  if (isDir) {
    error = "Target is a directory: " + path;
    return false;
  }

  std::string parent = workspace_path::parent(canonical);
  if (parent.empty()) parent = ".";
  if (!isDirectory(parent)) {
    error = "Parent directory not found: " + parent;
    return false;
  }

  static unsigned long counter = 0;
  unsigned long suffix = ++counter;
#ifdef _WIN32
  unsigned long pid = static_cast<unsigned long>(GetCurrentProcessId());
#else
  unsigned long pid = static_cast<unsigned long>(getpid());
#endif
  char tempName[128];
  std::snprintf(tempName, sizeof(tempName), ".msxbas2rom_tmp_%lu_%lu",
                pid, suffix);
  std::string tempPath = workspace_path::join(parent, tempName);

  {
    std::ofstream file(tempPath.c_str(), std::ios::binary | std::ios::trunc);
    if (!file) {
      error = "Cannot create temporary file in: " + parent;
      return false;
    }
    file.write(content.data(), content.size());
    file.close();
    if (!file) {
      std::remove(tempPath.c_str());
      error = "Cannot write temporary file: " + tempPath;
      return false;
    }
  }

#ifndef _WIN32
  struct stat existingInfo;
  if (exists && stat(canonical.c_str(), &existingInfo) == 0) {
    chmod(tempPath.c_str(), existingInfo.st_mode & 07777);
  }
#endif

#ifdef _WIN32
  if (!MoveFileExA(tempPath.c_str(), canonical.c_str(),
                   MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
    std::remove(tempPath.c_str());
    error = "Cannot replace file: " + path;
    return false;
  }
#else
  if (std::rename(tempPath.c_str(), canonical.c_str()) != 0) {
    std::remove(tempPath.c_str());
    error = "Cannot replace file: " + path;
    return false;
  }
#endif
  error.clear();
  return true;
}

bool FileWorkspaceFileSystem::writeBinaryAtomic(
    const std::string& path, const std::vector<unsigned char>& content,
    std::string& error) {
  std::string canonical;
  if (!canonicalize(path, canonical, error)) return false;

  bool exists = false, isDir = false, isFile = false;
  statPath(canonical, exists, isDir, isFile);
  if (isDir) {
    error = "Target is a directory: " + path;
    return false;
  }

  std::string parent = workspace_path::parent(canonical);
  if (parent.empty()) parent = ".";
  if (!isDirectory(parent)) {
    error = "Parent directory not found: " + parent;
    return false;
  }

  static unsigned long counter = 0;
  unsigned long suffix = ++counter;
#ifdef _WIN32
  unsigned long pid = static_cast<unsigned long>(GetCurrentProcessId());
#else
  unsigned long pid = static_cast<unsigned long>(getpid());
#endif
  char tempName[128];
  std::snprintf(tempName, sizeof(tempName), ".msxbas2rom_tmp_%lu_%lu",
                pid, suffix);
  std::string tempPath = workspace_path::join(parent, tempName);

  {
    std::ofstream file(tempPath.c_str(), std::ios::binary | std::ios::trunc);
    if (!file) {
      error = "Cannot create temporary file in: " + parent;
      return false;
    }
    if (!content.empty()) {
      file.write(reinterpret_cast<const char*>(content.data()),
                 static_cast<std::streamsize>(content.size()));
    }
    file.close();
    if (!file) {
      std::remove(tempPath.c_str());
      error = "Cannot write temporary file: " + tempPath;
      return false;
    }
  }

#ifndef _WIN32
  struct stat existingInfo;
  if (exists && stat(canonical.c_str(), &existingInfo) == 0) {
    chmod(tempPath.c_str(), existingInfo.st_mode & 07777);
  }
#endif

#ifdef _WIN32
  if (!MoveFileExA(tempPath.c_str(), canonical.c_str(),
                   MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
    std::remove(tempPath.c_str());
    error = "Cannot replace file: " + path;
    return false;
  }
#else
  if (std::rename(tempPath.c_str(), canonical.c_str()) != 0) {
    std::remove(tempPath.c_str());
    error = "Cannot replace file: " + path;
    return false;
  }
#endif
  error.clear();
  return true;
}

bool FileWorkspaceFileSystem::listDirectory(
    const std::string& path, std::vector<std::string>& names,
    std::string& error) {
  names.clear();
  std::string canonical;
  if (!canonicalize(path, canonical, error)) return false;
  if (!isDirectory(canonical)) {
    error = "Directory not found: " + path;
    return false;
  }
#ifdef _WIN32
  std::string pattern = workspace_path::join(canonical, "*");
  WIN32_FIND_DATAA data;
  HANDLE handle = FindFirstFileA(pattern.c_str(), &data);
  if (handle == INVALID_HANDLE_VALUE) {
    error = "Cannot list directory: " + path;
    return false;
  }
  do {
    std::string name(data.cFileName);
    if (name != "." && name != "..") names.push_back(name);
  } while (FindNextFileA(handle, &data));
  FindClose(handle);
#else
  DIR* directory = opendir(canonical.c_str());
  if (!directory) {
    error = "Cannot list directory: " + path;
    return false;
  }
  struct dirent* entry;
  while ((entry = readdir(directory)) != nullptr) {
    std::string name(entry->d_name);
    if (name != "." && name != "..") names.push_back(name);
  }
  closedir(directory);
#endif
  error.clear();
  return true;
}
