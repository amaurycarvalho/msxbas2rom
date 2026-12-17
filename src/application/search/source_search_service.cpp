#include "source_search_service.h"

#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>

#include "cursor_codec.h"
#include "safe_regex.h"
#include "source_revision.h"
#include "workspace_file_classifier.h"
#include "workspace_path_policy.h"
#include "workspace_text_lines.h"

namespace {

bool parsePositiveInteger(const std::string& value, int& number) {
  if (value.empty()) return false;
  char* end = nullptr;
  long parsed = std::strtol(value.c_str(), &end, 10);
  if (!end || *end != '\0' || parsed < 1) return false;
  number = static_cast<int>(parsed);
  return true;
}

}  // namespace

SourceSearchService::SourceSearchService(
    std::shared_ptr<WorkspaceFileSystem> fileSystem,
    std::shared_ptr<WorkspacePathResolver> pathResolver)
    : fs(fileSystem),
      resolver(pathResolver),
      maxScannedLines(200000),
      maxScannedBytes(8LL * 1024LL * 1024LL) {}

void SourceSearchService::setScanLimits(int maxLines, long long maxBytes) {
  maxScannedLines = maxLines;
  maxScannedBytes = maxBytes;
}

bool SourceSearchService::collectFiles(const std::string& canonicalPath,
                                       std::vector<std::string>& files,
                                       WorkspaceError& error) const {
  if (fs->isRegularFile(canonicalPath)) {
    files.push_back(canonicalPath);
    return true;
  }
  if (!fs->isDirectory(canonicalPath)) {
    error = WorkspaceError("file_not_found",
                           "Search path not found: " + canonicalPath,
                           "Select a file or directory inside the workspace.");
    return false;
  }

  std::set<std::string> visitedDirectories;
  std::vector<std::string> pending;
  pending.push_back(canonicalPath);
  while (!pending.empty()) {
    std::string directory = pending.back();
    pending.pop_back();
    if (visitedDirectories.count(directory) > 0) continue;
    visitedDirectories.insert(directory);

    std::vector<std::string> names;
    std::string listError;
    if (!fs->listDirectory(directory, names, listError)) {
      error = WorkspaceError("read_error",
                             listError.empty()
                                 ? "Cannot list directory: " + directory
                                 : listError);
      return false;
    }
    std::sort(names.begin(), names.end());
    for (std::size_t i = 0; i < names.size(); i++) {
      std::string child = workspace_path::join(directory, names[i]);
      std::string childCanonical;
      std::string canonicalizeError;
      if (!fs->canonicalize(child, childCanonical, canonicalizeError)) {
        continue;
      }
      childCanonical = workspace_path::lexicallyNormalize(childCanonical);
      if (!resolver->isInside(childCanonical)) continue;
      if (fs->isDirectory(childCanonical)) {
        pending.push_back(childCanonical);
      } else if (fs->isRegularFile(childCanonical)) {
        files.push_back(childCanonical);
      }
    }
  }

  std::sort(files.begin(), files.end());
  std::sort(files.begin(), files.end(),
            [this](const std::string& left, const std::string& right) {
              return resolver->relativePath(left) <
                     resolver->relativePath(right);
            });
  error = WorkspaceError();
  return true;
}

