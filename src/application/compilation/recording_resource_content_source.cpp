#include "recording_resource_content_source.h"

RecordingResourceContentSource::RecordingResourceContentSource(
    std::shared_ptr<ResourceContentSource> resourceContentSource,
    std::shared_ptr<CompilationDependencyRecorder> dependencyRecorder,
    std::function<std::string(const std::string&, const std::string&)>
        resolver)
    : inner(resourceContentSource),
      recorder(dependencyRecorder),
      keyResolver(resolver) {}

std::string RecordingResourceContentSource::dependencyKey(
    const std::string& filename) const {
  if (keyResolver) return keyResolver(referencingFile, filename);
  return filename;
}

bool RecordingResourceContentSource::readBinary(
    const std::string& filename, std::vector<unsigned char>& content,
    std::string& error) {
  if (!inner || !inner->readBinary(filename, content, error)) return false;
  if (recorder) recorder->recordBytes(dependencyKey(filename), content);
  return true;
}

bool RecordingResourceContentSource::readText(const std::string& filename,
                                              std::string& content,
                                              std::string& error) {
  if (!inner || !inner->readText(filename, content, error)) return false;
  if (recorder) recorder->recordText(dependencyKey(filename), content);
  return true;
}

bool RecordingResourceContentSource::exists(
    const std::string& filename) const {
  return inner && inner->exists(filename);
}

void RecordingResourceContentSource::setReferencingFile(
    const std::string& file) {
  referencingFile = file;
  if (inner) inner->setReferencingFile(file);
}

std::string RecordingResourceContentSource::resourcePath(
    const std::string& filename) const {
  return inner ? inner->resourcePath(filename) : filename;
}
