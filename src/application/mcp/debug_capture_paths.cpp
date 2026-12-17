#include "debug_capture_paths.h"

#include "workspace_path_policy.h"

std::string debugRomBaseName(const std::string& romPath) {
  std::string name = workspace_path::filename(romPath);
  std::size_t dot = name.find_last_of('.');
  if (dot != std::string::npos && dot > 0) {
    name = name.substr(0, dot);
  }
  return name;
}

std::string debugArtifactSuffix(const std::string& kind) {
  if (kind == "ram") return ".ram-c000-ffff.bin";
  if (kind == "screenshot") return ".screen.png";
  if (kind == "vram") return ".vram.bin";
  if (kind == "vdpRegs") return ".vdp-regs.bin";
  if (kind == "cpuRegs") return ".cpu-regs.bin";
  if (kind == "metadata") return ".capture.txt";
  return "";
}

std::string debugArtifactPath(const std::string& romPath,
                              const std::string& kind) {
  std::string suffix = debugArtifactSuffix(kind);
  if (suffix.empty()) return "";
  std::string directory = workspace_path::parent(romPath);
  std::string file = debugRomBaseName(romPath) + suffix;
  if (directory.empty()) return file;
  return workspace_path::join(directory, file);
}
