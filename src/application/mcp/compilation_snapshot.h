#ifndef COMPILATION_SNAPSHOT_H_INCLUDED
#define COMPILATION_SNAPSHOT_H_INCLUDED

#include <string>

#include "compilation_result.h"

struct CompilationSnapshot {
  std::string id;
  CompilationResult result;
  std::string primaryInput;
  long long createdAt;

  CompilationSnapshot() : createdAt(0) {}
};

#endif  // COMPILATION_SNAPSHOT_H_INCLUDED
