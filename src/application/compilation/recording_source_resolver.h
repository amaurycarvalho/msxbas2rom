#ifndef RECORDING_SOURCE_RESOLVER_H_INCLUDED
#define RECORDING_SOURCE_RESOLVER_H_INCLUDED

#include <memory>
#include <string>

#include "compilation_dependency_recorder.h"
#include "source_resolver.h"

class RecordingSourceResolver : public SourceResolver {
 private:
  std::shared_ptr<SourceResolver> inner;
  std::shared_ptr<CompilationDependencyRecorder> recorder;

 public:
  RecordingSourceResolver(
      std::shared_ptr<SourceResolver> sourceResolver,
      std::shared_ptr<CompilationDependencyRecorder> dependencyRecorder);

  bool resolve(const std::string& name, SourceDocument& document) override;
  bool resolveFrom(const std::string& referencingFile,
                   const std::string& name,
                   SourceDocument& document) override;
  std::string lastError() const override;
};

#endif  // RECORDING_SOURCE_RESOLVER_H_INCLUDED
