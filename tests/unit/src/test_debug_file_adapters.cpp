/***
 * @file test_debug_file_adapters.cpp
 * @brief Explicit file-backed adapter tests for embedded assets and openMSX execution
 */

// NOLINTBEGIN
// test-inventory: file-adapter

#include <atomic>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#ifndef _WIN32
#include <signal.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

#include "debug_capture_paths.h"
#include "debug_capture_types.h"
#include "doctest/doctest.h"
#include "embedded_debug_assets.h"
#include "file_workspace_file_system.h"
#include "openmsx_capture_runner.h"
#include "openmsx_launcher_config.h"
#include "process_executor.h"
#include "test_temp_dir.h"

namespace {

class TestCancelToken : public CancellationToken {
 private:
  std::atomic<bool> cancelled;

 public:
  TestCancelToken() : cancelled(false) {}
  void cancel() { cancelled.store(true); }
  bool isCancelled() const override { return cancelled.load(); }
};

std::string readText(const std::string& path) {
  std::ifstream input(path.c_str(), std::ios::binary);
  if (!input) return "";
  return std::string((std::istreambuf_iterator<char>(input)),
                     std::istreambuf_iterator<char>());
}

void writeText(const std::string& path, const std::string& content) {
  std::ofstream output(path.c_str(), std::ios::binary | std::ios::trunc);
  output.write(content.data(), content.size());
  output.close();
}

bool directoryHasRunDirectory(const std::string& directory) {
  FileWorkspaceFileSystem fs;
  std::vector<std::string> names;
  std::string error;
  if (!fs.listDirectory(directory, names, error)) return false;
  for (std::size_t i = 0; i < names.size(); i++) {
    if (names[i].find(".msx-memory-debug-") == 0) return true;
  }
  return false;
}

#ifndef _WIN32
volatile sig_atomic_t inheritedSignalMarkerWritten = 0;
int inheritedSignalMarkerFd = -1;

void recordInheritedSignal(int) {
  if (!inheritedSignalMarkerWritten && inheritedSignalMarkerFd >= 0) {
    char marker = 1;
    ssize_t written =
        write(inheritedSignalMarkerFd, &marker, sizeof(marker));
    (void)written;
    inheritedSignalMarkerWritten = 1;
  }
}

const char kStubOpenMsx[] = R"SH(#!/bin/sh
settings=""
rom=""
machine=""
config_cmd=""
while [ $# -gt 0 ]; do
  case "$1" in
    -setting) shift; settings="$1" ;;
    -cart) shift; rom="$1" ;;
    -machine) shift; machine="$1" ;;
    -command) shift; config_cmd="$1" ;;
  esac
  shift
done
run_dir=$(dirname "$settings")
rom_dir=$(dirname "$rom")
base=$(basename "$rom")
base=${base%.*}
config_path=$(printf '%s' "$config_cmd" | sed 's/^source "//; s/"$//')
cp "$config_path" "$rom_dir/config-copy.tcl" 2>/dev/null || true
head -c 16384 /dev/zero > "$rom_dir/$base.ram-c000-ffff.bin"
printf '\211PNG\r\n\032\n' > "$rom_dir/$base.screen.png"
head -c 16 /dev/zero > "$rom_dir/$base.vram.bin"
head -c 64 /dev/zero > "$rom_dir/$base.vdp-regs.bin"
head -c 26 /dev/zero > "$rom_dir/$base.cpu-regs.bin"
if [ "$base" = "timeout" ]; then
cat > "$run_dir/metadata.txt" <<EOF
trigger=program_start_timeout
emulated_time=4.25
machine=$machine
program_start_status=not_started
program_start_entry=16400
program_counter=4660
EOF
else
cat > "$run_dir/metadata.txt" <<EOF
trigger=fallback
emulated_time=2.5
machine=$machine
ram_size=16384
vram_start=0
vram_size=16
vram_physical_size=16
screenshot=1
screenshot_mode=scaled
cpu_regs=1
EOF
fi
echo "stub openmsx stdout"
echo "stub openmsx stderr" >&2
exit 0
)SH";
#endif

}  // namespace

