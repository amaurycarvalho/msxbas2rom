#ifndef SNAPSHOT_STALENESS_CHECKER_H_INCLUDED
#define SNAPSHOT_STALENESS_CHECKER_H_INCLUDED

#include <memory>
#include <string>

#include "compilation_snapshot.h"
#include "workspace_file_system.h"
#include "workspace_path_resolver.h"

class SnapshotStalenessChecker {
 private:
  std::shared_ptr<WorkspaceFileSystem> fs;
  std::shared_ptr<WorkspacePathResolver> resolver;

 public:
  SnapshotStalenessChecker(std::shared_ptr<WorkspaceFileSystem> fileSystem,
                           std::shared_ptr<WorkspacePathResolver> pathResolver);

  bool isStale(const CompilationSnapshot& snapshot,
               std::string& changedPath) const;
};

#endif  // SNAPSHOT_STALENESS_CHECKER_H_INCLUDED
