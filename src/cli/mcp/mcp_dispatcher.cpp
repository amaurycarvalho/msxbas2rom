#include "mcp_dispatcher.h"

#include <exception>

namespace {

const char kProtocolVersion[] = "2026-07-28";
const char kInstructions[] =
    "Compile with compile_program, inspect with get_symbols or "
    "get_compilation_debug, edit workspace text lines, search with "
    "search_source, and author TinySprite .spr files with get_tiny_sprite, "
    "write_tiny_sprite, and edit_tiny_sprite. Use "
    "get_compilation_debug.resources to discover compiled resource indices "
    "for FILE and SPRITE LOAD. Capture runtime state with "
    "capture_msx_memory, inspect memory with read_msx_memory, and fetch "
    "screenshots with get_msx_screenshot. To configure openMSX, call "
    "get_compiler_reference with section openmsxSetup. Use explicit "
    "compilationId and captureId handles returned by those tools.";

bool validRequestId(const nlohmann::json& id) {
  return id.is_string() || id.is_number() || id.is_null();
}

bool isSupportedLegacyVersion(const std::string& version) {
  return version == "2024-11-05" || version == "2025-03-26" ||
         version == "2025-06-18" || version == kProtocolVersion;
}

nlohmann::json supportedLegacyVersions() {
  nlohmann::json supported = nlohmann::json::array();
  supported.push_back("2024-11-05");
  supported.push_back("2025-03-26");
  supported.push_back("2025-06-18");
  supported.push_back(kProtocolVersion);
  return supported;
}

void adaptLegacyResponse(std::string& response) {
  try {
    nlohmann::json parsed = nlohmann::json::parse(response);
    if (!parsed.is_object() || !parsed.contains("result") ||
        !parsed["result"].is_object()) {
      return;
    }
    parsed["result"].erase("resultType");
    parsed["result"].erase("ttlMs");
    parsed["result"].erase("cacheScope");
    response = parsed.dump();
  } catch (...) {
  }
}

}  // namespace

McpDispatcher::McpDispatcher(std::shared_ptr<McpToolRegistry> toolRegistry,
                             const std::string& name,
                             const std::string& version)
    : registry(toolRegistry),
      serverName(name),
      serverVersion(version),
      protocolMode(ProtocolMode::Undecided),
      legacyClientCapabilities(nlohmann::json::object()) {}

nlohmann::json McpDispatcher::baseMeta() const {
  nlohmann::json serverInfo = nlohmann::json::object();
  serverInfo["name"] = serverName;
  serverInfo["version"] = serverVersion;
  nlohmann::json meta = nlohmann::json::object();
  meta["io.modelcontextprotocol/serverInfo"] = serverInfo;
  return meta;
}

static nlohmann::json jsonRpcResult(const nlohmann::json& id,
                                    const nlohmann::json& result) {
  nlohmann::json response = nlohmann::json::object();
  response["jsonrpc"] = "2.0";
  response["id"] = id;
  response["result"] = result;
  return response;
}

nlohmann::json McpDispatcher::jsonRpcError(
    const nlohmann::json& id, int code, const std::string& message,
    const nlohmann::json& data) const {
  nlohmann::json response = nlohmann::json::object();
  response["jsonrpc"] = "2.0";
  response["id"] = id;
  nlohmann::json error = nlohmann::json::object();
  error["code"] = code;
  error["message"] = message;
  if (!data.is_null()) error["data"] = data;
  response["error"] = error;
  return response;
}

nlohmann::json McpDispatcher::discoverResult() const {
  nlohmann::json result = nlohmann::json::object();
  result["resultType"] = "complete";
  nlohmann::json versions = nlohmann::json::array();
  versions.push_back(kProtocolVersion);
  result["supportedVersions"] = versions;
  nlohmann::json capabilities = nlohmann::json::object();
  capabilities["tools"] = nlohmann::json::object();
  result["capabilities"] = capabilities;
  result["ttlMs"] = 0;
  result["cacheScope"] = "private";
  result["instructions"] = kInstructions;
  result["_meta"] = baseMeta();
  return result;
}

