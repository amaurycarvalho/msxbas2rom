#include "snapshot_staleness_checker.h"

#include <map>
#include <vector>

#include "source_revision.h"

SnapshotStalenessChecker::SnapshotStalenessChecker(
    std::shared_ptr<WorkspaceFileSystem> fileSystem,
    std::shared_ptr<WorkspacePathResolver> pathResolver)
    : fs(fileSystem), resolver(pathResolver) {}

bool SnapshotStalenessChecker::isStale(const CompilationSnapshot& snapshot,
                                       std::string& changedPath) const {
  changedPath.clear();
  if (!fs || !resolver) return false;

  const std::map<std::string, std::string>& dependencies =
      snapshot.result.dependencyRevisions;
  for (std::map<std::string, std::string>::const_iterator it =
           dependencies.begin();
       it != dependencies.end(); ++it) {
    std::string canonical;
    WorkspaceError error;
    if (!resolver->resolvePath(it->first, snapshot.primaryInput, canonical,
                               error)) {
      changedPath = it->first;
      return true;
    }
    if (!fs->exists(canonical) || !fs->isRegularFile(canonical)) {
      changedPath = it->first;
      return true;
    }
    std::vector<unsigned char> content;
    std::string readError;
    if (!fs->readBinary(canonical, content, readError)) {
      changedPath = it->first;
      return true;
    }
    if (contentRevision(content) != it->second) {
      changedPath = resolver->relativePath(canonical);
      if (changedPath.empty()) changedPath = it->first;
      return true;
    }
  }
  return false;
}
