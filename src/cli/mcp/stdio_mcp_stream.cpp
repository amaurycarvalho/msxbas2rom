#include "stdio_mcp_stream.h"

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

StdioMcpStream::StdioMcpStream()
    : input(stdin), output(stdout), inputErrorFlag(false) {
#ifdef _WIN32
  _setmode(_fileno(stdin), _O_BINARY);
  _setmode(_fileno(stdout), _O_BINARY);
#endif
}

StdioMcpStream::StdioMcpStream(FILE* inputStream, FILE* outputStream)
    : input(inputStream), output(outputStream), inputErrorFlag(false) {}

StdioMcpStream::~StdioMcpStream() { flush(); }

bool StdioMcpStream::readLine(std::string& line) {
  line.clear();
  if (!input) {
    inputErrorFlag = true;
    return false;
  }

  char buffer[4096];
  bool readAny = false;
  while (true) {
    if (!std::fgets(buffer, sizeof(buffer), input)) {
      if (std::ferror(input)) inputErrorFlag = true;
      if (readAny) {
        if (!line.empty() && line[line.size() - 1] == '\r') {
          line.erase(line.size() - 1);
        }
        return true;
      }
      return false;
    }
    readAny = true;
    line += buffer;
    if (!line.empty() && line[line.size() - 1] == '\n') {
      line.erase(line.size() - 1);
      if (!line.empty() && line[line.size() - 1] == '\r') {
        line.erase(line.size() - 1);
      }
      return true;
    }
  }
}

bool StdioMcpStream::writeLine(const std::string& line) {
  std::lock_guard<std::mutex> lock(writeMutex);
  if (!output) return false;
  if (std::fwrite(line.data(), 1, line.size(), output) != line.size()) {
    return false;
  }
  if (std::fputc('\n', output) == EOF) return false;
  return std::fflush(output) == 0;
}

void StdioMcpStream::flush() {
  std::lock_guard<std::mutex> lock(writeMutex);
  if (output) std::fflush(output);
}

bool StdioMcpStream::inputError() const { return inputErrorFlag; }
