#include "mcp_server.h"

#include <cstdio>

#include "json.hpp"

McpServer::McpServer(std::shared_ptr<McpStream> mcpStream,
                     std::shared_ptr<McpDispatcher> mcpDispatcher,
                     std::function<void(const std::string&)> logHandler)
    : stream(mcpStream),
      dispatcher(mcpDispatcher),
      logger(logHandler),
      inputClosed(false) {}

std::string McpServer::requestKeyFor(const nlohmann::json& id) {
  return id.dump();
}

void McpServer::log(const std::string& message) const {
  if (logger) {
    logger(message);
  } else {
    std::fprintf(stderr, "%s\n", message.c_str());
  }
}

void McpServer::cancelFromNotification(const std::string& line) {
  nlohmann::json message = nlohmann::json::parse(line, nullptr, false);
  if (message.is_discarded() || !message.is_object() ||
      !message.contains("method") || !message["method"].is_string() ||
      message["method"].get<std::string>() != "notifications/cancelled") {
    return;
  }
  if (!message.contains("params") || !message["params"].is_object()) return;
  const nlohmann::json& params = message["params"];
  const nlohmann::json* requestId = nullptr;
  if (params.contains("requestId")) {
    requestId = &params["requestId"];
  } else if (params.contains("id")) {
    requestId = &params["id"];
  }
  if (!requestId) return;

  std::string key = requestKeyFor(*requestId);
  std::lock_guard<std::mutex> lock(activeMutex);
  std::map<std::string, std::shared_ptr<AtomicCancellationToken> >::iterator
      it = activeTokens.find(key);
  if (it != activeTokens.end()) it->second->cancel();
}

McpServer::WorkItem McpServer::enqueueLine(const std::string& line) {
  WorkItem item;
  item.line = line;
  item.token = std::make_shared<AtomicCancellationToken>();

  nlohmann::json message = nlohmann::json::parse(line, nullptr, false);
  if (!message.is_discarded() && message.is_object() &&
      message.contains("id")) {
    const nlohmann::json& id = message["id"];
    if (id.is_string() || id.is_number()) {
      item.hasRequestKey = true;
      item.requestKey = requestKeyFor(id);
      std::lock_guard<std::mutex> lock(activeMutex);
      activeTokens[item.requestKey] = item.token;
    }
  }

  {
    std::lock_guard<std::mutex> lock(queueMutex);
    queue.push_back(item);
  }
  queueCondition.notify_one();
  return item;
}

void McpServer::workerLoop() {
  while (true) {
    WorkItem item;
    {
      std::unique_lock<std::mutex> lock(queueMutex);
      queueCondition.wait(lock, [this]() {
        return !queue.empty() || inputClosed;
      });
      if (queue.empty() && inputClosed) break;
      item = queue.front();
      queue.pop_front();
    }

    if (item.token && item.token->isCancelled()) {
      if (item.hasRequestKey) {
        std::lock_guard<std::mutex> lock(activeMutex);
        activeTokens.erase(item.requestKey);
      }
      continue;
    }

    std::string response;
    bool hasResponse = false;
    try {
      if (dispatcher) {
        dispatcher->handleLine(item.line, response, hasResponse, item.token);
      }
    } catch (const std::exception& error) {
      log(std::string("MCP internal error: ") + error.what());
      hasResponse = false;
    } catch (...) {
      log("MCP internal unknown error");
      hasResponse = false;
    }

    {
      std::lock_guard<std::mutex> lock(activeMutex);
      bool cancelled = item.token && item.token->isCancelled();
      if (hasResponse && !cancelled && stream) {
        if (!stream->writeLine(response)) {
          log("MCP failed to write response");
        }
      }
      if (item.hasRequestKey) activeTokens.erase(item.requestKey);
    }
  }
}

int McpServer::run() {
  if (!stream || !dispatcher) return 1;

  inputClosed = false;
  std::thread worker(&McpServer::workerLoop, this);

  while (true) {
    std::string line;
    if (!stream->readLine(line)) break;

    nlohmann::json message = nlohmann::json::parse(line, nullptr, false);
    if (!message.is_discarded() && message.is_object() &&
        message.contains("method") && message["method"].is_string() &&
        message["method"].get<std::string>() == "notifications/cancelled") {
      cancelFromNotification(line);
      continue;
    }
    enqueueLine(line);
  }

  {
    std::lock_guard<std::mutex> lock(queueMutex);
    inputClosed = true;
  }
  queueCondition.notify_one();
  worker.join();
  stream->flush();
  return stream->inputError() ? 1 : 0;
}
