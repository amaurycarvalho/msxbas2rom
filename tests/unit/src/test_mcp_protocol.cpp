/***
 * @file test_mcp_protocol.cpp
 * @brief MCP JSON-RPC protocol and schema envelope tests
 */

// NOLINTBEGIN

#include <algorithm>
#include <stdexcept>
#include <string>

#include "doctest/doctest.h"
#include "test_mcp_support.h"

using nlohmann::json;

namespace {

bool hasErrorCode(const json& response, int code) {
  return response.contains("error") && response["error"].is_object() &&
         response["error"].value("code", 0) == code;
}

}  // namespace

TEST_SUITE("MCP protocol") {
  TEST_CASE("Discover and tools list return required metadata") {
    McpTestFixture fixture;
    json discover = fixture.request("server/discover", json::object(), 1);
    REQUIRE(discover.contains("result"));
    const json& result = discover["result"];
    CHECK(result.value("resultType", "") == "complete");
    REQUIRE(result.contains("supportedVersions"));
    bool hasVersion = false;
    for (std::size_t i = 0; i < result["supportedVersions"].size(); i++) {
      if (result["supportedVersions"][i] == "2026-07-28") hasVersion = true;
    }
    CHECK(hasVersion);
    CHECK(result.contains("capabilities"));
    CHECK(result.contains("ttlMs"));
    CHECK(result.contains("cacheScope"));
    CHECK(result.value("instructions", "").find("openmsxSetup") !=
          std::string::npos);
    CHECK(result.value("instructions", "").find("get_compiler_reference") !=
          std::string::npos);
    CHECK(result["_meta"]["io.modelcontextprotocol/serverInfo"]["name"] ==
          "msxbas2rom");
    CHECK(result["_meta"]["io.modelcontextprotocol/serverInfo"]["version"] ==
          "test");

    json tools = fixture.request("tools/list", json::object(), 2);
    REQUIRE(tools.contains("result"));
    const json& listResult = tools["result"];
    CHECK(listResult.value("resultType", "") == "complete");
    CHECK(listResult.contains("ttlMs"));
    CHECK(listResult.contains("cacheScope"));
    REQUIRE(listResult["tools"].is_array());
    std::vector<std::string> names;
    for (std::size_t i = 0; i < listResult["tools"].size(); i++) {
      const json& tool = listResult["tools"][i];
      names.push_back(tool.value("name", ""));
      CHECK(tool.contains("title"));
      CHECK(tool.contains("description"));
      CHECK(tool["inputSchema"].value("type", "") == "object");
      CHECK(tool["inputSchema"].value("additionalProperties", true) == false);
      REQUIRE(tool.contains("annotations"));
      CHECK(tool["annotations"].contains("readOnlyHint"));
      CHECK(tool["annotations"].contains("destructiveHint"));
      CHECK(tool["annotations"].contains("idempotentHint"));
      CHECK(tool["annotations"].contains("openWorldHint"));
    }
    std::vector<std::string> sorted = names;
    std::sort(sorted.begin(), sorted.end());
    CHECK(names == sorted);
    CHECK(names.size() == 28);
    CHECK(std::find(names.begin(), names.end(), "get_compiler_reference") !=
          names.end());
    CHECK(std::find(names.begin(), names.end(), "get_tiny_sprite") !=
          names.end());
    CHECK(std::find(names.begin(), names.end(), "write_tiny_sprite") !=
          names.end());
    CHECK(std::find(names.begin(), names.end(), "edit_tiny_sprite") !=
          names.end());
  }

  TEST_CASE("Per-request metadata is required and stateless") {
    McpTestFixture fixture;
    json discover = fixture.request("server/discover", json::object(), 1);
    CHECK(discover.contains("result"));

    json response =
        fixture.dispatchLine(makeMcpRequest("server/discover", json::object(),
                                            2, false).dump());
    REQUIRE(hasErrorCode(response, -32602));

    json params = json::object();
    json meta = json::object();
    meta["io.modelcontextprotocol/protocolVersion"] = "2026-07-28";
    params["_meta"] = meta;
    response = fixture.dispatchLine(
        makeMcpRequest("server/discover", params, 3, false).dump());
    CHECK(hasErrorCode(response, -32602));

    meta = json::object();
    meta["io.modelcontextprotocol/protocolVersion"] = "2026-07-28";
    meta["io.modelcontextprotocol/clientCapabilities"] = "not-an-object";
    params["_meta"] = meta;
    response = fixture.dispatchLine(
        makeMcpRequest("server/discover", params, 4, false).dump());
    CHECK(hasErrorCode(response, -32602));

    json missingParams = makeMcpRequest("server/discover", json::object(), 5);
    missingParams.erase("params");
    response = fixture.dispatchLine(missingParams.dump());
    CHECK(hasErrorCode(response, -32602));
  }

  TEST_CASE("Unsupported version and modern initialize rejection") {
    McpTestFixture fixture;
    json meta = validMcpMeta();
    meta["io.modelcontextprotocol/protocolVersion"] = "2024-11-05";
    json params = json::object();
    params["_meta"] = meta;
    json response = fixture.request("server/discover", params, 1);
    REQUIRE(hasErrorCode(response, -32022));
    CHECK(response["error"]["data"]["requested"] == "2024-11-05");
    bool supported = false;
    for (std::size_t i = 0;
         i < response["error"]["data"]["supported"].size(); i++) {
      if (response["error"]["data"]["supported"][i] == "2026-07-28") {
        supported = true;
      }
    }
    CHECK(supported);

    json initParams = json::object();
    initParams["_meta"] = validMcpMeta();
    response = fixture.request("initialize", initParams, 2);
    REQUIRE(hasErrorCode(response, -32601));
    CHECK(std::string(response["error"]["message"].get<std::string>())
              .find("2026-07-28") != std::string::npos);

    json legacyParams = json::object();
    legacyParams["protocolVersion"] = "2025-06-18";
    legacyParams["capabilities"] = json::object();
    json legacyClient = json::object();
    legacyClient["name"] = "legacy-client";
    legacyClient["version"] = "1";
    legacyParams["clientInfo"] = legacyClient;
    response = fixture.dispatchLine(
        makeMcpRequest("initialize", legacyParams, 3, false).dump());
    REQUIRE(hasErrorCode(response, -32601));
    CHECK(std::string(response["error"]["message"].get<std::string>())
              .find("2026-07-28") != std::string::npos);
  }

  TEST_CASE("Legacy initialize negotiates versions and rejects unsupported ones") {
    const char* versions[] = {"2024-11-05", "2025-03-26", "2025-06-18",
                              "2026-07-28"};
    for (std::size_t i = 0; i < 4; i++) {
      McpTestFixture fixture;
      json params = json::object();
      params["protocolVersion"] = versions[i];
      params["capabilities"] = json::object();
      json response = fixture.dispatchLine(
          makeMcpRequest("initialize", params, 1, false).dump());
      REQUIRE(response.contains("result"));
      const json& result = response["result"];
      CHECK(result.value("protocolVersion", "") == versions[i]);
      REQUIRE(result.contains("capabilities"));
      CHECK(result["capabilities"]["tools"].is_object());
      CHECK(result["serverInfo"].value("name", "") == "msxbas2rom");
      CHECK(result["serverInfo"].value("version", "") == "test");
      CHECK(result.contains("instructions"));
      CHECK(result.contains("resultType") == false);
    }

    McpTestFixture rejected;
    json badParams = json::object();
    badParams["protocolVersion"] = "1999-01-01";
    json response = rejected.dispatchLine(
        makeMcpRequest("initialize", badParams, 1, false).dump());
    REQUIRE(hasErrorCode(response, -32022));
    CHECK(response["error"]["data"]["requested"] == "1999-01-01");
    bool hasModern = false;
    bool hasLegacy = false;
    for (std::size_t i = 0;
         i < response["error"]["data"]["supported"].size(); i++) {
      if (response["error"]["data"]["supported"][i] == "2026-07-28") {
        hasModern = true;
      }
      if (response["error"]["data"]["supported"][i] == "2025-06-18") {
        hasLegacy = true;
      }
    }
    CHECK(hasModern);
    CHECK(hasLegacy);

    json retryParams = json::object();
    retryParams["protocolVersion"] = "2025-06-18";
    json retry = rejected.dispatchLine(
        makeMcpRequest("initialize", retryParams, 2, false).dump());
    CHECK(retry.contains("result"));
  }

  TEST_CASE("Legacy initialize translates tools and notifications stay silent") {
    McpTestFixture fixture;
    fixture.addText("hello.bas", "10 PRINT 1\n20 END\n");

    json initParams = json::object();
    initParams["protocolVersion"] = "2025-06-18";
    initParams["capabilities"] = json::object();
    json init = fixture.dispatchLine(
        makeMcpRequest("initialize", initParams, 1, false).dump());
    REQUIRE(init.contains("result"));

    json notification = json::object();
    notification["jsonrpc"] = "2.0";
    notification["method"] = "notifications/initialized";
    bool hasResponse = true;
    fixture.dispatchLine(notification.dump(), &hasResponse);
    CHECK(hasResponse == false);

    json listRequest = json::object();
    listRequest["jsonrpc"] = "2.0";
    listRequest["id"] = 2;
    listRequest["method"] = "tools/list";
    json list = fixture.dispatchLine(listRequest.dump());
    REQUIRE(list.contains("result"));
    const json& listResult = list["result"];
    REQUIRE(listResult["tools"].is_array());
    CHECK(listResult["tools"].size() == 28);
    CHECK(listResult.contains("resultType") == false);
    CHECK(listResult.contains("ttlMs") == false);
    CHECK(listResult.contains("cacheScope") == false);

    json callParams = json::object();
    callParams["name"] = "get_lines";
    json args = json::object();
    args["path"] = "hello.bas";
    callParams["arguments"] = args;
    json call = fixture.dispatchLine(
        makeMcpRequest("tools/call", callParams, 3, false).dump());
    REQUIRE(call.contains("result"));
    const json& callResult = call["result"];
    CHECK(callResult.value("isError", false) == false);
    CHECK(callResult["structuredContent"].value("ok", false) == true);
    CHECK(callResult["structuredContent"].contains("lines"));
    CHECK(callResult.contains("content"));
    CHECK(callResult.contains("resultType") == false);
    CHECK(callResult.contains("ttlMs") == false);
    CHECK(callResult.contains("cacheScope") == false);

    json missingParams = json::object();
    missingParams["name"] = "get_lines";
    json missingArgs = json::object();
    missingArgs["path"] = "missing.bas";
    missingParams["arguments"] = missingArgs;
    json missing = fixture.dispatchLine(
        makeMcpRequest("tools/call", missingParams, 4, false).dump());
    REQUIRE(missing.contains("result"));
    CHECK(missing["result"].value("isError", false) == false);
    CHECK(missing["result"]["structuredContent"].value("ok", true) == false);
    CHECK(missing["result"]["structuredContent"].value("motivo", "") ==
          "file_not_found");
  }

  TEST_CASE("Legacy state is isolated from modern connections") {
    McpTestFixture modern;
    json discover = modern.request("server/discover", json::object(), 1);
    REQUIRE(discover.contains("result"));

    json initParams = json::object();
    initParams["protocolVersion"] = "2025-06-18";
    json rejected = modern.dispatchLine(
        makeMcpRequest("initialize", initParams, 2, false).dump());
    REQUIRE(hasErrorCode(rejected, -32601));
    CHECK(std::string(rejected["error"]["message"].get<std::string>())
              .find("2026-07-28") != std::string::npos);
    json later = modern.request("server/discover", json::object(), 3);
    CHECK(later.contains("result"));

    McpTestFixture legacy;
    json legacyInit = json::object();
    legacyInit["protocolVersion"] = "2025-06-18";
    json accepted = legacy.dispatchLine(
        makeMcpRequest("initialize", legacyInit, 1, false).dump());
    REQUIRE(accepted.contains("result"));

    McpTestFixture fresh;
    json listParams = json::object();
    json noMeta = fresh.dispatchLine(
        makeMcpRequest("tools/list", listParams, 2, false).dump());
    REQUIRE(hasErrorCode(noMeta, -32602));
  }

  TEST_CASE("Malformed requests and unknown methods keep channel alive") {
    McpTestFixture fixture;
    json malformed = fixture.dispatchLine("{not json");
    CHECK(hasErrorCode(malformed, -32700));

    json invalid = fixture.dispatchLine("{\"jsonrpc\":\"2.0\"}");
    CHECK(hasErrorCode(invalid, -32600));

    json unknownMethod = fixture.request("unknown/method", json::object(), 3);
    CHECK(hasErrorCode(unknownMethod, -32601));

    json toolsParams = json::object();
    toolsParams["name"] = "does_not_exist";
    toolsParams["arguments"] = json::object();
    toolsParams["_meta"] = validMcpMeta();
    json unknownTool = fixture.request("tools/call", toolsParams, 4);
    CHECK(hasErrorCode(unknownTool, -32602));

    json discover = fixture.request("server/discover", json::object(), 5);
    CHECK(discover.contains("result"));
  }

  TEST_CASE("Notifications produce no responses") {
    McpTestFixture fixture;
    json notification = json::object();
    notification["jsonrpc"] = "2.0";
    notification["method"] = "notifications/cancelled";
    json params = json::object();
    params["requestId"] = 99;
    notification["params"] = params;
    bool hasResponse = true;
    fixture.dispatchLine(notification.dump(), &hasResponse);
    CHECK(hasResponse == false);
  }

  TEST_CASE("Tool schema validation is recoverable and internal failures use isError") {
    McpTestFixture fixture;

    json compileArgs = json::object();
    compileArgs["path"] = "program.bas";
    compileArgs["pcode"] = true;
    json response = fixture.callTool("compile_program", compileArgs, 1);
    REQUIRE(response.contains("result"));
    const json& result = response["result"];
    CHECK(result.value("isError", false) == false);
    CHECK(result["structuredContent"].value("ok", true) == false);
    CHECK(result["structuredContent"].value("motivo", "") ==
          "invalid_arguments");
    CHECK(result.contains("structuredContent"));
    CHECK(result.contains("content"));
    CHECK(result["content"][0].value("type", "") == "text");
    CHECK(result.contains("_meta"));

    auto registry = std::make_shared<McpToolRegistry>();
    McpToolDefinition tool;
    tool.name = "explode";
    tool.title = "Explode";
    tool.description = "Test internal failure";
    tool.inputSchema = json::parse(
        "{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}");
    tool.handler = [](const json&,
                      const std::shared_ptr<CancellationToken>&)
        -> McpToolOutcome { throw std::runtime_error("boom"); };
    REQUIRE(registry->add(tool) == true);
    McpDispatcher dispatcher(registry, "msxbas2rom", "test");
    std::string out;
    bool has = false;
    dispatcher.handleLine(makeMcpToolCall("explode", json::object()).dump(), out,
                          has, nullptr);
    REQUIRE(has == true);
    json explodeResponse = json::parse(out);
    CHECK(explodeResponse["result"].value("isError", false) == true);
    CHECK(explodeResponse["result"]["structuredContent"].value("motivo", "") ==
          "internal_error");

    dispatcher.handleLine(
        makeMcpRequest("server/discover", json::object(), 7).dump(), out, has,
        nullptr);
    REQUIRE(has == true);
    CHECK(json::parse(out).contains("result"));
  }
}

// NOLINTEND