bool SourceSearchService::search(
    const std::string& path, const std::string& pattern, bool ignoreCase,
    const std::string& cursor, int pageSize,
    const std::shared_ptr<CancellationToken>& cancellation,
    SourceSearchResult& result, WorkspaceError& error) {
  result = SourceSearchResult();
  if (!fs || !resolver) {
    error = WorkspaceError("invalid_workspace",
                           "Search services are not configured");
    return false;
  }

  std::regex compiled;
  std::string regexCode;
  std::string regexMessage;
  if (!SafeRegex::compile(pattern, ignoreCase, compiled, regexCode,
                          regexMessage)) {
    error = WorkspaceError(
        regexCode, regexMessage,
        "Use a restricted ECMAScript pattern without unsafe or complex constructs.");
    return false;
  }

  if (pageSize <= 0) pageSize = 100;
  if (pageSize > 500) pageSize = 500;

  std::string canonicalPath;
  if (!resolver->resolvePath(path, "", canonicalPath, error)) return false;
  if (!fs->exists(canonicalPath)) {
    error = WorkspaceError("file_not_found",
                           "Search path not found: " + path,
                           "Check the workspace-relative path.");
    return false;
  }

  if (!fs->isDirectory(canonicalPath)) {
    if (!fs->isRegularFile(canonicalPath)) {
      error = WorkspaceError("not_a_file",
                             "Path is not a regular file: " + path,
                             "Select a workspace text file or directory.");
      return false;
    }
    std::string fileContent;
    std::string readError;
    if (!fs->readText(canonicalPath, fileContent, readError)) {
      error = WorkspaceError(
          "read_error",
          readError.empty() ? "Cannot read file: " + path : readError,
          "Check file permissions and encoding.");
      return false;
    }
    WorkspaceFileKind kind =
        WorkspaceFileClassifier::classify(canonicalPath, fileContent, true);
    if (kind == WorkspaceFileKind::Generated) {
      error = WorkspaceError(
          "generated_file",
          "Generated artifact is not editable as text: " + path,
          "Choose a source or resource file instead.");
      return false;
    }
    if (kind == WorkspaceFileKind::Binary) {
      error = WorkspaceError(
          "binary_file", "Binary resource is not editable as text: " + path,
          "Use a specialized tool for this resource when available.");
      return false;
    }
  }

  std::string startRelative;
  int startLine = 1;
  int startColumn = 1;
  bool hasCursor = !cursor.empty();
  if (hasCursor) {
    std::vector<std::string> fields;
    int parsedLine = 0;
    int parsedColumn = 0;
    if (!decodeCursor(cursor, fields) || fields.size() != 7 ||
        fields[0] != "search" || fields[1] != canonicalPath ||
        fields[2] != pattern ||
        fields[3] != (ignoreCase ? "1" : "0") ||
        !parsePositiveInteger(fields[5], parsedLine) ||
        !parsePositiveInteger(fields[6], parsedColumn)) {
      error = WorkspaceError(
          "invalid_cursor",
          "Search cursor is invalid, expired, or belongs to another query",
          "Restart the search without a cursor.");
      return false;
    }
    startRelative = fields[4];
    startLine = parsedLine;
    startColumn = parsedColumn;
  }

  std::vector<std::string> files;
  if (!collectFiles(canonicalPath, files, error)) return false;

  long long scannedBytes = 0;
  int scannedLines = 0;
  int scannedFiles = 0;

  for (std::size_t fileIndex = 0; fileIndex < files.size(); fileIndex++) {
    if (cancellation && cancellation->isCancelled()) {
      error = WorkspaceError("cancelled", "Search cancelled");
      return false;
    }

    const std::string& fileCanonical = files[fileIndex];
    std::string relative = resolver->relativePath(fileCanonical);
    if (hasCursor && relative < startRelative) continue;
    bool startingAtThisFile = hasCursor && relative == startRelative;

    std::string content;
    std::string readError;
    if (!fs->readText(fileCanonical, content, readError)) {
      continue;
    }
    WorkspaceFileKind kind =
        WorkspaceFileClassifier::classify(fileCanonical, content, true);
    if (kind != WorkspaceFileKind::Text) continue;

    scannedFiles++;
    WorkspaceTextDocument document;
    parseWorkspaceText(content, document);
    for (std::size_t lineIndex = 0; lineIndex < document.lines.size();
         lineIndex++) {
      if (cancellation && cancellation->isCancelled()) {
        error = WorkspaceError("cancelled", "Search cancelled");
        return false;
      }

      int lineNumber = static_cast<int>(lineIndex + 1);
      if (startingAtThisFile && lineNumber < startLine) continue;

      const std::string& line = document.lines[lineIndex];
      scannedLines++;
      scannedBytes += static_cast<long long>(line.size()) + 1;
      if (scannedLines > maxScannedLines || scannedBytes > maxScannedBytes) {
        error = WorkspaceError(
            "search_limit_exceeded",
            "Search exceeded the configured scanned line or byte limit",
            "Narrow the search path or pattern and try again.");
        return false;
      }

      std::size_t searchOffset = 0;
      if (startingAtThisFile && lineNumber == startLine) {
        if (static_cast<std::size_t>(startColumn - 1) > line.size()) {
          error = WorkspaceError(
              "invalid_cursor",
              "Search cursor column is outside the source line",
              "Restart the search without a cursor.");
          return false;
        }
        searchOffset = static_cast<std::size_t>(startColumn - 1);
      }

      std::string::const_iterator searchStart = line.begin() + searchOffset;
      while (searchStart <= line.end()) {
        std::smatch match;
        if (!std::regex_search(searchStart, line.end(), match, compiled)) {
          break;
        }
        std::size_t matchPosition =
            static_cast<std::size_t>(match[0].first - line.begin());
        int column = static_cast<int>(matchPosition) + 1;
        int length = static_cast<int>(match.length(0));

        if (static_cast<int>(result.matches.size()) >= pageSize) {
          std::vector<std::string> fields;
          fields.push_back("search");
          fields.push_back(canonicalPath);
          fields.push_back(pattern);
          fields.push_back(ignoreCase ? "1" : "0");
          fields.push_back(relative);
          fields.push_back(std::to_string(lineNumber));
          fields.push_back(std::to_string(column));
          result.nextCursor = encodeCursor(fields);
          result.scannedFiles = scannedFiles;
          result.scannedLines = scannedLines;
          result.scannedBytes = scannedBytes;
          error = WorkspaceError();
          return true;
        }

        SourceSearchMatch item;
        item.path = relative;
        item.line = lineNumber;
        item.column = column;
        item.length = length;
        item.text = line;
        item.match = match[0].str();
        result.matches.push_back(item);

        if (length == 0) {
          if (matchPosition >= line.size()) break;
          searchStart = line.begin() + matchPosition + 1;
        } else {
          searchStart = line.begin() + matchPosition + length;
        }
      }
    }
  }

  result.scannedFiles = scannedFiles;
  result.scannedLines = scannedLines;
  result.scannedBytes = scannedBytes;
  error = WorkspaceError();
  return true;
}
