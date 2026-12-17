#ifndef MCP_TOOL_REGISTRY_H_INCLUDED
#define MCP_TOOL_REGISTRY_H_INCLUDED

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "cancellation_token.h"
#include "json.hpp"

struct McpToolOutcome {
  bool isError;
  nlohmann::json structuredContent;
  std::string message;
  std::vector<nlohmann::json> extraContent;

  McpToolOutcome() : isError(false), structuredContent(nlohmann::json::object()) {}
};

using McpToolHandler = std::function<McpToolOutcome(
    const nlohmann::json&, const std::shared_ptr<CancellationToken>&)>;

struct McpToolDefinition {
  std::string name;
  std::string title;
  std::string description;
  nlohmann::json inputSchema;
  bool readOnlyHint;
  bool destructiveHint;
  bool idempotentHint;
  bool openWorldHint;
  McpToolHandler handler;

  McpToolDefinition()
      : readOnlyHint(false),
        destructiveHint(false),
        idempotentHint(false),
        openWorldHint(false) {}
};

class McpToolRegistry {
 private:
  std::map<std::string, McpToolDefinition> tools;

 public:
  McpToolRegistry();

  bool add(const McpToolDefinition& tool);
  const McpToolDefinition* find(const std::string& name) const;
  std::vector<McpToolDefinition> sortedTools() const;
  bool validateArguments(const McpToolDefinition& tool,
                         const nlohmann::json& arguments,
                         std::string& error) const;
};

#endif  // MCP_TOOL_REGISTRY_H_INCLUDED
