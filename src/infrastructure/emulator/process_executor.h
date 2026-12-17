#ifndef PROCESS_EXECUTOR_H_INCLUDED
#define PROCESS_EXECUTOR_H_INCLUDED

#include <memory>
#include <string>
#include <vector>

#include "cancellation_token.h"

struct ProcessRequest {
  std::vector<std::string> argv;
  std::string workingDirectory;
  std::string logPath;
  int timeoutSeconds;

  ProcessRequest() : timeoutSeconds(120) {}
};

struct ProcessResult {
  bool started;
  bool timedOut;
  bool cancelled;
  int exitCode;
  std::string error;
  std::string logText;

  ProcessResult()
      : started(false),
        timedOut(false),
        cancelled(false),
        exitCode(-1) {}
};

class SystemProcessExecutor {
 public:
  ProcessResult run(
      const ProcessRequest& request,
      const std::shared_ptr<CancellationToken>& cancellation) const;
};

#endif  // PROCESS_EXECUTOR_H_INCLUDED
