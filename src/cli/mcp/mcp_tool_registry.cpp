#include "mcp_tool_registry.h"

#include "mcp_schema.h"

McpToolRegistry::McpToolRegistry() {}

bool McpToolRegistry::add(const McpToolDefinition& tool) {
  if (tool.name.empty() || !tool.handler) return false;
  tools[tool.name] = tool;
  return true;
}

const McpToolDefinition* McpToolRegistry::find(
    const std::string& name) const {
  std::map<std::string, McpToolDefinition>::const_iterator it =
      tools.find(name);
  if (it == tools.end()) return nullptr;
  return &it->second;
}

std::vector<McpToolDefinition> McpToolRegistry::sortedTools() const {
  std::vector<McpToolDefinition> result;
  for (std::map<std::string, McpToolDefinition>::const_iterator it =
           tools.begin();
       it != tools.end(); ++it) {
    result.push_back(it->second);
  }
  return result;
}

bool McpToolRegistry::validateArguments(const McpToolDefinition& tool,
                                        const nlohmann::json& arguments,
                                        std::string& error) const {
  return validateMcpSchema(tool.inputSchema, arguments, "arguments", error);
}
