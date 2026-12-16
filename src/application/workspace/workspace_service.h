#ifndef WORKSPACE_SERVICE_H_INCLUDED
#define WORKSPACE_SERVICE_H_INCLUDED

#include <memory>
#include <string>
#include <vector>

#include "workspace_error.h"
#include "workspace_file_system.h"
#include "workspace_path_resolver.h"
#include "workspace_text_lines.h"

struct WorkspaceLineEntry {
  int line;
  std::string text;

  WorkspaceLineEntry() : line(0) {}
  WorkspaceLineEntry(int number, const std::string& value)
      : line(number), text(value) {}
};

struct WorkspaceLineReadResult {
  std::string path;
  std::string revision;
  int lineCount;
  int line;
  int startLine;
  std::string text;
  std::vector<WorkspaceLineEntry> lines;
  std::string nextCursor;

  WorkspaceLineReadResult()
      : lineCount(0), line(0), startLine(0) {}
};

struct WorkspaceLineWriteResult {
  std::string path;
  std::string revision;
  int lineCount;
  int line;
  std::string text;

  WorkspaceLineWriteResult() : lineCount(0), line(0) {}
};

class WorkspaceService {
 private:
  std::shared_ptr<WorkspaceFileSystem> fs;
  std::shared_ptr<WorkspacePathResolver> resolver;

  bool loadTextFile(const std::string& path, std::string& canonical,
                    std::string& relative, std::string& content,
                    std::string& revision, WorkspaceTextDocument& document,
                    WorkspaceError& error);
  bool writeTextFile(const std::string& canonical, const std::string& relative,
                     const WorkspaceTextDocument& document,
                     std::string& revision, WorkspaceError& error);
  bool checkRevision(const std::string& expectedRevision,
                     const std::string& currentRevision,
                     WorkspaceError& error) const;

 public:
  WorkspaceService(std::shared_ptr<WorkspaceFileSystem> fileSystem,
                   std::shared_ptr<WorkspacePathResolver> pathResolver);

  bool getLine(const std::string& path, int line,
               WorkspaceLineReadResult& result, WorkspaceError& error);
  bool getLines(const std::string& path, const std::string& cursor,
                int pageSize, WorkspaceLineReadResult& result,
                WorkspaceError& error);
  bool setLine(const std::string& path, int line, const std::string& text,
               const std::string& expectedRevision,
               WorkspaceLineWriteResult& result, WorkspaceError& error);
  bool insertLine(const std::string& path, int line, const std::string& text,
                  const std::string& expectedRevision,
                  WorkspaceLineWriteResult& result, WorkspaceError& error);
  bool deleteLine(const std::string& path, int line,
                  const std::string& expectedRevision,
                  WorkspaceLineWriteResult& result, WorkspaceError& error);
};

#endif  // WORKSPACE_SERVICE_H_INCLUDED
