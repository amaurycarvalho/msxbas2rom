#include "cursor_codec.h"

namespace {

const char kCursorPrefix[] = "mcp1:";

char hexDigit(unsigned int value) {
  return value < 10 ? static_cast<char>('0' + value)
                    : static_cast<char>('a' + (value - 10));
}

int hexValue(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

}  // namespace

std::string encodeCursor(const std::vector<std::string>& fields) {
  std::string payload;
  for (std::size_t i = 0; i < fields.size(); i++) {
    if (i) payload.push_back('\n');
    payload += fields[i];
  }

  std::string encoded(kCursorPrefix);
  for (std::size_t i = 0; i < payload.size(); i++) {
    unsigned char value = static_cast<unsigned char>(payload[i]);
    encoded.push_back(hexDigit((value >> 4) & 0x0F));
    encoded.push_back(hexDigit(value & 0x0F));
  }
  return encoded;
}

bool decodeCursor(const std::string& cursor, std::vector<std::string>& fields) {
  fields.clear();
  std::size_t prefixLength = sizeof(kCursorPrefix) - 1;
  if (cursor.size() < prefixLength ||
      cursor.compare(0, prefixLength, kCursorPrefix) != 0) {
    return false;
  }

  std::string hex = cursor.substr(prefixLength);
  if (hex.size() % 2 != 0) return false;

  std::string payload;
  payload.reserve(hex.size() / 2);
  for (std::size_t i = 0; i < hex.size(); i += 2) {
    int high = hexValue(hex[i]);
    int low = hexValue(hex[i + 1]);
    if (high < 0 || low < 0) return false;
    payload.push_back(static_cast<char>((high << 4) | low));
  }

  fields.push_back("");
  for (std::size_t i = 0; i < payload.size(); i++) {
    if (payload[i] == '\n') {
      fields.push_back("");
    } else {
      fields.back().push_back(payload[i]);
    }
  }
  return !fields.empty();
}
