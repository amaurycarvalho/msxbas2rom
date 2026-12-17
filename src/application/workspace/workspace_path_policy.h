#ifndef WORKSPACE_PATH_POLICY_H_INCLUDED
#define WORKSPACE_PATH_POLICY_H_INCLUDED

#include <string>

namespace workspace_path {

std::string normalizeSeparators(const std::string& path);
bool hasControlCharacters(const std::string& path);
bool isAbsolute(const std::string& path);
std::string lexicallyNormalize(const std::string& path);
std::string parent(const std::string& path);
std::string filename(const std::string& path);
std::string join(const std::string& base, const std::string& relative);
bool isWithin(const std::string& root, const std::string& candidate);
std::string relativeTo(const std::string& root, const std::string& candidate);

}  // namespace workspace_path

#endif  // WORKSPACE_PATH_POLICY_H_INCLUDED
