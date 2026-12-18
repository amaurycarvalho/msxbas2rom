#include "msx_debug_capture_service.h"

#include <cctype>
#include <cmath>
#include <map>
#include <vector>

#include "debug_capture_paths.h"
#include "source_revision.h"

namespace {

bool isSafeMachineName(const std::string& machine) {
  if (machine.empty()) return false;
  for (std::size_t i = 0; i < machine.size(); i++) {
    unsigned char c = static_cast<unsigned char>(machine[i]);
    bool valid = std::isalnum(c) != 0 || c == '_' || c == '.' || c == '+' ||
                 c == '-';
    if (!valid) return false;
  }
  return true;
}

bool containsControlCharacter(const std::string& value) {
  for (std::size_t i = 0; i < value.size(); i++) {
    unsigned char c = static_cast<unsigned char>(value[i]);
    if (c < 0x20 || c == 0x7F) return true;
  }
  return false;
}

std::string lowerString(const std::string& value) {
  std::string lowered;
  lowered.reserve(value.size());
  for (std::size_t i = 0; i < value.size(); i++) {
    lowered.push_back(
        static_cast<char>(std::tolower(static_cast<unsigned char>(value[i]))));
  }
  return lowered;
}

std::string upperString(const std::string& value) {
  std::string upper;
  upper.reserve(value.size());
  for (std::size_t i = 0; i < value.size(); i++) {
    upper.push_back(
        static_cast<char>(std::toupper(static_cast<unsigned char>(value[i]))));
  }
  return upper;
}

bool isFiniteNonNegative(double value) {
  return std::isfinite(value) && value >= 0.0;
}

bool isSupportedKeyName(const std::string& key) {
  if (key.size() == 1) {
    unsigned char c = static_cast<unsigned char>(key[0]);
    return c >= 0x20 && c <= 0x7E;
  }
  std::string upper = upperString(key);
  return upper == "SPACE" || upper == "RETURN" || upper == "ENTER" ||
         upper == "BACKSPACE" || upper == "TAB" || upper == "ESC" ||
         upper == "ESCAPE" || upper == "UP" || upper == "DOWN" ||
         upper == "LEFT" || upper == "RIGHT" || upper == "SHIFT" ||
         upper == "CTRL" || upper == "GRAPH" || upper == "CAPS";
}

std::string stateOrEmpty(const std::string& value) { return lowerString(value); }

}  // namespace

MsxDebugCaptureService::MsxDebugCaptureService(
    std::shared_ptr<WorkspaceFileSystem> fileSystem,
    std::shared_ptr<WorkspacePathResolver> pathResolver,
    std::shared_ptr<DebugCaptureRunner> captureRunner,
    std::shared_ptr<DebugCaptureStore> captureStore,
    std::shared_ptr<MsxMemoryReader> reader)
    : fs(fileSystem),
      resolver(pathResolver),
      runner(captureRunner),
      store(captureStore),
      memoryReader(reader) {}

