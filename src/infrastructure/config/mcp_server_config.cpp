#include "mcp_server_config.h"

#include <fstream>
#include <iterator>

#include "json.hpp"
#include "workspace_path_policy.h"

namespace {

bool fail(std::string& error, const std::string& message) {
  error = message;
  return false;
}

bool readNonEmptyString(const nlohmann::json& object, const std::string& key,
                        const std::string& fieldPath, bool& present,
                        std::string& value, std::string& error) {
  present = false;
  if (!object.contains(key)) return true;
  const nlohmann::json& field = object[key];
  if (!field.is_string()) {
    return fail(error, fieldPath + ": expected non-empty string");
  }
  std::string parsed = field.get<std::string>();
  if (parsed.empty()) {
    return fail(error, fieldPath + ": expected non-empty string");
  }
  present = true;
  value = parsed;
  return true;
}

bool parseOpenMsxConfig(const nlohmann::json& object,
                        const std::string& configDirectory,
                        McpOpenMsxConfig& openmsx, std::string& error) {
  for (nlohmann::json::const_iterator it = object.begin();
       it != object.end(); ++it) {
    const std::string key = it.key();
    if (key != "executable" && key != "args" && key != "flatpakApp" &&
        key != "settingsPath") {
      return fail(error, "tools.openmsx." + key + ": unknown field");
    }
  }

  std::string value;
  if (!readNonEmptyString(object, "executable", "tools.openmsx.executable",
                          openmsx.hasExecutable, value, error)) {
    return false;
  }
  if (openmsx.hasExecutable) openmsx.executable = value;

  if (!readNonEmptyString(object, "flatpakApp", "tools.openmsx.flatpakApp",
                          openmsx.hasFlatpakApp, value, error)) {
    return false;
  }
  if (openmsx.hasFlatpakApp) openmsx.flatpakApp = value;

  if (!readNonEmptyString(object, "settingsPath", "tools.openmsx.settingsPath",
                          openmsx.hasSettingsPath, value, error)) {
    return false;
  }
  if (openmsx.hasSettingsPath) {
    if (workspace_path::isAbsolute(value)) {
      openmsx.settingsPath = value;
    } else {
      openmsx.settingsPath = workspace_path::lexicallyNormalize(
          workspace_path::join(configDirectory, value));
    }
  }

  if (object.contains("args")) {
    const nlohmann::json& args = object["args"];
    if (!args.is_array()) {
      return fail(error, "tools.openmsx.args: expected array of strings");
    }
    openmsx.hasArgs = true;
    openmsx.args.clear();
    for (std::size_t i = 0; i < args.size(); i++) {
      const std::string path = "tools.openmsx.args[" +
                               std::to_string(static_cast<unsigned long>(i)) +
                               "]";
      if (!args[i].is_string() || args[i].get<std::string>().empty()) {
        return fail(error, path + ": expected non-empty string");
      }
      openmsx.args.push_back(args[i].get<std::string>());
    }
  }

  if (openmsx.hasFlatpakApp && (openmsx.hasExecutable || openmsx.hasArgs)) {
    return fail(error,
                "tools.openmsx.flatpakApp: cannot be combined with "
                "executable or args");
  }

  return true;
}

}  // namespace

McpOpenMsxConfig::McpOpenMsxConfig()
    : hasExecutable(false),
      hasArgs(false),
      hasFlatpakApp(false),
      hasSettingsPath(false) {}

McpOpenMsxEnvironmentConfig::McpOpenMsxEnvironmentConfig()
    : hasExecutable(false),
      hasArgs(false),
      hasFlatpakApp(false),
      hasSettingsPath(false) {}

