#ifndef MCP_DISPATCHER_H_INCLUDED
#define MCP_DISPATCHER_H_INCLUDED

#include <memory>
#include <string>

#include "cancellation_token.h"
#include "mcp_tool_registry.h"
#include "json.hpp"

class McpDispatcher {
 private:
  std::shared_ptr<McpToolRegistry> registry;
  std::string serverName;
  std::string serverVersion;

  nlohmann::json baseMeta() const;
  nlohmann::json discoverResult() const;
  nlohmann::json toolsListResult() const;
  nlohmann::json toolResult(const McpToolOutcome& outcome) const;
  nlohmann::json jsonRpcError(const nlohmann::json& id, int code,
                              const std::string& message,
                              const nlohmann::json& data) const;

  bool handleToolsCall(const nlohmann::json& id,
                       const nlohmann::json& params,
                       const std::shared_ptr<CancellationToken>& cancellation,
                       std::string& response, bool& hasResponse);

 public:
  McpDispatcher(std::shared_ptr<McpToolRegistry> toolRegistry,
                const std::string& name, const std::string& version);

  bool handleLine(const std::string& line, std::string& response,
                  bool& hasResponse,
                  const std::shared_ptr<CancellationToken>& cancellation);
};

#endif  // MCP_DISPATCHER_H_INCLUDED
