#include "recording_source_resolver.h"

RecordingSourceResolver::RecordingSourceResolver(
    std::shared_ptr<SourceResolver> sourceResolver,
    std::shared_ptr<CompilationDependencyRecorder> dependencyRecorder)
    : inner(sourceResolver), recorder(dependencyRecorder) {}

bool RecordingSourceResolver::resolve(const std::string& name,
                                      SourceDocument& document) {
  if (!inner || !inner->resolve(name, document)) return false;
  if (recorder) {
    std::string key = document.logicalName.empty() ? name : document.logicalName;
    recorder->recordText(key, document.content);
  }
  return true;
}

bool RecordingSourceResolver::resolveFrom(const std::string& referencingFile,
                                          const std::string& name,
                                          SourceDocument& document) {
  if (!inner || !inner->resolveFrom(referencingFile, name, document)) {
    return false;
  }
  if (recorder) {
    std::string key = document.logicalName.empty() ? name : document.logicalName;
    recorder->recordText(key, document.content);
  }
  return true;
}

std::string RecordingSourceResolver::lastError() const {
  return inner ? inner->lastError() : "Source resolver is not configured";
}
