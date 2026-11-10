#include <stdint.h>
#include <time.h>

static inline uint64_t get_timestamp_raw(void) {
  struct timespec time;
  clock_gettime(CLOCK_MONOTONIC, &time);
  return time.tv_sec * (uint64_t)1000000000 + time.tv_nsec;
}

static inline uint64_t get_timestamp_with_datum(uint64_t datum) {
  return get_timestamp_raw() - datum;
}

static inline uint64_t get_timestamp(void) {
  return get_timestamp_raw();
}
