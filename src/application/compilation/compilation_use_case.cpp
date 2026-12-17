/***
 * @file compilation_use_case.cpp
 * @brief Application compilation workflow implementation
 * @author Amaury Carvalho (2026)
 */

#include "compilation_use_case.h"

#include <cstdio>
#include <cstring>
#include <set>
#include <string>

#include "build_options.h"
#include "build_options_resolver.h"
#include "cancellation_token.h"
#include "code_node.h"
#include "compilation_dependency_recorder.h"
#include "lexeme.h"
#include "compiler.h"
#include "kernel_image.h"
#include "kernel_module_library.h"
#include "lexer.h"
#include "logger.h"
#include "resource_content_source.h"
#include "resource_manager.h"
#include "source_revision.h"
#include "symbol_export_context.h"
#include "parser.h"
#include "resource_content_source.h"
#include "resource_manager.h"
#include "rom.h"
#include "rom_artifact.h"
#include "rom_writer.h"
#include "source_resolver.h"
#include "symbol_manager.h"
#include "symbol_output_sink.h"
#include "z80.h"

using namespace std;


static string severityName(Logger::LogLevel level) {
  switch (level) {
    case Logger::LogLevel::INFO:
      return "info";
    case Logger::LogLevel::WARNING:
      return "warning";
    case Logger::LogLevel::DEBUG:
      return "debug";
    case Logger::LogLevel::ERR:
      return "error";
  }
  return "info";
}

static string lexemeTypeName(const shared_ptr<Lexeme>& lexeme) {
  if (!lexeme) return "";
  return lexeme->getSubTypeName();
}

static void populateDiagnosticEntries(CompilationResult& result) {
  result.diagnosticEntries.clear();
  if (!result.diagnostics) return;
  vector<Logger::LogEntry>& entries = result.diagnostics->getAll();
  for (std::size_t i = 0; i < entries.size(); i++) {
    CompilationDiagnosticEntry item;
    item.severity = severityName(entries[i].severity);
    item.message = entries[i].message;
    item.file = entries[i].file;
    item.line = entries[i].line;
    item.column = entries[i].column;
    item.code = entries[i].code;
    result.diagnosticEntries.push_back(item);
  }
  result.diagnosticsText = result.diagnostics->trace().toString();
}

static void populateSymbols(CompilationResult& result,
                            shared_ptr<Compiler> compiler) {
  result.symbols.clear();
  if (!compiler) return;
  shared_ptr<SymbolManager> manager = compiler->getSymbolManager();
  if (!manager || !manager->context) return;
  shared_ptr<SymbolExportContext> context = manager->context;

  for (std::size_t i = 0; i < context->kernelSymbolAddresses.size(); i++) {
    if (context->kernelSymbolAddresses[i].size() < 3) continue;
    CompilationSymbol symbol;
    symbol.name = context->kernelSymbolAddresses[i][0];
    symbol.kind = "kernel";
    symbol.type = context->kernelSymbolAddresses[i][2];
    symbol.address =
        stoi(context->kernelSymbolAddresses[i][1], nullptr, 16);
    symbol.segment = 0;
    symbol.size = 0;
    symbol.isCode =
        symbol.type.find("jump") != string::npos ||
        symbol.type.find("code") != string::npos;
    symbol.sourceLine = 0;
    result.symbols.push_back(symbol);
  }

  for (std::size_t i = 0; i < context->codeList.size(); i++) {
    shared_ptr<CodeNode> item = context->codeList[i];
    if (!item || !item->debug) continue;
    CompilationSymbol symbol;
    symbol.name = item->name;
    if (item->is_code) {
      symbol.kind = "code";
    } else if (item->name.compare(0, 4, "LIT_") == 0) {
      symbol.kind = "literal";
    } else {
      symbol.kind = "data";
    }
    symbol.type = lexemeTypeName(item->lexeme);
    symbol.address = (item->segm << 16) | item->addr_within_segm;
    symbol.segment = item->segm;
    symbol.size = item->length;
    symbol.isCode = item->is_code;
    symbol.sourceLine = item->lineNumber;
    result.symbols.push_back(symbol);
  }

  for (std::size_t i = 0; i < context->dataList.size(); i++) {
    shared_ptr<CodeNode> item = context->dataList[i];
    if (!item || !item->debug) continue;
    CompilationSymbol symbol;
    symbol.name = item->name;
    symbol.kind = "variable";
    symbol.type = lexemeTypeName(item->lexeme);
    symbol.address = (item->segm << 16) | item->addr_within_segm;
    symbol.segment = item->segm;
    symbol.size = item->length;
    symbol.isCode = false;
    symbol.sourceLine = item->lineNumber;
    result.symbols.push_back(symbol);
  }
}