bool MsxDebugCaptureService::normalizeOptions(
    const DebugCaptureOptions& input, DebugCaptureOptions& normalized,
    DebugCaptureError& error) const {
  normalized = input;

  if (!isSafeMachineName(normalized.machine)) {
    error = DebugCaptureError(
        "invalid_machine", "Machine name is not a valid identifier",
        "Use an openMSX machine name containing letters, digits, '.', '+', '-' or '_'.");
    return false;
  }
  if (!isFiniteNonNegative(normalized.delaySeconds)) {
    error = DebugCaptureError(
        "invalid_delay", "delaySeconds must be a non-negative number",
        "Use a non-negative number of emulated seconds.");
    return false;
  }
  if (normalized.screenshotMode != "scaled" &&
      normalized.screenshotMode != "raw") {
    error = DebugCaptureError(
        "invalid_screenshot_mode", "screenshotMode must be scaled or raw",
        "Use scaled or raw screenshot mode.");
    return false;
  }
  if (normalized.vram.enabled && !normalized.vram.full) {
    if (normalized.vram.start < 0 || normalized.vram.length <= 0) {
      error = DebugCaptureError(
          "invalid_vram", "VRAM range start must be non-negative and length positive",
          "Use a full VRAM capture or a bounded range with start >= 0 and length > 0.");
      return false;
    }
  } else if (normalized.vram.enabled) {
    normalized.vram.start = 0;
    normalized.vram.length = -1;
  }

  for (std::size_t i = 0; i < normalized.breakpoints.size(); i++) {
    DebugCaptureBreakpoint& breakpoint = normalized.breakpoints[i];
    if (breakpoint.address < 0 || breakpoint.address > 0xFFFF) {
      error = DebugCaptureError(
          "invalid_breakpoint", "Breakpoint address must be between 0 and 65535",
          "Use a valid 16-bit Z80 address.");
      return false;
    }
    if (breakpoint.label.empty()) {
      breakpoint.label = "bp" + std::to_string(i + 1);
    }
    if (containsControlCharacter(breakpoint.label)) {
      error = DebugCaptureError(
          "invalid_breakpoint", "Breakpoint label contains control characters",
          "Use a printable label without control characters.");
      return false;
    }
    if (breakpoint.hasCondition) {
      if (breakpoint.conditionKind != "pcInSlot" ||
          breakpoint.conditionBlock < 0 ||
          breakpoint.conditionBlock > 255) {
        error = DebugCaptureError(
            "invalid_breakpoint_condition",
            "Unsupported breakpoint condition",
            "Use condition {kind: pcInSlot, block: N} with 0 <= N <= 255.");
        return false;
      }
    }
  }

  for (std::size_t i = 0; i < normalized.input.size(); i++) {
    DebugInputEvent& event = normalized.input[i];
    if (!isFiniteNonNegative(event.time)) {
      error = DebugCaptureError(
          "invalid_input_event", "Input event time must be a non-negative number",
          "Use non-negative emulated event times.");
      return false;
    }
    std::string kind = lowerString(event.kind);
    event.kind = kind;
    if (kind == "type") {
      if (event.text.empty() || containsControlCharacter(event.text)) {
        error = DebugCaptureError(
            "invalid_input_event",
            "Input type event requires single-line printable text",
            "Provide non-empty text without newlines or control characters.");
        return false;
      }
    } else if (kind == "key") {
      if (!isSupportedKeyName(event.key)) {
        error = DebugCaptureError(
            "unsupported_input_key", "Unsupported keyboard key: " + event.key,
            "Use a supported named MSX key or a single printable character.");
        return false;
      }
      if (!isFiniteNonNegative(event.duration)) {
        error = DebugCaptureError(
            "invalid_input_event", "Key duration must be non-negative",
            "Use a non-negative duration in emulated seconds.");
        return false;
      }
    } else if (kind == "joy") {
      event.direction = lowerString(event.direction);
      event.state = stateOrEmpty(event.state);
      if ((event.direction != "left" && event.direction != "right" &&
           event.direction != "up" && event.direction != "down") ||
          (event.state != "down" && event.state != "up")) {
        error = DebugCaptureError(
            "invalid_input_event", "Invalid joystick direction or state",
            "Use direction left/right/up/down and state down/up.");
        return false;
      }
    } else if (kind == "button") {
      event.button = lowerString(event.button);
      event.state = stateOrEmpty(event.state);
      if ((event.button != "a" && event.button != "b") ||
          (event.state != "down" && event.state != "up")) {
        error = DebugCaptureError(
            "invalid_input_event", "Invalid joystick button or state",
            "Use button a/b and state down/up.");
        return false;
      }
    } else {
      error = DebugCaptureError(
          "invalid_input_event", "Unknown input event kind: " + event.kind,
          "Use type, key, joy, or button events.");
      return false;
    }
  }

  if (!normalized.throttle.empty() && normalized.throttle != "on" &&
      normalized.throttle != "off") {
    error = DebugCaptureError(
        "invalid_throttle", "throttle must be on or off",
        "Use on, off, or omit throttle.");
    return false;
  }
  std::string explicitThrottle = lowerString(normalized.throttle);
  if (!explicitThrottle.empty()) {
    normalized.throttle = explicitThrottle;
  } else if (!normalized.input.empty()) {
    normalized.throttle = "on";
  } else if (normalized.accelerate) {
    normalized.throttle = "off";
  } else {
    normalized.throttle.clear();
  }

  if (normalized.timeoutSeconds < 1 || normalized.timeoutSeconds > 3600) {
    error = DebugCaptureError(
        "invalid_timeout", "timeoutSeconds must be between 1 and 3600",
        "Use a positive host wall-clock timeout in seconds.");
    return false;
  }
  if (normalized.hasProgramStartAddress &&
      (normalized.programStartAddress < 0 ||
       normalized.programStartAddress > 0xFFFF)) {
    error = DebugCaptureError(
        "invalid_program_start",
        "programStartAddress must be between 0 and 65535",
        "Use a valid 16-bit Z80 address or omit programStartAddress.");
    return false;
  }
  if (!std::isfinite(normalized.programStartTimeoutSeconds) ||
      normalized.programStartTimeoutSeconds <= 0.0 ||
      normalized.programStartTimeoutSeconds > 3600.0) {
    error = DebugCaptureError(
        "invalid_program_start_timeout",
        "programStartTimeoutSeconds must be between 0 and 3600",
        "Use a positive number of emulated seconds.");
    return false;
  }

  error = DebugCaptureError();
  return true;
}

