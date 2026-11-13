#include <stdint.h>
#include <time.h>

// Get the CLOCK_MONOTONIC time in ns. Up to the caller to ensure
// this is adjusted to the required datum.
static inline uint64_t get_timestamp(void) {
  struct timespec time;
  clock_gettime(CLOCK_MONOTONIC, &time);
  return time.tv_sec * (uint64_t)1000000000 + time.tv_nsec;
}
