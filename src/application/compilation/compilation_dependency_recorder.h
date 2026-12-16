#ifndef COMPILATION_DEPENDENCY_RECORDER_H_INCLUDED
#define COMPILATION_DEPENDENCY_RECORDER_H_INCLUDED

#include <map>
#include <mutex>
#include <string>
#include <vector>

class CompilationDependencyRecorder {
 private:
  std::map<std::string, std::string> dependencyRevisions;
  mutable std::mutex mutex;

 public:
  CompilationDependencyRecorder();

  void recordText(const std::string& path, const std::string& content);
  void recordBytes(const std::string& path,
                   const std::vector<unsigned char>& content);
  std::map<std::string, std::string> revisions() const;
  void clear();
};

#endif  // COMPILATION_DEPENDENCY_RECORDER_H_INCLUDED