TEST_SUITE("Debug asset and process file adapters") {
  TEST_CASE("Embedded debug assets match canonical skill scripts") {
    std::string tclMain =
        readText(testFixturePath(
            ".opencode/skills/msx-memory-debug-skill/scripts/"
            "msx-memory-capture.tcl"));
    std::string tclProcs =
        readText(testFixturePath(
            ".opencode/skills/msx-memory-debug-skill/scripts/"
            "msx-memory-capture-procs.tcl"));
    std::string xtest =
        readText(testFixturePath(
            ".opencode/skills/msx-memory-debug-skill/scripts/xtest_key.py"));
    REQUIRE(tclMain.size() > 0);
    REQUIRE(tclProcs.size() > 0);
    REQUIRE(xtest.size() > 0);
    CHECK(std::string(embedded_debug_assets::tclMain()) == tclMain);
    CHECK(std::string(embedded_debug_assets::tclProcs()) == tclProcs);
    CHECK(std::string(embedded_debug_assets::xtestHelper()) == xtest);
    CHECK(tclProcs.find("-encoding binary") == std::string::npos);
    CHECK(tclProcs.find("-translation binary") != std::string::npos);
    CHECK(tclProcs.find("proc msx_debug_program_started") !=
          std::string::npos);
    CHECK(tclProcs.find("proc msx_debug_program_start_timeout") !=
          std::string::npos);
    CHECK(tclProcs.find("msxDebugProgramStartTimeout") != std::string::npos);
    CHECK(tclProcs.find("msx_debug_user_setting msxDebugProgramStart \"\"") !=
          std::string::npos);
    CHECK(tclProcs.find("info exists msxDebugProgramStart]") ==
          std::string::npos);
    CHECK(tclProcs.find(
              "Waiting up to $start_timeout emulated seconds for program "
              "start") != std::string::npos);
  }

  TEST_CASE("Launcher argument parser handles shell words without evaluating") {
    std::vector<std::string> args;
    std::string error;
    REQUIRE(parseOpenMsxArgs("-ext fmpac \"two words\" 'single word'",
                             args, error) == true);
    REQUIRE(args.size() == 4);
    CHECK(args[0] == "-ext");
    CHECK(args[1] == "fmpac");
    CHECK(args[2] == "two words");
    CHECK(args[3] == "single word");
    CHECK(parseOpenMsxArgs("\"unterminated", args, error) == false);
    CHECK(error.find("Unterminated") != std::string::npos);
  }

#ifndef _WIN32
  TEST_CASE("System process executor captures logs, exit codes, timeout, and cancellation") {
    TestTempDir temp;
    SystemProcessExecutor executor;

    ProcessRequest normal;
    normal.argv = {"/bin/sh", "-c", "echo out; echo err >&2; exit 0"};
    normal.logPath = temp.file("normal.log");
    ProcessResult normalResult = executor.run(normal, nullptr);
    CHECK(normalResult.started == true);
    CHECK(normalResult.exitCode == 0);
    CHECK(normalResult.logText.find("out") != std::string::npos);
    CHECK(normalResult.logText.find("err") != std::string::npos);

    ProcessRequest nonzero = normal;
    nonzero.argv = {"/bin/sh", "-c", "exit 7"};
    nonzero.logPath = temp.file("nonzero.log");
    ProcessResult nonzeroResult = executor.run(nonzero, nullptr);
    CHECK(nonzeroResult.started == true);
    CHECK(nonzeroResult.exitCode == 7);

    ProcessRequest missing;
    missing.argv = {"/nonexistent/msxbas2rom-missing-executable"};
    missing.logPath = temp.file("missing.log");
    ProcessResult missingResult = executor.run(missing, nullptr);
    CHECK(missingResult.started == false);
    CHECK(missingResult.error.size() > 0);

    ProcessRequest timeout;
    timeout.argv = {"/bin/sh", "-c", "sleep 5"};
    timeout.logPath = temp.file("timeout.log");
    timeout.timeoutSeconds = 1;
    std::chrono::steady_clock::time_point started =
        std::chrono::steady_clock::now();
    ProcessResult timeoutResult = executor.run(timeout, nullptr);
    long long elapsedMs =
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - started)
            .count();
    CHECK(timeoutResult.timedOut == true);
    CHECK(elapsedMs < 2500);

    std::shared_ptr<TestCancelToken> token =
        std::make_shared<TestCancelToken>();
    std::thread canceller([token]() {
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
      token->cancel();
    });
    ProcessRequest cancelled;
    cancelled.argv = {"/bin/sh", "-c", "sleep 5"};
    cancelled.logPath = temp.file("cancelled.log");
    cancelled.timeoutSeconds = 10;
    ProcessResult cancelledResult = executor.run(cancelled, token);
    canceller.join();
    CHECK(cancelledResult.cancelled == true);
  }

  TEST_CASE("Pre-cancelled process does not invoke inherited SIGTERM handler") {
    TestTempDir temp;
    SystemProcessExecutor executor;
    int markerPipe[2] = {-1, -1};
    REQUIRE(pipe(markerPipe) == 0);

    inheritedSignalMarkerWritten = 0;
    inheritedSignalMarkerFd = markerPipe[1];
    struct sigaction action;
    action.sa_handler = recordInheritedSignal;
    sigemptyset(&action.sa_mask);
    action.sa_flags = 0;
    struct sigaction previousAction;
    REQUIRE(sigaction(SIGTERM, &action, &previousAction) == 0);

    std::shared_ptr<TestCancelToken> token =
        std::make_shared<TestCancelToken>();
    token->cancel();
    ProcessRequest request;
    request.argv = {"/bin/sh", "-c", "sleep 0.2; touch child-ran"};
    request.workingDirectory = temp.path();
    request.logPath = temp.file("pre-cancelled.log");
    request.timeoutSeconds = 10;
    ProcessResult result = executor.run(request, token);

    (void)sigaction(SIGTERM, &previousAction, nullptr);
    close(markerPipe[1]);
    char marker = 0;
    ssize_t markerRead = read(markerPipe[0], &marker, sizeof(marker));
    close(markerPipe[0]);
    inheritedSignalMarkerFd = -1;

    CHECK(result.cancelled == true);
    CHECK(markerRead == 0);
    CHECK(inheritedSignalMarkerWritten == 0);
    CHECK(testFileExists(temp.file("child-ran")) == false);
  }

  TEST_CASE("OpenMSX capture runner writes artifacts, escapes Tcl, and cleans run directory") {
    TestTempDir temp;
    std::string stubPath = temp.file("stub-openmsx.sh");
    writeText(stubPath, kStubOpenMsx);
    REQUIRE(chmod(stubPath.c_str(), 0700) == 0);
    writeText(temp.file("program.rom"), "rom");

    OpenMsxLauncherConfig config;
    config.executable = stubPath;
    OpenMsxCaptureRunner runner(config);

    DebugCaptureExecutionRequest request;
    request.romPath = temp.file("program.rom");
    request.romBaseName = debugRomBaseName(request.romPath);
    request.options.vram.enabled = true;
    request.options.vram.full = false;
    request.options.vram.start = 0;
    request.options.vram.length = 16;
    request.options.includeCpuRegisters = true;
    DebugCaptureBreakpoint breakpoint;
    breakpoint.label = "END\"; [exec touch pwn]; #";
    breakpoint.address = 0x8000;
    breakpoint.hasCondition = true;
    breakpoint.conditionKind = "pcInSlot";
    breakpoint.conditionBlock = 2;
    request.options.breakpoints.push_back(breakpoint);

    DebugCaptureExecutionResult result;
    REQUIRE(runner.execute(request, nullptr, result) == true);
    CHECK(result.success == true);
    CHECK(result.trigger == "fallback");
    CHECK(result.emulatedTime == 2.5);
    CHECK(result.machine == "Sharp_HB-8000_1.2");
    CHECK(result.ramSize == 16384);
    CHECK(result.vramStart == 0);
    CHECK(result.vramLength == 16);
    CHECK(result.vramPhysicalSize == 16);
    CHECK(result.hasCpuRegisters == true);
    CHECK(result.cpuRegisters.size() == 26);
    CHECK(result.programStartStatus == "unavailable");
    CHECK(result.programStartAddress == -1);
    CHECK(testFileExists(temp.file("program.ram-c000-ffff.bin")));
    CHECK(testFileExists(temp.file("program.screen.png")));
    CHECK(testFileExists(temp.file("program.cpu-regs.bin")));
    CHECK(testFileExists(temp.file("config-copy.tcl")));
    std::string configCopy = readText(temp.file("config-copy.tcl"));
    CHECK(configCopy.find("msxDebugMetadataFile") != std::string::npos);
    CHECK(configCopy.find("pc_in_slot X X 2") != std::string::npos);
    CHECK(configCopy.find("\\\"") != std::string::npos);
    CHECK(configCopy.find("\\[exec touch pwn\\]") != std::string::npos);
    CHECK(configCopy.find("debug set_bp 32768") != std::string::npos);
    CHECK(configCopy.find(
              "msxDebugProgramStartStatus \"MSX debug program start "
              "status\" \"unavailable\"") != std::string::npos);
    CHECK(configCopy.find("msxDebugProgramStartAddress") == std::string::npos);
    CHECK(directoryHasRunDirectory(temp.path()) == false);

    OpenMsxLauncherConfig missingConfig;
    missingConfig.executable = temp.file("missing-openmsx");
    OpenMsxCaptureRunner missingRunner(missingConfig);
    DebugCaptureExecutionResult missingResult;
    CHECK(missingRunner.execute(request, nullptr, missingResult) == false);
    CHECK(missingResult.errorCode == "emulator_not_found");
    CHECK(missingResult.errorHint.find("get_compiler_reference") !=
          std::string::npos);
    CHECK(missingResult.errorHint.find("openmsxSetup") !=
          std::string::npos);
    CHECK(directoryHasRunDirectory(temp.path()) == false);

    OpenMsxLauncherConfig sleeperConfig;
    sleeperConfig.executable = "/bin/sh";
    sleeperConfig.extraArgs.push_back("-c");
    sleeperConfig.extraArgs.push_back("sleep 5");
    OpenMsxCaptureRunner sleeperRunner(sleeperConfig);
    DebugCaptureExecutionRequest timeoutRequest = request;
    timeoutRequest.options.timeoutSeconds = 1;
    DebugCaptureExecutionResult timeoutResult;
    CHECK(sleeperRunner.execute(timeoutRequest, nullptr, timeoutResult) ==
          false);
    CHECK(timeoutResult.timedOut == true);
    CHECK(timeoutResult.errorCode == "capture_timeout");
    CHECK(directoryHasRunDirectory(temp.path()) == false);

    std::shared_ptr<TestCancelToken> token =
        std::make_shared<TestCancelToken>();
    std::thread canceller([token]() {
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
      token->cancel();
    });
    DebugCaptureExecutionRequest cancelRequest = request;
    cancelRequest.options.timeoutSeconds = 10;
    DebugCaptureExecutionResult cancelResult;
    CHECK(sleeperRunner.execute(cancelRequest, token, cancelResult) == false);
    canceller.join();
    CHECK(cancelResult.cancelled == true);
    CHECK(directoryHasRunDirectory(temp.path()) == false);
  }

  TEST_CASE("OpenMSX capture runner resolves program start from header or override") {
    TestTempDir temp;
    std::string stubPath = temp.file("stub-openmsx.sh");
    writeText(stubPath, kStubOpenMsx);
    REQUIRE(chmod(stubPath.c_str(), 0700) == 0);
    std::string rom("AB", 2);
    rom.push_back(static_cast<char>(0x10));
    rom.push_back(static_cast<char>(0x40));
    rom += "payload";
    writeText(temp.file("cart.rom"), rom);

    OpenMsxLauncherConfig config;
    config.executable = stubPath;
    OpenMsxCaptureRunner runner(config);

    DebugCaptureExecutionRequest request;
    request.romPath = temp.file("cart.rom");
    request.romBaseName = debugRomBaseName(request.romPath);
    DebugCaptureExecutionResult result;
    REQUIRE(runner.execute(request, nullptr, result) == true);
    CHECK(result.programStartStatus == "not_started");
    CHECK(result.programStartAddress == 0x4010);
    std::string headerConfig = readText(temp.file("config-copy.tcl"));
    CHECK(headerConfig.find(
              "msxDebugProgramStart \"MSX debug wait for program start\" "
              "\"1\"") != std::string::npos);
    CHECK(headerConfig.find(
              "msxDebugProgramStartAddress \"MSX debug program start "
              "address\" \"16400\"") != std::string::npos);
    CHECK(headerConfig.find("debug set_bp 16400 1 [list "
                            "msx_debug_program_started 16400]") !=
          std::string::npos);

    std::string plainRom(0x4000, '\0');
    std::string plainHeader("AB", 2);
    plainHeader.push_back(static_cast<char>(0x18));
    plainHeader.push_back(static_cast<char>(0x40));
    plainHeader += std::string(6, '\0');
    plainHeader += "MSXB2R";
    plainHeader += "payload";
    plainRom += plainHeader;
    writeText(temp.file("plain.rom"), plainRom);
    DebugCaptureExecutionRequest plainRequest;
    plainRequest.romPath = temp.file("plain.rom");
    plainRequest.romBaseName = debugRomBaseName(plainRequest.romPath);
    DebugCaptureExecutionResult plainResult;
    REQUIRE(runner.execute(plainRequest, nullptr, plainResult) == true);
    CHECK(plainResult.programStartStatus == "not_started");
    CHECK(plainResult.programStartAddress == 0x4018);
    std::string plainConfig = readText(temp.file("config-copy.tcl"));
    CHECK(plainConfig.find("debug set_bp 16408 1 [list "
                           "msx_debug_program_started 16408]") !=
          std::string::npos);

    request.options.hasProgramStartAddress = true;
    request.options.programStartAddress = 0x8074;
    DebugCaptureExecutionResult overrideResult;
    REQUIRE(runner.execute(request, nullptr, overrideResult) == true);
    CHECK(overrideResult.programStartStatus == "not_started");
    CHECK(overrideResult.programStartAddress == 0x8074);
    std::string overrideConfig = readText(temp.file("config-copy.tcl"));
    CHECK(overrideConfig.find(
              "msxDebugProgramStartAddress \"MSX debug program start "
              "address\" \"32884\"") != std::string::npos);
    CHECK(overrideConfig.find("debug set_bp 32884 1 [list "
                              "msx_debug_program_started 32884]") !=
          std::string::npos);

    request.options.waitForProgramStart = false;
    DebugCaptureExecutionResult disabledResult;
    REQUIRE(runner.execute(request, nullptr, disabledResult) == true);
    CHECK(disabledResult.programStartStatus == "disabled");
    std::string disabledConfig = readText(temp.file("config-copy.tcl"));
    CHECK(disabledConfig.find(
              "msxDebugProgramStart \"MSX debug wait for program start\"") ==
          std::string::npos);
    CHECK(disabledConfig.find("debug set_bp 32884 1 [list "
                              "msx_debug_program_started 32884]") ==
          std::string::npos);

    writeText(temp.file("timeout.rom"), rom);
    DebugCaptureExecutionRequest timeoutRequest;
    timeoutRequest.romPath = temp.file("timeout.rom");
    timeoutRequest.romBaseName = debugRomBaseName(timeoutRequest.romPath);
    DebugCaptureExecutionResult timeoutResult;
    CHECK(runner.execute(timeoutRequest, nullptr, timeoutResult) == false);
    CHECK(timeoutResult.errorCode == "program_start_timeout");
    CHECK(timeoutResult.trigger == "program_start_timeout");
    CHECK(timeoutResult.emulatedTime == 4.25);
    CHECK(timeoutResult.programCounter == 4660);
    CHECK(timeoutResult.programStartAddress == 16400);
    CHECK(timeoutResult.errorMessage.find("4.25s") != std::string::npos);
    CHECK(timeoutResult.errorMessage.find("0x1234") != std::string::npos);
    CHECK(timeoutResult.errorMessage.find("0x4010") != std::string::npos);
    CHECK(timeoutResult.errorHint.find("programStartTimeoutSeconds") !=
          std::string::npos);
    CHECK(directoryHasRunDirectory(temp.path()) == false);
  }
#endif
}

// NOLINTEND
