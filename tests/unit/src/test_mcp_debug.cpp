/***
 * @file test_mcp_debug.cpp
 * @brief Headless MSX memory-debug capture, store, and memory reader tests
 */

// NOLINTBEGIN

#include <algorithm>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "debug_capture_paths.h"
#include "debug_capture_store.h"
#include "debug_capture_types.h"
#include "doctest/doctest.h"
#include "in_memory_workspace_file_system.h"
#include "msx_debug_capture_service.h"
#include "msx_memory_reader.h"
#include "source_revision.h"
#include "test_mcp_support.h"
#include "workspace_path_resolver.h"

using nlohmann::json;

namespace {

class AtomicTestToken : public CancellationToken {
 private:
  bool cancelled;

 public:
  AtomicTestToken() : cancelled(false) {}
  void cancel() { cancelled = true; }
  bool isCancelled() const override { return cancelled; }
};

class FakeCaptureRunner : public DebugCaptureRunner {
 public:
  int calls;
  DebugCaptureExecutionRequest lastRequest;
  std::function<bool(const DebugCaptureExecutionRequest&,
                     const std::shared_ptr<CancellationToken>&,
                     DebugCaptureExecutionResult&)>
      handler;

  FakeCaptureRunner() : calls(0) {}

  bool execute(
      const DebugCaptureExecutionRequest& request,
      const std::shared_ptr<CancellationToken>& cancellation,
      DebugCaptureExecutionResult& result) override {
    calls++;
    lastRequest = request;
    if (handler) return handler(request, cancellation, result);
    result.success = false;
    result.errorCode = "emulator_failed";
    result.errorMessage = "Fake runner has no handler";
    return false;
  }
};

struct DebugFixture {
  std::shared_ptr<InMemoryWorkspaceFileSystem> fs;
  std::shared_ptr<WorkspacePathResolver> resolver;
  std::shared_ptr<FakeCaptureRunner> runner;
  std::shared_ptr<DebugCaptureStore> store;
  std::shared_ptr<MsxMemoryReader> reader;
  std::shared_ptr<MsxDebugCaptureService> service;
  long long now;
  int idCounter;

  DebugFixture()
      : fs(std::make_shared<InMemoryWorkspaceFileSystem>()),
        resolver(std::make_shared<WorkspacePathResolver>(fs)),
        runner(std::make_shared<FakeCaptureRunner>()),
        now(100),
        idCounter(0) {
    fs->addDirectory("/ws");
    WorkspaceError error;
    resolver->initialize("/ws", error);
    long long* clockValue = &now;
    int* counterValue = &idCounter;
    store = std::make_shared<DebugCaptureStore>(
        [clockValue]() { return *clockValue; },
        [counterValue]() {
          (*counterValue)++;
          return std::string("capture-") + std::to_string(*counterValue);
        },
        3600, 8);
    reader = std::make_shared<MsxMemoryReader>(fs);
    service = std::make_shared<MsxDebugCaptureService>(fs, resolver, runner,
                                                       store, reader);
    fs->addBinaryFile("/ws/program.rom",
                      std::vector<unsigned char>{0x41, 0x42});
  }

  void installDefaultHandler() {
    runner->handler = [this](const DebugCaptureExecutionRequest& request,
                             const std::shared_ptr<CancellationToken>&,
                             DebugCaptureExecutionResult& result) -> bool {
      std::vector<unsigned char> ram(16384, 0);
      ram[0] = 0x11;
      ram[1] = 0x22;
      ram[0x3FFF] = 0xEE;
      fs->addBinaryFile(debugArtifactPath(request.romPath, "ram"), ram);

      if (request.options.screenshot) {
        fs->addBinaryFile(debugArtifactPath(request.romPath, "screenshot"),
                          std::vector<unsigned char>{0x89, 'P', 'N', 'G'});
      }
      if (request.options.vram.enabled) {
        int length = request.options.vram.full ? 16
                                                : request.options.vram.length;
        std::vector<unsigned char> vram(static_cast<std::size_t>(length), 0x33);
        fs->addBinaryFile(debugArtifactPath(request.romPath, "vram"), vram);
        std::vector<unsigned char> regs(64, 0x44);
        fs->addBinaryFile(debugArtifactPath(request.romPath, "vdpRegs"), regs);
        result.vramStart = request.options.vram.full
                               ? 0
                               : request.options.vram.start;
        result.vramLength = length;
        result.vramPhysicalSize = 16;
      }
      if (request.options.includeCpuRegisters) {
        std::vector<unsigned char> cpu(26, 0);
        for (std::size_t i = 0; i < cpu.size(); i++) {
          cpu[i] = static_cast<unsigned char>(i + 1);
        }
        fs->addBinaryFile(debugArtifactPath(request.romPath, "cpuRegs"), cpu);
        result.hasCpuRegisters = true;
        result.cpuRegisters = cpu;
      }

      result.success = true;
      result.exitCode = 0;
      result.trigger = "fallback";
      result.emulatedTime = request.options.delaySeconds;
      result.machine = request.options.machine;
      result.ramSize = 16384;
      result.screenshot = request.options.screenshot;
      result.screenshotMode = request.options.screenshotMode;
      result.programStartStatus = "started";
      result.programStartAddress = 0x4010;
      result.programStartTime = 0.1;
      return true;
    };
  }
};

std::vector<unsigned char> bytesOfSize(std::size_t size,
                                       unsigned char start) {
  std::vector<unsigned char> bytes(size, 0);
  for (std::size_t i = 0; i < size; i++) {
    bytes[i] = static_cast<unsigned char>(start + i);
  }
  return bytes;
}

void addSnapshotArtifact(DebugCaptureSnapshot& snapshot,
                         std::shared_ptr<InMemoryWorkspaceFileSystem> fs,
                         const std::string& kind, const std::string& relative,
                         const std::vector<unsigned char>& bytes) {
  std::string canonical = "/ws/" + relative;
  fs->addBinaryFile(canonical, bytes);
  DebugCaptureArtifact artifact;
  artifact.kind = kind;
  artifact.canonicalPath = canonical;
  artifact.relativePath = relative;
  artifact.size = bytes.size();
  artifact.revision = contentRevision(bytes);
  snapshot.artifacts[kind] = artifact;
}

}  // namespace

