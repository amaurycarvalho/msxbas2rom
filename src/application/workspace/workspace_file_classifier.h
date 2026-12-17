#ifndef WORKSPACE_FILE_CLASSIFIER_H_INCLUDED
#define WORKSPACE_FILE_CLASSIFIER_H_INCLUDED

#include <string>

enum class WorkspaceFileKind { Text, Binary, Generated };

class WorkspaceFileClassifier {
 public:
  static WorkspaceFileKind classify(const std::string& path,
                                    const std::string& content,
                                    bool hasContent);
  static WorkspaceFileKind classifyPath(const std::string& path);
  static bool isGeneratedExtension(const std::string& extensionLower);
  static bool isBinaryExtension(const std::string& extensionLower);
};

#endif  // WORKSPACE_FILE_CLASSIFIER_H_INCLUDED
