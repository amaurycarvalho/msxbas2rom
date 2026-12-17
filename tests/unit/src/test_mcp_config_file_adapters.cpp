// test-inventory: file-adapter

#include <fstream>
#include <string>

#include "doctest/doctest.h"
#include "mcp_server_config.h"
#include "test_temp_dir.h"
#include "workspace_path_policy.h"

namespace {

void writeText(const std::string& path, const std::string& content) {
  std::ofstream output(path.c_str(), std::ios::binary | std::ios::trunc);
  output.write(content.data(), content.size());
  output.close();
}

}  // namespace

TEST_SUITE("MCP server config file adapter") {
  TEST_CASE("Loads a valid configuration file from disk") {
    TestTempDir temp;
    const std::string path = temp.file("mcp.json");
    writeText(path,
              "{\"version\":1,\"tools\":{\"openmsx\":{"
              "\"executable\":\"openmsx-custom\","
              "\"args\":[\"-ext\",\"fmpac\"],"
              "\"settingsPath\":\"settings.xml\"}}}");
    McpServerConfig config;
    std::string error;
    REQUIRE(loadMcpServerConfigFile(path, config, error) == true);
    CHECK(error.empty());
    CHECK(config.openmsx.executable == "openmsx-custom");
    REQUIRE(config.openmsx.args.size() == 2);
    CHECK(config.openmsx.settingsPath ==
          workspace_path::lexicallyNormalize(
              workspace_path::join(temp.path(), "settings.xml")));
  }

  TEST_CASE("Reports missing files and field-qualified schema errors") {
    TestTempDir temp;
    McpServerConfig config;
    std::string error;
    CHECK(loadMcpServerConfigFile(temp.file("missing.json"), config, error) ==
          false);
    CHECK(error.find("Cannot read MCP configuration file") !=
          std::string::npos);

    const std::string malformed = temp.file("malformed.json");
    writeText(malformed, "{");
    CHECK(loadMcpServerConfigFile(malformed, config, error) == false);
    CHECK(error.find("Malformed JSON configuration") != std::string::npos);

    const std::string invalid = temp.file("invalid.json");
    writeText(invalid,
              "{\"version\":1,\"tools\":{\"openmsx\":{\"unknown\":true}}}");
    CHECK(loadMcpServerConfigFile(invalid, config, error) == false);
    CHECK(error.find("tools.openmsx.unknown") != std::string::npos);
  }
}
