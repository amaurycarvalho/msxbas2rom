#include "workspace_service.h"

#include <cstdlib>

#include "cursor_codec.h"
#include "source_revision.h"
#include "workspace_file_classifier.h"
#include "workspace_text_lines.h"

namespace {

bool parseInteger(const std::string& value, int& number) {
  if (value.empty()) return false;
  char* end = nullptr;
  long parsed = std::strtol(value.c_str(), &end, 10);
  if (!end || *end != '\0') return false;
  number = static_cast<int>(parsed);
  return true;
}

}  // namespace

WorkspaceService::WorkspaceService(
    std::shared_ptr<WorkspaceFileSystem> fileSystem,
    std::shared_ptr<WorkspacePathResolver> pathResolver)
    : fs(fileSystem), resolver(pathResolver) {}

bool WorkspaceService::checkRevision(const std::string& expectedRevision,
                                     const std::string& currentRevision,
                                     WorkspaceError& error) const {
  if (expectedRevision.empty() || expectedRevision == currentRevision) {
    return true;
  }
  error = WorkspaceError(
      "revision_mismatch",
      "Expected revision does not match the current file revision",
      "Read the file again and retry with the current revision.");
  return false;
}

bool WorkspaceService::loadTextFile(const std::string& path,
                                    std::string& canonical,
                                    std::string& relative,
                                    std::string& content,
                                    std::string& revision,
                                    WorkspaceTextDocument& document,
                                    WorkspaceError& error) {
  if (!resolver || !fs) {
    error = WorkspaceError("invalid_workspace",
                           "Workspace services are not configured");
    return false;
  }
  if (!resolver->resolvePath(path, "", canonical, error)) return false;
  if (!fs->exists(canonical)) {
    error = WorkspaceError("file_not_found",
                           "File not found: " + path,
                           "Check the path inside the workspace.");
    return false;
  }
  if (!fs->isRegularFile(canonical)) {
    error = WorkspaceError("not_a_file",
                           "Path is not a regular file: " + path,
                           "Select a workspace text file.");
    return false;
  }

  std::string readError;
  if (!fs->readText(canonical, content, readError)) {
    error = WorkspaceError(
        "read_error",
        readError.empty() ? "Cannot read file: " + path : readError,
        "Check file permissions and encoding.");
    return false;
  }

  WorkspaceFileKind kind =
      WorkspaceFileClassifier::classify(canonical, content, true);
  if (kind == WorkspaceFileKind::Generated) {
    error = WorkspaceError(
        "generated_file",
        "Generated artifact is not editable as text: " + path,
        "Choose a source or resource file instead.");
    return false;
  }
  if (kind == WorkspaceFileKind::Binary) {
    error = WorkspaceError(
        "binary_file",
        "Binary resource is not editable as text: " + path,
        "Use a specialized tool for this resource when available.");
    return false;
  }

  relative = resolver->relativePath(canonical);
  revision = contentRevision(content);
  parseWorkspaceText(content, document);
  error = WorkspaceError();
  return true;
}

bool WorkspaceService::writeTextFile(const std::string& canonical,
                                     const std::string& relative,
                                     const WorkspaceTextDocument& document,
                                     std::string& revision,
                                     WorkspaceError& error) {
  std::string content = serializeWorkspaceText(document);
  std::string writeError;
  if (!fs->writeTextAtomic(canonical, content, writeError)) {
    error = WorkspaceError(
        "write_error",
        writeError.empty() ? "Cannot write file" : writeError,
        "Check file permissions and available space.");
    return false;
  }
  revision = contentRevision(content);
  error = WorkspaceError();
  return true;
}

bool WorkspaceService::getLine(const std::string& path, int line,
                               WorkspaceLineReadResult& result,
                               WorkspaceError& error) {
  std::string canonical, relative, content, revision;
  WorkspaceTextDocument document;
  if (!loadTextFile(path, canonical, relative, content, revision, document,
                    error)) {
    return false;
  }
  int lineCount = static_cast<int>(document.lines.size());
  if (line < 1 || line > lineCount) {
    error = WorkspaceError(
        "line_out_of_range",
        "Line " + std::to_string(line) + " is outside 1.." +
            std::to_string(lineCount),
        "Read the file line count and choose a valid 1-based line.");
    return false;
  }

  result = WorkspaceLineReadResult();
  result.path = relative;
  result.revision = revision;
  result.lineCount = lineCount;
  result.line = line;
  result.startLine = line;
  result.text = document.lines[line - 1];
  error = WorkspaceError();
  return true;
}