TEST_SUITE("MCP debug capture service") {
  TEST_CASE("Capture validates paths, normalizes options, and returns metadata") {
    DebugFixture fixture;
    fixture.installDefaultHandler();

    DebugCaptureSnapshot snapshot;
    DebugCaptureError error;
    auto token = std::make_shared<AtomicTestToken>();
    REQUIRE(fixture.service->capture("program.rom", DebugCaptureOptions(),
                                     token, snapshot, error) == true);
    CHECK(fixture.runner->calls == 1);
    CHECK(fixture.runner->lastRequest.options.machine == "Sharp_HB-8000_1.2");
    CHECK(fixture.runner->lastRequest.options.delaySeconds == 5.0);
    CHECK(fixture.runner->lastRequest.options.screenshot == true);
    CHECK(fixture.runner->lastRequest.options.screenshotMode == "scaled");
    CHECK(fixture.runner->lastRequest.options.throttle.empty());
    CHECK(snapshot.id == "capture-1");
    CHECK(snapshot.metadata.trigger == "fallback");
    CHECK(snapshot.metadata.emulatedTime == 5.0);
    CHECK(snapshot.metadata.machine == "Sharp_HB-8000_1.2");
    CHECK(snapshot.metadata.ramSize == 16384);
    CHECK(snapshot.metadata.programStartStatus == "started");
    CHECK(snapshot.metadata.programStartAddress == 0x4010);
    CHECK(snapshot.metadata.programStartTime == 0.1);
    CHECK(snapshot.artifacts.count("ram") == 1);
    CHECK(snapshot.artifacts.count("screenshot") == 1);
    CHECK(snapshot.artifacts["ram"].relativePath ==
          "program.ram-c000-ffff.bin");
    CHECK(snapshot.artifacts["ram"].size == 16384);
    CHECK(snapshot.artifacts["ram"].revision.size() > 0);

    DebugCaptureOptions accelerated;
    accelerated.accelerate = true;
    DebugCaptureSnapshot second;
    REQUIRE(fixture.service->capture("program.rom", accelerated, token, second,
                                     error) == true);
    CHECK(fixture.runner->lastRequest.options.throttle == "off");

    DebugCaptureOptions withInput;
    withInput.accelerate = true;
    DebugInputEvent event;
    event.time = 1.0;
    event.kind = "key";
    event.key = "RETURN";
    event.duration = 0.1;
    withInput.input.push_back(event);
    REQUIRE(fixture.service->capture("program.rom", withInput, token,
                                     second, error) == true);
    CHECK(fixture.runner->lastRequest.options.throttle == "on");

    DebugCaptureOptions explicitThrottle = withInput;
    explicitThrottle.throttle = "off";
    REQUIRE(fixture.service->capture("program.rom", explicitThrottle, token,
                                     second, error) == true);
    CHECK(fixture.runner->lastRequest.options.throttle == "off");

    auto cancelledToken = std::make_shared<AtomicTestToken>();
    cancelledToken->cancel();
    int callsBefore = fixture.runner->calls;
    CHECK(fixture.service->capture("program.rom", DebugCaptureOptions(),
                                   cancelledToken, second, error) == false);
    CHECK(error.code == "capture_cancelled");
    CHECK(fixture.runner->calls == callsBefore);
  }

  TEST_CASE("Capture rejects invalid paths, options, breakpoints, and input") {
    DebugFixture fixture;
    fixture.installDefaultHandler();
    auto token = std::make_shared<AtomicTestToken>();
    DebugCaptureSnapshot snapshot;
    DebugCaptureError error;

    int callsBefore = fixture.runner->calls;
    CHECK(fixture.service->capture("missing.rom", DebugCaptureOptions(), token,
                                   snapshot, error) == false);
    CHECK(error.code == "rom_not_found");
    CHECK(fixture.runner->calls == callsBefore);

    CHECK(fixture.service->capture("../outside.rom", DebugCaptureOptions(),
                                   token, snapshot, error) == false);
    CHECK(error.code == "path_outside_workspace");
    CHECK(fixture.runner->calls == callsBefore);

    DebugCaptureOptions invalid = DebugCaptureOptions();
    invalid.machine = "bad machine";
    CHECK(fixture.service->capture("program.rom", invalid, token, snapshot,
                                   error) == false);
    CHECK(error.code == "invalid_machine");

    invalid = DebugCaptureOptions();
    invalid.delaySeconds = -1.0;
    CHECK(fixture.service->capture("program.rom", invalid, token, snapshot,
                                   error) == false);
    CHECK(error.code == "invalid_delay");

    invalid = DebugCaptureOptions();
    DebugCaptureBreakpoint breakpoint;
    breakpoint.address = 0x8000;
    breakpoint.hasCondition = true;
    breakpoint.conditionKind = "tcl";
    breakpoint.conditionBlock = 1;
    invalid.breakpoints.push_back(breakpoint);
    CHECK(fixture.service->capture("program.rom", invalid, token, snapshot,
                                   error) == false);
    CHECK(error.code == "invalid_breakpoint_condition");

    invalid = DebugCaptureOptions();
    DebugInputEvent event;
    event.time = 0.5;
    event.kind = "key";
    event.key = "NOT_A_KEY";
    invalid.input.push_back(event);
    CHECK(fixture.service->capture("program.rom", invalid, token, snapshot,
                                   error) == false);
    CHECK(error.code == "unsupported_input_key");

    invalid = DebugCaptureOptions();
    invalid.throttle = "fast";
    CHECK(fixture.service->capture("program.rom", invalid, token, snapshot,
                                   error) == false);
    CHECK(error.code == "invalid_throttle");

    invalid = DebugCaptureOptions();
    invalid.hasProgramStartAddress = true;
    invalid.programStartAddress = 70000;
    CHECK(fixture.service->capture("program.rom", invalid, token, snapshot,
                                   error) == false);
    CHECK(error.code == "invalid_program_start");

    invalid = DebugCaptureOptions();
    invalid.programStartTimeoutSeconds = 0.0;
    CHECK(fixture.service->capture("program.rom", invalid, token, snapshot,
                                   error) == false);
    CHECK(error.code == "invalid_program_start_timeout");
  }

  TEST_CASE("Capture includes optional VRAM, CPU registers, and failure context") {
    DebugFixture fixture;
    fixture.installDefaultHandler();
    auto token = std::make_shared<AtomicTestToken>();
    DebugCaptureOptions options;
    options.includeCpuRegisters = true;
    options.vram.enabled = true;
    options.vram.full = false;
    options.vram.start = 0x100;
    options.vram.length = 8;
    options.breakpoints.push_back(DebugCaptureBreakpoint());
    options.breakpoints.back().label = "END";
    options.breakpoints.back().address = 0x8000;

    DebugCaptureSnapshot snapshot;
    DebugCaptureError error;
    REQUIRE(fixture.service->capture("program.rom", options, token, snapshot,
                                     error) == true);
    CHECK(snapshot.artifacts.count("vram") == 1);
    CHECK(snapshot.artifacts.count("vdpRegs") == 1);
    CHECK(snapshot.artifacts.count("cpuRegs") == 1);
    CHECK(snapshot.metadata.vramStart == 0x100);
    CHECK(snapshot.metadata.vramLength == 8);
    CHECK(snapshot.metadata.vramPhysicalSize == 16);
    CHECK(snapshot.metadata.hasCpuRegisters == true);
    REQUIRE(snapshot.metadata.registers.size() == 26);
    CHECK(snapshot.metadata.registers[0].name == "F");
    CHECK(snapshot.metadata.registers[0].value == 1);
    CHECK(snapshot.metadata.registers[25].name == "R");
    CHECK(snapshot.metadata.registers[25].value == 26);

    fixture.runner->handler =
        [](const DebugCaptureExecutionRequest&,
           const std::shared_ptr<CancellationToken>&,
           DebugCaptureExecutionResult& result) -> bool {
      result.success = false;
      result.errorCode = "emulator_failed";
      result.errorMessage = "openMSX failed";
      result.errorHint = "Check config";
      result.logTail = "last log line";
      return false;
    };
    CHECK(fixture.service->capture("program.rom", options, token, snapshot,
                                   error) == false);
    CHECK(error.code == "emulator_failed");
    CHECK(error.message.find("last log line") != std::string::npos);
  }
}

