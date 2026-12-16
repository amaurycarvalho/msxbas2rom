#ifndef MSX_DEBUG_CAPTURE_SERVICE_H_INCLUDED
#define MSX_DEBUG_CAPTURE_SERVICE_H_INCLUDED

#include <memory>
#include <string>
#include <vector>

#include "debug_capture_store.h"
#include "debug_capture_types.h"
#include "msx_memory_reader.h"
#include "workspace_file_system.h"
#include "workspace_path_resolver.h"

class MsxDebugCaptureService {
 private:
  std::shared_ptr<WorkspaceFileSystem> fs;
  std::shared_ptr<WorkspacePathResolver> resolver;
  std::shared_ptr<DebugCaptureRunner> runner;
  std::shared_ptr<DebugCaptureStore> store;
  std::shared_ptr<MsxMemoryReader> memoryReader;

  bool normalizeOptions(const DebugCaptureOptions& input,
                        DebugCaptureOptions& normalized,
                        DebugCaptureError& error) const;
  bool loadSnapshot(const std::string& captureId,
                    std::shared_ptr<DebugCaptureSnapshot>& snapshot,
                    DebugCaptureError& error) const;
  bool readExpectedArtifact(const std::string& canonicalRomPath,
                            const std::string& kind, bool required,
                            DebugCaptureArtifact* artifact,
                            std::vector<unsigned char>* bytes,
                            DebugCaptureError& error) const;
  bool buildSnapshot(const DebugCaptureExecutionRequest& request,
                     const DebugCaptureExecutionResult& execution,
                     DebugCaptureSnapshot& snapshot,
                     DebugCaptureError& error) const;

 public:
  MsxDebugCaptureService(
      std::shared_ptr<WorkspaceFileSystem> fileSystem,
      std::shared_ptr<WorkspacePathResolver> pathResolver,
      std::shared_ptr<DebugCaptureRunner> captureRunner,
      std::shared_ptr<DebugCaptureStore> captureStore,
      std::shared_ptr<MsxMemoryReader> reader);

  bool capture(const std::string& path, const DebugCaptureOptions& options,
               const std::shared_ptr<CancellationToken>& cancellation,
               DebugCaptureSnapshot& snapshot, DebugCaptureError& error);

  bool readMemory(const std::string& captureId, const std::string& region,
                  bool hasAddress, int address, bool hasLength, int length,
                  MsxMemoryReadResult& result, DebugCaptureError& error);

  bool readScreenshot(const std::string& captureId,
                      std::vector<unsigned char>& bytes,
                      DebugCaptureSnapshot& snapshot,
                      DebugCaptureError& error);
};

#endif  // MSX_DEBUG_CAPTURE_SERVICE_H_INCLUDED
