#include "base64.h"

std::string base64Encode(const std::vector<unsigned char>& content) {
  static const char* alphabet =
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string encoded;
  encoded.reserve(((content.size() + 2) / 3) * 4);
  std::size_t i = 0;
  while (i + 2 < content.size()) {
    unsigned int value =
        (static_cast<unsigned int>(content[i]) << 16) |
        (static_cast<unsigned int>(content[i + 1]) << 8) |
        static_cast<unsigned int>(content[i + 2]);
    encoded.push_back(alphabet[(value >> 18) & 0x3F]);
    encoded.push_back(alphabet[(value >> 12) & 0x3F]);
    encoded.push_back(alphabet[(value >> 6) & 0x3F]);
    encoded.push_back(alphabet[value & 0x3F]);
    i += 3;
  }
  if (i < content.size()) {
    unsigned int value = static_cast<unsigned int>(content[i]) << 16;
    bool hasSecond = i + 1 < content.size();
    if (hasSecond) {
      value |= static_cast<unsigned int>(content[i + 1]) << 8;
    }
    encoded.push_back(alphabet[(value >> 18) & 0x3F]);
    encoded.push_back(alphabet[(value >> 12) & 0x3F]);
    encoded.push_back(hasSecond ? alphabet[(value >> 6) & 0x3F] : '=');
    encoded.push_back('=');
  }
  return encoded;
}