nlohmann::json McpDispatcher::toolsListResult() const {
  nlohmann::json result = nlohmann::json::object();
  result["resultType"] = "complete";
  nlohmann::json list = nlohmann::json::array();

  if (registry) {
    std::vector<McpToolDefinition> definitions = registry->sortedTools();
    for (std::size_t i = 0; i < definitions.size(); i++) {
      const McpToolDefinition& tool = definitions[i];
      nlohmann::json item = nlohmann::json::object();
      item["name"] = tool.name;
      item["title"] = tool.title;
      item["description"] = tool.description;
      item["inputSchema"] = tool.inputSchema;
      nlohmann::json annotations = nlohmann::json::object();
      annotations["readOnlyHint"] = tool.readOnlyHint;
      annotations["destructiveHint"] = tool.destructiveHint;
      annotations["idempotentHint"] = tool.idempotentHint;
      annotations["openWorldHint"] = tool.openWorldHint;
      item["annotations"] = annotations;
      list.push_back(item);
    }
  }

  result["tools"] = list;
  result["ttlMs"] = 0;
  result["cacheScope"] = "private";
  result["_meta"] = baseMeta();
  return result;
}

nlohmann::json McpDispatcher::toolResult(
    const McpToolOutcome& outcome) const {
  nlohmann::json result = nlohmann::json::object();
  result["resultType"] = "complete";

  std::string serialized = outcome.structuredContent.dump(2);
  std::string text = outcome.message;
  if (!text.empty()) text += "\n";
  text += serialized;

  nlohmann::json content = nlohmann::json::array();
  nlohmann::json textBlock = nlohmann::json::object();
  textBlock["type"] = "text";
  textBlock["text"] = text;
  content.push_back(textBlock);
  for (std::size_t i = 0; i < outcome.extraContent.size(); i++) {
    content.push_back(outcome.extraContent[i]);
  }
  result["content"] = content;
  result["structuredContent"] = outcome.structuredContent;
  if (outcome.isError) result["isError"] = true;
  result["_meta"] = baseMeta();
  return result;
}

bool McpDispatcher::handleToolsCall(
    const nlohmann::json& id, const nlohmann::json& params,
    const std::shared_ptr<CancellationToken>& cancellation,
    std::string& response, bool& hasResponse) {
  if (!params.contains("name") || !params["name"].is_string() ||
      params["name"].get<std::string>().empty()) {
    response = jsonRpcError(id, -32602,
                            "Invalid params: tools/call requires a tool name",
                            nlohmann::json())
                   .dump();
    hasResponse = true;
    return true;
  }

  std::string name = params["name"].get<std::string>();
  nlohmann::json arguments = nlohmann::json::object();
  if (params.contains("arguments")) {
    if (!params["arguments"].is_object()) {
      response =
          jsonRpcError(id, -32602,
                       "Invalid params: tool arguments must be an object",
                       nlohmann::json())
              .dump();
      hasResponse = true;
      return true;
    }
    arguments = params["arguments"];
  }

  if (!registry) {
    response = jsonRpcError(id, -32602, "Unknown tool: " + name,
                            nlohmann::json())
                   .dump();
    hasResponse = true;
    return true;
  }

  const McpToolDefinition* tool = registry->find(name);
  if (!tool) {
    response = jsonRpcError(id, -32602, "Unknown tool: " + name,
                            nlohmann::json())
                   .dump();
    hasResponse = true;
    return true;
  }

  std::string validationError;
  if (!registry->validateArguments(*tool, arguments, validationError)) {
    McpToolOutcome outcome;
    outcome.isError = false;
    outcome.message = "Invalid tool arguments";
    outcome.structuredContent["ok"] = false;
    outcome.structuredContent["motivo"] = "invalid_arguments";
    outcome.structuredContent["detalhe"] = validationError;
    outcome.structuredContent["dica"] =
        "Fix the arguments to match the tool input schema.";
    response = jsonRpcResult(id, toolResult(outcome)).dump();
    hasResponse = true;
    return true;
  }

  if (cancellation && cancellation->isCancelled()) {
    hasResponse = false;
    return true;
  }

  McpToolOutcome outcome;
  try {
    outcome = tool->handler(arguments, cancellation);
  } catch (const std::exception& error) {
    outcome = McpToolOutcome();
    outcome.isError = true;
    outcome.message = "Internal tool error";
    outcome.structuredContent["ok"] = false;
    outcome.structuredContent["motivo"] = "internal_error";
    outcome.structuredContent["detalhe"] = error.what();
    outcome.structuredContent["dica"] =
        "Retry the request; if it persists, check server diagnostics on stderr.";
  } catch (...) {
    outcome = McpToolOutcome();
    outcome.isError = true;
    outcome.message = "Internal tool error";
    outcome.structuredContent["ok"] = false;
    outcome.structuredContent["motivo"] = "internal_error";
    outcome.structuredContent["detalhe"] = "Unknown internal failure";
    outcome.structuredContent["dica"] =
        "Retry the request; if it persists, check server diagnostics on stderr.";
  }

  if (cancellation && cancellation->isCancelled()) {
    hasResponse = false;
    return true;
  }

  response = jsonRpcResult(id, toolResult(outcome)).dump();
  hasResponse = true;
  return true;
}