bool MsxDebugCaptureService::readExpectedArtifact(
    const std::string& canonicalRomPath, const std::string& kind,
    bool required, DebugCaptureArtifact* artifact,
    std::vector<unsigned char>* bytes, DebugCaptureError& error) const {
  std::string canonical = debugArtifactPath(canonicalRomPath, kind);
  if (canonical.empty() || !resolver->isInside(canonical)) {
    error = DebugCaptureError(
        "path_outside_workspace",
        "Capture artifact path escapes the workspace",
        "Use a ROM path inside the workspace.");
    return false;
  }
  bool exists = fs->exists(canonical) && fs->isRegularFile(canonical);
  if (!exists) {
    if (required) {
      error = DebugCaptureError(
          "artifact_not_found",
          "Required capture artifact is missing: " + kind,
          "Run capture_msx_memory again and check emulator diagnostics.");
      return false;
    }
    return true;
  }
  std::vector<unsigned char> content;
  std::string readError;
  if (!fs->readBinary(canonical, content, readError)) {
    error = DebugCaptureError(
        "artifact_not_found",
        "Cannot read capture artifact: " + kind,
        "Run capture_msx_memory again.");
    return false;
  }
  if (artifact) {
    artifact->kind = kind;
    artifact->canonicalPath = canonical;
    artifact->relativePath = resolver->relativePath(canonical);
    artifact->revision = contentRevision(content);
    artifact->size = content.size();
  }
  if (bytes) *bytes = content;
  return true;
}

