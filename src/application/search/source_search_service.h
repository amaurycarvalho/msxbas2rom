#ifndef SOURCE_SEARCH_SERVICE_H_INCLUDED
#define SOURCE_SEARCH_SERVICE_H_INCLUDED

#include <memory>
#include <string>
#include <vector>

#include "cancellation_token.h"
#include "workspace_error.h"
#include "workspace_file_system.h"
#include "workspace_path_resolver.h"

struct SourceSearchMatch {
  std::string path;
  int line;
  int column;
  int length;
  std::string text;
  std::string match;

  SourceSearchMatch() : line(0), column(0), length(0) {}
};

struct SourceSearchResult {
  std::vector<SourceSearchMatch> matches;
  std::string nextCursor;
  int scannedFiles;
  int scannedLines;
  long long scannedBytes;

  SourceSearchResult() : scannedFiles(0), scannedLines(0), scannedBytes(0) {}
};

class SourceSearchService {
 private:
  std::shared_ptr<WorkspaceFileSystem> fs;
  std::shared_ptr<WorkspacePathResolver> resolver;
  int maxScannedLines;
  long long maxScannedBytes;

  bool collectFiles(const std::string& canonicalPath,
                    std::vector<std::string>& files,
                    WorkspaceError& error) const;

 public:
  SourceSearchService(std::shared_ptr<WorkspaceFileSystem> fileSystem,
                      std::shared_ptr<WorkspacePathResolver> pathResolver);

  void setScanLimits(int maxLines, long long maxBytes);

  bool search(const std::string& path, const std::string& pattern,
              bool ignoreCase, const std::string& cursor, int pageSize,
              const std::shared_ptr<CancellationToken>& cancellation,
              SourceSearchResult& result, WorkspaceError& error);
};

#endif  // SOURCE_SEARCH_SERVICE_H_INCLUDED