bool WorkspaceService::getLines(const std::string& path,
                                const std::string& cursor, int pageSize,
                                WorkspaceLineReadResult& result,
                                WorkspaceError& error) {
  std::string canonical, relative, content, revision;
  WorkspaceTextDocument document;
  if (!loadTextFile(path, canonical, relative, content, revision, document,
                    error)) {
    return false;
  }

  int lineCount = static_cast<int>(document.lines.size());
  int startLine = 1;
  if (!cursor.empty()) {
    std::vector<std::string> fields;
    int parsedLine = 0;
    if (!decodeCursor(cursor, fields) || fields.size() != 4 ||
        fields[0] != "lines" || fields[1] != relative ||
        fields[2] != revision || !parseInteger(fields[3], parsedLine) ||
        parsedLine < 1 || parsedLine > lineCount + 1) {
      error = WorkspaceError(
          "invalid_cursor",
          "Cursor is invalid, expired, or belongs to another revision",
          "Restart pagination without a cursor.");
      return false;
    }
    startLine = parsedLine;
  }

  if (pageSize <= 0) pageSize = 100;
  if (pageSize > 500) pageSize = 500;

  result = WorkspaceLineReadResult();
  result.path = relative;
  result.revision = revision;
  result.lineCount = lineCount;
  result.startLine = startLine;

  if (lineCount == 0 || startLine > lineCount) {
    error = WorkspaceError();
    return true;
  }

  int endLine = startLine + pageSize - 1;
  if (endLine > lineCount) endLine = lineCount;
  for (int line = startLine; line <= endLine; line++) {
    result.lines.push_back(
        WorkspaceLineEntry(line, document.lines[line - 1]));
  }
  if (endLine < lineCount) {
    std::vector<std::string> fields;
    fields.push_back("lines");
    fields.push_back(relative);
    fields.push_back(revision);
    fields.push_back(std::to_string(endLine + 1));
    result.nextCursor = encodeCursor(fields);
  }
  error = WorkspaceError();
  return true;
}

bool WorkspaceService::setLine(const std::string& path, int line,
                               const std::string& text,
                               const std::string& expectedRevision,
                               WorkspaceLineWriteResult& result,
                               WorkspaceError& error) {
  std::string canonical, relative, content, revision;
  WorkspaceTextDocument document;
  if (!loadTextFile(path, canonical, relative, content, revision, document,
                    error)) {
    return false;
  }
  if (!checkRevision(expectedRevision, revision, error)) return false;

  int lineCount = static_cast<int>(document.lines.size());
  if (line < 1 || line > lineCount) {
    error = WorkspaceError(
        "line_out_of_range",
        "Line " + std::to_string(line) + " is outside 1.." +
            std::to_string(lineCount),
        "Choose a valid 1-based line.");
    return false;
  }
  bool terminated = line < lineCount || document.finalNewline;
  if (!workspaceLineFitsModel(text, terminated, document.newline)) {
    error = WorkspaceError(
        "invalid_line",
        "Line text exceeds the compiler 254-byte line model or contains a terminator",
        "Keep line text single-line and within 254 bytes including its terminator.");
    return false;
  }

  document.lines[line - 1] = text;
  std::string newRevision;
  if (!writeTextFile(canonical, relative, document, newRevision, error)) {
    return false;
  }

  result = WorkspaceLineWriteResult();
  result.path = relative;
  result.revision = newRevision;
  result.lineCount = lineCount;
  result.line = line;
  result.text = text;
  error = WorkspaceError();
  return true;
}

bool WorkspaceService::insertLine(const std::string& path, int line,
                                  const std::string& text,
                                  const std::string& expectedRevision,
                                  WorkspaceLineWriteResult& result,
                                  WorkspaceError& error) {
  std::string canonical, relative, content, revision;
  WorkspaceTextDocument document;
  if (!loadTextFile(path, canonical, relative, content, revision, document,
                    error)) {
    return false;
  }
  if (!checkRevision(expectedRevision, revision, error)) return false;

  int lineCount = static_cast<int>(document.lines.size());
  if (line < 1 || line > lineCount + 1) {
    error = WorkspaceError(
        "line_out_of_range",
        "Line " + std::to_string(line) + " is outside 1.." +
            std::to_string(lineCount + 1),
        "Insert before a valid line or at lineCount + 1 to append.");
    return false;
  }
  bool terminated = line <= lineCount ? true : document.finalNewline;
  if (!workspaceLineFitsModel(text, terminated, document.newline)) {
    error = WorkspaceError(
        "invalid_line",
        "Line text exceeds the compiler 254-byte line model or contains a terminator",
        "Keep line text single-line and within 254 bytes including its terminator.");
    return false;
  }

  document.lines.insert(document.lines.begin() + (line - 1), text);
  std::string newRevision;
  if (!writeTextFile(canonical, relative, document, newRevision, error)) {
    return false;
  }

  result = WorkspaceLineWriteResult();
  result.path = relative;
  result.revision = newRevision;
  result.lineCount = static_cast<int>(document.lines.size());
  result.line = line;
  result.text = text;
  error = WorkspaceError();
  return true;
}

bool WorkspaceService::deleteLine(const std::string& path, int line,
                                  const std::string& expectedRevision,
                                  WorkspaceLineWriteResult& result,
                                  WorkspaceError& error) {
  std::string canonical, relative, content, revision;
  WorkspaceTextDocument document;
  if (!loadTextFile(path, canonical, relative, content, revision, document,
                    error)) {
    return false;
  }
  if (!checkRevision(expectedRevision, revision, error)) return false;

  int lineCount = static_cast<int>(document.lines.size());
  if (line < 1 || line > lineCount) {
    error = WorkspaceError(
        "line_out_of_range",
        "Line " + std::to_string(line) + " is outside 1.." +
            std::to_string(lineCount),
        "Choose a valid 1-based line.");
    return false;
  }

  std::string removed = document.lines[line - 1];
  document.lines.erase(document.lines.begin() + (line - 1));
  std::string newRevision;
  if (!writeTextFile(canonical, relative, document, newRevision, error)) {
    return false;
  }

  result = WorkspaceLineWriteResult();
  result.path = relative;
  result.revision = newRevision;
  result.lineCount = static_cast<int>(document.lines.size());
  result.line = line;
  result.text = removed;
  error = WorkspaceError();
  return true;
}
