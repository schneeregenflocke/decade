#include "scoped_file_size_limit.hpp"

#include <sys/resource.h>

#include <csignal>

ScopedFileSizeLimit::ScopedFileSizeLimit(rlim_t bytes)
    : previous_handler_(std::signal(SIGXFSZ, SIG_IGN)) {
  getrlimit(RLIMIT_FSIZE, &previous_limit_);
  const rlimit limit{.rlim_cur = bytes, .rlim_max = previous_limit_.rlim_max};
  setrlimit(RLIMIT_FSIZE, &limit);
}

ScopedFileSizeLimit::~ScopedFileSizeLimit() {
  setrlimit(RLIMIT_FSIZE, &previous_limit_);
  std::signal(SIGXFSZ, previous_handler_);
}
