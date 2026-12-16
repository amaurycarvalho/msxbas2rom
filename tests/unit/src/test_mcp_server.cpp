/***
 * @file test_mcp_server.cpp
 * @brief MCP server threading, cancellation, and EOF lifecycle tests
 */

// NOLINTBEGIN

#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "doctest/doctest.h"
#include "json.hpp"
#include "mcp_server.h"
#include "test_mcp_support.h"

using nlohmann::json;

namespace {

class ScriptedStream : public McpStream {
 private:
  std::vector<std::string> inputLines;
  std::size_t index;
  std::function<void(std::size_t)> beforeRead;
  std::vector<std::string> outputs;
  bool errorFlag;

 public:
  ScriptedStream(const std::vector<std::string>& lines,
                 std::function<void(std::size_t)> hook = nullptr)
      : inputLines(lines), index(0), beforeRead(hook), errorFlag(false) {}

  bool readLine(std::string& line) override {
    if (beforeRead) beforeRead(index);
    if (index >= inputLines.size()) return false;
    line = inputLines[index++];
    return true;
  }

  bool writeLine(const std::string& line) override {
    outputs.push_back(line);
    return true;
  }

  bool inputError() const override { return errorFlag; }
  const std::vector<std::string>& lines() const { return outputs; }
};

void ignoreLog(const std::string&) {}

}  // namespace

TEST_SUITE("MCP server lifecycle") {
  TEST_CASE("stdin EOF drains received requests and exits cleanly") {
    McpTestFixture fixture;
    std::vector<std::string> lines;
    lines.push_back(
        makeMcpRequest("server/discover", json::object(), 1).dump());
    lines.push_back(makeMcpRequest("tools/list", json::object(), 2).dump());

    auto stream = std::make_shared<ScriptedStream>(lines);
    McpServer server(stream, fixture.dispatcher, ignoreLog);
    CHECK(server.run() == 0);
    REQUIRE(stream->lines().size() == 2);
    json first = json::parse(stream->lines()[0]);
    json second = json::parse(stream->lines()[1]);
    CHECK(first.value("id", 0) == 1);
    CHECK(first.contains("result"));
    CHECK(second.value("id", 0) == 2);
    CHECK(second.contains("result"));
  }

  TEST_CASE("Cancellation suppresses response and server keeps serving") {
    std::atomic<bool> started(false);
    auto registry = std::make_shared<McpToolRegistry>();

    McpToolDefinition waitTool;
    waitTool.name = "wait_for_cancel";
    waitTool.title = "Wait";
    waitTool.description = "Wait until cancellation";
    waitTool.inputSchema = json::parse(
        "{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}");
    waitTool.handler = [&started](
                           const json&,
                           const std::shared_ptr<CancellationToken>& token) {
      started.store(true);
      while (!token || !token->isCancelled()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
      }
      McpToolOutcome outcome;
      outcome.structuredContent["ok"] = true;
      return outcome;
    };
    REQUIRE(registry->add(waitTool) == true);
    auto dispatcher =
        std::make_shared<McpDispatcher>(registry, "msxbas2rom", "test");

    json waitCall = makeMcpToolCall("wait_for_cancel", json::object(), 10);
    json notification = json::object();
    notification["jsonrpc"] = "2.0";
    notification["method"] = "notifications/cancelled";
    json cancelParams = json::object();
    cancelParams["requestId"] = 10;
    notification["params"] = cancelParams;
    json discover =
        makeMcpRequest("server/discover", json::object(), 11);

    std::vector<std::string> lines;
    lines.push_back(waitCall.dump());
    lines.push_back(notification.dump());
    lines.push_back(discover.dump());

    auto stream = std::make_shared<ScriptedStream>(
        lines,
        [&started](std::size_t readIndex) {
          if (readIndex == 1) {
            for (int i = 0; i < 5000 && !started.load(); i++) {
              std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
          }
        });
    McpServer server(stream, dispatcher, ignoreLog);
    CHECK(server.run() == 0);
    REQUIRE(stream->lines().size() == 1);
    json response = json::parse(stream->lines()[0]);
    CHECK(response.value("id", 0) == 11);
    CHECK(response.contains("result"));
  }
}

// NOLINTEND
