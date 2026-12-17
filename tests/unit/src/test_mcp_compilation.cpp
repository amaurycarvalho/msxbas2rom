/***
 * @file test_mcp_compilation.cpp
 * @brief Structured compilation, cancellation, snapshots, and option mapping tests
 */

// NOLINTBEGIN

#include <memory>
#include <string>
#include <vector>

#include "build_options.h"
#include "build_options_resolver.h"
#include "cancellation_token.h"
#include "compilation_dependency_recorder.h"
#include "compilation_options_mapper.h"
#include "compilation_request.h"
#include "compilation_result.h"
#include "compilation_snapshot.h"
#include "compilation_snapshot_store.h"
#include "compilation_use_case.h"
#include "doctest/doctest.h"
#include "in_memory_resource_content_source.h"
#include "in_memory_rom_writer.h"
#include "in_memory_source_resolver.h"
#include "in_memory_symbol_output_sink.h"
#include "in_memory_workspace_file_system.h"
#include "recording_resource_content_source.h"
#include "recording_source_resolver.h"
#include "snapshot_staleness_checker.h"
#include "source_revision.h"
#include "test_support.h"
#include "workspace_path_resolver.h"

namespace {

class CountingToken : public CancellationToken {
 private:
  mutable int checks;
  int cancelAfter;

 public:
  explicit CountingToken(int after) : checks(0), cancelAfter(after) {}
  bool isCancelled() const override {
    checks++;
    return checks >= cancelAfter;
  }
  int callCount() const { return checks; }
};

struct MapperFixture {
  std::shared_ptr<InMemoryWorkspaceFileSystem> fs;
  std::shared_ptr<WorkspacePathResolver> resolver;
  CompilationOptionsMapper mapper;

  MapperFixture()
      : fs(std::make_shared<InMemoryWorkspaceFileSystem>()),
        resolver(std::make_shared<WorkspacePathResolver>(fs)),
        mapper(fs, resolver) {
    fs->addDirectory("/ws");
    fs->addDirectory("/ws/src");
    fs->addDirectory("/ws/out");
    fs->addTextFile("/ws/src/main.bas", "10 END\n");
    fs->addTextFile("/ws/file.rom", "x");
    WorkspaceError error;
    resolver->initialize("/ws", error);
  }
};

}  // namespace