bool McpDispatcher::handleLegacyInitialize(const nlohmann::json& id,
                                           const nlohmann::json& request,
                                           std::string& response) {
  if (!request.contains("params") || !request["params"].is_object()) {
    response = jsonRpcError(id, -32602,
                            "Invalid params: initialize requires a params "
                            "object",
                            nlohmann::json())
                   .dump();
    return true;
  }
  const nlohmann::json& params = request["params"];
  if (!params.contains("protocolVersion") ||
      !params["protocolVersion"].is_string()) {
    response = jsonRpcError(id, -32602,
                            "Invalid params: initialize requires a string "
                            "protocolVersion",
                            nlohmann::json())
                   .dump();
    return true;
  }

  std::string requestedVersion = params["protocolVersion"].get<std::string>();
  if (!isSupportedLegacyVersion(requestedVersion)) {
    nlohmann::json data = nlohmann::json::object();
    data["supported"] = supportedLegacyVersions();
    data["requested"] = requestedVersion;
    response = jsonRpcError(id, -32022, "Unsupported protocol version", data)
                   .dump();
    return true;
  }

  protocolMode = ProtocolMode::Legacy;
  legacyProtocolVersion = requestedVersion;
  if (params.contains("capabilities") && params["capabilities"].is_object()) {
    legacyClientCapabilities = params["capabilities"];
  } else {
    legacyClientCapabilities = nlohmann::json::object();
  }

  nlohmann::json result = nlohmann::json::object();
  result["protocolVersion"] = legacyProtocolVersion;
  nlohmann::json capabilities = nlohmann::json::object();
  capabilities["tools"] = nlohmann::json::object();
  result["capabilities"] = capabilities;
  nlohmann::json serverInfo = nlohmann::json::object();
  serverInfo["name"] = serverName;
  serverInfo["version"] = serverVersion;
  result["serverInfo"] = serverInfo;
  result["instructions"] = kInstructions;
  response = jsonRpcResult(id, result).dump();
  return true;
}

bool McpDispatcher::handleLegacyRequest(
    const nlohmann::json& id, const std::string& method,
    const nlohmann::json& request,
    const std::shared_ptr<CancellationToken>& cancellation,
    std::string& response, bool& hasResponse) {
  if (method == "ping") {
    response = jsonRpcResult(id, nlohmann::json::object()).dump();
    hasResponse = true;
    return true;
  }

  nlohmann::json params = nlohmann::json::object();
  if (request.contains("params")) {
    if (!request["params"].is_object()) {
      response = jsonRpcError(id, -32602,
                              "Invalid params: params must be an object",
                              nlohmann::json())
                     .dump();
      hasResponse = true;
      return true;
    }
    params = request["params"];
  }

  nlohmann::json capabilities = legacyClientCapabilities;
  if (params.contains("_meta") && params["_meta"].is_object()) {
    const char* capabilitiesKey =
        "io.modelcontextprotocol/clientCapabilities";
    if (params["_meta"].contains(capabilitiesKey) &&
        params["_meta"][capabilitiesKey].is_object()) {
      capabilities = params["_meta"][capabilitiesKey];
    }
  }

  nlohmann::json meta = nlohmann::json::object();
  meta["io.modelcontextprotocol/protocolVersion"] = kProtocolVersion;
  meta["io.modelcontextprotocol/clientCapabilities"] = capabilities;
  params["_meta"] = meta;

  bool handled = dispatchCoreRequest(id, method, params, cancellation,
                                     response, hasResponse);
  if (handled && hasResponse) adaptLegacyResponse(response);
  return handled;
}

bool McpDispatcher::dispatchCoreRequest(
    const nlohmann::json& id, const std::string& method,
    const nlohmann::json& params,
    const std::shared_ptr<CancellationToken>& cancellation,
    std::string& response, bool& hasResponse) {
  if (method == "server/discover") {
    response = jsonRpcResult(id, discoverResult()).dump();
    hasResponse = true;
    return true;
  }

  if (method == "tools/list") {
    response = jsonRpcResult(id, toolsListResult()).dump();
    hasResponse = true;
    return true;
  }

  if (method == "tools/call") {
    return handleToolsCall(id, params, cancellation, response, hasResponse);
  }

  response = jsonRpcError(id, -32601, "Method not found: " + method,
                          nlohmann::json())
                 .dump();
  hasResponse = true;
  return true;
}

