#ifndef STDIO_MCP_STREAM_H_INCLUDED
#define STDIO_MCP_STREAM_H_INCLUDED

#include <cstdio>
#include <mutex>
#include <string>

#include "mcp_stream.h"

class StdioMcpStream : public McpStream {
 private:
  FILE* input;
  FILE* output;
  std::mutex writeMutex;
  bool inputErrorFlag;

 public:
  StdioMcpStream();
  StdioMcpStream(FILE* inputStream, FILE* outputStream);
  ~StdioMcpStream();

  bool readLine(std::string& line) override;
  bool writeLine(const std::string& line) override;
  void flush() override;
  bool inputError() const override;
};

#endif  // STDIO_MCP_STREAM_H_INCLUDED
