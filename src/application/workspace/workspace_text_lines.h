#ifndef WORKSPACE_TEXT_LINES_H_INCLUDED
#define WORKSPACE_TEXT_LINES_H_INCLUDED

#include <string>
#include <vector>

struct WorkspaceTextDocument {
  std::vector<std::string> lines;
  std::string newline;
  bool finalNewline;

  WorkspaceTextDocument() : newline("\n"), finalNewline(false) {}
};

void parseWorkspaceText(const std::string& content,
                        WorkspaceTextDocument& document);
std::string serializeWorkspaceText(const WorkspaceTextDocument& document);
bool validateWorkspaceLineText(const std::string& text);
bool workspaceLineFitsModel(const std::string& line, bool terminated,
                            const std::string& newline);

#endif  // WORKSPACE_TEXT_LINES_H_INCLUDED
