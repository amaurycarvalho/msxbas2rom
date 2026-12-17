#include "compilation_options_mapper.h"

#include "build_options_resolver.h"
#include "workspace_path_policy.h"

CompilationOptionsMapper::CompilationOptionsMapper(
    std::shared_ptr<WorkspaceFileSystem> fileSystem,
    std::shared_ptr<WorkspacePathResolver> pathResolver)
    : fs(fileSystem), resolver(pathResolver) {}

bool CompilationOptionsMapper::mapCompileMode(
    const std::string& value, BuildOptions::CompileMode& mode) const {
  if (value == "plain") {
    mode = BuildOptions::CompileMode::Plain;
  } else if (value == "ascii8") {
    mode = BuildOptions::CompileMode::ASCII8;
  } else if (value == "ascii16") {
    mode = BuildOptions::CompileMode::ASCII16;
  } else if (value == "ascii16x") {
    mode = BuildOptions::CompileMode::ASCII16X;
  } else if (value == "konami4") {
    mode = BuildOptions::CompileMode::Konami4;
  } else if (value == "konamiSCC") {
    mode = BuildOptions::CompileMode::KonamiSCC;
  } else {
    return false;
  }
  return true;
}

bool CompilationOptionsMapper::mapSymbols(
    const std::string& value, BuildOptions::SymbolsMode& symbols) const {
  if (value == "none") {
    symbols = BuildOptions::SymbolsMode::None;
  } else if (value == "noi") {
    symbols = BuildOptions::SymbolsMode::NoICE;
  } else if (value == "omds") {
    symbols = BuildOptions::SymbolsMode::Omds;
  } else if (value == "symbol") {
    symbols = BuildOptions::SymbolsMode::Symbol;
  } else if (value == "cdb") {
    symbols = BuildOptions::SymbolsMode::Cdb;
  } else if (value == "elf") {
    symbols = BuildOptions::SymbolsMode::Elf;
  } else {
    return false;
  }
  return true;
}

bool CompilationOptionsMapper::map(
    const CompilationOptionsInput& input,
    CompilationOptionsMappingResult& result) const {
  result = CompilationOptionsMappingResult();
  if (!fs || !resolver) {
    result.error = WorkspaceError("invalid_workspace",
                                  "Compilation mapper is not configured");
    return false;
  }
  if (input.path.empty()) {
    result.error = WorkspaceError("invalid_arguments",
                                  "compile_program requires a path",
                                  "Provide a workspace-relative source path.");
    return false;
  }

  std::string sourceCanonical;
  if (!resolver->resolvePath(input.path, "", sourceCanonical, result.error)) {
    return false;
  }

  std::shared_ptr<BuildOptions> opts = std::make_shared<BuildOptions>();
  opts->autoROM = input.autoMode;
  opts->pinGameGraphics = input.pinGameGraphics;
  opts->forceOverflowModules = input.forceOverflowModules;
  opts->lineNumber = input.lineNumbers;
  opts->debug = input.debug;
  opts->quiet = input.quiet;

  if (input.hasCompileMode) {
    if (!mapCompileMode(input.compileMode, opts->compileMode)) {
      result.error =
          WorkspaceError("invalid_arguments",
                         "Invalid compileMode: " + input.compileMode,
                         "Use one of plain, ascii8, ascii16, ascii16x, "
                         "konami4, or konamiSCC.");
      return false;
    }
  }

  if (input.hasSymbols) {
    if (!mapSymbols(input.symbols, opts->symbols)) {
      result.error =
          WorkspaceError("invalid_arguments", "Invalid symbols: " + input.symbols,
                         "Use none, noi, omds, symbol, cdb, or elf.");
      return false;
    }
  }

  opts->inputFilename = sourceCanonical;

  if (input.hasInputPath) {
    std::string canonicalInputPath;
    if (!resolver->resolvePath(input.inputPath, "", canonicalInputPath,
                               result.error)) {
      return false;
    }
    opts->inputPath = canonicalInputPath;
  } else {
    opts->inputPath = workspace_path::parent(sourceCanonical);
  }

  if (input.hasOutputPath) {
    std::string canonicalOutputPath;
    if (!resolver->resolvePath(input.outputPath, "", canonicalOutputPath,
                               result.error)) {
      return false;
    }
    if (!fs->exists(canonicalOutputPath)) {
      result.error = WorkspaceError(
          "invalid_output_path",
          "outputPath directory does not exist inside the workspace: " +
              input.outputPath,
          "Create the directory first or omit outputPath to write beside the source.");
      return false;
    }
    if (!fs->isDirectory(canonicalOutputPath)) {
      result.error = WorkspaceError(
          "invalid_output_path",
          "outputPath must be a directory inside the workspace: " +
              input.outputPath,
          "Provide a workspace-relative directory path.");
      return false;
    }
    opts->outputPath = canonicalOutputPath;
  } else {
    opts->outputPath = opts->inputPath;
  }

  build_options::setInputFilename(*opts, sourceCanonical);

  std::string mappedOutput;
  WorkspaceError outputError;
  if (!resolver->resolvePath(opts->outputFilename, "", mappedOutput,
                             outputError)) {
    result.error = outputError;
    return false;
  }
  std::string mappedBase;
  WorkspaceError baseError;
  if (!resolver->resolvePath(opts->baseFilename, "", mappedBase, baseError)) {
    result.error = baseError;
    return false;
  }
  opts->baseFilename = mappedBase;
  opts->outputFilename = mappedOutput;

  result.ok = true;
  result.options = opts;
  result.inputCanonical = sourceCanonical;
  result.error = WorkspaceError();
  return true;
}