bool McpDispatcher::handleLine(
    const std::string& line, std::string& response, bool& hasResponse,
    const std::shared_ptr<CancellationToken>& cancellation) {
  response.clear();
  hasResponse = false;

  nlohmann::json request;
  try {
    request = nlohmann::json::parse(line);
  } catch (...) {
    response = jsonRpcError(nlohmann::json(), -32700, "Parse error",
                            nlohmann::json())
                   .dump();
    hasResponse = true;
    return true;
  }

  if (!request.is_object()) {
    response = jsonRpcError(nlohmann::json(), -32600, "Invalid Request",
                            nlohmann::json())
                   .dump();
    hasResponse = true;
    return true;
  }

  bool hasId = request.contains("id");
  nlohmann::json id = hasId ? request["id"] : nlohmann::json();
  if (hasId && !validRequestId(id)) {
    response = jsonRpcError(nlohmann::json(), -32600,
                            "Invalid Request: invalid id", nlohmann::json())
                   .dump();
    hasResponse = true;
    return true;
  }

  if (!request.contains("jsonrpc") || !request["jsonrpc"].is_string() ||
      request["jsonrpc"].get<std::string>() != "2.0" ||
      !request.contains("method") || !request["method"].is_string()) {
    response = jsonRpcError(hasId ? id : nlohmann::json(), -32600,
                            "Invalid Request", nlohmann::json())
                   .dump();
    hasResponse = true;
    return true;
  }

  std::string method = request["method"].get<std::string>();
  if (!hasId) {
    hasResponse = false;
    return true;
  }

  if (method == "initialize") {
    if (protocolMode == ProtocolMode::Modern) {
      response = jsonRpcError(
                     id, -32601,
                     "Method not found: initialize; protocol version " +
                         std::string(kProtocolVersion) +
                         " is supported without an initialize handshake",
                     nlohmann::json())
                     .dump();
      hasResponse = true;
      return true;
    }
    hasResponse = true;
    return handleLegacyInitialize(id, request, response);
  }

  if (protocolMode == ProtocolMode::Legacy) {
    return handleLegacyRequest(id, method, request, cancellation, response,
                               hasResponse);
  }

  if (!request.contains("params") || !request["params"].is_object()) {
    response = jsonRpcError(id, -32602,
                            "Invalid params: params must be an object",
                            nlohmann::json())
                   .dump();
    hasResponse = true;
    return true;
  }

  const nlohmann::json& params = request["params"];
  if (protocolMode == ProtocolMode::Undecided && params.contains("_meta") &&
      params["_meta"].is_object()) {
    protocolMode = ProtocolMode::Modern;
  }
  if (!params.contains("_meta") || !params["_meta"].is_object()) {
    response = jsonRpcError(
                   id, -32602,
                   "Invalid params: params._meta must be an object",
                   nlohmann::json())
                   .dump();
    hasResponse = true;
    return true;
  }

  const nlohmann::json& meta = params["_meta"];
  const char* versionKey = "io.modelcontextprotocol/protocolVersion";
  const char* capabilitiesKey = "io.modelcontextprotocol/clientCapabilities";
  if (!meta.contains(versionKey) || !meta[versionKey].is_string()) {
    response = jsonRpcError(
                   id, -32602,
                   "Invalid params: params._meta must include a string " +
                       std::string(versionKey),
                   nlohmann::json())
                   .dump();
    hasResponse = true;
    return true;
  }
  if (!meta.contains(capabilitiesKey) || !meta[capabilitiesKey].is_object()) {
    response = jsonRpcError(
                   id, -32602,
                   "Invalid params: params._meta must include an object " +
                       std::string(capabilitiesKey),
                   nlohmann::json())
                   .dump();
    hasResponse = true;
    return true;
  }

  std::string requestedVersion = meta[versionKey].get<std::string>();
  if (requestedVersion != kProtocolVersion) {
    nlohmann::json data = nlohmann::json::object();
    nlohmann::json supported = nlohmann::json::array();
    supported.push_back(kProtocolVersion);
    data["supported"] = supported;
    data["requested"] = requestedVersion;
    response = jsonRpcError(id, -32022, "Unsupported protocol version", data)
                   .dump();
    hasResponse = true;
    return true;
  }

  return dispatchCoreRequest(id, method, params, cancellation, response,
                             hasResponse);
}
