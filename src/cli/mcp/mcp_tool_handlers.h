#ifndef MCP_TOOL_HANDLERS_H_INCLUDED
#define MCP_TOOL_HANDLERS_H_INCLUDED

#include <memory>

class CompilationOptionsMapper;
class CompilerReferenceCatalog;
class CompilationSnapshotStore;
class DebugCaptureRunner;
class DebugCaptureStore;
class KernelImage;
class KernelModuleLibrary;
class McpToolRegistry;
class MsxDebugCaptureService;
class MsxMemoryReader;
class MtfService;
class ResourceContentSource;
class RomWriter;
class SnapshotStalenessChecker;
class SourceResolver;
class SourceSearchService;
class SymbolOutputSink;
class TinySpriteService;
class WorkspaceFileSystem;
class WorkspacePathResolver;
class WorkspaceService;

struct McpToolDependencies {
  std::shared_ptr<WorkspaceFileSystem> workspaceFileSystem;
  std::shared_ptr<WorkspacePathResolver> workspaceResolver;
  std::shared_ptr<WorkspaceService> workspaceService;
  std::shared_ptr<SourceSearchService> searchService;
  std::shared_ptr<CompilationSnapshotStore> snapshotStore;
  std::shared_ptr<SnapshotStalenessChecker> stalenessChecker;
  std::shared_ptr<CompilationOptionsMapper> optionsMapper;
  std::shared_ptr<CompilerReferenceCatalog> referenceCatalog;
  std::shared_ptr<SourceResolver> sourceResolver;
  std::shared_ptr<KernelImage> kernelImage;
  std::shared_ptr<ResourceContentSource> resourceContentSource;
  std::shared_ptr<SymbolOutputSink> symbolOutputSink;
  std::shared_ptr<RomWriter> romWriter;
  std::shared_ptr<KernelModuleLibrary> moduleLibrary;
  std::shared_ptr<DebugCaptureRunner> debugCaptureRunner;
  std::shared_ptr<DebugCaptureStore> debugCaptureStore;
  std::shared_ptr<MsxDebugCaptureService> debugCaptureService;
  std::shared_ptr<MsxMemoryReader> memoryReader;
  std::shared_ptr<TinySpriteService> tinySpriteService;
  std::shared_ptr<MtfService> mtfService;
};

class McpToolHandlers {
 private:
  McpToolDependencies deps;

 public:
  explicit McpToolHandlers(const McpToolDependencies& dependencies);

  void registerTools(McpToolRegistry& registry);
};

#endif  // MCP_TOOL_HANDLERS_H_INCLUDED
