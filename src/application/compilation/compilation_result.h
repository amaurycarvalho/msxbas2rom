/***
 * @file compilation_result.h
 * @brief Application compilation result
 * @author Amaury Carvalho (2026)
 */

#ifndef COMPILATION_RESULT_H_INCLUDED
#define COMPILATION_RESULT_H_INCLUDED

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "compilation_artifact_metadata.h"
#include "compilation_diagnostic_entry.h"
#include "compilation_resource_entry.h"
#include "compilation_statistics.h"
#include "compilation_symbol.h"

class Logger;
class RomArtifact;

class CompilationResult {
 public:
  bool success;
  int exitCode;
  bool retriedWithAscii8;
  bool cancelled;
  std::string output;
  std::string diagnosticsText;
  std::string failureMessage;
  std::shared_ptr<Logger> diagnostics;
  std::shared_ptr<RomArtifact> artifact;
  std::vector<CompilationDiagnosticEntry> diagnosticEntries;
  std::vector<CompilationResourceEntry> resources;
  std::vector<CompilationSymbol> symbols;
  CompilationStatistics statistics;
  bool hasStatistics;
  CompilationArtifactMetadata artifactMetadata;
  bool hasArtifactMetadata;
  std::string symbolsFilename;
  std::map<std::string, std::string> dependencyRevisions;

  CompilationResult()
      : success(false),
        exitCode(1),
        retriedWithAscii8(false),
        cancelled(false),
        hasStatistics(false),
        hasArtifactMetadata(false) {}
};

#endif  // COMPILATION_RESULT_H_INCLUDED
