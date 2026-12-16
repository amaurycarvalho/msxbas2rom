#include "debug_capture_store.h"

#include <chrono>
#include <cstdio>
#include <mutex>
#include <random>
#include <vector>

#include "source_revision.h"

namespace {

long long steadyNowSeconds() {
  return static_cast<long long>(
      std::chrono::duration_cast<std::chrono::seconds>(
          std::chrono::steady_clock::now().time_since_epoch())
          .count());
}

std::string randomIdentifier() {
  static std::mutex mutex;
  static std::mt19937_64 generator([]() {
    std::random_device device;
    unsigned long long seed = static_cast<unsigned long long>(device());
    seed ^= static_cast<unsigned long long>(
        std::chrono::high_resolution_clock::now().time_since_epoch().count());
    return seed;
  }());

  std::lock_guard<std::mutex> lock(mutex);
  unsigned long long high = generator();
  unsigned long long low = generator();
  char buffer[40];
  std::snprintf(buffer, sizeof(buffer), "%016llx%016llx", high, low);
  return std::string(buffer);
}

}  // namespace

DebugCaptureStore::DebugCaptureStore(
    std::function<long long()> timeProvider,
    std::function<std::string()> idProvider, long long retentionSeconds,
    std::size_t maximumEntries)
    : clock(timeProvider),
      idGenerator(idProvider),
      ttlSeconds(retentionSeconds),
      maxEntries(maximumEntries) {}

long long DebugCaptureStore::now() const {
  return clock ? clock() : steadyNowSeconds();
}

std::string DebugCaptureStore::nextId() const {
  return idGenerator ? idGenerator() : randomIdentifier();
}

void DebugCaptureStore::pruneExpired() {
  long long current = now();
  for (std::map<std::string, std::shared_ptr<DebugCaptureSnapshot> >::iterator
           it = captures.begin();
       it != captures.end();) {
    if (current - it->second->createdAt > ttlSeconds) {
      it = captures.erase(it);
    } else {
      ++it;
    }
  }
}

std::string DebugCaptureStore::put(
    const DebugCaptureSnapshot& snapshot) {
  pruneExpired();

  std::string id = nextId();
  if (id.empty() || captures.count(id) > 0) {
    id = randomIdentifier();
  }
  while (captures.count(id) > 0) {
    id = randomIdentifier();
  }

  while (maxEntries > 0 && captures.size() >= maxEntries) {
    std::map<std::string, std::shared_ptr<DebugCaptureSnapshot> >::iterator
        oldest = captures.end();
    for (std::map<std::string, std::shared_ptr<DebugCaptureSnapshot> >::
             iterator it = captures.begin();
         it != captures.end(); ++it) {
      if (oldest == captures.end() ||
          it->second->createdAt < oldest->second->createdAt ||
          (it->second->createdAt == oldest->second->createdAt &&
           it->first < oldest->first)) {
        oldest = it;
      }
    }
    if (oldest == captures.end()) break;
    captures.erase(oldest);
  }

  std::shared_ptr<DebugCaptureSnapshot> stored =
      std::make_shared<DebugCaptureSnapshot>(snapshot);
  stored->id = id;
  stored->createdAt = now();
  captures[id] = stored;
  return id;
}

bool DebugCaptureStore::get(
    const std::string& id, std::shared_ptr<DebugCaptureSnapshot>& out,
    DebugCaptureError& error) {
  std::map<std::string, std::shared_ptr<DebugCaptureSnapshot> >::iterator it =
      captures.find(id);
  if (it == captures.end()) {
    error = DebugCaptureError(
        "capture_not_found", "Unknown captureId: " + id,
        "Call capture_msx_memory and use the returned captureId.");
    return false;
  }
  if (now() - it->second->createdAt > ttlSeconds) {
    captures.erase(it);
    error = DebugCaptureError(
        "capture_expired", "Capture handle has expired: " + id,
        "Call capture_msx_memory again to create a new captureId.");
    return false;
  }
  out = it->second;
  error = DebugCaptureError();
  return true;
}

bool DebugCaptureStore::isStale(const DebugCaptureSnapshot& snapshot,
                                WorkspaceFileSystem& fs,
                                std::string& changedKind,
                                std::string& changedPath) const {
  changedKind.clear();
  changedPath.clear();
  for (std::map<std::string, DebugCaptureArtifact>::const_iterator it =
           snapshot.artifacts.begin();
       it != snapshot.artifacts.end(); ++it) {
    const DebugCaptureArtifact& artifact = it->second;
    if (!fs.exists(artifact.canonicalPath) ||
        !fs.isRegularFile(artifact.canonicalPath)) {
      changedKind = artifact.kind;
      changedPath = artifact.relativePath;
      return true;
    }
    std::vector<unsigned char> content;
    std::string readError;
    if (!fs.readBinary(artifact.canonicalPath, content, readError)) {
      changedKind = artifact.kind;
      changedPath = artifact.relativePath;
      return true;
    }
    if (contentRevision(content) != artifact.revision) {
      changedKind = artifact.kind;
      changedPath = artifact.relativePath;
      return true;
    }
  }
  return false;
}

void DebugCaptureStore::clear() { captures.clear(); }
