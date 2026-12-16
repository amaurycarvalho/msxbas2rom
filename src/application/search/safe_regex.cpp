#include "safe_regex.h"

#include <new>
#include <vector>

namespace {

const std::size_t kMaxPatternBytes = 256;
const int kMaxGroups = 64;
const int kMaxQuantifiers = 64;
const int kMaxAlternations = 64;

bool isDigit(char c) { return c >= '0' && c <= '9'; }

std::size_t braceQuantifierLength(const std::string& pattern,
                                  std::size_t offset) {
  if (offset >= pattern.size() || pattern[offset] != '{') return 0;
  std::size_t pos = offset + 1;
  bool hasLower = false;
  while (pos < pattern.size() && isDigit(pattern[pos])) {
    hasLower = true;
    pos++;
  }
  if (!hasLower) return 0;
  if (pos < pattern.size() && pattern[pos] == '}') return pos - offset + 1;
  if (pos >= pattern.size() || pattern[pos] != ',') return 0;
  pos++;
  while (pos < pattern.size() && isDigit(pattern[pos])) pos++;
  if (pos < pattern.size() && pattern[pos] == '}') return pos - offset + 1;
  return 0;
}

bool reject(std::string& code, std::string& message, const std::string& text) {
  code = "unsupported_regex";
  message = text;
  return false;
}

}  // namespace

bool SafeRegex::validate(const std::string& pattern, std::string& errorCode,
                         std::string& errorMessage) {
  errorCode.clear();
  errorMessage.clear();

  if (pattern.size() > kMaxPatternBytes) {
    return reject(errorCode, errorMessage,
                  "Regex pattern exceeds the 256-byte limit");
  }

  int groupCount = 0;
  int quantifierCount = 0;
  int alternationCount = 0;
  bool inClass = false;
  bool classFirst = false;
  bool lastWasQuantifier = false;
  bool lastClosedGroupHadQuantifier = false;
  std::vector<bool> groupContainsQuantifier;

  for (std::size_t i = 0; i < pattern.size(); i++) {
    char c = pattern[i];

    if (inClass) {
      if (c == '\\') {
        if (i + 1 < pattern.size()) i++;
        classFirst = false;
        continue;
      }
      if (classFirst && c == '^') {
        continue;
      }
      if (c == ']') {
        if (classFirst) {
          classFirst = false;
          continue;
        }
        inClass = false;
        lastWasQuantifier = false;
        lastClosedGroupHadQuantifier = false;
        continue;
      }
      classFirst = false;
      continue;
    }

    if (c == '\\') {
      if (i + 1 >= pattern.size()) {
        return reject(errorCode, errorMessage,
                      "Regex pattern ends with an incomplete escape");
      }
      char escaped = pattern[i + 1];
      if (escaped >= '1' && escaped <= '9') {
        return reject(errorCode, errorMessage,
                      "Regex backreferences are not allowed");
      }
      if (escaped == 'k') {
        return reject(errorCode, errorMessage,
                      "Regex named backreferences are not allowed");
      }
      i++;
      lastWasQuantifier = false;
      lastClosedGroupHadQuantifier = false;
      continue;
    }

    if (c == '[') {
      inClass = true;
      classFirst = true;
      lastWasQuantifier = false;
      lastClosedGroupHadQuantifier = false;
      continue;
    }

    if (c == '(') {
      groupCount++;
      if (groupCount > kMaxGroups) {
        return reject(errorCode, errorMessage,
                      "Regex has too many groups (maximum 64)");
      }
      if (i + 1 < pattern.size() && pattern[i + 1] == '?') {
        if (i + 2 < pattern.size() && pattern[i + 2] == ':') {
          groupContainsQuantifier.push_back(false);
          i += 2;
        } else {
          return reject(errorCode, errorMessage,
                        "Regex lookarounds, named groups, and inline constructs are not allowed");
        }
      } else {
        groupContainsQuantifier.push_back(false);
      }
      lastWasQuantifier = false;
      lastClosedGroupHadQuantifier = false;
      continue;
    }

    if (c == ')') {
      if (groupContainsQuantifier.empty()) {
        return reject(errorCode, errorMessage, "Regex has an unmatched ')'");
      }
      bool hadQuantifier = groupContainsQuantifier.back();
      groupContainsQuantifier.pop_back();
      if (!groupContainsQuantifier.empty() && hadQuantifier) {
        groupContainsQuantifier.back() = true;
      }
      lastClosedGroupHadQuantifier = hadQuantifier;
      lastWasQuantifier = false;
      continue;
    }

    std::size_t quantifierLength = 0;
    if (c == '*' || c == '+' || c == '?') {
      quantifierLength = 1;
    } else if (c == '{') {
      quantifierLength = braceQuantifierLength(pattern, i);
    }

    if (quantifierLength > 0) {
      if (lastWasQuantifier) {
        return reject(errorCode, errorMessage,
                      "Regex has ambiguous or repeated quantifiers");
      }
      if (lastClosedGroupHadQuantifier) {
        return reject(errorCode, errorMessage,
                      "Regex has nested quantifiers");
      }
      quantifierCount++;
      if (quantifierCount > kMaxQuantifiers) {
        return reject(errorCode, errorMessage,
                      "Regex has too many quantifiers (maximum 64)");
      }
      if (!groupContainsQuantifier.empty()) {
        groupContainsQuantifier.back() = true;
      }
      lastWasQuantifier = true;
      lastClosedGroupHadQuantifier = false;
      i += quantifierLength - 1;
      continue;
    }

    if (c == '|') {
      alternationCount++;
      if (alternationCount > kMaxAlternations) {
        return reject(errorCode, errorMessage,
                      "Regex has too many alternations (maximum 64)");
      }
    }

    lastWasQuantifier = false;
    lastClosedGroupHadQuantifier = false;
  }

  return true;
}

bool SafeRegex::compile(const std::string& pattern, bool ignoreCase,
                        std::regex& compiled, std::string& errorCode,
                        std::string& errorMessage) {
  if (!validate(pattern, errorCode, errorMessage)) return false;

  try {
    std::regex::flag_type flags = std::regex::ECMAScript;
    if (ignoreCase) flags |= std::regex::icase;
    compiled = std::regex(pattern, flags);
  } catch (const std::regex_error& error) {
    errorCode = "invalid_regex";
    errorMessage = std::string("Invalid regular expression: ") + error.what();
    return false;
  } catch (const std::bad_alloc&) {
    errorCode = "unsupported_regex";
    errorMessage = "Regular expression is too complex";
    return false;
  }

  errorCode.clear();
  errorMessage.clear();
  return true;
}
