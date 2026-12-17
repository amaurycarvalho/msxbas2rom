#ifndef MCP_SERVER_CONFIG_H_INCLUDED
#define MCP_SERVER_CONFIG_H_INCLUDED

#include <string>
#include <vector>

#include "openmsx_launcher_config.h"

struct McpOpenMsxConfig {
  bool hasExecutable;
  std::string executable;
  bool hasArgs;
  std::vector<std::string> args;
  bool hasFlatpakApp;
  std::string flatpakApp;
  bool hasSettingsPath;
  std::string settingsPath;

  McpOpenMsxConfig();
};

struct McpServerConfig {
  McpOpenMsxConfig openmsx;
};

struct McpOpenMsxEnvironmentConfig {
  bool hasExecutable;
  std::string executable;
  bool hasArgs;
  std::string args;
  bool hasFlatpakApp;
  std::string flatpakApp;
  bool hasSettingsPath;
  std::string settingsPath;

  McpOpenMsxEnvironmentConfig();
};

bool parseMcpServerConfig(const std::string& jsonText,
                          const std::string& configDirectory,
                          McpServerConfig& config, std::string& error);

bool loadMcpServerConfigFile(const std::string& path,
                             McpServerConfig& config, std::string& error);

bool buildOpenMsxLauncherConfig(
    const McpServerConfig* jsonConfig,
    const McpOpenMsxEnvironmentConfig& environment,
    OpenMsxLauncherConfig& launcherConfig, std::string& error);

#endif  // MCP_SERVER_CONFIG_H_INCLUDED
