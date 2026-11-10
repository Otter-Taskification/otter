#include "trace-unique-refs.h"
#include "trace-state.h"
#include <assert.h>
#include <stdint.h>

static uint64_t get_unique_uint64_ref(trace_state_t *state, trace_ref_type_t ref_type) {
  assert(state != NULL);
  return __sync_fetch_and_add(&state->ref_generators.uint64_refs[ref_type], 1L);
}

static uint32_t get_unique_uint32_ref(trace_state_t *state, trace_ref_type_t ref_type) {
  assert(state != NULL);
  return __sync_fetch_and_add(&state->ref_generators.uint32_refs[ref_type], 1);
}

OTF2_RegionRef get_unique_rgn_ref(trace_state_t *state) {
  return (OTF2_RegionRef)get_unique_uint32_ref(state, trace_region);
}

OTF2_StringRef get_unique_str_ref(trace_state_t *state) {
  return (OTF2_StringRef)get_unique_uint32_ref(state, trace_string);
}

OTF2_StringRef get_unique_str_ref_void(void *state) {
  return get_unique_str_ref((trace_state_t *)state);
}

OTF2_LocationRef get_unique_loc_ref(trace_state_t *state) {
  return (OTF2_LocationRef)get_unique_uint64_ref(state, trace_location);
}

unique_id_t get_unique_thread_id(trace_state_t *state) {
  if (state == NULL) {
    return 0;
  }
  return (unique_id_t)get_unique_uint64_ref(state, trace_thread_id);
}

unique_id_t get_unique_task_id(trace_state_t *state) {
  if (state == NULL) {
    return 0;
  }
  return (unique_id_t)get_unique_uint64_ref(state, trace_task_id);
}
