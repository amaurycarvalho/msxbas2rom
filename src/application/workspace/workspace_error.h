#ifndef WORKSPACE_ERROR_H_INCLUDED
#define WORKSPACE_ERROR_H_INCLUDED

#include <string>

struct WorkspaceError {
  std::string code;
  std::string message;
  std::string hint;

  WorkspaceError() {}
  WorkspaceError(const std::string& code, const std::string& message,
                 const std::string& hint = "")
      : code(code), message(message), hint(hint) {}
};

#endif  // WORKSPACE_ERROR_H_INCLUDED
