#ifndef COMPILATION_RESOURCE_ENTRY_H_INCLUDED
#define COMPILATION_RESOURCE_ENTRY_H_INCLUDED

#include <string>

struct CompilationResourceEntry {
  int index;
  std::string path;
  bool packed;
  int packedSize;
  int unpackedSize;

  CompilationResourceEntry()
      : index(0), packed(false), packedSize(0), unpackedSize(0) {}
};

#endif  // COMPILATION_RESOURCE_ENTRY_H_INCLUDED
