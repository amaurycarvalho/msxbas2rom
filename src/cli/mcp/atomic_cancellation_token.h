#ifndef ATOMIC_CANCELLATION_TOKEN_H_INCLUDED
#define ATOMIC_CANCELLATION_TOKEN_H_INCLUDED

#include <atomic>

#include "cancellation_token.h"

class AtomicCancellationToken : public CancellationToken {
 private:
  std::atomic<bool> cancelled;

 public:
  AtomicCancellationToken() : cancelled(false) {}

  void cancel() { cancelled.store(true); }
  bool isCancelled() const override { return cancelled.load(); }
};

#endif  // ATOMIC_CANCELLATION_TOKEN_H_INCLUDED