static void populateStatistics(CompilationResult& result,
                               shared_ptr<Compiler> compiler,
                               shared_ptr<Rom> rom, bool megaROM) {
  if (!compiler || !rom) return;
  CompilationStatistics stats;
  stats.codeSize = compiler->getCodeSize();
  stats.ramSize = compiler->getRamSize();
  stats.ramUsagePercent = compiler->getRamMemoryPerc();
  stats.romSize = rom->romSize;
  stats.romCodeSize = rom->codeSize;
  stats.romResourcesSize = rom->resourcesSize;
  stats.codeShare = rom->codeShare;
  stats.resourcesShare = rom->resourcesShare;
  stats.kernelShare = rom->kernelShare;
  shared_ptr<ResourceManager> resources = compiler->getResourceManager();
  if (resources) {
    stats.resourceCount = static_cast<int>(resources->resources.size());
    stats.resourcesPackedSize = resources->resourcesPackedSize;
    stats.resourcesUnpackedSize = resources->resourcesUnpackedSize;
    stats.packedRate = resources->packedRate;
  }
  stats.hasFont = compiler->getFont();
  stats.hasAkm = compiler->getAkm();
  stats.hasTinySprite = compiler->getHasTinySprite();
  stats.megaROM = megaROM;
  stats.pt3 = compiler->getPt3();
  shared_ptr<Parser> parser = compiler->getParser();
  stats.fileSupport = parser ? parser->getHasFileSupport() : false;
  shared_ptr<RomArtifact> artifact = rom->getArtifact();
  if (artifact) {
    stats.resourceMapSegment = artifact->resourceMapSegment;
    stats.resourceMapAddress = artifact->resourceMapAddress;
  }
  result.statistics = stats;
  result.hasStatistics = true;
}

static void populateResourceEntries(CompilationResult& result,
                                    shared_ptr<Compiler> compiler) {
  result.resources.clear();
  if (!compiler) return;
  shared_ptr<ResourceManager> manager = compiler->getResourceManager();
  if (!manager) return;
  for (std::size_t i = 0; i < manager->resources.size(); i++) {
    shared_ptr<ResourceReader> reader = manager->resources[i];
    if (!reader) continue;
    CompilationResourceEntry entry;
    entry.index = static_cast<int>(i);
    entry.path = i < manager->resourcePaths.size()
                     ? manager->resourcePaths[i]
                     : reader->getFilename();
    entry.packed = reader->isPacked;
    entry.packedSize = reader->packedSize;
    entry.unpackedSize = reader->unpackedSize;
    result.resources.push_back(entry);
  }
}

static int findArtifactEntryAddress(
    const vector<vector<unsigned char>>& pages) {
  int firstValidAddress = -1;
  for (std::size_t i = 0; i < pages.size(); i++) {
    const vector<unsigned char>& page = pages[i];
    if (page.size() < 4 || page[0] != 'A' || page[1] != 'B') continue;
    int initAddress = static_cast<int>(page[2]) |
                      (static_cast<int>(page[3]) << 8);
    if (initAddress < 0x4000 || initAddress > 0x7FFF) continue;
    if (page.size() >= 16 &&
        std::memcmp(&page[10], "MSXB2R", 6) == 0) {
      return initAddress;
    }
    if (firstValidAddress < 0) firstValidAddress = initAddress;
  }
  return firstValidAddress;
}

static void populateArtifactMetadata(CompilationResult& result,
                                     shared_ptr<Compiler> compiler,
                                     shared_ptr<Rom> rom,
                                     const shared_ptr<BuildOptions>& opts) {
  if (!rom || !opts) return;
  shared_ptr<RomArtifact> artifact = rom->getArtifact();
  if (!artifact) return;
  CompilationArtifactMetadata metadata;
  metadata.filename = opts->outputFilename;
  metadata.pageCount = static_cast<int>(artifact->pages.size());
  metadata.megaROM = artifact->megaROM;
  vector<unsigned char> bytes;
  for (std::size_t i = 0; i < artifact->pages.size(); i++) {
    bytes.insert(bytes.end(), artifact->pages[i].begin(),
                 artifact->pages[i].end());
  }
  metadata.size = static_cast<long long>(bytes.size());
  metadata.checksum = contentRevision(bytes);
  metadata.entryAddress = findArtifactEntryAddress(artifact->pages);
  result.artifactMetadata = metadata;
  result.hasArtifactMetadata = true;
  if (compiler && opts->symbols != BuildOptions::SymbolsMode::None) {
    shared_ptr<SymbolManager> manager = compiler->getSymbolManager();
    if (manager && manager->context) {
      result.symbolsFilename = manager->context->exportFilename;
    }
  }
}

