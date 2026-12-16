#include "public/otter-trace/strings.h"
#include "trace-state.h"
#include <assert.h>

otter_string_ref_t get_string_ref(trace_state_t *state, const char *string) {
  assert(state != NULL);
  if (string == NULL || string[0] == '\0') {
    return OTTER_STRING_UNDEFINED;
  }
  otter_string_ref_t string_ref = OTTER_STRING_UNDEFINED;
  pthread_mutex_lock(&state->strings.lock);
  string_ref = string_registry_insert(state->strings.instance, string);
  pthread_mutex_unlock(&state->strings.lock);
  return string_ref;
}