TEST_SUITE("Structured compilation") {
  TEST_CASE("Successful in-memory compile exposes metadata and dependencies") {
    auto source = std::make_shared<InMemorySourceResolver>();
    source->add("main.bas", "INCLUDE \"child.bas\"\n10 PRINT \"OK\"\n20 END\n");
    source->add("child.bas", "5 PRINT \"CHILD\"\n");
    auto resources = std::make_shared<InMemoryResourceContentSource>();
    auto sink = std::make_shared<InMemorySymbolOutputSink>();
    auto writer = std::make_shared<InMemoryRomWriter>();
    auto recorder = std::make_shared<CompilationDependencyRecorder>();
    auto recordingSource =
        std::make_shared<RecordingSourceResolver>(source, recorder);
    auto recordingResources =
        std::make_shared<RecordingResourceContentSource>(resources, recorder);

    auto opts = std::make_shared<BuildOptions>();
    build_options::setInputFilename(opts, "main.bas");
    opts->symbols = BuildOptions::SymbolsMode::Symbol;

    CompilationRequest request(opts, recordingSource, makeTestKernelImage(),
                               recordingResources, sink, writer);
    request.dependencyRecorder = recorder;

    CompilationUseCase useCase;
    CompilationResult result = useCase.execute(request);

    REQUIRE(result.success == true);
    CHECK(result.exitCode == 0);
    CHECK(result.cancelled == false);
    CHECK(result.diagnosticEntries.empty() == false);
    CHECK(result.symbols.empty() == false);
    bool foundCode = false;
    for (std::size_t i = 0; i < result.symbols.size(); i++) {
      if (result.symbols[i].kind == "code") {
        foundCode = true;
        CHECK(result.symbols[i].sourceLine >= 0);
        break;
      }
    }
    CHECK(foundCode);
    CHECK(result.hasStatistics == true);
    CHECK(result.statistics.codeSize > 0);
    CHECK(result.statistics.romSize > 0);
    CHECK(result.hasArtifactMetadata == true);
    CHECK(result.artifactMetadata.size > 0);
    CHECK(result.artifactMetadata.pageCount > 0);
    CHECK(result.artifactMetadata.checksum.find(':') != std::string::npos);
    CHECK(result.artifactMetadata.entryAddress >= 0x4000);
    CHECK(result.artifactMetadata.entryAddress <= 0x7FFF);
    CHECK(result.symbolsFilename == "main.symbol");
    CHECK(result.dependencyRevisions.count("main.bas") == 1);
    CHECK(result.dependencyRevisions.count("child.bas") == 1);
  }

  TEST_CASE("Failure exposes diagnostics and failure context without symbols") {
    auto source = std::make_shared<InMemorySourceResolver>();
    source->add("bad.bas", "10 PRINT (\n20 END\n");
    auto resources = std::make_shared<InMemoryResourceContentSource>();
    auto sink = std::make_shared<InMemorySymbolOutputSink>();
    auto writer = std::make_shared<InMemoryRomWriter>();

    auto opts = std::make_shared<BuildOptions>();
    build_options::setInputFilename(opts, "bad.bas");
    CompilationRequest request(opts, source, makeTestKernelImage(), resources,
                               sink, writer);

    CompilationUseCase useCase;
    CompilationResult result = useCase.execute(request);

    CHECK(result.success == false);
    CHECK(result.exitCode == 1);
    CHECK(result.artifact.get() == nullptr);
    CHECK(result.symbols.empty());
    CHECK(result.diagnosticEntries.empty() == false);
    CHECK(result.diagnosticsText.empty() == false);
  }

  TEST_CASE("Resource recording captures text and binary dependency revisions") {
    auto inner = std::make_shared<InMemoryResourceContentSource>();
    inner->addText("asset.txt", "hello");
    inner->addBinary("asset.bin", std::vector<unsigned char>{1, 2, 3});
    auto recorder = std::make_shared<CompilationDependencyRecorder>();
    auto recording = std::make_shared<RecordingResourceContentSource>(
        inner, recorder);
    recording->setReferencingFile("/ws/main.bas");

    std::string text;
    std::string error;
    REQUIRE(recording->readText("asset.txt", text, error) == true);
    std::vector<unsigned char> bytes;
    REQUIRE(recording->readBinary("asset.bin", bytes, error) == true);

    std::map<std::string, std::string> revisions = recorder->revisions();
    REQUIRE(revisions.count("asset.txt") == 1);
    REQUIRE(revisions.count("asset.bin") == 1);
    CHECK(revisions["asset.txt"] == contentRevision(std::string("hello")));
    CHECK(revisions["asset.bin"] ==
          contentRevision(std::vector<unsigned char>{1, 2, 3}));
  }
}

TEST_SUITE("Compilation cancellation") {
  TEST_CASE("Cancelled compile stops and reports cancellation") {
    auto source = std::make_shared<InMemorySourceResolver>();
    source->add("main.bas", "10 PRINT \"OK\"\n20 PRINT \"MORE\"\n30 END\n");
    auto resources = std::make_shared<InMemoryResourceContentSource>();
    auto sink = std::make_shared<InMemorySymbolOutputSink>();
    auto writer = std::make_shared<InMemoryRomWriter>();
    auto opts = std::make_shared<BuildOptions>();
    build_options::setInputFilename(opts, "main.bas");

    auto token = std::make_shared<CountingToken>(3);
    CompilationRequest request(opts, source, makeTestKernelImage(), resources,
                               sink, writer);
    request.cancellationToken = token;

    CompilationUseCase useCase;
    CompilationResult result = useCase.execute(request);

    CHECK(result.success == false);
    CHECK(result.cancelled == true);
    CHECK(result.exitCode == 1);
    CHECK(result.artifact.get() == nullptr);
    CHECK(writer->hasArtifact() == false);
  }

  TEST_CASE("Already cancelled token prevents compilation") {
    auto source = std::make_shared<InMemorySourceResolver>();
    source->add("main.bas", "10 END\n");
    auto resources = std::make_shared<InMemoryResourceContentSource>();
    auto sink = std::make_shared<InMemorySymbolOutputSink>();
    auto writer = std::make_shared<InMemoryRomWriter>();
    auto opts = std::make_shared<BuildOptions>();
    build_options::setInputFilename(opts, "main.bas");

    auto token = std::make_shared<CountingToken>(1);
    CompilationRequest request(opts, source, makeTestKernelImage(), resources,
                               sink, writer);
    request.cancellationToken = token;

    CompilationUseCase useCase;
    CompilationResult result = useCase.execute(request);
    CHECK(result.cancelled == true);
    CHECK(result.success == false);
    CHECK(writer->hasArtifact() == false);
  }
}

