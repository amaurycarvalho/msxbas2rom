#ifndef MCP_STREAM_H_INCLUDED
#define MCP_STREAM_H_INCLUDED

#include <string>

class McpStream {
 public:
  virtual ~McpStream() {}

  virtual bool readLine(std::string& line) = 0;
  virtual bool writeLine(const std::string& line) = 0;
  virtual void flush() {}
  virtual bool inputError() const { return false; }
};

#endif  // MCP_STREAM_H_INCLUDED
