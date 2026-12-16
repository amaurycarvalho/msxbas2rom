#ifndef OPENMSX_CAPTURE_RUNNER_H_INCLUDED
#define OPENMSX_CAPTURE_RUNNER_H_INCLUDED

#include <memory>
#include <string>

#include "debug_capture_types.h"
#include "openmsx_launcher_config.h"
#include "process_executor.h"

class OpenMsxCaptureRunner : public DebugCaptureRunner {
 private:
  OpenMsxLauncherConfig config;
  SystemProcessExecutor processExecutor;

 public:
  explicit OpenMsxCaptureRunner(const OpenMsxLauncherConfig& launcherConfig);

  bool execute(
      const DebugCaptureExecutionRequest& request,
      const std::shared_ptr<CancellationToken>& cancellation,
      DebugCaptureExecutionResult& result) override;
};

#endif  // OPENMSX_CAPTURE_RUNNER_H_INCLUDED