bool MsxDebugCaptureService::buildSnapshot(
    const DebugCaptureExecutionRequest& request,
    const DebugCaptureExecutionResult& execution,
    DebugCaptureSnapshot& snapshot, DebugCaptureError& error) const {
  snapshot = DebugCaptureSnapshot();

  DebugCaptureArtifact ramArtifact;
  std::vector<unsigned char> ramBytes;
  if (!readExpectedArtifact(request.romPath, "ram", true, &ramArtifact,
                            &ramBytes, error)) {
    return false;
  }
  if (ramBytes.size() != 16384) {
    error = DebugCaptureError(
        "artifact_not_found",
        "RAM artifact does not contain exactly 16384 bytes",
        "Run capture_msx_memory again.");
    return false;
  }
  snapshot.artifacts["ram"] = ramArtifact;

  if (request.options.screenshot) {
    DebugCaptureArtifact screenshotArtifact;
    if (!readExpectedArtifact(request.romPath, "screenshot", true,
                              &screenshotArtifact, nullptr, error)) {
      return false;
    }
    snapshot.artifacts["screenshot"] = screenshotArtifact;
  }

  int vramStart = execution.vramStart;
  int vramLength = execution.vramLength;
  int vramPhysicalSize = execution.vramPhysicalSize;
  if (request.options.vram.enabled) {
    DebugCaptureArtifact vramArtifact;
    std::vector<unsigned char> vramBytes;
    if (!readExpectedArtifact(request.romPath, "vram", true, &vramArtifact,
                              &vramBytes, error)) {
      return false;
    }
    if (vramBytes.empty()) {
      error = DebugCaptureError(
          "artifact_not_found", "VRAM artifact is empty",
          "Run capture_msx_memory again with VRAM capture enabled.");
      return false;
    }
    if (!request.options.vram.full &&
        static_cast<int>(vramBytes.size()) != request.options.vram.length) {
      error = DebugCaptureError(
          "artifact_not_found",
          "VRAM artifact size does not match the requested range",
          "Run capture_msx_memory again.");
      return false;
    }
    DebugCaptureArtifact vdpArtifact;
    std::vector<unsigned char> vdpBytes;
    if (!readExpectedArtifact(request.romPath, "vdpRegs", true, &vdpArtifact,
                              &vdpBytes, error)) {
      return false;
    }
    if (vdpBytes.size() != 64) {
      error = DebugCaptureError(
          "artifact_not_found",
          "VDP register artifact does not contain 64 bytes",
          "Run capture_msx_memory again.");
      return false;
    }
    snapshot.artifacts["vram"] = vramArtifact;
    snapshot.artifacts["vdpRegs"] = vdpArtifact;
    if (vramLength <= 0) {
      vramLength = static_cast<int>(vramBytes.size());
    }
    if (vramPhysicalSize <= 0) {
      vramPhysicalSize = vramStart + vramLength;
    }
    if (request.options.vram.full) {
      vramStart = 0;
      vramLength = static_cast<int>(vramBytes.size());
    }
  }

  std::vector<DebugRegisterValue> registers;
  if (request.options.includeCpuRegisters) {
    DebugCaptureArtifact cpuArtifact;
    std::vector<unsigned char> cpuBytes;
    if (!readExpectedArtifact(request.romPath, "cpuRegs", true, &cpuArtifact,
                              &cpuBytes, error)) {
      return false;
    }
    if (cpuBytes.size() != 26) {
      error = DebugCaptureError(
          "artifact_not_found",
          "CPU registers artifact does not contain 26 bytes",
          "Run capture_msx_memory again with includeCpuRegisters enabled.");
      return false;
    }
    registers = parseCpuRegisters(cpuBytes);
    snapshot.artifacts["cpuRegs"] = cpuArtifact;
  }

  DebugCaptureArtifact metadataArtifact;
  if (!readExpectedArtifact(request.romPath, "metadata", false,
                            &metadataArtifact, nullptr, error)) {
    return false;
  }
  if (!metadataArtifact.kind.empty()) {
    snapshot.artifacts["metadata"] = metadataArtifact;
  }

  snapshot.metadata.trigger =
      execution.trigger.empty() ? "fallback" : execution.trigger;
  snapshot.metadata.emulatedTime = execution.emulatedTime;
  snapshot.metadata.machine = execution.machine.empty()
                                  ? request.options.machine
                                  : execution.machine;
  snapshot.metadata.ramSize = static_cast<int>(ramBytes.size());
  snapshot.metadata.vramStart = vramStart;
  snapshot.metadata.vramLength = vramLength;
  snapshot.metadata.vramPhysicalSize = vramPhysicalSize;
  snapshot.metadata.screenshot = request.options.screenshot;
  snapshot.metadata.screenshotMode = request.options.screenshotMode;
  snapshot.metadata.hasCpuRegisters = request.options.includeCpuRegisters;
  snapshot.metadata.registers = registers;
  snapshot.metadata.programStartStatus = execution.programStartStatus;
  snapshot.metadata.programStartAddress = execution.programStartAddress;
  snapshot.metadata.programStartTime = execution.programStartTime;
  error = DebugCaptureError();
  return true;
}

