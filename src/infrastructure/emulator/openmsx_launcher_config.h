#ifndef OPENMSX_LAUNCHER_CONFIG_H_INCLUDED
#define OPENMSX_LAUNCHER_CONFIG_H_INCLUDED

#include <string>
#include <vector>

struct OpenMsxLauncherConfig {
  std::string executable;
  std::vector<std::string> extraArgs;
  std::string flatpakApp;
  std::string settingsPath;

  OpenMsxLauncherConfig() : executable("openmsx") {}
};

bool parseOpenMsxArgs(const std::string& input,
                      std::vector<std::string>& args,
                      std::string& error);

#endif  // OPENMSX_LAUNCHER_CONFIG_H_INCLUDED
