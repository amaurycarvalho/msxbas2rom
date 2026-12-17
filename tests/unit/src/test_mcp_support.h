/***
 * @file test_mcp_support.h
 * @brief In-memory MCP server fixture for unit tests
 */

#ifndef TEST_MCP_SUPPORT_H_INCLUDED
#define TEST_MCP_SUPPORT_H_INCLUDED

#include <functional>
#include <memory>
#include <string>

#include "compilation_options_mapper.h"
#include "compilation_snapshot_store.h"
#include "compiler_reference_catalog.h"
#include "debug_capture_store.h"
#include "debug_capture_types.h"
#include "in_memory_resource_content_source.h"
#include "in_memory_rom_writer.h"
#include "in_memory_symbol_output_sink.h"
#include "in_memory_workspace_file_system.h"
#include "json.hpp"
#include "mcp_dispatcher.h"
#include "mcp_tool_handlers.h"
#include "mcp_tool_registry.h"
#include "msx_debug_capture_service.h"
#include "msx_memory_reader.h"
#include "mtf_service.h"
#include "snapshot_staleness_checker.h"
#include "source_search_service.h"
#include "test_support.h"
#include "tiny_sprite_service.h"
#include "workspace_path_resolver.h"
#include "workspace_resource_content_source.h"
#include "workspace_service.h"
#include "workspace_source_resolver.h"

inline nlohmann::json validMcpMeta() {
  nlohmann::json meta = nlohmann::json::object();
  meta["io.modelcontextprotocol/protocolVersion"] = "2026-07-28";
  meta["io.modelcontextprotocol/clientCapabilities"] = nlohmann::json::object();
  return meta;
}

inline nlohmann::json makeMcpRequest(const std::string& method,
                                     const nlohmann::json& params,
                                     const nlohmann::json& id,
                                     bool addMeta = true) {
  nlohmann::json request = nlohmann::json::object();
  request["jsonrpc"] = "2.0";
  request["id"] = id;
  request["method"] = method;
  nlohmann::json requestParams = params;
  if (addMeta && requestParams.is_object() &&
      !requestParams.contains("_meta")) {
    requestParams["_meta"] = validMcpMeta();
  }
  request["params"] = requestParams;
  return request;
}

inline nlohmann::json makeMcpToolCall(const std::string& name,
                                      const nlohmann::json& arguments,
                                      const nlohmann::json& id = 1) {
  nlohmann::json params = nlohmann::json::object();
  params["name"] = name;
  params["arguments"] = arguments;
  params["_meta"] = validMcpMeta();
  return makeMcpRequest("tools/call", params, id);
}

class TestDebugCaptureRunner : public DebugCaptureRunner {
 public:
  int calls;
  DebugCaptureExecutionRequest lastRequest;
  std::function<bool(const DebugCaptureExecutionRequest&,
                     const std::shared_ptr<CancellationToken>&,
                     DebugCaptureExecutionResult&)>
      handler;

  TestDebugCaptureRunner() : calls(0) {}

  bool execute(
      const DebugCaptureExecutionRequest& request,
      const std::shared_ptr<CancellationToken>& cancellation,
      DebugCaptureExecutionResult& result) override {
    calls++;
    lastRequest = request;
    if (handler) return handler(request, cancellation, result);
    result.success = false;
    result.errorCode = "emulator_failed";
    result.errorMessage = "Test debug runner has no handler";
    return false;
  }
};

struct McpTestFixture {
  std::shared_ptr<InMemoryWorkspaceFileSystem> fs;
  std::shared_ptr<WorkspacePathResolver> resolver;
  std::shared_ptr<WorkspaceService> workspaceService;
  std::shared_ptr<TinySpriteService> tinySpriteService;
  std::shared_ptr<MtfService> mtfService;
  std::shared_ptr<SourceSearchService> searchService;
  std::shared_ptr<CompilerReferenceCatalog> referenceCatalog;
  std::shared_ptr<CompilationSnapshotStore> snapshotStore;
  std::shared_ptr<SnapshotStalenessChecker> stalenessChecker;
  std::shared_ptr<CompilationOptionsMapper> optionsMapper;
  std::shared_ptr<WorkspaceSourceResolver> sourceResolver;
  std::shared_ptr<WorkspaceResourceContentSource> resourceContent;
  std::shared_ptr<InMemorySymbolOutputSink> symbolSink;
  std::shared_ptr<InMemoryRomWriter> romWriter;
  std::shared_ptr<TestDebugCaptureRunner> debugCaptureRunner;
  std::shared_ptr<DebugCaptureStore> debugCaptureStore;
  std::shared_ptr<MsxMemoryReader> memoryReader;
  std::shared_ptr<MsxDebugCaptureService> debugCaptureService;
  std::shared_ptr<McpToolRegistry> registry;
  std::shared_ptr<McpDispatcher> dispatcher;
  std::shared_ptr<McpToolHandlers> handlers;

