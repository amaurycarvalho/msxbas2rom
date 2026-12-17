#ifndef RECORDING_RESOURCE_CONTENT_SOURCE_H_INCLUDED
#define RECORDING_RESOURCE_CONTENT_SOURCE_H_INCLUDED

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "compilation_dependency_recorder.h"
#include "resource_content_source.h"

class RecordingResourceContentSource : public ResourceContentSource {
 private:
  std::shared_ptr<ResourceContentSource> inner;
  std::shared_ptr<CompilationDependencyRecorder> recorder;
  std::function<std::string(const std::string&, const std::string&)>
      keyResolver;
  std::string referencingFile;

  std::string dependencyKey(const std::string& filename) const;

 public:
  RecordingResourceContentSource(
      std::shared_ptr<ResourceContentSource> resourceContentSource,
      std::shared_ptr<CompilationDependencyRecorder> dependencyRecorder,
      std::function<std::string(const std::string&, const std::string&)>
          keyResolver = nullptr);

  bool readBinary(const std::string& filename,
                  std::vector<unsigned char>& content,
                  std::string& error) override;
  bool readText(const std::string& filename, std::string& content,
                std::string& error) override;
  bool exists(const std::string& filename) const override;
  void setReferencingFile(const std::string& file) override;
  std::string resourcePath(const std::string& filename) const override;
};

#endif  // RECORDING_RESOURCE_CONTENT_SOURCE_H_INCLUDED
