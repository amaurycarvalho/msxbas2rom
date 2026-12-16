#ifndef CANCELLATION_TOKEN_H_INCLUDED
#define CANCELLATION_TOKEN_H_INCLUDED

class CancellationToken {
 public:
  virtual ~CancellationToken() {}
  virtual bool isCancelled() const = 0;
};

#endif  // CANCELLATION_TOKEN_H_INCLUDED
