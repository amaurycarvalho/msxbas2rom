#ifndef MCP_SERVER_H_INCLUDED
#define MCP_SERVER_H_INCLUDED

#include <condition_variable>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "atomic_cancellation_token.h"
#include "mcp_dispatcher.h"
#include "mcp_stream.h"

class McpServer {
 private:
  struct WorkItem {
    std::string line;
    std::shared_ptr<AtomicCancellationToken> token;
    std::string requestKey;
    bool hasRequestKey;

    WorkItem() : hasRequestKey(false) {}
  };

  std::shared_ptr<McpStream> stream;
  std::shared_ptr<McpDispatcher> dispatcher;
  std::function<void(const std::string&)> logger;

  std::mutex queueMutex;
  std::condition_variable queueCondition;
  std::deque<WorkItem> queue;
  bool inputClosed;

  std::mutex activeMutex;
  std::map<std::string, std::shared_ptr<AtomicCancellationToken> >
      activeTokens;

  static std::string requestKeyFor(const nlohmann::json& id);
  void log(const std::string& message) const;
  void workerLoop();
  void cancelFromNotification(const std::string& line);
  WorkItem enqueueLine(const std::string& line);

 public:
  McpServer(std::shared_ptr<McpStream> mcpStream,
            std::shared_ptr<McpDispatcher> mcpDispatcher,
            std::function<void(const std::string&)> logHandler = nullptr);

  int run();
};

#endif  // MCP_SERVER_H_INCLUDED
