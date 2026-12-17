#include "workspace_path_policy.h"

#include <ctype.h>

#include <vector>

namespace workspace_path {

namespace {

std::string drivePrefix(const std::string& path) {
  if (path.size() >= 2 && isalpha(static_cast<unsigned char>(path[0])) &&
      path[1] == ':') {
    return path.substr(0, 2);
  }
  return "";
}

std::vector<std::string> split(const std::string& path) {
  std::vector<std::string> parts;
  std::string current;
  for (std::size_t i = 0; i < path.size(); i++) {
    if (path[i] == '/') {
      if (!current.empty()) {
        parts.push_back(current);
        current.clear();
      }
    } else {
      current.push_back(path[i]);
    }
  }
  if (!current.empty()) parts.push_back(current);
  return parts;
}

}  // namespace

std::string normalizeSeparators(const std::string& path) {
  std::string result = path;
  for (std::size_t i = 0; i < result.size(); i++) {
    if (result[i] == '\\') result[i] = '/';
  }
  return result;
}

bool hasControlCharacters(const std::string& path) {
  for (std::size_t i = 0; i < path.size(); i++) {
    unsigned char c = static_cast<unsigned char>(path[i]);
    if (c < 0x20 || c == 0x7F) return true;
  }
  return false;
}

bool isAbsolute(const std::string& rawPath) {
  std::string path = normalizeSeparators(rawPath);
  if (path.empty()) return false;
  if (path[0] == '/') return true;
  return path.size() >= 3 && drivePrefix(path).size() == 2 &&
         path[2] == '/';
}

std::string lexicallyNormalize(const std::string& rawPath) {
  std::string path = normalizeSeparators(rawPath);
  if (path.empty()) return "";

  std::string prefix = drivePrefix(path);
  bool absolute = false;
  if (path.compare(0, 1, "/") == 0) {
    absolute = true;
    path = path.substr(1);
  } else if (prefix.size() == 2) {
    absolute = true;
    path = path.substr(2);
    if (!path.empty() && path[0] == '/') path = path.substr(1);
  }

  std::vector<std::string> parts = split(path);
  std::vector<std::string> normalized;
  for (std::size_t i = 0; i < parts.size(); i++) {
    if (parts[i] == "." || parts[i].empty()) continue;
    if (parts[i] == "..") {
      if (!normalized.empty()) normalized.pop_back();
      continue;
    }
    normalized.push_back(parts[i]);
  }

  std::string result;
  if (prefix.size() == 2) result += prefix;
  if (absolute && !(prefix.size() == 2)) result += "/";
  if (absolute && prefix.size() == 2) result += "/";
  for (std::size_t i = 0; i < normalized.size(); i++) {
    if (i) result += "/";
    result += normalized[i];
  }
  if (result.empty() && absolute) result = "/";
  if (result.size() > 1 && result.back() == '/') result.pop_back();
  return result;
}

std::string parent(const std::string& rawPath) {
  std::string path = normalizeSeparators(rawPath);
  while (path.size() > 1 && path.back() == '/') path.pop_back();
  std::size_t pos = path.find_last_of('/');
  if (pos == std::string::npos) return "";
  if (pos == 0) return "/";
  std::string result = path.substr(0, pos);
  if (result.size() == 2 && drivePrefix(result).size() == 2) {
    return result + "/";
  }
  return result;
}

std::string filename(const std::string& rawPath) {
  std::string path = normalizeSeparators(rawPath);
  while (path.size() > 1 && path.back() == '/') path.pop_back();
  std::size_t pos = path.find_last_of('/');
  if (pos == std::string::npos) return path;
  return path.substr(pos + 1);
}

std::string join(const std::string& base, const std::string& relative) {
  std::string b = normalizeSeparators(base);
  std::string r = normalizeSeparators(relative);
  if (b.empty()) return r;
  if (r.empty()) return b;
  if (isAbsolute(r)) return r;
  if (b[b.size() - 1] == '/') return b + r;
  return b + "/" + r;
}

bool isWithin(const std::string& rawRoot, const std::string& rawCandidate) {
  std::string root = lexicallyNormalize(rawRoot);
  std::string candidate = lexicallyNormalize(rawCandidate);
  if (root.empty() || candidate.empty()) return false;
  if (root == candidate) return true;
  if (root == "/") return candidate[0] == '/';
  if (root.back() == '/') {
    return candidate.compare(0, root.size(), root) == 0;
  }
  if (candidate.size() <= root.size()) return false;
  if (candidate.compare(0, root.size(), root) != 0) return false;
  return candidate[root.size()] == '/';
}

std::string relativeTo(const std::string& rawRoot,
                       const std::string& rawCandidate) {
  std::string root = lexicallyNormalize(rawRoot);
  std::string candidate = lexicallyNormalize(rawCandidate);
  if (!isWithin(root, candidate)) return "";
  if (root == candidate) return "";
  if (root == "/") return candidate.substr(1);
  return candidate.substr(root.size() + 1);
}

}  // namespace workspace_path
