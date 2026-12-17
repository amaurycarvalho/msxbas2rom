#include "openmsx_capture_runner.h"

#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#endif

#include "debug_capture_paths.h"
#include "embedded_debug_assets.h"
#include "workspace_path_policy.h"

namespace {

const char kSettingsXml[] =
    "<!DOCTYPE settings SYSTEM 'settings.dtd'>\n"
    "<settings>\n"
    "  <settings/>\n"
    "  <bindings/>\n"
    "  <shortcuts/>\n"
    "</settings>\n";

struct RunDirectoryCleanup {
  std::string path;

  ~RunDirectoryCleanup() {
    if (path.empty()) return;
#ifdef _WIN32
    std::string pattern = path + "\\*";
    WIN32_FIND_DATAA data;
    HANDLE handle = FindFirstFileA(pattern.c_str(), &data);
    if (handle != INVALID_HANDLE_VALUE) {
      do {
        std::string name(data.cFileName);
        if (name == "." || name == "..") continue;
        std::string child = path + "\\" + name;
        DWORD attributes = GetFileAttributesA(child.c_str());
        if (attributes != INVALID_FILE_ATTRIBUTES &&
            (attributes & FILE_ATTRIBUTE_DIRECTORY)) {
          RemoveDirectoryA(child.c_str());
        } else {
          DeleteFileA(child.c_str());
        }
      } while (FindNextFileA(handle, &data));
      FindClose(handle);
    }
    RemoveDirectoryA(path.c_str());
#else
    DIR* directory = opendir(path.c_str());
    if (directory) {
      struct dirent* entry;
      while ((entry = readdir(directory)) != NULL) {
        std::string name(entry->d_name);
        if (name == "." || name == "..") continue;
        std::string child = path + "/" + name;
        struct stat info;
        if (stat(child.c_str(), &info) == 0 && S_ISDIR(info.st_mode)) {
          rmdir(child.c_str());
        } else {
          unlink(child.c_str());
        }
      }
      closedir(directory);
    }
    rmdir(path.c_str());
#endif
  }
};

bool writeFile(const std::string& path, const std::string& content,
               std::string& error) {
  std::ofstream file(path.c_str(), std::ios::binary | std::ios::trunc);
  if (!file) {
    error = "Cannot write file: " + path;
    return false;
  }
  file.write(content.data(), content.size());
  file.close();
  if (!file) {
    error = "Cannot write file: " + path;
    return false;
  }
  return true;
}

bool readFile(const std::string& path, std::string& content) {
  std::ifstream file(path.c_str(), std::ios::binary);
  if (!file) return false;
  content.assign((std::istreambuf_iterator<char>(file)),
                 std::istreambuf_iterator<char>());
  return true;
}

bool regularFileExists(const std::string& path) {
#ifdef _WIN32
  DWORD attributes = GetFileAttributesA(path.c_str());
  return attributes != INVALID_FILE_ATTRIBUTES &&
         (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
#else
  struct stat info;
  return stat(path.c_str(), &info) == 0 && S_ISREG(info.st_mode);
#endif
}

bool readCartridgeInitAddress(const std::string& path, int& address) {
  std::ifstream file(path.c_str(), std::ios::binary);
  if (!file) return false;
  file.seekg(0, std::ios::end);
  std::streamoff fileSize = file.tellg();
  if (fileSize < 4) return false;
  const std::streamoff pageSize = 0x4000;
  int firstValidAddress = -1;
  for (std::streamoff offset = 0; offset + 4 <= fileSize;
       offset += pageSize) {
    file.seekg(offset, std::ios::beg);
    unsigned char header[4];
    if (!file.read(reinterpret_cast<char*>(header), sizeof(header))) break;
    if (header[0] != 'A' || header[1] != 'B') continue;
    int initAddress = static_cast<int>(header[2]) |
                      (static_cast<int>(header[3]) << 8);
    if (initAddress < 0x4000 || initAddress > 0x7FFF) continue;
    if (offset + 16 <= fileSize) {
      file.seekg(offset + 10, std::ios::beg);
      char signature[6];
      if (file.read(signature, sizeof(signature)) &&
          std::memcmp(signature, "MSXB2R", sizeof(signature)) == 0) {
        address = initAddress;
        return true;
      }
    }
    if (firstValidAddress < 0) firstValidAddress = initAddress;
  }
  if (firstValidAddress >= 0) {
    address = firstValidAddress;
    return true;
  }
  return false;
}

bool makeDirectory(const std::string& path) {
#ifdef _WIN32
  return CreateDirectoryA(path.c_str(), NULL) != 0;
#else
  return mkdir(path.c_str(), 0700) == 0;
#endif
}

std::string tclQuote(const std::string& value) {
  std::string quoted;
  quoted.push_back('"');
  for (std::size_t i = 0; i < value.size(); i++) {
    unsigned char c = static_cast<unsigned char>(value[i]);
    switch (c) {
      case '\\':
        quoted += "\\\\";
        break;
      case '"':
        quoted += "\\\"";
        break;
      case '$':
        quoted += "\\$";
        break;
      case '[':
        quoted += "\\[";
        break;
      case ']':
        quoted += "\\]";
        break;
      case '\n':
        quoted += "\\u000a";
        break;
      case '\r':
        quoted += "\\u000d";
        break;
      case '\t':
        quoted += "\\u0009";
        break;
      default:
        if (c < 0x20 || c == 0x7F) {
          char buffer[8];
          std::snprintf(buffer, sizeof(buffer), "\\u%04x",
                        static_cast<unsigned int>(c));
          quoted += buffer;
        } else {
          quoted.push_back(static_cast<char>(c));
        }
        break;
    }
  }
  quoted.push_back('"');
  return quoted;
}

std::string formatNumber(double value) {
  char buffer[64];
  std::snprintf(buffer, sizeof(buffer), "%.12g", value);
  return std::string(buffer);
}

std::string trimDiagnosticTail(const std::string& log) {
  const std::size_t maximum = 4096;
  if (log.size() <= maximum) return log;
  return log.substr(log.size() - maximum);
}

std::string lowerString(const std::string& value) {
  std::string lowered;
  for (std::size_t i = 0; i < value.size(); i++) {
    lowered.push_back(static_cast<char>(
        std::tolower(static_cast<unsigned char>(value[i]))));
  }
  return lowered;
}

bool hasJoystickEvent(const std::vector<DebugInputEvent>& events) {
  for (std::size_t i = 0; i < events.size(); i++) {
    if (events[i].kind == "joy" || events[i].kind == "button") return true;
  }
  return false;
}

std::string buildInputScript(const std::vector<DebugInputEvent>& events) {
  std::ostringstream output;
  for (std::size_t i = 0; i < events.size(); i++) {
    const DebugInputEvent& event = events[i];
    if (event.kind == "type") {
      output << "type " << formatNumber(event.time) << " " << event.text
             << "\n";
    } else if (event.kind == "key") {
      output << "key " << formatNumber(event.time) << " " << event.key << " "
             << formatNumber(event.duration) << "\n";
    } else if (event.kind == "joy") {
      output << "joy " << formatNumber(event.time) << " " << event.direction
             << " " << event.state << "\n";
    } else if (event.kind == "button") {
      output << "joybutton " << formatNumber(event.time) << " " << event.button
             << " " << event.state << "\n";
    }
  }
  return output.str();
}

bool parseDoubleValue(const std::string& text, double& value) {
  if (text.empty()) return false;
  char* end = NULL;
  value = std::strtod(text.c_str(), &end);
  return end != NULL && *end == '\0';
}

bool parseIntValue(const std::string& text, int& value) {
  if (text.empty()) return false;
  char* end = NULL;
  long parsed = std::strtol(text.c_str(), &end, 10);
  if (end == NULL || *end != '\0') return false;
  value = static_cast<int>(parsed);
  return true;
}

bool parseMetadataFile(const std::string& path,
                       DebugCaptureExecutionResult& result,
                       std::string& error) {
  std::string content;
  if (!readFile(path, content)) {
    error = "Capture metadata file was not produced";
    return false;
  }
  std::istringstream lines(content);
  std::string line;
  bool hasTrigger = false;
  while (std::getline(lines, line)) {
    if (!line.empty() && line[line.size() - 1] == '\r') {
      line.erase(line.size() - 1);
    }
    std::size_t equals = line.find('=');
    if (equals == std::string::npos) continue;
    std::string key = line.substr(0, equals);
    std::string value = line.substr(equals + 1);
    if (key == "trigger") {
      result.trigger = value;
      hasTrigger = !value.empty();
    } else if (key == "emulated_time") {
      parseDoubleValue(value, result.emulatedTime);
    } else if (key == "machine") {
      result.machine = value;
    } else if (key == "ram_size") {
      parseIntValue(value, result.ramSize);
    } else if (key == "vram_start") {
      parseIntValue(value, result.vramStart);
    } else if (key == "vram_size") {
      parseIntValue(value, result.vramLength);
    } else if (key == "vram_physical_size") {
      parseIntValue(value, result.vramPhysicalSize);
    } else if (key == "screenshot") {
      result.screenshot = value == "1" || lowerString(value) == "true";
    } else if (key == "screenshot_mode") {
      result.screenshotMode = value;
    } else if (key == "cpu_regs") {
      result.hasCpuRegisters = value == "1" || lowerString(value) == "true";
    } else if (key == "program_start_status") {
      result.programStartStatus = value;
    } else if (key == "program_start_entry") {
      parseIntValue(value, result.programStartAddress);
    } else if (key == "program_start_time") {
      parseDoubleValue(value, result.programStartTime);
    } else if (key == "program_counter") {
      parseIntValue(value, result.programCounter);
    }
  }
  if (!hasTrigger) {
    error = "Capture metadata did not include a trigger";
    return false;
  }
  return true;
}

std::string buildConfigScript(const std::string& runDirectory,
                              const std::string& settingsPath,
                              const DebugCaptureExecutionRequest& request,
                              bool hasInput, bool joystick,
                              bool programStartActive,
                              int programStartAddress,
                              const std::string& programStartStatus) {
  std::string procsPath = workspace_path::join(
      runDirectory, "msx-memory-capture-procs.tcl");
  std::string inputPath = workspace_path::join(runDirectory, "input.txt");
  std::string metadataPath = workspace_path::join(runDirectory, "metadata.txt");
  std::ostringstream script;
  script << "source " << tclQuote(procsPath) << "\n";
  script << "user_setting create string msxDebugRomPath \"MSX debug ROM path\" "
         << tclQuote(request.romPath) << "\n";
  script << "user_setting create string msxDebugDelay \"MSX debug delay\" "
         << tclQuote(formatNumber(request.options.delaySeconds)) << "\n";
  script << "user_setting create string msxDebugScreenshotMode "
            "\"MSX debug screenshot mode\" "
         << tclQuote(request.options.screenshotMode) << "\n";
  script << "user_setting create string msxDebugScreenshot "
            "\"MSX debug screenshot enabled\" "
         << tclQuote(request.options.screenshot ? "1" : "0") << "\n";
  script << "user_setting create string msxDebugMachine "
            "\"MSX debug machine\" "
         << tclQuote(request.options.machine) << "\n";
  script << "user_setting create string msxDebugMetadataFile "
            "\"MSX debug metadata file\" "
         << tclQuote(metadataPath) << "\n";
  if (request.options.vram.enabled) {
    script << "user_setting create string msxDebugVram \"MSX debug VRAM capture\" "
           << tclQuote("1") << "\n";
    script << "user_setting create string msxDebugVramStart "
              "\"MSX debug VRAM start\" "
           << tclQuote(request.options.vram.full
                           ? std::string()
                           : std::to_string(request.options.vram.start))
           << "\n";
    script << "user_setting create string msxDebugVramLength "
              "\"MSX debug VRAM length\" "
           << tclQuote(request.options.vram.full
                           ? std::string()
                           : std::to_string(request.options.vram.length))
           << "\n";
  }
  if (request.options.includeCpuRegisters) {
    script << "user_setting create string msxDebugCpuRegs "
              "\"MSX debug CPU registers\" "
           << tclQuote("1") << "\n";
  }
  if (hasInput) {
    script << "user_setting create string msxDebugInput "
              "\"MSX debug input script\" "
           << tclQuote(inputPath) << "\n";
    script << "user_setting create string msxDebugXtstHelper "
              "\"MSX debug XTEST helper\" "
           << tclQuote(workspace_path::join(runDirectory, "xtest_key.py"))
           << "\n";
  }
  if (joystick) {
    script << "plug joyporta keyjoystick1\n";
  }
  if (!request.options.throttle.empty()) {
    script << "set throttle " << request.options.throttle << "\n";
  }
  if (!programStartStatus.empty()) {
    script << "user_setting create string msxDebugProgramStartStatus "
              "\"MSX debug program start status\" "
           << tclQuote(programStartStatus) << "\n";
  }
  if (programStartActive) {
    script << "user_setting create string msxDebugProgramStart "
              "\"MSX debug wait for program start\" "
           << tclQuote("1") << "\n";
    script << "user_setting create string msxDebugProgramStartAddress "
              "\"MSX debug program start address\" "
           << tclQuote(std::to_string(programStartAddress)) << "\n";
    script << "user_setting create string msxDebugProgramStartTimeout "
              "\"MSX debug program start timeout\" "
           << tclQuote(formatNumber(
                  request.options.programStartTimeoutSeconds))
           << "\n";
  }
  if (!request.options.breakpoints.empty()) {
    script << "user_setting create string msxDebugBreakpoints "
              "\"MSX debug breakpoints\" "
           << tclQuote("configured") << "\n";
    for (std::size_t i = 0; i < request.options.breakpoints.size(); i++) {
      const DebugCaptureBreakpoint& breakpoint =
          request.options.breakpoints[i];
      std::string condition = "1";
      if (breakpoint.hasCondition) {
        condition = "{[pc_in_slot X X " +
                    std::to_string(breakpoint.conditionBlock) + "]}";
      }
      script << "debug set_bp " << breakpoint.address << " " << condition
             << " [list msx_debug_bp_fired "
           << tclQuote(breakpoint.label) << " " << breakpoint.address
           << "]\n";
    }
  }
  if (programStartActive) {
    script << "debug set_bp " << programStartAddress << " 1 [list "
           << "msx_debug_program_started " << programStartAddress << "]\n";
  }
  (void)settingsPath;
  return script.str();
}

}  // namespace

OpenMsxCaptureRunner::OpenMsxCaptureRunner(
    const OpenMsxLauncherConfig& launcherConfig)
    : config(launcherConfig) {}

bool OpenMsxCaptureRunner::execute(
    const DebugCaptureExecutionRequest& request,
    const std::shared_ptr<CancellationToken>& cancellation,
    DebugCaptureExecutionResult& result) {
  result = DebugCaptureExecutionResult();
  if (cancellation && cancellation->isCancelled()) {
    result.cancelled = true;
    result.errorCode = "capture_cancelled";
    result.errorMessage = "Capture was cancelled";
    return false;
  }

  if (hasJoystickEvent(request.options.input)) {
#ifdef _WIN32
    result.errorCode = "joystick_unavailable";
    result.errorMessage = "Joystick input requires an X11 display";
    result.errorHint = "Run the capture without joystick events or on X11.";
    return false;
#else
    const char* display = std::getenv("DISPLAY");
    if (!display || !*display) {
      result.errorCode = "joystick_unavailable";
      result.errorMessage = "Joystick input requires an X11 display";
      result.errorHint = "Set DISPLAY to an X server or remove joystick events.";
      return false;
    }
#endif
  }

  std::string settingsPath = config.settingsPath;
  if (!settingsPath.empty() && !regularFileExists(settingsPath)) {
    result.errorCode = "emulator_not_configured";
    result.errorMessage = "Configured MSX_DEBUG_SETTINGS file not found";
    result.errorHint = "Fix MSX_DEBUG_SETTINGS or unset it to generate settings.";
    return false;
  }

  bool programStartActive = false;
  int programStartAddress = -1;
  std::string programStartStatus;
  if (!request.options.waitForProgramStart) {
    programStartStatus = "disabled";
    if (request.options.hasProgramStartAddress) {
      programStartAddress = request.options.programStartAddress;
    }
  } else {
    if (request.options.hasProgramStartAddress) {
      programStartAddress = request.options.programStartAddress;
    } else if (!readCartridgeInitAddress(request.romPath, programStartAddress)) {
      programStartAddress = -1;
    }
    if (programStartAddress >= 0) {
      programStartActive = true;
      programStartStatus = "not_started";
    } else {
      programStartStatus = "unavailable";
    }
  }
  result.programStartStatus = programStartStatus;
  result.programStartAddress = programStartAddress;
  result.programStartTime = -1.0;
  result.programCounter = -1;

  std::string romDirectory = workspace_path::parent(request.romPath);
  std::string runDirectory;
  bool created = false;
  unsigned long long seed = static_cast<unsigned long long>(
      std::chrono::steady_clock::now().time_since_epoch().count());
#ifdef _WIN32
  unsigned long pid = static_cast<unsigned long>(GetCurrentProcessId());
#else
  unsigned long pid = static_cast<unsigned long>(getpid());
#endif
  for (int attempt = 0; attempt < 100 && !created; attempt++) {
    char suffix[64];
    std::snprintf(suffix, sizeof(suffix), "%lu_%llu_%d", pid,
                  seed + static_cast<unsigned long long>(attempt), attempt);
    runDirectory = workspace_path::join(
        romDirectory, std::string(".msx-memory-debug-") + suffix);
    if (makeDirectory(runDirectory)) {
      created = true;
    }
  }
  if (!created) {
    result.errorCode = "emulator_failed";
    result.errorMessage = "Cannot create temporary debug run directory";
    result.errorHint = "Check workspace directory permissions.";
    return false;
  }
  RunDirectoryCleanup cleanup;
  cleanup.path = runDirectory;

  std::string fileError;
  std::string mainTclPath =
      workspace_path::join(runDirectory, "msx-memory-capture.tcl");
  std::string procsPath =
      workspace_path::join(runDirectory, "msx-memory-capture-procs.tcl");
  std::string xtestPath = workspace_path::join(runDirectory, "xtest_key.py");
  if (!writeFile(mainTclPath, embedded_debug_assets::tclMain(), fileError) ||
      !writeFile(procsPath, embedded_debug_assets::tclProcs(), fileError) ||
      !writeFile(xtestPath, embedded_debug_assets::xtestHelper(), fileError)) {
    result.errorCode = "emulator_failed";
    result.errorMessage = fileError;
    result.errorHint = "Check workspace directory permissions.";
    return false;
  }

  bool hasInput = !request.options.input.empty();
  bool joystick = hasJoystickEvent(request.options.input);
  std::string inputPath = workspace_path::join(runDirectory, "input.txt");
  if (hasInput) {
    if (!writeFile(inputPath, buildInputScript(request.options.input),
                   fileError)) {
      result.errorCode = "emulator_failed";
      result.errorMessage = fileError;
      result.errorHint = "Check workspace directory permissions.";
      return false;
    }
  }

  if (settingsPath.empty()) {
    settingsPath = workspace_path::join(runDirectory, "settings.xml");
    if (!writeFile(settingsPath, kSettingsXml, fileError)) {
      result.errorCode = "emulator_failed";
      result.errorMessage = fileError;
      result.errorHint = "Check workspace directory permissions.";
      return false;
    }
  }

  std::string configPath = workspace_path::join(runDirectory, "config.tcl");
  if (!writeFile(configPath,
                 buildConfigScript(runDirectory, settingsPath, request,
                                   hasInput, joystick, programStartActive,
                                   programStartAddress, programStartStatus),
                 fileError)) {
    result.errorCode = "emulator_failed";
    result.errorMessage = fileError;
    result.errorHint = "Check workspace directory permissions.";
    return false;
  }

  std::vector<std::string> argv;
  if (!config.flatpakApp.empty()) {
    argv.push_back("flatpak");
    argv.push_back("run");
    argv.push_back(config.flatpakApp);
  } else {
    argv.push_back(config.executable.empty() ? "openmsx" : config.executable);
    argv.insert(argv.end(), config.extraArgs.begin(), config.extraArgs.end());
  }
  argv.push_back("-setting");
  argv.push_back(settingsPath);
  argv.push_back("-machine");
  argv.push_back(request.options.machine);
  argv.push_back("-cart");
  argv.push_back(request.romPath);
  argv.push_back("-command");
  argv.push_back("source " + tclQuote(configPath));
  argv.push_back("-script");
  argv.push_back(mainTclPath);

  ProcessRequest processRequest;
  processRequest.argv = argv;
  processRequest.workingDirectory = runDirectory;
  processRequest.logPath = workspace_path::join(runDirectory, "openmsx.log");
  processRequest.timeoutSeconds = request.options.timeoutSeconds;
  ProcessResult process =
      processExecutor.run(processRequest, cancellation);
  result.logTail = trimDiagnosticTail(process.logText);

  if (process.cancelled) {
    result.cancelled = true;
    result.errorCode = "capture_cancelled";
    result.errorMessage = "Capture was cancelled";
    return false;
  }
  if (process.timedOut) {
    result.timedOut = true;
    result.errorCode = "capture_timeout";
    result.errorMessage = "openMSX capture timed out after " +
                          std::to_string(request.options.timeoutSeconds) +
                          " seconds";
    result.errorHint = "Increase timeoutSeconds or fix the emulated program.";
    return false;
  }
  if (!process.started) {
    result.errorCode = "emulator_not_found";
    result.errorMessage = process.error.empty() ? "Cannot launch openMSX"
                                                : process.error;
    result.errorHint =
        "Check OPENMSX_EXECUTABLE, OPENMSX_FLATPAK_APP, or OPENMSX_ARGS, or "
        "call get_compiler_reference with section openmsxSetup for setup "
        "guidance.";
    return false;
  }
  if (!process.error.empty() || process.exitCode != 0) {
    result.exitCode = process.exitCode;
    result.errorCode = "emulator_failed";
    result.errorMessage =
        process.error.empty()
            ? "openMSX exited with status " + std::to_string(process.exitCode)
            : process.error;
    result.errorHint = "Check emulator diagnostics and launch configuration.";
    return false;
  }

  std::string metadataPath = workspace_path::join(runDirectory, "metadata.txt");
  std::string metadataError;
  if (!parseMetadataFile(metadataPath, result, metadataError)) {
    result.errorCode = "emulator_failed";
    result.errorMessage = metadataError;
    result.errorHint = "Check emulator diagnostics and capture scripts.";
    return false;
  }

  if (result.trigger == "program_start_timeout") {
    char pcBuffer[16];
    char entryBuffer[16];
    std::snprintf(pcBuffer, sizeof(pcBuffer), "0x%04X",
                  result.programCounter >= 0 ? result.programCounter : 0);
    std::snprintf(entryBuffer, sizeof(entryBuffer), "0x%04X",
                  result.programStartAddress >= 0
                      ? result.programStartAddress
                      : 0);
    result.success = false;
    result.errorCode = "program_start_timeout";
    result.errorMessage =
        "Program did not reach entry address " + std::string(entryBuffer) +
        " before the emulated program start timeout: emulatedTime=" +
        formatNumber(result.emulatedTime) + "s, pc=" +
        std::string(pcBuffer);
    result.errorHint =
        "Increase programStartTimeoutSeconds, verify programStartAddress, or "
        "set waitForProgramStart=false to use power-on timing.";
    return false;
  }

  if (result.hasCpuRegisters) {
    std::string cpuPath = debugArtifactPath(request.romPath, "cpuRegs");
    std::vector<unsigned char> cpuBytes;
    std::ifstream cpuFile(cpuPath.c_str(), std::ios::binary);
    if (cpuFile) {
      cpuBytes.assign((std::istreambuf_iterator<char>(cpuFile)),
                      std::istreambuf_iterator<char>());
      result.cpuRegisters.assign(cpuBytes.begin(), cpuBytes.end());
    }
  }

  result.success = true;
  result.exitCode = 0;
  return true;
}