bool MsxDebugCaptureService::capture(
    const std::string& path, const DebugCaptureOptions& options,
    const std::shared_ptr<CancellationToken>& cancellation,
    DebugCaptureSnapshot& snapshot, DebugCaptureError& error) {
  if (!fs || !resolver || !runner || !store || !memoryReader) {
    error = DebugCaptureError(
        "internal_error", "Debug capture dependencies are not configured");
    return false;
  }

  std::string canonicalRom;
  WorkspaceError workspaceError;
  if (!resolver->resolvePath(path, "", canonicalRom, workspaceError)) {
    error = DebugCaptureError(workspaceError.code, workspaceError.message,
                              workspaceError.hint);
    return false;
  }
  if (!fs->exists(canonicalRom) || !fs->isRegularFile(canonicalRom)) {
    error = DebugCaptureError(
        "rom_not_found", "ROM file not found: " + path,
        "Pass an existing ROM path inside the workspace.");
    return false;
  }

  DebugCaptureOptions normalized;
  if (!normalizeOptions(options, normalized, error)) return false;

  DebugCaptureExecutionRequest request;
  request.romPath = canonicalRom;
  request.romBaseName = debugRomBaseName(canonicalRom);
  request.romRelativePath = resolver->relativePath(canonicalRom);
  request.options = normalized;

  if (cancellation && cancellation->isCancelled()) {
    error = DebugCaptureError("capture_cancelled", "Capture was cancelled",
                              "Retry capture_msx_memory when ready.");
    return false;
  }

  DebugCaptureExecutionResult execution;
  bool executed = runner->execute(request, cancellation, execution);
  if (execution.cancelled || (cancellation && cancellation->isCancelled())) {
    error = DebugCaptureError("capture_cancelled", "Capture was cancelled",
                              "Retry capture_msx_memory when ready.");
    return false;
  }
  if (!executed || !execution.success) {
    if (execution.errorCode.empty()) {
      error = DebugCaptureError(
          execution.timedOut ? "capture_timeout" : "emulator_failed",
          execution.errorMessage.empty()
              ? (execution.timedOut ? "openMSX capture timed out"
                                    : "openMSX capture failed")
              : execution.errorMessage,
          execution.errorHint.empty()
              ? "Check the openMSX launcher configuration and emulator diagnostics."
              : execution.errorHint);
    } else {
      error = DebugCaptureError(execution.errorCode, execution.errorMessage,
                                execution.errorHint);
    }
    if (!execution.logTail.empty()) {
      if (!error.message.empty()) error.message += ": ";
      error.message += execution.logTail;
    }
    return false;
  }

  if (!buildSnapshot(request, execution, snapshot, error)) return false;
  snapshot.id = store->put(snapshot);
  error = DebugCaptureError();
  return true;
}

bool MsxDebugCaptureService::loadSnapshot(
    const std::string& captureId,
    std::shared_ptr<DebugCaptureSnapshot>& snapshot,
    DebugCaptureError& error) const {
  if (!fs || !store) {
    error = DebugCaptureError(
        "internal_error", "Capture services are not configured");
    return false;
  }
  if (!store->get(captureId, snapshot, error)) return false;
  std::string changedKind;
  std::string changedPath;
  if (store->isStale(*snapshot, *fs, changedKind, changedPath)) {
    error = DebugCaptureError(
        "capture_stale",
        "Capture artifacts changed after capture: " +
            (changedKind.empty() ? std::string("artifact") : changedKind) +
            (changedPath.empty() ? std::string() : " (" + changedPath + ")"),
        "Run capture_msx_memory again.");
    return false;
  }
  error = DebugCaptureError();
  return true;
}

bool MsxDebugCaptureService::readMemory(
    const std::string& captureId, const std::string& region, bool hasAddress,
    int address, bool hasLength, int length, MsxMemoryReadResult& result,
    DebugCaptureError& error) {
  if (!memoryReader) {
    error = DebugCaptureError(
        "internal_error", "Memory reader is not configured");
    return false;
  }
  std::shared_ptr<DebugCaptureSnapshot> snapshot;
  if (!loadSnapshot(captureId, snapshot, error)) return false;
  return memoryReader->read(*snapshot, region, hasAddress, address, hasLength,
                            length, result, error);
}

bool MsxDebugCaptureService::readScreenshot(
    const std::string& captureId, std::vector<unsigned char>& bytes,
    DebugCaptureSnapshot& snapshot, DebugCaptureError& error) {
  if (!fs) {
    error = DebugCaptureError(
        "internal_error", "Workspace filesystem is not configured");
    return false;
  }
  std::shared_ptr<DebugCaptureSnapshot> loaded;
  if (!loadSnapshot(captureId, loaded, error)) return false;
  std::map<std::string, DebugCaptureArtifact>::const_iterator it =
      loaded->artifacts.find("screenshot");
  if (it == loaded->artifacts.end()) {
    error = DebugCaptureError(
        "artifact_not_found", "Capture has no screenshot artifact",
        "Capture again with screenshot enabled.");
    return false;
  }
  std::string readError;
  if (!fs->readBinary(it->second.canonicalPath, bytes, readError)) {
    error = DebugCaptureError(
        "artifact_not_found", "Screenshot artifact cannot be read",
        "Run capture_msx_memory again.");
    return false;
  }
  snapshot = *loaded;
  error = DebugCaptureError();
  return true;
}