TEST_SUITE("MCP debug capture store") {
  TEST_CASE("Store handles expire, cap retention, and detect stale artifacts") {
    long long now = 100;
    int id = 0;
    auto fs = std::make_shared<InMemoryWorkspaceFileSystem>();
    DebugCaptureStore store(
        [&now]() { return now; },
        [&id]() {
          id++;
          return std::string("cap-") + std::to_string(id);
        },
        3600, 2);

    DebugCaptureSnapshot first;
    DebugCaptureArtifact artifact;
    artifact.kind = "ram";
    artifact.canonicalPath = "/ws/program.ram-c000-ffff.bin";
    artifact.relativePath = "program.ram-c000-ffff.bin";
    artifact.revision = contentRevision(std::vector<unsigned char>{1, 2, 3});
    artifact.size = 3;
    first.artifacts["ram"] = artifact;
    std::string firstId = store.put(first);
    CHECK(firstId == "cap-1");

    std::shared_ptr<DebugCaptureSnapshot> loaded;
    DebugCaptureError error;
    REQUIRE(store.get(firstId, loaded, error) == true);
    CHECK(loaded->id == "cap-1");
    CHECK(store.get("missing", loaded, error) == false);
    CHECK(error.code == "capture_not_found");

    fs->addBinaryFile("/ws/program.ram-c000-ffff.bin",
                      std::vector<unsigned char>{1, 2, 3});
    std::string changedKind;
    std::string changedPath;
    CHECK(store.isStale(*loaded, *fs, changedKind, changedPath) == false);

    fs->addBinaryFile("/ws/program.ram-c000-ffff.bin",
                      std::vector<unsigned char>{1, 2, 4});
    CHECK(store.isStale(*loaded, *fs, changedKind, changedPath) == true);
    CHECK(changedKind == "ram");
    CHECK(changedPath == "program.ram-c000-ffff.bin");

    auto emptyFs = std::make_shared<InMemoryWorkspaceFileSystem>();
    CHECK(store.isStale(*loaded, *emptyFs, changedKind, changedPath) == true);
    CHECK(changedKind == "ram");

    now += 200;
    DebugCaptureSnapshot second;
    std::string secondId = store.put(second);
    DebugCaptureSnapshot third;
    std::string thirdId = store.put(third);
    CHECK(secondId == "cap-2");
    CHECK(thirdId == "cap-3");
    CHECK(store.get(firstId, loaded, error) == false);
    CHECK(error.code == "capture_not_found");
    CHECK(store.get(secondId, loaded, error) == true);
    now += 3601;
    CHECK(store.get(thirdId, loaded, error) == false);
    CHECK(error.code == "capture_expired");
  }
}

