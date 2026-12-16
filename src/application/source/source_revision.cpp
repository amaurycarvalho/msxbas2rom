#include "source_revision.h"

#include <cstdio>

namespace {

std::string formatRevision(unsigned long long hash, std::size_t size) {
  char buffer[64];
  std::snprintf(buffer, sizeof(buffer), "%016llx:%llu", hash,
                static_cast<unsigned long long>(size));
  return std::string(buffer);
}

unsigned long long fnv1a(const unsigned char* data, std::size_t size) {
  unsigned long long hash = 1469598103934665603ULL;
  for (std::size_t i = 0; i < size; i++) {
    hash ^= static_cast<unsigned long long>(data[i]);
    hash *= 1099511628211ULL;
  }
  return hash;
}

}  // namespace

std::string contentRevision(const std::string& content) {
  return formatRevision(
      fnv1a(reinterpret_cast<const unsigned char*>(content.data()),
            content.size()),
      content.size());
}

std::string contentRevision(const std::vector<unsigned char>& content) {
  return formatRevision(
      fnv1a(content.empty() ? nullptr : content.data(), content.size()),
      content.size());
}