TEST_SUITE("Compilation snapshots") {
  TEST_CASE("Opaque handles expire and cap retention") {
    long long now = 100;
    int idCounter = 0;
    auto clock = [&now]() { return now; };
    auto ids = [&idCounter]() {
      idCounter++;
      return std::string("snapshot-") + std::to_string(idCounter);
    };
    CompilationSnapshotStore store(clock, ids, 3600, 2);

    CompilationSnapshot first;
    first.result.success = true;
    std::string firstId = store.put(first);
    CHECK(firstId == "snapshot-1");

    std::shared_ptr<CompilationSnapshot> loaded;
    std::string code, message, hint;
    REQUIRE(store.get(firstId, loaded, code, message, hint) == true);
    CHECK(loaded->result.success == true);

    CHECK(store.get("missing", loaded, code, message, hint) == false);
    CHECK(code == "compilation_not_found");

    CompilationSnapshot second;
    second.result.success = false;
    std::string secondId = store.put(second);
    now += 200;
    CompilationSnapshot third;
    third.result.success = true;
    std::string thirdId = store.put(third);
    CHECK(store.get(firstId, loaded, code, message, hint) == false);
    CHECK(code == "compilation_not_found");
    CHECK(store.get(secondId, loaded, code, message, hint) == true);
    CHECK(loaded->result.success == false);
    CHECK(store.get(thirdId, loaded, code, message, hint) == true);

    now += 3601;
    CHECK(store.get(thirdId, loaded, code, message, hint) == false);
    CHECK(code == "compilation_expired");
  }

  TEST_CASE("Staleness checker detects edited and missing dependencies") {
    auto fs = std::make_shared<InMemoryWorkspaceFileSystem>();
    fs->addDirectory("/ws");
    fs->addTextFile("/ws/main.bas", "10 END\n");
    auto resolver = std::make_shared<WorkspacePathResolver>(fs);
    WorkspaceError error;
    resolver->initialize("/ws", error);
    SnapshotStalenessChecker checker(fs, resolver);

    CompilationSnapshot snapshot;
    snapshot.primaryInput = "/ws/main.bas";
    snapshot.result.dependencyRevisions["main.bas"] =
        contentRevision(std::string("10 END\n"));

    std::string changed;
    CHECK(checker.isStale(snapshot, changed) == false);

    std::string writeError;
    REQUIRE(fs->writeTextAtomic("/ws/main.bas", "10 PRINT 1\n", writeError) ==
            true);
    CHECK(checker.isStale(snapshot, changed) == true);
    CHECK(changed == "main.bas");
  }
}

