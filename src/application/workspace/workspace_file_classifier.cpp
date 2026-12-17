#include "workspace_file_classifier.h"

#include <ctype.h>

#include "workspace_path_policy.h"

namespace {

std::string lowerExtension(const std::string& path) {
  std::string name = workspace_path::filename(path);
  std::size_t pos = name.find_last_of('.');
  if (pos == std::string::npos) return "";
  std::string ext = name.substr(pos);
  std::string lower;
  for (std::size_t i = 0; i < ext.size(); i++) {
    lower.push_back(static_cast<char>(tolower(static_cast<unsigned char>(ext[i]))));
  }
  return lower;
}

bool looksBinary(const std::string& content) {
  int controlCount = 0;
  for (std::size_t i = 0; i < content.size(); i++) {
    unsigned char c = static_cast<unsigned char>(content[i]);
    if (c == 0) return true;
    if (c == '\t' || c == '\n' || c == '\r') continue;
    if (c < 0x20 || c == 0x7F) {
      controlCount++;
      if (controlCount > 2) return true;
    }
  }
  return false;
}

}  // namespace

bool WorkspaceFileClassifier::isGeneratedExtension(
    const std::string& extensionLower) {
  return extensionLower == ".rom" || extensionLower == ".noi" ||
         extensionLower == ".omds" || extensionLower == ".cdb" ||
         extensionLower == ".symbol" || extensionLower == ".elf";
}

bool WorkspaceFileClassifier::isBinaryExtension(
    const std::string& extensionLower) {
  return extensionLower == ".akm" || extensionLower == ".akx" ||
         extensionLower == ".mtf" || extensionLower == ".bin" ||
         extensionLower == ".dat" ||          extensionLower == ".pt3" ||
         extensionLower == ".sc2" || extensionLower == ".sc4" ||
         extensionLower == ".sc4pal" || extensionLower == ".sc4tiles" ||
         extensionLower == ".sc4super" || extensionLower == ".sc4map" ||
         extensionLower == ".sc5" || extensionLower == ".sc6" ||
         extensionLower == ".sc7" || extensionLower == ".sc8";
}

WorkspaceFileKind WorkspaceFileClassifier::classify(const std::string& path,
                                                    const std::string& content,
                                                    bool hasContent) {
  std::string ext = lowerExtension(path);
  if (isGeneratedExtension(ext)) return WorkspaceFileKind::Generated;
  if (isBinaryExtension(ext)) return WorkspaceFileKind::Binary;
  if (hasContent && looksBinary(content)) return WorkspaceFileKind::Binary;
  return WorkspaceFileKind::Text;
}

WorkspaceFileKind WorkspaceFileClassifier::classifyPath(
    const std::string& path) {
  return classify(path, "", false);
}
