#ifndef MCP_SCHEMA_H_INCLUDED
#define MCP_SCHEMA_H_INCLUDED

#include <string>

#include "json.hpp"

bool validateMcpSchema(const nlohmann::json& schema,
                       const nlohmann::json& value, const std::string& path,
                       std::string& error);

#endif  // MCP_SCHEMA_H_INCLUDED
