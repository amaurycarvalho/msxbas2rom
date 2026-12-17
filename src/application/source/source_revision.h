#ifndef SOURCE_REVISION_H_INCLUDED
#define SOURCE_REVISION_H_INCLUDED

#include <string>
#include <vector>

std::string contentRevision(const std::string& content);
std::string contentRevision(const std::vector<unsigned char>& content);

#endif  // SOURCE_REVISION_H_INCLUDED