TEST_SUITE("MCP compilation options mapper") {
  TEST_CASE("Maps all typed options into confined BuildOptions") {
    MapperFixture fixture;
    CompilationOptionsInput input;
    input.path = "src/main.bas";
    input.hasCompileMode = true;
    input.compileMode = "ascii8";
    input.autoMode = true;
    input.hasInputPath = true;
    input.inputPath = "src";
    input.hasOutputPath = true;
    input.outputPath = "out";
    input.pinGameGraphics = true;
    input.forceOverflowModules.push_back("module-a");
    input.hasSymbols = true;
    input.symbols = "noi";
    input.lineNumbers = true;
    input.debug = true;
    input.quiet = true;

    CompilationOptionsMappingResult result;
    REQUIRE(fixture.mapper.map(input, result) == true);
    REQUIRE(result.options.get() != nullptr);
    CHECK(result.inputCanonical == "/ws/src/main.bas");
    CHECK(result.options->inputFilename == "/ws/src/main.bas");
    CHECK(result.options->inputPath == "/ws/src");
    CHECK(result.options->outputPath == "/ws/out");
    CHECK(result.options->baseFilename == "/ws/out/main[ASCII8]");
    CHECK(result.options->outputFilename == "/ws/out/main[ASCII8].rom");
    CHECK(result.options->compileMode ==
          BuildOptions::CompileMode::ASCII8);
    CHECK(result.options->megaROM == true);
    CHECK(result.options->autoROM == true);
    CHECK(result.options->pinGameGraphics == true);
    CHECK(result.options->forceOverflowModules.size() == 1);
    CHECK(result.options->symbols == BuildOptions::SymbolsMode::NoICE);
    CHECK(result.options->lineNumber == true);
    CHECK(result.options->debug == true);
    CHECK(result.options->quiet == true);
  }

  TEST_CASE("Maps compile modes and symbols listed by the schema") {
    MapperFixture fixture;
    const char* modes[] = {"plain", "ascii8", "ascii16", "ascii16x",
                           "konami4", "konamiSCC"};
    BuildOptions::CompileMode expectedModes[] = {
        BuildOptions::CompileMode::Plain,
        BuildOptions::CompileMode::ASCII8,
        BuildOptions::CompileMode::ASCII16,
        BuildOptions::CompileMode::ASCII16X,
        BuildOptions::CompileMode::Konami4,
        BuildOptions::CompileMode::KonamiSCC};
    for (std::size_t i = 0; i < sizeof(modes) / sizeof(modes[0]); i++) {
      CompilationOptionsInput input;
      input.path = "src/main.bas";
      input.hasCompileMode = true;
      input.compileMode = modes[i];
      CompilationOptionsMappingResult result;
      REQUIRE(fixture.mapper.map(input, result) == true);
      CHECK(result.options->compileMode == expectedModes[i]);
    }

    const char* symbolModes[] = {"none", "noi", "omds", "symbol", "cdb",
                                 "elf"};
    BuildOptions::SymbolsMode expectedSymbols[] = {
        BuildOptions::SymbolsMode::None, BuildOptions::SymbolsMode::NoICE,
        BuildOptions::SymbolsMode::Omds, BuildOptions::SymbolsMode::Symbol,
        BuildOptions::SymbolsMode::Cdb, BuildOptions::SymbolsMode::Elf};
    for (std::size_t i = 0; i < sizeof(symbolModes) / sizeof(symbolModes[0]);
         i++) {
      CompilationOptionsInput input;
      input.path = "src/main.bas";
      input.hasSymbols = true;
      input.symbols = symbolModes[i];
      CompilationOptionsMappingResult result;
      REQUIRE(fixture.mapper.map(input, result) == true);
      CHECK(result.options->symbols == expectedSymbols[i]);
    }
  }

  TEST_CASE("Rejects invalid values and paths outside workspace") {
    MapperFixture fixture;
    CompilationOptionsInput input;
    input.path = "src/main.bas";
    input.hasCompileMode = true;
    input.compileMode = "pcoded";
    CompilationOptionsMappingResult result;
    CHECK(fixture.mapper.map(input, result) == false);
    CHECK(result.error.code == "invalid_arguments");

    input = CompilationOptionsInput();
    input.path = "src/main.bas";
    input.hasSymbols = true;
    input.symbols = "bad";
    CHECK(fixture.mapper.map(input, result) == false);
    CHECK(result.error.code == "invalid_arguments");

    input = CompilationOptionsInput();
    input.path = "src/main.bas";
    input.hasOutputPath = true;
    input.outputPath = "../outside";
    CHECK(fixture.mapper.map(input, result) == false);
    CHECK(result.error.code == "path_outside_workspace");

    input = CompilationOptionsInput();
    input.path = "src/main.bas";
    input.hasOutputPath = true;
    input.outputPath = "file.rom";
    CHECK(fixture.mapper.map(input, result) == false);
    CHECK(result.error.code == "invalid_output_path");

    input = CompilationOptionsInput();
    input.path = "src/main.bas";
    input.hasOutputPath = true;
    input.outputPath = "missing";
    CHECK(fixture.mapper.map(input, result) == false);
    CHECK(result.error.code == "invalid_output_path");

    input = CompilationOptionsInput();
    input.path = "../outside.bas";
    CHECK(fixture.mapper.map(input, result) == false);
    CHECK(result.error.code == "path_outside_workspace");

    input = CompilationOptionsInput();
    CHECK(fixture.mapper.map(input, result) == false);
    CHECK(result.error.code == "invalid_arguments");
  }
}

// NOLINTEND
