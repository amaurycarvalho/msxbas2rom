#ifndef COMPILATION_SYMBOL_H_INCLUDED
#define COMPILATION_SYMBOL_H_INCLUDED

#include <string>

struct CompilationSymbol {
  std::string name;
  std::string kind;
  std::string type;
  int address;
  int segment;
  int size;
  bool isCode;
  int sourceLine;

  CompilationSymbol()
      : address(0), segment(0), size(0), isCode(false), sourceLine(0) {}
};

#endif  // COMPILATION_SYMBOL_H_INCLUDED