TEST_SUITE("MCP memory region reader") {
  TEST_CASE("Reader slices RAM, VRAM, VDP regs, and CPU registers") {
    auto fs = std::make_shared<InMemoryWorkspaceFileSystem>();
    fs->addDirectory("/ws");
    auto reader = std::make_shared<MsxMemoryReader>(fs);
    DebugCaptureSnapshot snapshot;
    snapshot.metadata.vramStart = 0x100;
    snapshot.metadata.vramLength = 8;

    std::vector<unsigned char> ram(16384, 0x2E);
    ram[0] = 0x41;
    ram[1] = 0x42;
    ram[0x3FFF] = 0x5A;
    addSnapshotArtifact(snapshot, fs, "ram", "program.ram-c000-ffff.bin", ram);

    std::vector<unsigned char> vram = bytesOfSize(8, 0x10);
    addSnapshotArtifact(snapshot, fs, "vram", "program.vram.bin", vram);
    std::vector<unsigned char> vdp = bytesOfSize(64, 0x20);
    addSnapshotArtifact(snapshot, fs, "vdpRegs", "program.vdp-regs.bin", vdp);
    std::vector<unsigned char> cpu = bytesOfSize(26, 1);
    addSnapshotArtifact(snapshot, fs, "cpuRegs", "program.cpu-regs.bin", cpu);

    MsxMemoryReadResult result;
    DebugCaptureError error;
    REQUIRE(reader->read(snapshot, "ram", true, 0xC000, true, 4, result,
                         error) == true);
    CHECK(result.address == 0xC000);
    CHECK(result.length == 4);
    CHECK(result.regionSize == 16384);
    CHECK(result.hex == "41422e2e");
    CHECK(result.ascii == "AB..");

    REQUIRE(reader->read(snapshot, "ram", false, 0, false, 0, result,
                         error) == true);
    CHECK(result.address == 0xC000);
    CHECK(result.length == 256);
    CHECK(reader->read(snapshot, "ram", true, 0xFFFF, false, 0, result,
                       error) == true);
    CHECK(result.length == 1);
    CHECK(result.hex == "5a");

    CHECK(reader->read(snapshot, "ram", true, 0xBFFF, true, 1, result,
                       error) == false);
    CHECK(error.code == "invalid_memory_range");
    CHECK(reader->read(snapshot, "ram", true, 0xC000, true, 4097, result,
                       error) == false);
    CHECK(error.code == "invalid_memory_range");
    CHECK(reader->read(snapshot, "ram", true, 0xFFFE, true, 4, result,
                       error) == false);
    CHECK(error.code == "invalid_memory_range");

    REQUIRE(reader->read(snapshot, "vram", true, 0x100, true, 4, result,
                         error) == true);
    CHECK(result.address == 0x100);
    CHECK(result.regionSize == 8);
    CHECK(result.hex == "10111213");
    CHECK(reader->read(snapshot, "vram", true, 0x108, true, 1, result,
                       error) == false);
    CHECK(error.code == "invalid_memory_range");

    REQUIRE(reader->read(snapshot, "vdpRegs", false, 0, true, 64, result,
                         error) == true);
    CHECK(result.hex.substr(0, 4) == "2021");

    REQUIRE(reader->read(snapshot, "cpuRegs", false, 0, false, 0, result,
                         error) == true);
    REQUIRE(result.registers.size() == 26);
    CHECK(result.registers[1].name == "A");
    CHECK(result.registers[1].value == 2);
    CHECK(result.registers[23].name == "PCl");
    CHECK(result.registers[23].value == 24);

    DebugCaptureSnapshot empty;
    CHECK(reader->read(empty, "vram", false, 0, false, 0, result, error) ==
          false);
    CHECK(error.code == "artifact_not_found");
    CHECK(reader->read(empty, "cpuRegs", false, 0, false, 0, result,
                       error) == false);
    CHECK(error.code == "artifact_not_found");
  }

  TEST_CASE("Service reports unknown and stale capture handles") {
    DebugFixture fixture;
    fixture.installDefaultHandler();
    auto token = std::make_shared<AtomicTestToken>();
    DebugCaptureSnapshot snapshot;
    DebugCaptureError error;
    REQUIRE(fixture.service->capture("program.rom", DebugCaptureOptions(),
                                     token, snapshot, error) == true);

    MsxMemoryReadResult read;
    CHECK(fixture.service->readMemory("unknown", "ram", false, 0, false, 0,
                                      read, error) == false);
    CHECK(error.code == "capture_not_found");

    std::vector<unsigned char> changed(16384, 0x99);
    fixture.fs->addBinaryFile("/ws/program.ram-c000-ffff.bin", changed);
    CHECK(fixture.service->readMemory(snapshot.id, "ram", false, 0, false, 0,
                                      read, error) == false);
    CHECK(error.code == "capture_stale");

    std::vector<unsigned char> screenshot;
    DebugCaptureSnapshot loaded;
    CHECK(fixture.service->readScreenshot(snapshot.id, screenshot, loaded,
                                          error) == false);
    CHECK(error.code == "capture_stale");
  }
}

