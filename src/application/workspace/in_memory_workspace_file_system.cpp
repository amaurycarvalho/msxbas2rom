#include "in_memory_workspace_file_system.h"

#include <algorithm>

#include "workspace_path_policy.h"

InMemoryWorkspaceFileSystem::InMemoryWorkspaceFileSystem()
    : workingDirectory("/"), canonicalizeDepth(0) {
  directories.insert("/");
}

void InMemoryWorkspaceFileSystem::setWorkingDirectory(
    const std::string& directory) {
  workingDirectory = workspace_path::lexicallyNormalize(directory);
  if (workingDirectory.empty()) workingDirectory = "/";
  directories.insert(workingDirectory);
}

void InMemoryWorkspaceFileSystem::addDirectory(const std::string& path) {
  std::string absolute = path;
  if (!workspace_path::isAbsolute(absolute)) {
    absolute = workspace_path::join(workingDirectory, absolute);
  }
  absolute = workspace_path::lexicallyNormalize(absolute);
  while (!absolute.empty()) {
    directories.insert(absolute);
    std::string parent = workspace_path::parent(absolute);
    if (parent.empty() || parent == absolute) break;
    absolute = parent;
  }
}

void InMemoryWorkspaceFileSystem::addTextFile(const std::string& path,
                                              const std::string& content) {
  std::string absolute = path;
  if (!workspace_path::isAbsolute(absolute)) {
    absolute = workspace_path::join(workingDirectory, absolute);
  }
  absolute = workspace_path::lexicallyNormalize(absolute);
  std::string parent = workspace_path::parent(absolute);
  if (!parent.empty()) addDirectory(parent);
  files[absolute] = content;
}

void InMemoryWorkspaceFileSystem::addBinaryFile(
    const std::string& path, const std::vector<unsigned char>& content) {
  std::string bytes(content.begin(), content.end());
  addTextFile(path, bytes);
}

void InMemoryWorkspaceFileSystem::addSymlink(const std::string& link,
                                             const std::string& target) {
  std::string linkPath = link;
  if (!workspace_path::isAbsolute(linkPath)) {
    linkPath = workspace_path::join(workingDirectory, linkPath);
  }
  linkPath = workspace_path::lexicallyNormalize(linkPath);
  symlinks[linkPath] = target;
}

bool InMemoryWorkspaceFileSystem::canonicalize(const std::string& path,
                                               std::string& canonical,
                                               std::string& error) {
  if (path.empty()) {
    error = "Path is empty";
    return false;
  }
  std::string absolute = workspace_path::normalizeSeparators(path);
  if (!workspace_path::isAbsolute(absolute)) {
    absolute = workspace_path::join(workingDirectory, absolute);
  }
  absolute = workspace_path::lexicallyNormalize(absolute);

  for (int depth = 0; depth < 16; depth++) {
    bool changed = false;
    std::string prefix;
    std::size_t start = absolute[0] == '/' ? 1 : 0;
    std::size_t pos = start;
    while (pos <= absolute.size()) {
      bool atEnd = pos == absolute.size();
      if (atEnd || absolute[pos] == '/') {
        std::string candidate = absolute.substr(0, pos);
        if (candidate.empty()) candidate = "/";
        std::map<std::string, std::string>::const_iterator it =
            symlinks.find(candidate);
        if (it != symlinks.end()) {
          std::string target = workspace_path::normalizeSeparators(it->second);
          if (!workspace_path::isAbsolute(target)) {
            target = workspace_path::join(workspace_path::parent(candidate),
                                          target);
          }
          std::string remainder = atEnd ? "" : absolute.substr(pos);
          absolute = workspace_path::lexicallyNormalize(target + remainder);
          changed = true;
          break;
        }
      }
      if (!atEnd) pos++;
      if (atEnd) break;
    }
    if (!changed) {
      canonical = absolute;
      error.clear();
      return true;
    }
  }

  error = "Too many symbolic links";
  return false;
}

bool InMemoryWorkspaceFileSystem::exists(const std::string& path) {
  std::string canonical, error;
  if (!canonicalize(path, canonical, error)) return false;
  return files.count(canonical) > 0 || directories.count(canonical) > 0;
}

bool InMemoryWorkspaceFileSystem::isRegularFile(const std::string& path) {
  std::string canonical, error;
  if (!canonicalize(path, canonical, error)) return false;
  return files.count(canonical) > 0;
}

bool InMemoryWorkspaceFileSystem::isDirectory(const std::string& path) {
  std::string canonical, error;
  if (!canonicalize(path, canonical, error)) return false;
  return directories.count(canonical) > 0;
}

bool InMemoryWorkspaceFileSystem::readText(const std::string& path,
                                           std::string& content,
                                           std::string& error) {
  std::string canonical;
  if (!canonicalize(path, canonical, error)) return false;
  std::map<std::string, std::string>::const_iterator it = files.find(canonical);
  if (it == files.end()) {
    error = "File not found: " + path;
    return false;
  }
  content = it->second;
  error.clear();
  return true;
}

bool InMemoryWorkspaceFileSystem::readBinary(
    const std::string& path, std::vector<unsigned char>& content,
    std::string& error) {
  std::string bytes;
  if (!readText(path, bytes, error)) return false;
  content.assign(bytes.begin(), bytes.end());
  error.clear();
  return true;
}

bool InMemoryWorkspaceFileSystem::writeTextAtomic(const std::string& path,
                                                  const std::string& content,
                                                  std::string& error) {
  std::string canonical;
  if (!canonicalize(path, canonical, error)) return false;
  std::string parent = workspace_path::parent(canonical);
  if (!parent.empty() && directories.count(parent) == 0) {
    error = "Parent directory not found: " + parent;
    return false;
  }
  files[canonical] = content;
  error.clear();
  return true;
}

bool InMemoryWorkspaceFileSystem::writeBinaryAtomic(
    const std::string& path, const std::vector<unsigned char>& content,
    std::string& error) {
  std::string bytes(content.begin(), content.end());
  return writeTextAtomic(path, bytes, error);
}

bool InMemoryWorkspaceFileSystem::listDirectory(
    const std::string& path, std::vector<std::string>& names,
    std::string& error) {
  names.clear();
  std::string canonical;
  if (!canonicalize(path, canonical, error)) return false;
  if (directories.count(canonical) == 0) {
    error = "Directory not found: " + path;
    return false;
  }

  std::set<std::string> unique;
  for (std::map<std::string, std::string>::const_iterator it = files.begin();
       it != files.end(); ++it) {
    if (workspace_path::parent(it->first) == canonical) {
      unique.insert(workspace_path::filename(it->first));
    }
  }
  for (std::set<std::string>::const_iterator it = directories.begin();
       it != directories.end(); ++it) {
    if (*it != canonical && workspace_path::parent(*it) == canonical) {
      unique.insert(workspace_path::filename(*it));
    }
  }
  for (std::map<std::string, std::string>::const_iterator it =
           symlinks.begin();
       it != symlinks.end(); ++it) {
    if (workspace_path::parent(it->first) == canonical) {
      unique.insert(workspace_path::filename(it->first));
    }
  }
  names.assign(unique.begin(), unique.end());
  error.clear();
  return true;
}