static void finalizeFailure(CompilationResult& result) {
  result.success = false;
  result.exitCode = 1;
  if (result.diagnostics) {
    populateDiagnosticEntries(result);
    if (result.failureMessage.empty()) {
      result.failureMessage = result.diagnostics->trace().toString();
    }
  }
  if (result.diagnosticsText.empty()) {
    result.diagnosticsText = result.failureMessage;
  }
}

static void appendLogger(shared_ptr<Logger> target, shared_ptr<Logger> source) {
  if (target && source) target->add(source);
}

CompilationResult CompilationUseCase::execute(
    const CompilationRequest& request) {
  CompilationResult result;
  shared_ptr<BuildOptions> opts = request.options;
  shared_ptr<SourceResolver> sourceResolver = request.sourceResolver;
  shared_ptr<KernelImage> kernelImage = request.kernelImage;
  shared_ptr<KernelModuleLibrary> moduleLibrary = request.moduleLibrary;
  shared_ptr<ResourceContentSource> resourceSource =
      request.resourceContentSource;
  shared_ptr<SymbolOutputSink> symbolSink = request.symbolOutputSink;
  shared_ptr<RomWriter> romWriter = request.romWriter;

  set<Logger::LogLevel> logLevels = {Logger::LogLevel::ERR};
  shared_ptr<CancellationToken> cancellationToken = request.cancellationToken;
  shared_ptr<CompilationDependencyRecorder> dependencyRecorder =
      request.dependencyRecorder;
  shared_ptr<Lexer> lexer;
  shared_ptr<Rom> rom;
  shared_ptr<Parser> parser;
  shared_ptr<Compiler> compiler;
  shared_ptr<ICpuOpcodeWriter> cpu;
  shared_ptr<Logger> logger;
  bool retriedWithAscii8 = false;

  result.diagnostics = make_shared<Logger>();

  if (!opts) {
    result.failureMessage = "ERROR: Build options are missing!\n";
    result.output = result.failureMessage;
    if (dependencyRecorder) result.dependencyRevisions = dependencyRecorder->revisions();
    return result;
  }

  if (!sourceResolver || !kernelImage || !resourceSource || !symbolSink ||
      !romWriter) {
    result.failureMessage = "ERROR: Compilation services are missing!\n";
    result.output = result.failureMessage;
    if (dependencyRecorder) result.dependencyRevisions = dependencyRecorder->revisions();
    return result;
  }

  if (cancellationToken && cancellationToken->isCancelled()) {
    result.cancelled = true;
    result.failureMessage = "ERROR: Compilation cancelled\n";
    result.output += result.failureMessage;
    finalizeFailure(result);
    if (dependencyRecorder) result.dependencyRevisions = dependencyRecorder->revisions();
    return result;
  }

  if (opts->debug) logLevels.insert(Logger::LogLevel::DEBUG);
  if (!opts->quiet) {
    logLevels.insert(Logger::LogLevel::INFO);
    logLevels.insert(Logger::LogLevel::WARNING);
    result.output += "Converting " + opts->inputFilename + " to " +
                     opts->outputFilename + " ...\n";
  }

  while (true) {
    lexer = make_shared<Lexer>(sourceResolver);
    parser = make_shared<Parser>();
    cpu = make_shared<Z80OpcodeWriter>();
    compiler =
        make_shared<Compiler>(cpu, kernelImage, resourceSource, symbolSink);
    rom = make_shared<Rom>(romWriter, moduleLibrary);
    lexer->setCancellationToken(cancellationToken);
    parser->setCancellationToken(cancellationToken);
    compiler->setCancellationToken(cancellationToken);
    rom->setCancellationToken(cancellationToken);

    /// LEXICAL ANALYSIS
    logger = lexer->getLogger();
    logger->info("(1) Doing lexical analysis...");

    if (!lexer->load(opts)) {
      if (!logger->containErrors()) {
        logger->error("Cannot load input file for lexical analysis");
      }
      appendLogger(result.diagnostics, logger);
      result.output += logger->trace().toString();
      if (cancellationToken && cancellationToken->isCancelled()) result.cancelled = true;
      result.failureMessage = logger->trace().toString();
      finalizeFailure(result);
      if (dependencyRecorder) result.dependencyRevisions = dependencyRecorder->revisions();
      return result;
    }

    if (!lexer->evaluate()) {
      if (!logger->containErrors()) logger->error("Unknown error");
      appendLogger(result.diagnostics, logger);
      result.output += logger->trace().toString();
      if (cancellationToken && cancellationToken->isCancelled()) result.cancelled = true;
      result.failureMessage = logger->trace().toString();
      finalizeFailure(result);
      if (dependencyRecorder) result.dependencyRevisions = dependencyRecorder->revisions();
      return result;
    }

    if (!retriedWithAscii8) {
      result.output += logger->filter(logLevels).toString();
    }
    appendLogger(result.diagnostics, logger);

    /// SYNTACTIC ANALYSIS
    logger = parser->getLogger();
    logger->info("(2) Doing syntactic analysis...");

    if (!parser->evaluate(lexer)) {
      if (!parser->getLineNumber()) {
        logger->error("Is the file empty?");
      } else if (!logger->containErrors()) {
        logger->error("Unknown error");
      }
      appendLogger(result.diagnostics, logger);
      result.output += logger->trace().toString();
      if (cancellationToken && cancellationToken->isCancelled()) result.cancelled = true;
      result.failureMessage = logger->trace().toString();
      finalizeFailure(result);
      if (dependencyRecorder) result.dependencyRevisions = dependencyRecorder->revisions();
      return result;
    }

    if (!retriedWithAscii8) {
      result.output += logger->filter(logLevels).toString();
    }
    appendLogger(result.diagnostics, logger);

    if (parser->getHasPt3()) {
      result.failureMessage =
          "ERROR: PT3 support is now DEPRECATED\n"
          "If you really need it, try to use v0.3.3.1 release.\n"
          "You can get it at:\n"
          "https://github.com/amaurycarvalho/msxbas2rom/releases/tag/v0.3.3.1";
      result.output += result.failureMessage;
      finalizeFailure(result);
      if (dependencyRecorder) result.dependencyRevisions = dependencyRecorder->revisions();
      return result;
    }

    /// SEMANTIC ANALYSIS
    logger = compiler->getLogger();
    logger->info("(3) Doing semantic analysis (compiling)...");

    if (!compiler->build(parser)) {
      if (!logger->containErrors()) logger->error("Unknown error");
      appendLogger(result.diagnostics, logger);
      result.output += logger->trace().toString();
      if (cancellationToken && cancellationToken->isCancelled()) result.cancelled = true;
      result.failureMessage = logger->trace().toString();
      finalizeFailure(result);
      if (dependencyRecorder) result.dependencyRevisions = dependencyRecorder->revisions();
      return result;
    }

    if (opts->megaROM) {
      if (opts->compileMode == BuildOptions::CompileMode::KonamiSCC) {
        logger->info(
            "    Compiling for MegaROM format (Konami with SCC mapper)");
      } else if (opts->compileMode == BuildOptions::CompileMode::Konami4) {
        logger->info("    Compiling for MegaROM format (Konami4 without SCC)");
      } else if (opts->compileMode == BuildOptions::CompileMode::ASCII16) {
        logger->info("    Compiling for MegaROM format (ASCII16 mapper)");
      } else if (opts->compileMode == BuildOptions::CompileMode::ASCII16X) {
        logger->info("    Compiling for MegaROM format (ASCII16-X mapper)");
      } else {
        logger->info("    Compiling for MegaROM format (ASCII8 mapper)");
      }
    }
    logger->info("    Compiled code size = " +
                 to_string(compiler->getCodeSize()) + " byte(s)");
    logger->info("    Memory allocated to variables = " +
                 to_string(compiler->getRamSize()) + " byte(s)");

    result.output += logger->filter(logLevels).toString();
    appendLogger(result.diagnostics, logger);

    /// ROM OUTPUT
    logger = rom->getLogger();
    logger->info("(4) Building ROM...");

    if (!rom->build(compiler)) {
      bool shouldRetryWithAscii8 =
          opts->autoROM && !retriedWithAscii8 &&
          opts->compileMode == BuildOptions::CompileMode::Plain &&
          rom->getLogger()->errors().toString().find("plain ROM limit") !=
              string::npos;

      if (shouldRetryWithAscii8) {
        logger->clear();
        logger->info(
            "WARNING: Plain ROM overflow detected.\n"
            "Auto mode activated to retry as an ASCII8 MegaROM...\n");
        result.output += logger->filter(logLevels).toString();

        opts->compileMode = BuildOptions::CompileMode::ASCII8;
        opts->megaROM = true;
        build_options::setInputFilename(opts, opts->inputFilename);
        retriedWithAscii8 = true;
        result.retriedWithAscii8 = true;
        continue;
      }

      if (!logger->containErrors()) logger->error("ROM building error");
      appendLogger(result.diagnostics, logger);
      result.output += logger->trace().toString();
      if (cancellationToken && cancellationToken->isCancelled()) result.cancelled = true;
      result.failureMessage = logger->trace().toString();
      finalizeFailure(result);
      if (dependencyRecorder) result.dependencyRevisions = dependencyRecorder->revisions();
      return result;
    }

    if (opts->symbols != BuildOptions::SymbolsMode::None) {
      compiler->getSymbolManager()->saveSymbol(opts);
    }

    break;
  }

  result.output += rom->getLogger()->filter(logLevels).toString();

  /// FINAL SUMMARY WITH COMPILATION STATISTICS
  if (!opts->quiet) {
    if (opts->megaROM) {
      if (opts->compileMode == BuildOptions::CompileMode::KonamiSCC) {
        result.output +=
            "    MegaROM mode activated (Konami with SCC mapper).\n";
      } else if (opts->compileMode == BuildOptions::CompileMode::Konami4) {
        result.output +=
            "    MegaROM mode activated (Konami4 without SCC mapper).\n";
      } else if (opts->compileMode == BuildOptions::CompileMode::ASCII16) {
        result.output += "    MegaROM mode activated (ASCII16 mapper).\n";
      } else if (opts->compileMode == BuildOptions::CompileMode::ASCII16X) {
        result.output += "    MegaROM mode activated (ASCII16-X mapper).\n";
      } else {
        result.output += "    MegaROM mode activated (ASCII8 mapper).\n";
      }
    } else {
      result.output += "    Plain ROM mode activated.\n";
    }

    char buffer[512];
    snprintf(buffer, sizeof(buffer), "    ROM size = %.0fK (%.1f%% free)\n",
             rom->romSize / 1024.0,
             100.0 - rom->codeShare - rom->resourcesShare - rom->kernelShare);
    result.output += buffer;

    auto resourceManager = compiler->getResourceManager();
    if (resourceManager->resources.size()) {
      snprintf(buffer, sizeof(buffer),
               "    Resources occupied %.1f%% of avaliable space\n",
               rom->resourcesShare);
      result.output += buffer;
      snprintf(buffer, sizeof(buffer),
               "      %i resource(s) found (%.1fK size",
               (int)resourceManager->resources.size(),
               resourceManager->resourcesPackedSize / 1024.0);
      result.output += buffer;
      if (resourceManager->resourcesPackedSize <
          resourceManager->resourcesUnpackedSize) {
        snprintf(buffer, sizeof(buffer), ", %.1f%% packed rate",
                 resourceManager->packedRate);
        result.output += buffer;
      }
      result.output += ")\n";
      if (opts->debug) result.output += resourceManager->toString();
    }

    snprintf(buffer, sizeof(buffer),
             "    Kernel code occupied %.1f%% of avaliable space\n",
             rom->kernelShare);
    result.output += buffer;
    if (compiler->getFont()) {
      result.output += "        Built-In fonts included in the kernel\n";
    }
    snprintf(buffer, sizeof(buffer),
             "    Compiled code occupied %.1f%% of avaliable space\n",
             rom->codeShare);
    result.output += buffer;

    snprintf(buffer, sizeof(buffer),
             "    RAM usage will be %.1f%% of avaliable capacity\n",
             compiler->getRamMemoryPerc());
    result.output += buffer;

    if (opts->symbols != BuildOptions::SymbolsMode::None) {
      result.output += "    Symbols file created for debugger support\n";
    }

    result.output += "Compilation finished with success.\n";
    result.output += "\nIncluded into this ROM:\n";
    result.output += "- XBASIC support routines, copyright by J.Suzuki 1989.\n";
    result.output += "- Pletter v0.5c1 by XL2S Entertainment 2008.\n";
    if (compiler->getAkm()) {
      result.output +=
          "- Arkos Tracker 2 minimalist player v2.0.1 by Julien Névo, "
          "2021\n";
    }
    if (compiler->getHasTinySprite()) {
      result.output +=
          "- Tiny Sprite resource file support (Rafael Jannone, 2022)\n";
    }
  }

  result.success = true;
  result.exitCode = 0;
  result.artifact = rom->getArtifact();
  populateDiagnosticEntries(result);
  populateSymbols(result, compiler);
  populateStatistics(result, compiler, rom, opts->megaROM);
  populateResourceEntries(result, compiler);
  populateArtifactMetadata(result, compiler, rom, opts);
  if (dependencyRecorder) result.dependencyRevisions = dependencyRecorder->revisions();

  return result;
}
