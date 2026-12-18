#ifndef COMPILATION_ARTIFACT_METADATA_H_INCLUDED
#define COMPILATION_ARTIFACT_METADATA_H_INCLUDED

#include <string>

struct CompilationArtifactMetadata {
  std::string filename;
  long long size;
  int pageCount;
  bool megaROM;
  std::string checksum;
  int entryAddress;

  CompilationArtifactMetadata()
      : size(0), pageCount(0), megaROM(false), entryAddress(-1) {}
};

#endif  // COMPILATION_ARTIFACT_METADATA_H_INCLUDED