bool parseMcpServerConfig(const std::string& jsonText,
                          const std::string& configDirectory,
                          McpServerConfig& config, std::string& error) {
  config = McpServerConfig();
  error.clear();

  nlohmann::json root;
  try {
    root = nlohmann::json::parse(jsonText);
  } catch (const nlohmann::json::parse_error& exception) {
    return fail(error, std::string("Malformed JSON configuration: ") +
                           exception.what());
  }

  if (!root.is_object()) {
    return fail(error, "root: expected object");
  }

  for (nlohmann::json::const_iterator it = root.begin(); it != root.end();
       ++it) {
    const std::string key = it.key();
    if (key != "version" && key != "tools") {
      return fail(error, key + ": unknown field");
    }
  }

  if (!root.contains("version")) {
    return fail(error, "version: required field");
  }
  const nlohmann::json& version = root["version"];
  bool versionOne = false;
  if (version.is_number_integer()) {
    if (version.is_number_unsigned()) {
      versionOne = version.get<unsigned long long>() == 1ULL;
    } else {
      versionOne = version.get<long long>() == 1LL;
    }
  }
  if (!versionOne) {
    return fail(error, "version: expected integer 1");
  }

  if (!root.contains("tools")) return true;

  const nlohmann::json& tools = root["tools"];
  if (!tools.is_object()) {
    return fail(error, "tools: expected object");
  }
  for (nlohmann::json::const_iterator it = tools.begin(); it != tools.end();
       ++it) {
    const std::string key = it.key();
    if (key != "openmsx") {
      return fail(error, "tools." + key + ": unknown tool");
    }
  }

  if (!tools.contains("openmsx")) return true;

  const nlohmann::json& openmsx = tools["openmsx"];
  if (!openmsx.is_object()) {
    return fail(error, "tools.openmsx: expected object");
  }
  return parseOpenMsxConfig(openmsx, configDirectory, config.openmsx, error);
}

bool loadMcpServerConfigFile(const std::string& path,
                             McpServerConfig& config, std::string& error) {
  config = McpServerConfig();
  error.clear();

  if (path.empty()) {
    return fail(error, "MCP configuration file path is empty");
  }

  std::ifstream file(path.c_str(), std::ios::binary);
  if (!file) {
    return fail(error, "Cannot read MCP configuration file: " + path);
  }
  std::string content((std::istreambuf_iterator<char>(file)),
                      std::istreambuf_iterator<char>());
  if (file.bad()) {
    return fail(error, "Cannot read MCP configuration file: " + path);
  }

  std::string parseError;
  if (!parseMcpServerConfig(content, workspace_path::parent(path), config,
                            parseError)) {
    return fail(error,
                "Invalid MCP configuration file '" + path + "': " + parseError);
  }
  return true;
}

bool buildOpenMsxLauncherConfig(
    const McpServerConfig* jsonConfig,
    const McpOpenMsxEnvironmentConfig& environment,
    OpenMsxLauncherConfig& launcherConfig, std::string& error) {
  launcherConfig = OpenMsxLauncherConfig();
  error.clear();

  if (jsonConfig) {
    if (jsonConfig->openmsx.hasExecutable) {
      launcherConfig.executable = jsonConfig->openmsx.executable;
    }
    if (jsonConfig->openmsx.hasArgs) {
      launcherConfig.extraArgs = jsonConfig->openmsx.args;
    }
    if (jsonConfig->openmsx.hasFlatpakApp) {
      launcherConfig.flatpakApp = jsonConfig->openmsx.flatpakApp;
    }
    if (jsonConfig->openmsx.hasSettingsPath) {
      launcherConfig.settingsPath = jsonConfig->openmsx.settingsPath;
    }
  }

  if (environment.hasExecutable) {
    launcherConfig.executable = environment.executable;
  }
  if (environment.hasFlatpakApp) {
    launcherConfig.flatpakApp = environment.flatpakApp;
  }
  if (environment.hasSettingsPath) {
    launcherConfig.settingsPath = environment.settingsPath;
  }
  if (environment.hasArgs) {
    std::string parseError;
    if (!parseOpenMsxArgs(environment.args, launcherConfig.extraArgs,
                          parseError)) {
      return fail(error, parseError);
    }
  }

  return true;
}