namespace {

void installFixtureCaptureHandler(McpTestFixture& fixture) {
  fixture.debugCaptureRunner->handler =
      [&fixture](const DebugCaptureExecutionRequest& request,
                 const std::shared_ptr<CancellationToken>&,
                 DebugCaptureExecutionResult& result) -> bool {
    std::vector<unsigned char> ram(16384, 0);
    ram[0] = 0x01;
    ram[1] = 0x02;
    ram[0x3FFF] = 0x03;
    fixture.fs->addBinaryFile(debugArtifactPath(request.romPath, "ram"), ram);
    result.success = true;
    result.exitCode = 0;
    result.trigger = "breakpoint:END@32768";
    result.emulatedTime = request.options.delaySeconds;
    result.machine = request.options.machine;
    result.ramSize = 16384;
    result.screenshot = request.options.screenshot;
    result.screenshotMode = request.options.screenshotMode;
    result.programStartStatus = "not_started";
    result.programStartAddress = request.options.hasProgramStartAddress
                                     ? request.options.programStartAddress
                                     : 0x4010;
    result.programStartTime = -1.0;
    if (request.options.screenshot) {
      fixture.fs->addBinaryFile(debugArtifactPath(request.romPath, "screenshot"),
                                std::vector<unsigned char>{0x89, 'P', 'N', 'G'});
    }
    if (request.options.vram.enabled) {
      int length = request.options.vram.full ? 16
                                              : request.options.vram.length;
      fixture.fs->addBinaryFile(debugArtifactPath(request.romPath, "vram"),
                                std::vector<unsigned char>(
                                    static_cast<std::size_t>(length), 0));
      fixture.fs->addBinaryFile(
          debugArtifactPath(request.romPath, "vdpRegs"),
          std::vector<unsigned char>(64, 0));
      result.vramStart =
          request.options.vram.full ? 0 : request.options.vram.start;
      result.vramLength = length;
      result.vramPhysicalSize = 16;
    }
    if (request.options.includeCpuRegisters) {
      std::vector<unsigned char> cpu(26, 0);
      for (std::size_t i = 0; i < cpu.size(); i++) {
        cpu[i] = static_cast<unsigned char>(i + 1);
      }
      fixture.fs->addBinaryFile(debugArtifactPath(request.romPath, "cpuRegs"),
                                cpu);
      result.hasCpuRegisters = true;
      result.cpuRegisters = cpu;
    }
    return true;
  };
}

}  // namespace

