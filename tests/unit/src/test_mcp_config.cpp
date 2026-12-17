#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "mcp_server_config.h"

namespace {

bool parseConfig(const std::string& text, const std::string& directory,
                 McpServerConfig& config, std::string& error) {
  return parseMcpServerConfig(text, directory, config, error);
}

void expectFailure(const std::string& text, const std::string& expected,
                   const std::string& directory = "/cfg") {
  McpServerConfig config;
  std::string error;
  CHECK(parseConfig(text, directory, config, error) == false);
  CHECK(error.find(expected) != std::string::npos);
}

}  // namespace

TEST_SUITE("MCP server JSON configuration") {
  TEST_CASE("Parses a valid openMSX configuration") {
    const std::string text =
        "{"
        "\"version\": 1,"
        "\"tools\": {"
        "\"openmsx\": {"
        "\"executable\": \"/opt/openmsx/bin/openmsx\","
        "\"args\": [\"-ext\", \"fmpac\"],"
        "\"settingsPath\": \"settings.xml\""
        "}"
        "}"
        "}";
    McpServerConfig config;
    std::string error;
    REQUIRE(parseConfig(text, "/config-dir", config, error) == true);
    CHECK(error.empty());
    CHECK(config.openmsx.hasExecutable == true);
    CHECK(config.openmsx.executable == "/opt/openmsx/bin/openmsx");
    CHECK(config.openmsx.hasArgs == true);
    REQUIRE(config.openmsx.args.size() == 2);
    CHECK(config.openmsx.args[0] == "-ext");
    CHECK(config.openmsx.args[1] == "fmpac");
    CHECK(config.openmsx.hasFlatpakApp == false);
    CHECK(config.openmsx.hasSettingsPath == true);
    CHECK(config.openmsx.settingsPath == "/config-dir/settings.xml");
  }

  TEST_CASE("Parses Flatpak configuration and minimal documents") {
    McpServerConfig config;
    std::string error;
    REQUIRE(parseConfig(
                "{\"version\":1,\"tools\":{\"openmsx\":{\"flatpakApp\":"
                "\"org.openmsx.openMSX\"}}}",
                "/cfg", config, error) == true);
    CHECK(config.openmsx.hasFlatpakApp == true);
    CHECK(config.openmsx.flatpakApp == "org.openmsx.openMSX");
    CHECK(config.openmsx.hasExecutable == false);
    CHECK(config.openmsx.hasArgs == false);

    const std::string minimalDocuments[] = {
        "{\"version\":1}",
        "{\"version\":1,\"tools\":{}}",
        "{\"version\":1,\"tools\":{\"openmsx\":{}}}",
    };
    for (std::size_t i = 0; i < 3; i++) {
      McpServerConfig minimal;
      std::string minimalError;
      CHECK(parseConfig(minimalDocuments[i], "/cfg", minimal,
                        minimalError) == true);
      CHECK(minimal.openmsx.hasExecutable == false);
      CHECK(minimal.openmsx.hasArgs == false);
      CHECK(minimal.openmsx.hasFlatpakApp == false);
      CHECK(minimal.openmsx.hasSettingsPath == false);
    }
  }

  TEST_CASE("Rejects malformed and schema-invalid documents") {
    expectFailure("{", "Malformed JSON");
    expectFailure("[]", "root: expected object");
    expectFailure("{\"tools\":{}}", "version: required field");
    expectFailure("{\"version\":2}", "version: expected integer 1");
    expectFailure("{\"version\":\"1\"}", "version: expected integer 1");
    expectFailure("{\"version\":1.0}", "version: expected integer 1");
    expectFailure("{\"version\":1,\"extra\":true}", "extra: unknown field");
    expectFailure("{\"version\":1,\"tools\":[]}", "tools: expected object");
    expectFailure("{\"version\":1,\"tools\":{\"other\":{}}}",
                  "tools.other: unknown tool");
    expectFailure(
        "{\"version\":1,\"tools\":{\"openmsx\":{\"unknown\":\"x\"}}}",
        "tools.openmsx.unknown: unknown field");
    expectFailure(
        "{\"version\":1,\"tools\":{\"openmsx\":{\"executable\":42}}}",
        "tools.openmsx.executable: expected non-empty string");
    expectFailure(
        "{\"version\":1,\"tools\":{\"openmsx\":{\"executable\":\"\"}}}",
        "tools.openmsx.executable: expected non-empty string");
    expectFailure(
        "{\"version\":1,\"tools\":{\"openmsx\":{\"args\":\"-ext\"}}}",
        "tools.openmsx.args: expected array of strings");
    expectFailure(
        "{\"version\":1,\"tools\":{\"openmsx\":{\"args\":[\"-ext\",1]}}}",
        "tools.openmsx.args[1]: expected non-empty string");
    expectFailure(
        "{\"version\":1,\"tools\":{\"openmsx\":{\"args\":[\"\"]}}}",
        "tools.openmsx.args[0]: expected non-empty string");
    expectFailure(
        "{\"version\":1,\"tools\":{\"openmsx\":{\"settingsPath\":0}}}",
        "tools.openmsx.settingsPath: expected non-empty string");
    expectFailure(
        "{\"version\":1,\"tools\":{\"openmsx\":{\"settingsPath\":\"\"}}}",
        "tools.openmsx.settingsPath: expected non-empty string");
    expectFailure(
        "{\"version\":1,\"tools\":{\"openmsx\":{\"flatpakApp\":\"org.x\","
        "\"executable\":\"openmsx\"}}}",
        "tools.openmsx.flatpakApp: cannot be combined");
    expectFailure(
        "{\"version\":1,\"tools\":{\"openmsx\":{\"flatpakApp\":\"org.x\","
        "\"args\":[\"-ext\"]}}}",
        "tools.openmsx.flatpakApp: cannot be combined");
  }

  TEST_CASE("Resolves JSON settings paths without tilde expansion") {
    McpServerConfig absolute;
    std::string error;
    REQUIRE(parseConfig(
                "{\"version\":1,\"tools\":{\"openmsx\":{\"settingsPath\":"
                "\"/var/lib/openmsx/settings.xml\"}}}",
                "/cfg", absolute, error) == true);
    CHECK(absolute.openmsx.settingsPath == "/var/lib/openmsx/settings.xml");

    McpServerConfig relative;
    REQUIRE(parseConfig(
                "{\"version\":1,\"tools\":{\"openmsx\":{\"settingsPath\":"
                "\"../settings.xml\"}}}",
                "/etc/msx", relative, error) == true);
    CHECK(relative.openmsx.settingsPath == "/etc/settings.xml");

    McpServerConfig tilde;
    REQUIRE(parseConfig(
                "{\"version\":1,\"tools\":{\"openmsx\":{\"settingsPath\":"
                "\"~/settings.xml\"}}}",
                "/etc/msx", tilde, error) == true);
    CHECK(tilde.openmsx.settingsPath == "/etc/msx/~/settings.xml");

    McpServerConfig noDirectory;
    REQUIRE(parseConfig(
                "{\"version\":1,\"tools\":{\"openmsx\":{\"settingsPath\":"
                "\"settings.xml\"}}}",
                "", noDirectory, error) == true);
    CHECK(noDirectory.openmsx.settingsPath == "settings.xml");
  }

  TEST_CASE("Merges defaults, JSON, and environment per field") {
    OpenMsxLauncherConfig defaults;
    McpOpenMsxEnvironmentConfig emptyEnvironment;
    std::string error;
    REQUIRE(buildOpenMsxLauncherConfig(nullptr, emptyEnvironment, defaults,
                                       error) == true);
    CHECK(defaults.executable == "openmsx");
    CHECK(defaults.extraArgs.empty());
    CHECK(defaults.flatpakApp.empty());
    CHECK(defaults.settingsPath.empty());

    McpServerConfig config;
    REQUIRE(parseConfig(
                "{\"version\":1,\"tools\":{\"openmsx\":{"
                "\"executable\":\"/json/openmsx\","
                "\"args\":[\"-ext\",\"json-arg\"],"
                "\"settingsPath\":\"json.xml\"}}}",
                "/cfg", config, error) == true);

    OpenMsxLauncherConfig fromJson;
    REQUIRE(buildOpenMsxLauncherConfig(&config, emptyEnvironment, fromJson,
                                       error) == true);
    CHECK(fromJson.executable == "/json/openmsx");
    REQUIRE(fromJson.extraArgs.size() == 2);
    CHECK(fromJson.extraArgs[0] == "-ext");
    CHECK(fromJson.extraArgs[1] == "json-arg");
    CHECK(fromJson.settingsPath == "/cfg/json.xml");
    CHECK(fromJson.flatpakApp.empty());

    McpOpenMsxEnvironmentConfig environment;
    environment.hasArgs = true;
    environment.args = "\"-ext\" 'two words'";
    OpenMsxLauncherConfig merged;
    REQUIRE(buildOpenMsxLauncherConfig(&config, environment, merged,
                                       error) == true);
    CHECK(merged.executable == "/json/openmsx");
    REQUIRE(merged.extraArgs.size() == 2);
    CHECK(merged.extraArgs[0] == "-ext");
    CHECK(merged.extraArgs[1] == "two words");
    CHECK(merged.settingsPath == "/cfg/json.xml");

    environment.hasSettingsPath = true;
    environment.settingsPath = "relative/env-settings.xml";
    REQUIRE(buildOpenMsxLauncherConfig(&config, environment, merged,
                                       error) == true);
    CHECK(merged.settingsPath == "relative/env-settings.xml");
    CHECK(merged.executable == "/json/openmsx");
  }

  TEST_CASE("Preserves legacy environment behavior and Flatpak precedence") {
    McpOpenMsxEnvironmentConfig environment;
    environment.hasExecutable = true;
    environment.executable = "/env/openmsx";
    environment.hasArgs = true;
    environment.args = "-ext \"two words\"";
    environment.hasSettingsPath = true;
    environment.settingsPath = "cwd/settings.xml";
    OpenMsxLauncherConfig launcher;
    std::string error;
    REQUIRE(buildOpenMsxLauncherConfig(nullptr, environment, launcher,
                                       error) == true);
    CHECK(launcher.executable == "/env/openmsx");
    REQUIRE(launcher.extraArgs.size() == 2);
    CHECK(launcher.extraArgs[0] == "-ext");
    CHECK(launcher.extraArgs[1] == "two words");
    CHECK(launcher.settingsPath == "cwd/settings.xml");

    McpServerConfig jsonFlatpak;
    REQUIRE(parseConfig(
                "{\"version\":1,\"tools\":{\"openmsx\":{\"flatpakApp\":"
                "\"org.openmsx.openMSX\"}}}",
                "/cfg", jsonFlatpak, error) == true);
    McpOpenMsxEnvironmentConfig envArgs;
    envArgs.hasArgs = true;
    envArgs.args = "-ext fmpac";
    OpenMsxLauncherConfig flatpakWins;
    REQUIRE(buildOpenMsxLauncherConfig(&jsonFlatpak, envArgs, flatpakWins,
                                       error) == true);
    CHECK(flatpakWins.flatpakApp == "org.openmsx.openMSX");
    REQUIRE(flatpakWins.extraArgs.size() == 2);
    CHECK(flatpakWins.extraArgs[0] == "-ext");

    McpServerConfig jsonExecutable;
    REQUIRE(parseConfig(
                "{\"version\":1,\"tools\":{\"openmsx\":{"
                "\"executable\":\"/json/openmsx\",\"args\":[\"-ext\"]}}}",
                "/cfg", jsonExecutable, error) == true);
    McpOpenMsxEnvironmentConfig envFlatpak;
    envFlatpak.hasFlatpakApp = true;
    envFlatpak.flatpakApp = "org.openmsx.openMSX";
    REQUIRE(buildOpenMsxLauncherConfig(&jsonExecutable, envFlatpak,
                                       flatpakWins, error) == true);
    CHECK(flatpakWins.flatpakApp == "org.openmsx.openMSX");
    CHECK(flatpakWins.executable == "/json/openmsx");

    McpOpenMsxEnvironmentConfig badArgs;
    badArgs.hasArgs = true;
    badArgs.args = "\"unterminated";
    CHECK(buildOpenMsxLauncherConfig(nullptr, badArgs, launcher, error) ==
          false);
    CHECK(error.find("Unterminated") != std::string::npos);
  }
}
