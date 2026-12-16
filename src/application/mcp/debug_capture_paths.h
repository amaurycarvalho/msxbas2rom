#ifndef DEBUG_CAPTURE_PATHS_H_INCLUDED
#define DEBUG_CAPTURE_PATHS_H_INCLUDED

#include <string>

std::string debugRomBaseName(const std::string& romPath);
std::string debugArtifactSuffix(const std::string& kind);
std::string debugArtifactPath(const std::string& romPath,
                              const std::string& kind);

#endif  // DEBUG_CAPTURE_PATHS_H_INCLUDED