  McpTestFixture() {
    fs = std::make_shared<InMemoryWorkspaceFileSystem>();
    fs->addDirectory("/ws");
    resolver = std::make_shared<WorkspacePathResolver>(fs);
    WorkspaceError error;
    resolver->initialize("/ws", error);
    workspaceService = std::make_shared<WorkspaceService>(fs, resolver);
    tinySpriteService =
        std::make_shared<TinySpriteService>(fs, resolver);
    mtfService = std::make_shared<MtfService>(fs, resolver);
    searchService = std::make_shared<SourceSearchService>(fs, resolver);
    referenceCatalog = std::make_shared<CompilerReferenceCatalog>();
    snapshotStore = std::make_shared<CompilationSnapshotStore>();
    stalenessChecker =
        std::make_shared<SnapshotStalenessChecker>(fs, resolver);
    optionsMapper =
        std::make_shared<CompilationOptionsMapper>(fs, resolver);
    sourceResolver =
        std::make_shared<WorkspaceSourceResolver>(fs, resolver);
    resourceContent =
        std::make_shared<WorkspaceResourceContentSource>(fs, resolver);
    symbolSink = std::make_shared<InMemorySymbolOutputSink>();
    romWriter = std::make_shared<InMemoryRomWriter>();
    debugCaptureRunner = std::make_shared<TestDebugCaptureRunner>();
    debugCaptureStore = std::make_shared<DebugCaptureStore>();
    memoryReader = std::make_shared<MsxMemoryReader>(fs);
    debugCaptureService = std::make_shared<MsxDebugCaptureService>(
        fs, resolver, debugCaptureRunner, debugCaptureStore, memoryReader);

    McpToolDependencies deps;
    deps.workspaceFileSystem = fs;
    deps.workspaceResolver = resolver;
    deps.workspaceService = workspaceService;
    deps.tinySpriteService = tinySpriteService;
    deps.mtfService = mtfService;
    deps.searchService = searchService;
    deps.referenceCatalog = referenceCatalog;
    deps.snapshotStore = snapshotStore;
    deps.stalenessChecker = stalenessChecker;
    deps.optionsMapper = optionsMapper;
    deps.sourceResolver = sourceResolver;
    deps.kernelImage = makeTestKernelImage();
    deps.resourceContentSource = resourceContent;
    deps.symbolOutputSink = symbolSink;
    deps.romWriter = romWriter;
    deps.moduleLibrary = nullptr;
    deps.debugCaptureRunner = debugCaptureRunner;
    deps.debugCaptureStore = debugCaptureStore;
    deps.debugCaptureService = debugCaptureService;
    deps.memoryReader = memoryReader;

    registry = std::make_shared<McpToolRegistry>();
    handlers = std::make_shared<McpToolHandlers>(deps);
    handlers->registerTools(*registry);
    dispatcher =
        std::make_shared<McpDispatcher>(registry, "msxbas2rom", "test");
  }

  std::string path(const std::string& relative) const {
    return relative == "." ? "/ws" : "/ws/" + relative;
  }

  void addText(const std::string& relative, const std::string& content) {
    fs->addTextFile(path(relative), content);
  }

  void addBinary(const std::string& relative,
                 const std::vector<unsigned char>& content) {
    fs->addBinaryFile(path(relative), content);
  }

  nlohmann::json dispatchLine(const std::string& line,
                              bool* hasResponse = nullptr) {
    std::string response;
    bool has = false;
    dispatcher->handleLine(line, response, has, nullptr);
    if (hasResponse) *hasResponse = has;
    if (!has) return nlohmann::json();
    return nlohmann::json::parse(response);
  }

  nlohmann::json request(const std::string& method,
                         const nlohmann::json& params,
                         const nlohmann::json& id = 1,
                         bool* hasResponse = nullptr) {
    return dispatchLine(makeMcpRequest(method, params, id).dump(),
                        hasResponse);
  }

  nlohmann::json callTool(const std::string& name,
                          const nlohmann::json& arguments,
                          const nlohmann::json& id = 1,
                          bool* hasResponse = nullptr) {
    return dispatchLine(makeMcpToolCall(name, arguments, id).dump(),
                        hasResponse);
  }
};

#endif  // TEST_MCP_SUPPORT_H_INCLUDED
