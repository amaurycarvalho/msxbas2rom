#ifndef CURSOR_CODEC_H_INCLUDED
#define CURSOR_CODEC_H_INCLUDED

#include <string>
#include <vector>

std::string encodeCursor(const std::vector<std::string>& fields);
bool decodeCursor(const std::string& cursor, std::vector<std::string>& fields);

#endif  // CURSOR_CODEC_H_INCLUDED