TEST_SUITE("MCP debug tools") {
  TEST_CASE("Debug tools capture, read, and return image content") {
    McpTestFixture fixture;
    fixture.addBinary("program.rom", std::vector<unsigned char>{1, 2, 3});
    installFixtureCaptureHandler(fixture);

    json tools = fixture.request("tools/list", json::object(), 1);
    REQUIRE(tools.contains("result"));
    std::vector<std::string> names;
    std::map<std::string, json> byName;
    for (std::size_t i = 0; i < tools["result"]["tools"].size(); i++) {
      const json& tool = tools["result"]["tools"][i];
      names.push_back(tool.value("name", ""));
      byName[tool.value("name", "")] = tool;
    }
    std::vector<std::string> sorted = names;
    std::sort(sorted.begin(), sorted.end());
    CHECK(names == sorted);
    CHECK(byName.count("capture_msx_memory") == 1);
    CHECK(byName.count("read_msx_memory") == 1);
    CHECK(byName.count("get_msx_screenshot") == 1);
    CHECK(byName["capture_msx_memory"]["annotations"].value(
              "readOnlyHint", true) == false);
    CHECK(byName["capture_msx_memory"]["annotations"].value(
              "destructiveHint", false) == true);
    CHECK(byName["read_msx_memory"]["annotations"].value(
              "readOnlyHint", false) == true);

    json args = json::object();
    args["path"] = "program.rom";
    args["machine"] = "Panasonic_FS-A1WX";
    args["delaySeconds"] = 2.5;
    args["screenshotMode"] = "raw";
    args["vram"] = true;
    args["includeCpuRegisters"] = true;
    json breakpoint = json::object();
    breakpoint["label"] = "END";
    breakpoint["address"] = 32768;
    json condition = json::object();
    condition["kind"] = "pcInSlot";
    condition["block"] = 2;
    breakpoint["condition"] = condition;
    args["breakpoints"] = json::array({breakpoint});
    args["programStartAddress"] = 32884;
    args["programStartTimeoutSeconds"] = 12.5;
    json inputEvent = json::object();
    inputEvent["time"] = 1.0;
    inputEvent["kind"] = "key";
    inputEvent["key"] = "RETURN";
    inputEvent["duration"] = 0.05;
    args["input"] = json::array({inputEvent});
    args["accelerate"] = true;

    json response = fixture.callTool("capture_msx_memory", args, 2);
    const json& result = response["result"];
    CHECK(result.value("isError", false) == false);
    const json& structured = result["structuredContent"];
    CHECK(structured.value("ok", false) == true);
    std::string captureId = structured.value("captureId", "");
    REQUIRE(captureId.size() > 0);
    CHECK(structured.value("trigger", "") == "breakpoint:END@32768");
    CHECK(structured.value("emulatedTime", 0.0) == 2.5);
    CHECK(structured.value("machine", "") == "Panasonic_FS-A1WX");
    CHECK(structured["programStart"].value("status", "") == "not_started");
    CHECK(structured["programStart"].value("entryAddress", 0) == 32884);
    CHECK(structured["programStart"].contains("emulatedTime") == false);
    CHECK(structured["artifacts"].contains("ram"));
    CHECK(structured["artifacts"]["ram"].value("path", "") ==
          "program.ram-c000-ffff.bin");
    CHECK(structured["artifacts"].contains("screenshot"));
    CHECK(structured["artifacts"].contains("vram"));
    CHECK(structured["artifacts"].contains("vdpRegs"));
    CHECK(structured["artifacts"].contains("cpuRegs"));
    CHECK(structured["registers"].value("F", 0) == 1);
    CHECK(structured["registers"].value("A", 0) == 2);
    CHECK(fixture.debugCaptureRunner->lastRequest.options.throttle == "on");
    CHECK(fixture.debugCaptureRunner->lastRequest.options.breakpoints.size() ==
          1);
    CHECK(fixture.debugCaptureRunner->lastRequest.options.breakpoints[0]
              .conditionBlock == 2);
    CHECK(fixture.debugCaptureRunner->lastRequest.options.waitForProgramStart ==
          true);
    CHECK(fixture.debugCaptureRunner->lastRequest.options.hasProgramStartAddress ==
          true);
    CHECK(fixture.debugCaptureRunner->lastRequest.options.programStartAddress ==
          32884);
    CHECK(fixture.debugCaptureRunner->lastRequest.options
              .programStartTimeoutSeconds == 12.5);

    json readRam = json::object();
    readRam["captureId"] = captureId;
    readRam["region"] = "ram";
    readRam["address"] = 0xC000;
    readRam["length"] = 2;
    json ramResponse = fixture.callTool("read_msx_memory", readRam, 3);
    const json& ramStructured = ramResponse["result"]["structuredContent"];
    CHECK(ramStructured.value("ok", false) == true);
    CHECK(ramStructured.value("hex", "") == "0102");
    CHECK(ramStructured.value("ascii", "") == "..");
    CHECK(ramStructured.value("regionSize", 0) == 16384);

    json readVram = readRam;
    readVram["region"] = "vram";
    readVram["address"] = 0;
    readVram["length"] = 4;
    json vramResponse = fixture.callTool("read_msx_memory", readVram, 4);
    CHECK(vramResponse["result"]["structuredContent"].value("ok", false) ==
          true);

    json readCpu = json::object();
    readCpu["captureId"] = captureId;
    readCpu["region"] = "cpuRegs";
    json cpuResponse = fixture.callTool("read_msx_memory", readCpu, 5);
    const json& cpuStructured = cpuResponse["result"]["structuredContent"];
    CHECK(cpuStructured.value("ok", false) == true);
    CHECK(cpuStructured["registers"].value("A", 0) == 2);
    CHECK(cpuStructured["registers"].value("R", 0) == 26);

    json screenshot = json::object();
    screenshot["captureId"] = captureId;
    json screenshotResponse =
        fixture.callTool("get_msx_screenshot", screenshot, 6);
    const json& screenshotResult = screenshotResponse["result"];
    CHECK(screenshotResult.value("isError", false) == false);
    CHECK(screenshotResult["structuredContent"].value("mimeType", "") ==
          "image/png");
    CHECK(screenshotResult["structuredContent"].value("size", 0) == 4);
    CHECK(screenshotResult["structuredContent"].value("path", "") ==
          "program.screen.png");
    REQUIRE(screenshotResult["content"].size() == 2);
    CHECK(screenshotResult["content"][0].value("type", "") == "text");
    CHECK(screenshotResult["content"][1].value("type", "") == "image");
    CHECK(screenshotResult["content"][1].value("mimeType", "") == "image/png");
    CHECK(screenshotResult["content"][1].value("data", "").size() > 0);

    fixture.addBinary("program.ram-c000-ffff.bin",
                      std::vector<unsigned char>(16384, 0xFF));
    json staleResponse = fixture.callTool("read_msx_memory", readRam, 7);
    CHECK(staleResponse["result"].value("isError", false) == false);
    CHECK(staleResponse["result"]["structuredContent"].value("motivo", "") ==
          "capture_stale");
    json staleScreenshot =
        fixture.callTool("get_msx_screenshot", screenshot, 8);
    CHECK(staleScreenshot["result"]["structuredContent"].value("motivo", "") ==
          "capture_stale");

    json unknown = json::object();
    unknown["captureId"] = "missing";
    unknown["region"] = "ram";
    json unknownResponse = fixture.callTool("read_msx_memory", unknown, 9);
    CHECK(unknownResponse["result"]["structuredContent"].value("motivo", "") ==
          "capture_not_found");
  }

  TEST_CASE("Screenshot disabled returns artifact_not_found") {
    McpTestFixture fixture;
    fixture.addBinary("program.rom", std::vector<unsigned char>{1});
    installFixtureCaptureHandler(fixture);
    json args = json::object();
    args["path"] = "program.rom";
    args["screenshot"] = false;
    json response = fixture.callTool("capture_msx_memory", args, 1);
    const json& structured = response["result"]["structuredContent"];
    CHECK(structured.value("ok", false) == true);
    CHECK(structured.value("screenshot", true) == false);
    CHECK(structured["artifacts"].contains("screenshot") == false);
    json screenshot = json::object();
    screenshot["captureId"] = structured.value("captureId", "");
    json missing = fixture.callTool("get_msx_screenshot", screenshot, 2);
    CHECK(missing["result"].value("isError", false) == false);
    CHECK(missing["result"]["structuredContent"].value("motivo", "") ==
          "artifact_not_found");
  }

  TEST_CASE("Unavailable program start returns a structured warning") {
    McpTestFixture fixture;
    fixture.addBinary("program.rom", std::vector<unsigned char>{1});
    fixture.debugCaptureRunner->handler =
        [&fixture](const DebugCaptureExecutionRequest& request,
                   const std::shared_ptr<CancellationToken>&,
                   DebugCaptureExecutionResult& result) -> bool {
      std::vector<unsigned char> ram(16384, 0);
      fixture.fs->addBinaryFile(debugArtifactPath(request.romPath, "ram"), ram);
      fixture.fs->addBinaryFile(debugArtifactPath(request.romPath, "screenshot"),
                                std::vector<unsigned char>{0x89, 'P', 'N', 'G'});
      result.success = true;
      result.exitCode = 0;
      result.trigger = "fallback";
      result.emulatedTime = 2.1;
      result.machine = request.options.machine;
      result.ramSize = 16384;
      result.screenshot = request.options.screenshot;
      result.screenshotMode = request.options.screenshotMode;
      result.programStartStatus = "unavailable";
      result.programStartAddress = -1;
      result.programStartTime = -1.0;
      return true;
    };
    json args = json::object();
    args["path"] = "program.rom";
    json response = fixture.callTool("capture_msx_memory", args, 1);
    const json& result = response["result"];
    CHECK(result.value("isError", false) == false);
    const json& structured = result["structuredContent"];
    CHECK(structured.value("ok", false) == true);
    CHECK(structured["programStart"].value("status", "") == "unavailable");
    CHECK(structured["programStart"].value("code", "") ==
          "program_start_unavailable");
    CHECK(structured["programStart"].value("hint", "").find(
              "programStartAddress") != std::string::npos);
    REQUIRE(structured.contains("warnings"));
    REQUIRE(structured["warnings"].is_array());
    REQUIRE(structured["warnings"].size() == 1);
    CHECK(structured["warnings"][0].get<std::string>().find(
              "program_start_unavailable") != std::string::npos);
  }

  TEST_CASE("Program start timeout is returned as a recoverable diagnostic") {
    McpTestFixture fixture;
    fixture.addBinary("program.rom", std::vector<unsigned char>{1});
    fixture.debugCaptureRunner->handler =
        [](const DebugCaptureExecutionRequest&,
           const std::shared_ptr<CancellationToken>&,
           DebugCaptureExecutionResult& result) -> bool {
      result.success = false;
      result.errorCode = "program_start_timeout";
      result.errorMessage =
          "Program did not reach entry address 0x4010 before the emulated "
          "program start timeout: emulatedTime=2.5s, pc=0x1234";
      result.errorHint =
          "Increase programStartTimeoutSeconds, verify programStartAddress, or "
          "set waitForProgramStart=false to use power-on timing.";
      return false;
    };
    json args = json::object();
    args["path"] = "program.rom";
    args["programStartTimeoutSeconds"] = 5;
    json response = fixture.callTool("capture_msx_memory", args, 1);
    const json& result = response["result"];
    CHECK(result.value("isError", false) == false);
    const json& structured = result["structuredContent"];
    CHECK(structured.value("ok", true) == false);
    CHECK(structured.value("motivo", "") == "program_start_timeout");
    CHECK(structured.value("detalhe", "").find("2.5s") != std::string::npos);
    CHECK(structured.value("detalhe", "").find("0x1234") !=
          std::string::npos);
    CHECK(structured.value("detalhe", "").find("0x4010") !=
          std::string::npos);
    CHECK(structured.value("dica", "").find("programStartTimeoutSeconds") !=
          std::string::npos);
  }

  TEST_CASE("Capture validates schema, raw Tcl, input keys, and joystick limits") {
    McpTestFixture fixture;
    fixture.addBinary("program.rom", std::vector<unsigned char>{1});
    installFixtureCaptureHandler(fixture);

    json rawCondition = json::object();
    rawCondition["path"] = "program.rom";
    json breakpoint = json::object();
    breakpoint["address"] = 32768;
    breakpoint["condition"] = "[pc_in_slot X X 2]";
    rawCondition["breakpoints"] = json::array({breakpoint});
    json rawResponse = fixture.callTool("capture_msx_memory", rawCondition, 1);
    CHECK(rawResponse["result"].value("isError", false) == false);
    CHECK(rawResponse["result"]["structuredContent"].value("motivo", "") ==
          "invalid_arguments");

    json executableArg = json::object();
    executableArg["path"] = "program.rom";
    executableArg["openmsxExecutable"] = "/bin/sh";
    json executableResponse =
        fixture.callTool("capture_msx_memory", executableArg, 2);
    CHECK(executableResponse["result"].value("isError", false) == false);

    json negativeDelay = json::object();
    negativeDelay["path"] = "program.rom";
    negativeDelay["delaySeconds"] = -1;
    json delayResponse =
        fixture.callTool("capture_msx_memory", negativeDelay, 3);
    CHECK(delayResponse["result"].value("isError", false) == false);

    json invalidStart = json::object();
    invalidStart["path"] = "program.rom";
    invalidStart["programStartAddress"] = 70000;
    json invalidStartResponse =
        fixture.callTool("capture_msx_memory", invalidStart, 40);
    CHECK(invalidStartResponse["result"]["structuredContent"].value("motivo", "") ==
          "invalid_arguments");

    json invalidStartTimeout = json::object();
    invalidStartTimeout["path"] = "program.rom";
    invalidStartTimeout["programStartTimeoutSeconds"] = 0;
    json invalidStartTimeoutResponse =
        fixture.callTool("capture_msx_memory", invalidStartTimeout, 41);
    CHECK(invalidStartTimeoutResponse["result"]["structuredContent"].value(
              "motivo", "") == "invalid_program_start_timeout");

    int callsBefore = fixture.debugCaptureRunner->calls;
    json badKey = json::object();
    badKey["path"] = "program.rom";
    json event = json::object();
    event["time"] = 1.0;
    event["kind"] = "key";
    event["key"] = "NOT_A_KEY";
    badKey["input"] = json::array({event});
    json badKeyResponse = fixture.callTool("capture_msx_memory", badKey, 4);
    CHECK(badKeyResponse["result"].value("isError", false) == false);
    CHECK(badKeyResponse["result"]["structuredContent"].value("motivo", "") ==
          "unsupported_input_key");
    CHECK(fixture.debugCaptureRunner->calls == callsBefore);

    fixture.debugCaptureRunner->handler =
        [](const DebugCaptureExecutionRequest&,
           const std::shared_ptr<CancellationToken>&,
           DebugCaptureExecutionResult& result) -> bool {
      result.success = false;
      result.errorCode = "joystick_unavailable";
      result.errorMessage = "Joystick input requires an X11 display";
      result.errorHint = "Set DISPLAY";
      return false;
    };
    json joystick = json::object();
    joystick["path"] = "program.rom";
    json joyEvent = json::object();
    joyEvent["time"] = 1.0;
    joyEvent["kind"] = "joy";
    joyEvent["direction"] = "left";
    joyEvent["state"] = "down";
    joystick["input"] = json::array({joyEvent});
    json joystickResponse = fixture.callTool("capture_msx_memory", joystick, 5);
    CHECK(joystickResponse["result"].value("isError", false) == false);
    CHECK(joystickResponse["result"]["structuredContent"].value("motivo", "") ==
          "joystick_unavailable");
  }
}

// NOLINTEND
