#include "workspace_text_lines.h"

void parseWorkspaceText(const std::string& content,
                        WorkspaceTextDocument& document) {
  document.lines.clear();
  document.newline = "\n";
  document.finalNewline = !content.empty() && content[content.size() - 1] == '\n';

  std::size_t firstNewline = content.find('\n');
  if (firstNewline != std::string::npos && firstNewline > 0 &&
      content[firstNewline - 1] == '\r') {
    document.newline = "\r\n";
  }

  std::size_t offset = 0;
  while (offset < content.size()) {
    std::size_t newlinePos = content.find('\n', offset);
    if (newlinePos == std::string::npos) {
      document.lines.push_back(content.substr(offset));
      break;
    }
    std::string line = content.substr(offset, newlinePos - offset);
    if (!line.empty() && line[line.size() - 1] == '\r') {
      line.erase(line.size() - 1);
    }
    document.lines.push_back(line);
    offset = newlinePos + 1;
  }
}

std::string serializeWorkspaceText(const WorkspaceTextDocument& document) {
  if (document.lines.empty()) return "";
  std::string content;
  for (std::size_t i = 0; i < document.lines.size(); i++) {
    if (i) content += document.newline;
    content += document.lines[i];
  }
  if (document.finalNewline) content += document.newline;
  return content;
}

bool validateWorkspaceLineText(const std::string& text) {
  for (std::size_t i = 0; i < text.size(); i++) {
    unsigned char c = static_cast<unsigned char>(text[i]);
    if (c == '\n' || c == '\r' || c == 0) return false;
  }
  return true;
}

bool workspaceLineFitsModel(const std::string& line, bool terminated,
                            const std::string& newline) {
  if (!validateWorkspaceLineText(line)) return false;
  std::size_t total = line.size();
  if (terminated) total += newline.size();
  return total <= 254;
}
