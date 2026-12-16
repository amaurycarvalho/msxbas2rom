#include "compilation_snapshot_store.h"

#include <chrono>
#include <cstdio>
#include <mutex>
#include <random>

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

CompilationSnapshotStore::CompilationSnapshotStore(
    std::function<long long()> timeProvider,
    std::function<std::string()> idProvider, long long retentionSeconds,
    std::size_t maximumEntries)
    : clock(timeProvider),
      idGenerator(idProvider),
      ttlSeconds(retentionSeconds),
      maxEntries(maximumEntries) {}

long long CompilationSnapshotStore::now() const {
  return clock ? clock() : steadyNowSeconds();
}

std::string CompilationSnapshotStore::nextId() const {
  return idGenerator ? idGenerator() : randomIdentifier();
}

void CompilationSnapshotStore::pruneExpired() {
  long long current = now();
  for (std::map<std::string, std::shared_ptr<CompilationSnapshot> >::iterator
           it = snapshots.begin();
       it != snapshots.end();) {
    if (current - it->second->createdAt > ttlSeconds) {
      it = snapshots.erase(it);
    } else {
      ++it;
    }
  }
}

std::string CompilationSnapshotStore::put(
    const CompilationSnapshot& snapshot) {
  pruneExpired();

  std::string id = nextId();
  if (id.empty() || snapshots.count(id) > 0) {
    id = randomIdentifier();
  }
  while (snapshots.count(id) > 0) {
    id = randomIdentifier();
  }

  while (maxEntries > 0 && snapshots.size() >= maxEntries) {
    std::map<std::string, std::shared_ptr<CompilationSnapshot> >::iterator
        oldest = snapshots.end();
    for (std::map<std::string, std::shared_ptr<CompilationSnapshot> >::
             iterator it = snapshots.begin();
         it != snapshots.end(); ++it) {
      if (oldest == snapshots.end() ||
          it->second->createdAt < oldest->second->createdAt ||
          (it->second->createdAt == oldest->second->createdAt &&
           it->first < oldest->first)) {
        oldest = it;
      }
    }
    if (oldest == snapshots.end()) break;
    snapshots.erase(oldest);
  }

  std::shared_ptr<CompilationSnapshot> stored =
      std::make_shared<CompilationSnapshot>(snapshot);
  stored->id = id;
  stored->createdAt = now();
  snapshots[id] = stored;
  return id;
}

bool CompilationSnapshotStore::get(
    const std::string& id, std::shared_ptr<CompilationSnapshot>& out,
    std::string& errorCode, std::string& errorMessage, std::string& hint) {
  std::map<std::string, std::shared_ptr<CompilationSnapshot> >::iterator it =
      snapshots.find(id);
  if (it == snapshots.end()) {
    errorCode = "compilation_not_found";
    errorMessage = "Unknown compilationId: " + id;
    hint = "Call compile_program and use the returned compilationId.";
    return false;
  }
  if (now() - it->second->createdAt > ttlSeconds) {
    snapshots.erase(it);
    errorCode = "compilation_expired";
    errorMessage = "Compilation snapshot has expired: " + id;
    hint = "Call compile_program again to create a new compilationId.";
    return false;
  }
  out = it->second;
  errorCode.clear();
  errorMessage.clear();
  hint.clear();
  return true;
}

void CompilationSnapshotStore::clear() { snapshots.clear(); }
