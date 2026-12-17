/***
 * @file test_mcp_reference.cpp
 * @brief MCP compiler reference tool tests using in-memory adapters
 */

// NOLINTBEGIN

#include <algorithm>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "test_mcp_support.h"

using nlohmann::json;

namespace {

const json* findTool(const json& tools, const std::string& name) {
  for (std::size_t i = 0; i < tools.size(); i++) {
    if (tools[i].value("name", "") == name) return &tools[i];
  }
  return nullptr;
}

json referenceCall(McpTestFixture& fixture, const json& args, int id = 1) {
  json response = fixture.callTool("get_compiler_reference", args, id);
  REQUIRE(response.contains("result"));
  return response;
}

}  // namespace

TEST_SUITE("MCP compiler reference") {
  TEST_CASE("Reference tool is discoverable and annotated") {
    McpTestFixture fixture;
    json list = fixture.request("tools/list", json::object(), 1);
    REQUIRE(list.contains("result"));
    const json& tools = list["result"]["tools"];
    std::vector<std::string> names;
    for (std::size_t i = 0; i < tools.size(); i++) {
      names.push_back(tools[i].value("name", ""));
    }
    std::vector<std::string> sorted = names;
    std::sort(sorted.begin(), sorted.end());
    CHECK(names == sorted);

    const json* tool = findTool(tools, "get_compiler_reference");
    REQUIRE(tool != nullptr);
    CHECK((*tool).value("title", "").size() > 0);
    CHECK((*tool).value("description", "").size() > 0);
    CHECK((*tool)["inputSchema"].value("additionalProperties", true) ==
          false);
    const json& annotations = (*tool)["annotations"];
    CHECK(annotations.value("readOnlyHint", false) == true);
    CHECK(annotations.value("destructiveHint", true) == false);
    CHECK(annotations.value("idempotentHint", false) == true);
    CHECK(annotations.value("openWorldHint", true) == false);
    CHECK((*tool).value("description", "").find("openmsxSetup") !=
          std::string::npos);
    bool hasSetupSection = false;
    const json& sectionEnum = (*tool)["inputSchema"]["properties"]["section"]["enum"];
    for (std::size_t i = 0; i < sectionEnum.size(); i++) {
      if (sectionEnum[i] == "openmsxSetup") hasSetupSection = true;
    }
    CHECK(hasSetupSection);
  }

  TEST_CASE("Reference overview and all sections return embedded content") {
    McpTestFixture fixture;
    json overview = referenceCall(fixture, json::object(), 10);
    const json& overviewResult = overview["result"];
    CHECK(overviewResult.value("isError", false) == false);
    const json& overviewStructured = overviewResult["structuredContent"];
    CHECK(overviewStructured.value("ok", false) == true);
    CHECK(overviewStructured.value("section", "") == "overview");
    CHECK(overviewStructured.value("title", "").size() > 0);
    CHECK(overviewStructured.value("content", "").size() > 0);
    CHECK(overviewStructured["entries"].size() == 0);
    CHECK(overviewStructured["availableSections"].size() == 9);
    CHECK(overviewStructured.value("content", "").find("openmsxSetup") !=
          std::string::npos);
    CHECK(overviewStructured["counts"].value("statements", 0) > 50);
    CHECK(overviewStructured["counts"].value("functions", 0) > 50);
    CHECK(overviewStructured["counts"].value("specialCommands", 0) == 42);

    const char* sections[] = {"msxBasic", "statements", "functions",
                              "specialCommands", "dataTypes", "limitations",
                              "formats", "openmsxSetup"};
    for (std::size_t i = 0; i < 8; i++) {
      json args = json::object();
      args["section"] = sections[i];
      json response = referenceCall(fixture, args, 20 + static_cast<int>(i));
      const json& structured = response["result"]["structuredContent"];
      INFO("section: " << sections[i]);
      CHECK(response["result"].value("isError", false) == false);
      CHECK(structured.value("ok", false) == true);
      CHECK(structured.value("section", "") == sections[i]);
      CHECK(structured.value("title", "").size() > 0);
      CHECK(structured.value("summary", "").size() > 0);
      if (std::string(sections[i]) == "msxBasic" ||
          std::string(sections[i]) == "dataTypes" ||
          std::string(sections[i]) == "limitations" ||
          std::string(sections[i]) == "formats" ||
          std::string(sections[i]) == "openmsxSetup") {
        CHECK(structured.value("content", "").size() > 0);
      } else {
        CHECK(structured["entries"].size() > 0);
      }
      if (std::string(sections[i]) == "openmsxSetup") {
        const std::string setupContent = structured.value("content", "");
        const char* requiredTokens[] = {
            "org.openmsx.openMSX", "version", "tools.openmsx", "flatpakApp",
            "settingsPath", "--mcp-config", "server/discover", "tools/list",
            "OPENMSX_EXECUTABLE", "OPENMSX_FLATPAK_APP",
            "MSX_DEBUG_SETTINGS", "restart"};
        for (std::size_t j = 0; j < 12; j++) {
          CHECK(setupContent.find(requiredTokens[j]) != std::string::npos);
        }
      }
    }

    json statements = referenceCall(fixture, json::object(), 30);
    json sectionArgs = json::object();
    sectionArgs["section"] = "statements";
    statements = referenceCall(fixture, sectionArgs, 31);
    bool foundPrint = false;
    for (std::size_t i = 0;
         i < statements["result"]["structuredContent"]["entries"].size();
         i++) {
      const json& entry =
          statements["result"]["structuredContent"]["entries"][i];
      CHECK(entry.value("name", "").size() > 0);
      CHECK(entry.value("purpose", "").size() > 0);
      CHECK(entry.value("syntax", "").size() > 0);
      CHECK(entry["parameters"].size() > 0);
      if (entry.value("name", "") == "PRINT") foundPrint = true;
    }
    CHECK(foundPrint);
  }

  TEST_CASE("Reference lookup handles case, aliases, CMD names, and misses") {
    McpTestFixture fixture;

    json printArgs = json::object();
    printArgs["name"] = "print";
    json printResponse = referenceCall(fixture, printArgs, 40);
    const json& printStructured =
        printResponse["result"]["structuredContent"];
    CHECK(printResponse["result"].value("isError", false) == false);
    CHECK(printStructured.value("ok", false) == true);
    CHECK(printStructured.value("section", "") == "lookup");
    REQUIRE(printStructured["entries"].size() == 1);
    CHECK(printStructured["entries"][0].value("name", "") == "PRINT");
    CHECK(printStructured["entries"][0].value("syntax", "").find("PRINT") !=
          std::string::npos);

    json aliasArgs = json::object();
    aliasArgs["name"] = "?";
    aliasArgs["section"] = "statements";
    json aliasResponse = referenceCall(fixture, aliasArgs, 41);
    const json& aliasStructured =
        aliasResponse["result"]["structuredContent"];
    REQUIRE(aliasStructured["entries"].size() == 1);
    CHECK(aliasStructured["entries"][0].value("name", "") == "PRINT");

    json cmdArgs = json::object();
    cmdArgs["name"] = "cmd mtf";
    json cmdResponse = referenceCall(fixture, cmdArgs, 42);
    const json& cmdStructured = cmdResponse["result"]["structuredContent"];
    REQUIRE(cmdStructured["entries"].size() == 1);
    CHECK(cmdStructured["entries"][0].value("name", "") == "MTF");
    CHECK(cmdStructured["entries"][0].value("kind", "") == "specialCommand");

    json functionArgs = json::object();
    functionArgs["name"] = "spc";
    functionArgs["section"] = "functions";
    json functionResponse = referenceCall(fixture, functionArgs, 43);
    CHECK(functionResponse["result"]["structuredContent"]["entries"].size() >=
          1);

    json missArgs = json::object();
    missArgs["name"] = "does-not-exist";
    json missResponse = referenceCall(fixture, missArgs, 44);
    const json& missResult = missResponse["result"];
    CHECK(missResult.value("isError", false) == false);
    const json& missStructured = missResult["structuredContent"];
    CHECK(missStructured.value("ok", true) == false);
    CHECK(missStructured.value("motivo", "") == "reference_not_found");
    CHECK(missStructured.value("detalhe", "").size() > 0);
    CHECK(missStructured.value("dica", "").size() > 0);

    json wrongSection = json::object();
    wrongSection["name"] = "PRINT";
    wrongSection["section"] = "functions";
    json wrongSectionResponse = referenceCall(fixture, wrongSection, 45);
    CHECK(wrongSectionResponse["result"]["structuredContent"].value(
              "motivo", "") == "reference_not_found");
  }

  TEST_CASE("Reference schema validation rejects invalid arguments") {
    McpTestFixture fixture;

    json badSection = json::object();
    badSection["section"] = "not-a-section";
    json badSectionResponse = referenceCall(fixture, badSection, 50);
    CHECK(badSectionResponse["result"].value("isError", false) == false);
    CHECK(badSectionResponse["result"]["structuredContent"].value(
              "motivo", "") == "invalid_arguments");

    json emptyName = json::object();
    emptyName["name"] = "";
    json emptyNameResponse = referenceCall(fixture, emptyName, 51);
    CHECK(emptyNameResponse["result"].value("isError", false) == false);

    json unknownField = json::object();
    unknownField["offset"] = 0;
    json unknownFieldResponse = referenceCall(fixture, unknownField, 52);
    CHECK(unknownFieldResponse["result"].value("isError", false) == false);
  }

  TEST_CASE("Reference output is deterministic and workspace-independent") {
    McpTestFixture first;
    McpTestFixture second;
    second.addText("program.bas", "10 PRINT \"CHANGED\"\n");

    json args = json::object();
    args["section"] = "statements";
    json firstResponse = referenceCall(first, args, 60);
    json secondResponse = referenceCall(second, args, 60);
    CHECK(firstResponse["result"]["structuredContent"] ==
          secondResponse["result"]["structuredContent"]);

    json firstOverview = referenceCall(first, json::object(), 61);
    json secondOverview = referenceCall(first, json::object(), 62);
    CHECK(firstOverview["result"]["structuredContent"] ==
          secondOverview["result"]["structuredContent"]);
    CHECK(first.fs->exists("/ws/program.bas") == false);
  }
}

// NOLINTEND
