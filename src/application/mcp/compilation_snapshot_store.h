#ifndef COMPILATION_SNAPSHOT_STORE_H_INCLUDED
#define COMPILATION_SNAPSHOT_STORE_H_INCLUDED

#include <functional>
#include <map>
#include <memory>
#include <string>

#include "compilation_snapshot.h"

class CompilationSnapshotStore {
 private:
  std::map<std::string, std::shared_ptr<CompilationSnapshot> > snapshots;
  std::function<long long()> clock;
  std::function<std::string()> idGenerator;
  long long ttlSeconds;
  std::size_t maxEntries;

  long long now() const;
  std::string nextId() const;
  void pruneExpired();

 public:
  CompilationSnapshotStore(std::function<long long()> timeProvider = nullptr,
                           std::function<std::string()> idProvider = nullptr,
                           long long retentionSeconds = 3600,
                           std::size_t maximumEntries = 8);

  std::string put(const CompilationSnapshot& snapshot);
  bool get(const std::string& id, std::shared_ptr<CompilationSnapshot>& out,
           std::string& errorCode, std::string& errorMessage,
           std::string& hint);
  void clear();
};

#endif  // COMPILATION_SNAPSHOT_STORE_H_INCLUDED
