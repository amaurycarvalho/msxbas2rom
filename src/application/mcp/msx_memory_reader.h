#ifndef MSX_MEMORY_READER_H_INCLUDED
#define MSX_MEMORY_READER_H_INCLUDED

#include <memory>
#include <string>
#include <vector>

#include "debug_capture_types.h"
#include "workspace_file_system.h"

struct MsxMemoryReadResult {
  std::string region;
  int regionStartAddress;
  int address;
  int length;
  int regionSize;
  std::vector<unsigned char> bytes;
  std::string hex;
  std::string ascii;
  std::vector<DebugRegisterValue> registers;

  MsxMemoryReadResult()
      : regionStartAddress(0),
        address(0),
        length(0),
        regionSize(0) {}
};

std::vector<DebugRegisterValue> parseCpuRegisters(
    const std::vector<unsigned char>& bytes);

class MsxMemoryReader {
 private:
  std::shared_ptr<WorkspaceFileSystem> fs;

  bool readArtifactBytes(const DebugCaptureArtifact& artifact,
                         std::vector<unsigned char>& bytes,
                         DebugCaptureError& error) const;

 public:
  explicit MsxMemoryReader(
      std::shared_ptr<WorkspaceFileSystem> fileSystem);

  bool read(const DebugCaptureSnapshot& snapshot,
            const std::string& region, bool hasAddress, int address,
            bool hasLength, int length, MsxMemoryReadResult& result,
            DebugCaptureError& error) const;
};

#endif  // MSX_MEMORY_READER_H_INCLUDED
