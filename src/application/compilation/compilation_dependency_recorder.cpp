#include "compilation_dependency_recorder.h"

#include "source_revision.h"

CompilationDependencyRecorder::CompilationDependencyRecorder() {}

void CompilationDependencyRecorder::recordText(const std::string& path,
                                               const std::string& content) {
  if (path.empty()) return;
  std::lock_guard<std::mutex> lock(mutex);
  dependencyRevisions[path] = contentRevision(content);
}

void CompilationDependencyRecorder::recordBytes(
    const std::string& path, const std::vector<unsigned char>& content) {
  if (path.empty()) return;
  std::lock_guard<std::mutex> lock(mutex);
  dependencyRevisions[path] = contentRevision(content);
}

std::map<std::string, std::string> CompilationDependencyRecorder::revisions()
    const {
  std::lock_guard<std::mutex> lock(mutex);
  return dependencyRevisions;
}

void CompilationDependencyRecorder::clear() {
  std::lock_guard<std::mutex> lock(mutex);
  dependencyRevisions.clear();
}
