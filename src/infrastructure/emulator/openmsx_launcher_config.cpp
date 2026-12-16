#include "openmsx_launcher_config.h"

#include <cctype>

bool parseOpenMsxArgs(const std::string& input,
                      std::vector<std::string>& args, std::string& error) {
  args.clear();
  error.clear();
  std::string current;
  bool inWord = false;
  bool singleQuoted = false;
  bool doubleQuoted = false;

  for (std::size_t i = 0; i < input.size(); i++) {
    char c = input[i];
    if (singleQuoted) {
      if (c == '\'') {
        singleQuoted = false;
      } else {
        current.push_back(c);
      }
      inWord = true;
      continue;
    }
    if (doubleQuoted) {
      if (c == '"') {
        doubleQuoted = false;
      } else if (c == '\\' && i + 1 < input.size()) {
        char next = input[i + 1];
        if (next == '"' || next == '\\' || next == '$' || next == '`') {
          current.push_back(next);
          i++;
        } else {
          current.push_back(c);
        }
      } else {
        current.push_back(c);
      }
      inWord = true;
      continue;
    }

    if (std::isspace(static_cast<unsigned char>(c))) {
      if (inWord) {
        args.push_back(current);
        current.clear();
        inWord = false;
      }
      continue;
    }
    if (c == '\'') {
      singleQuoted = true;
      inWord = true;
      continue;
    }
    if (c == '"') {
      doubleQuoted = true;
      inWord = true;
      continue;
    }
    if (c == '\\' && i + 1 < input.size()) {
      current.push_back(input[i + 1]);
      i++;
      inWord = true;
      continue;
    }
    current.push_back(c);
    inWord = true;
  }

  if (singleQuoted || doubleQuoted) {
    error = "Unterminated quote in OPENMSX_ARGS";
    return false;
  }
  if (inWord) args.push_back(current);
  return true;
}
