#ifndef DEBUG_CAPTURE_STORE_H_INCLUDED
#define DEBUG_CAPTURE_STORE_H_INCLUDED

#include <functional>
#include <map>
#include <memory>
#include <string>

#include "debug_capture_types.h"
#include "workspace_file_system.h"

class DebugCaptureStore {
 private:
  std::map<std::string, std::shared_ptr<DebugCaptureSnapshot> > captures;
  std::function<long long()> clock;
  std::function<std::string()> idGenerator;
  long long ttlSeconds;
  std::size_t maxEntries;

  long long now() const;
  std::string nextId() const;
  void pruneExpired();

 public:
  DebugCaptureStore(std::function<long long()> timeProvider = nullptr,
                    std::function<std::string()> idProvider = nullptr,
                    long long retentionSeconds = 3600,
                    std::size_t maximumEntries = 8);

  std::string put(const DebugCaptureSnapshot& snapshot);
  bool get(const std::string& id,
           std::shared_ptr<DebugCaptureSnapshot>& out,
           DebugCaptureError& error);
  bool isStale(const DebugCaptureSnapshot& snapshot, WorkspaceFileSystem& fs,
               std::string& changedKind, std::string& changedPath) const;
  void clear();
};

#endif  // DEBUG_CAPTURE_STORE_H_INCLUDED
