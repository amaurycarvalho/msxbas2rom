#ifndef COMPILATION_DIAGNOSTIC_ENTRY_H_INCLUDED
#define COMPILATION_DIAGNOSTIC_ENTRY_H_INCLUDED

#include <string>

struct CompilationDiagnosticEntry {
  std::string severity;
  std::string message;
  std::string file;
  int line;
  int column;
  int code;

  CompilationDiagnosticEntry() : line(0), column(0), code(0) {}
};

#endif  // COMPILATION_DIAGNOSTIC_ENTRY_H_INCLUDED
