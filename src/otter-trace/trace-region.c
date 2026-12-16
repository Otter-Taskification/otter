/**
 * @file trace-region.c
 * @brief Implementation of unique Region Definition reference allocation and
 * OTF2 Region global definition writing.
 */

#include "public/otter-trace/trace-region.h"
#include "public/debug.h"
#include "trace-check-error-code.h"
#include "trace-state.h"
#include "trace-unique-refs.h"
#include <assert.h>
#include <otf2/otf2.h>
#include <pthread.h>

otter_region_ref_t trace_get_unique_region_ref(trace_state_t *state) {
  assert(state != NULL);
  return (otter_region_ref_t)get_unique_region_ref(state);
}

bool trace_write_region_definition(trace_state_t *state,
                                   const trace_region_def_t *def) {
  if (state == NULL) {
    LOG_ERROR("trace_write_region_definition called with NULL state");
    return false;
  }
  if (def == NULL) {
    LOG_ERROR("trace_write_region_definition called with NULL definition");
    return false;
  }
  if (def->ref == OTTER_REGION_UNDEFINED) {
    LOG_ERROR("trace_write_region_definition called with undefined region ref");
    return false;
  }

  pthread_mutex_lock(&state->global_def_writer.lock);
  OTF2_ErrorCode ret = OTF2_GlobalDefWriter_WriteRegion(
      state->global_def_writer.instance, def->ref, def->name,
      def->canonical_name, def->description, OTF2_REGION_ROLE_CODE,
      OTF2_PARADIGM_USER, OTF2_REGION_FLAG_NONE, def->source_file,
      def->start_line, def->end_line);
  CHECK_OTF2_ERROR_CODE(ret);
  pthread_mutex_unlock(&state->global_def_writer.lock);

  return ret == OTF2_SUCCESS;
}
