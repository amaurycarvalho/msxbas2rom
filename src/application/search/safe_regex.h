#ifndef SAFE_REGEX_H_INCLUDED
#define SAFE_REGEX_H_INCLUDED

#include <regex>
#include <string>

class SafeRegex {
 public:
  static bool validate(const std::string& pattern, std::string& errorCode,
                       std::string& errorMessage);
  static bool compile(const std::string& pattern, bool ignoreCase,
                      std::regex& compiled, std::string& errorCode,
                      std::string& errorMessage);
};

#endif  // SAFE_REGEX_H_INCLUDED
