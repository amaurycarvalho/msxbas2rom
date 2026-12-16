#include "msx_memory_reader.h"

namespace {

const int kDefaultSliceLength = 256;
const int kMaximumSliceLength = 4096;
const int kRamStartAddress = 0xC000;

char hexDigit(unsigned int value) {
  return value < 10 ? static_cast<char>('0' + value)
                    : static_cast<char>('a' + (value - 10));
}

void appendHex(std::string& out, const std::vector<unsigned char>& bytes,
               std::size_t begin, std::size_t count) {
  for (std::size_t i = 0; i < count && begin + i < bytes.size(); i++) {
    unsigned char value = bytes[begin + i];
    out.push_back(hexDigit((value >> 4) & 0x0F));
    out.push_back(hexDigit(value & 0x0F));
  }
}

void appendAscii(std::string& out, const std::vector<unsigned char>& bytes,
                 std::size_t begin, std::size_t count) {
  for (std::size_t i = 0; i < count && begin + i < bytes.size(); i++) {
    unsigned char value = bytes[begin + i];
    out.push_back(value >= 0x20 && value <= 0x7E
                      ? static_cast<char>(value)
                      : '.');
  }
}

}  // namespace

std::vector<DebugRegisterValue> parseCpuRegisters(
    const std::vector<unsigned char>& bytes) {
  static const char* names[26] = {
      "F",   "A",   "B",   "C",   "D",   "E",   "H",   "L",
      "F'",  "A'",  "B'",  "C'",  "D'",  "E'",  "H'",  "L'",
      "IXh", "IXl", "IYh", "IYl", "SPh", "SPl", "PCh", "PCl",
      "I",   "R"};
  std::vector<DebugRegisterValue> result;
  if (bytes.size() != 26) return result;
  for (std::size_t i = 0; i < 26; i++) {
    result.push_back(DebugRegisterValue(names[i], bytes[i]));
  }
  return result;
}

MsxMemoryReader::MsxMemoryReader(
    std::shared_ptr<WorkspaceFileSystem> fileSystem)
    : fs(fileSystem) {}

bool MsxMemoryReader::readArtifactBytes(
    const DebugCaptureArtifact& artifact,
    std::vector<unsigned char>& bytes, DebugCaptureError& error) const {
  if (!fs) {
    error = DebugCaptureError("internal_error",
                              "Workspace filesystem is not configured");
    return false;
  }
  std::string readError;
  if (!fs->readBinary(artifact.canonicalPath, bytes, readError)) {
    error = DebugCaptureError(
        "artifact_not_found",
        "Capture artifact cannot be read: " + artifact.relativePath,
        "Run capture_msx_memory again.");
    return false;
  }
  return true;
}

bool MsxMemoryReader::read(
    const DebugCaptureSnapshot& snapshot, const std::string& region,
    bool hasAddress, int address, bool hasLength, int length,
    MsxMemoryReadResult& result, DebugCaptureError& error) const {
  std::string artifactKind = region;
  if (artifactKind == "vdpRegs" || artifactKind == "cpuRegs") {
    artifactKind = region;
  } else if (artifactKind != "ram" && artifactKind != "vram") {
    error = DebugCaptureError("invalid_memory_range",
                              "Unknown memory region: " + region,
                              "Use ram, vram, vdpRegs, or cpuRegs.");
    return false;
  }

  std::map<std::string, DebugCaptureArtifact>::const_iterator artifactIt =
      snapshot.artifacts.find(artifactKind);
  if (artifactIt == snapshot.artifacts.end()) {
    error = DebugCaptureError(
        "artifact_not_found",
        "Capture has no " + region + " artifact",
        region == "cpuRegs"
            ? "Capture with includeCpuRegisters enabled."
            : "Capture again with the required VRAM option enabled.");
    return false;
  }

  std::vector<unsigned char> artifactBytes;
  if (!readArtifactBytes(artifactIt->second, artifactBytes, error)) {
    return false;
  }

  int regionStart = 0;
  if (region == "ram") {
    regionStart = kRamStartAddress;
  } else if (region == "vram") {
    regionStart = snapshot.metadata.vramStart;
  }

  int regionSize = static_cast<int>(artifactBytes.size());
  if (region == "cpuRegs" && regionSize != 26) {
    error = DebugCaptureError(
        "artifact_not_found",
        "CPU registers artifact has an unexpected size",
        "Run capture_msx_memory with includeCpuRegisters enabled.");
    return false;
  }

  int effectiveAddress = hasAddress ? address : regionStart;
  long long offsetValue =
      static_cast<long long>(effectiveAddress) - regionStart;
  if (offsetValue < 0 || offsetValue >= regionSize) {
    error = DebugCaptureError(
        "invalid_memory_range",
        "Memory address is outside the captured region",
        "Use an address within the captured region bounds.");
    return false;
  }
  int offset = static_cast<int>(offsetValue);
  int remaining = regionSize - offset;
  int sliceLength = length;
  if (!hasLength) {
    sliceLength = remaining < kDefaultSliceLength ? remaining
                                                  : kDefaultSliceLength;
  } else if (sliceLength <= 0 || sliceLength > kMaximumSliceLength ||
             sliceLength > remaining) {
    error = DebugCaptureError(
        "invalid_memory_range",
        "Memory slice length is outside the captured region or maximum limit",
        "Use a length between 1 and 4096 within the captured region.");
    return false;
  }

  result = MsxMemoryReadResult();
  result.region = region;
  result.regionStartAddress = regionStart;
  result.address = effectiveAddress;
  result.length = sliceLength;
  result.regionSize = regionSize;
  result.bytes.assign(artifactBytes.begin() + offset,
                      artifactBytes.begin() + offset + sliceLength);
  result.hex.clear();
  result.hex.reserve(static_cast<std::size_t>(sliceLength) * 2);
  appendHex(result.hex, artifactBytes, static_cast<std::size_t>(offset),
            static_cast<std::size_t>(sliceLength));
  result.ascii.clear();
  result.ascii.reserve(static_cast<std::size_t>(sliceLength));
  appendAscii(result.ascii, artifactBytes, static_cast<std::size_t>(offset),
              static_cast<std::size_t>(sliceLength));
  if (region == "cpuRegs") {
    result.registers = parseCpuRegisters(artifactBytes);
  }
  error = DebugCaptureError();
  return true;
}
