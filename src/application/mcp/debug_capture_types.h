#ifndef DEBUG_CAPTURE_TYPES_H_INCLUDED
#define DEBUG_CAPTURE_TYPES_H_INCLUDED

#include <cstddef>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "cancellation_token.h"

struct DebugCaptureBreakpoint {
  std::string label;
  int address;
  bool hasCondition;
  std::string conditionKind;
  int conditionBlock;

  DebugCaptureBreakpoint()
      : address(0),
        hasCondition(false),
        conditionBlock(0) {}
};

struct DebugInputEvent {
  double time;
  std::string kind;
  std::string text;
  std::string key;
  double duration;
  std::string direction;
  std::string state;
  std::string button;

  DebugInputEvent() : time(0.0), duration(0.1) {}
};

struct DebugVramOptions {
  bool enabled;
  bool full;
  int start;
  int length;

  DebugVramOptions() : enabled(false), full(true), start(0), length(-1) {}
};

struct DebugCaptureOptions {
  std::string machine;
  double delaySeconds;
  bool screenshot;
  std::string screenshotMode;
  DebugVramOptions vram;
  std::vector<DebugCaptureBreakpoint> breakpoints;
  std::vector<DebugInputEvent> input;
  bool accelerate;
  std::string throttle;
  bool includeCpuRegisters;
  int timeoutSeconds;
  bool waitForProgramStart;
  bool hasProgramStartAddress;
  int programStartAddress;
  double programStartTimeoutSeconds;

  DebugCaptureOptions()
      : machine("Sharp_HB-8000_1.2"),
        delaySeconds(5.0),
        screenshot(true),
        screenshotMode("scaled"),
        accelerate(false),
        includeCpuRegisters(false),
        timeoutSeconds(120),
        waitForProgramStart(true),
        hasProgramStartAddress(false),
        programStartAddress(0),
        programStartTimeoutSeconds(30.0) {}
};

struct DebugCaptureError {
  std::string code;
  std::string message;
  std::string hint;

  DebugCaptureError() {}
  DebugCaptureError(const std::string& errorCode,
                    const std::string& errorMessage,
                    const std::string& errorHint = "")
      : code(errorCode), message(errorMessage), hint(errorHint) {}
};

struct DebugRegisterValue {
  std::string name;
  int value;

  DebugRegisterValue() : value(0) {}
  DebugRegisterValue(const std::string& registerName, int registerValue)
      : name(registerName), value(registerValue) {}
};

struct DebugCaptureArtifact {
  std::string kind;
  std::string canonicalPath;
  std::string relativePath;
  std::string revision;
  std::size_t size;

  DebugCaptureArtifact() : size(0) {}
};

struct DebugCaptureMetadata {
  std::string trigger;
  double emulatedTime;
  std::string machine;
  int ramSize;
  int vramStart;
  int vramLength;
  int vramPhysicalSize;
  bool screenshot;
  std::string screenshotMode;
  bool hasCpuRegisters;
  std::vector<DebugRegisterValue> registers;
  std::string programStartStatus;
  int programStartAddress;
  double programStartTime;

  DebugCaptureMetadata()
      : emulatedTime(0.0),
        ramSize(0),
        vramStart(0),
        vramLength(0),
        vramPhysicalSize(0),
        screenshot(false),
        hasCpuRegisters(false),
        programStartAddress(-1),
        programStartTime(-1.0) {}
};

struct DebugCaptureExecutionRequest {
  std::string romPath;
  std::string romBaseName;
  std::string romRelativePath;
  DebugCaptureOptions options;

  DebugCaptureExecutionRequest() {}
};

struct DebugCaptureExecutionResult {
  bool success;
  bool timedOut;
  bool cancelled;
  int exitCode;
  std::string trigger;
  double emulatedTime;
  std::string machine;
  int ramSize;
  int vramStart;
  int vramLength;
  int vramPhysicalSize;
  bool screenshot;
  std::string screenshotMode;
  bool hasCpuRegisters;
  std::vector<unsigned char> cpuRegisters;
  std::string logTail;
  std::string errorCode;
  std::string errorMessage;
  std::string errorHint;
  std::string programStartStatus;
  int programStartAddress;
  double programStartTime;
  int programCounter;

  DebugCaptureExecutionResult()
      : success(false),
        timedOut(false),
        cancelled(false),
        exitCode(-1),
        emulatedTime(0.0),
        ramSize(0),
        vramStart(0),
        vramLength(0),
        vramPhysicalSize(0),
        screenshot(false),
        hasCpuRegisters(false),
        programStartAddress(-1),
        programStartTime(-1.0),
        programCounter(-1) {}
};

class DebugCaptureRunner {
 public:
  virtual ~DebugCaptureRunner() {}

  virtual bool execute(
      const DebugCaptureExecutionRequest& request,
      const std::shared_ptr<CancellationToken>& cancellation,
      DebugCaptureExecutionResult& result) = 0;
};

struct DebugCaptureSnapshot {
  std::string id;
  DebugCaptureMetadata metadata;
  std::map<std::string, DebugCaptureArtifact> artifacts;
  long long createdAt;

  DebugCaptureSnapshot() : createdAt(0) {}
};

#endif  // DEBUG_CAPTURE_TYPES_H_INCLUDED
