#ifndef SCOPED_FILE_SIZE_LIMIT_HPP
#define SCOPED_FILE_SIZE_LIMIT_HPP

#include <sys/resource.h>

// Lets every write past the given file size fail, as a full disk would. Unlike
// a read-only directory this also holds for root, which CI runs as.
class ScopedFileSizeLimit {
 public:
  explicit ScopedFileSizeLimit(rlim_t bytes);
  ~ScopedFileSizeLimit();
  ScopedFileSizeLimit(const ScopedFileSizeLimit&) = delete;
  ScopedFileSizeLimit& operator=(const ScopedFileSizeLimit&) = delete;
  ScopedFileSizeLimit(ScopedFileSizeLimit&&) = delete;
  ScopedFileSizeLimit& operator=(ScopedFileSizeLimit&&) = delete;

 private:
  rlimit previous_limit_{};
  void (*previous_handler_)(int);
};

#endif  // SCOPED_FILE_SIZE_LIMIT_HPP
