#ifndef COMPILATION_OPTIONS_MAPPER_H_INCLUDED
#define COMPILATION_OPTIONS_MAPPER_H_INCLUDED

#include <memory>
#include <string>
#include <vector>

#include "build_options.h"
#include "workspace_error.h"
#include "workspace_file_system.h"
#include "workspace_path_resolver.h"

struct CompilationOptionsInput {
  std::string path;
  bool hasCompileMode;
  std::string compileMode;
  bool autoMode;
  bool hasInputPath;
  std::string inputPath;
  bool hasOutputPath;
  std::string outputPath;
  bool pinGameGraphics;
  std::vector<std::string> forceOverflowModules;
  bool hasSymbols;
  std::string symbols;
  bool lineNumbers;
  bool debug;
  bool quiet;

  CompilationOptionsInput()
      : hasCompileMode(false),
        autoMode(false),
        hasInputPath(false),
        hasOutputPath(false),
        pinGameGraphics(false),
        hasSymbols(false),
        lineNumbers(false),
        debug(false),
        quiet(false) {}
};

struct CompilationOptionsMappingResult {
  bool ok;
  std::shared_ptr<BuildOptions> options;
  std::string inputCanonical;
  WorkspaceError error;

  CompilationOptionsMappingResult() : ok(false) {}
};

class CompilationOptionsMapper {
 private:
  std::shared_ptr<WorkspaceFileSystem> fs;
  std::shared_ptr<WorkspacePathResolver> resolver;

  bool mapCompileMode(const std::string& value,
                      BuildOptions::CompileMode& mode) const;
  bool mapSymbols(const std::string& value,
                  BuildOptions::SymbolsMode& symbols) const;

 public:
  CompilationOptionsMapper(std::shared_ptr<WorkspaceFileSystem> fileSystem,
                           std::shared_ptr<WorkspacePathResolver> pathResolver);

  bool map(const CompilationOptionsInput& input,
           CompilationOptionsMappingResult& result) const;
};

#endif  // COMPILATION_OPTIONS_MAPPER_H_INCLUDED
