/**
 * @file trace-location.c
 * @author Adam Tuft
 * @brief Defines trace_location_def_t which represents an OTF2 location, used
 * to record the location's definition in the trace. Responsible for new/delete,
 * adding a thread's attributes to its OTF2 attribute list when recording an
 * event, and writing a location's definition to the trace.
 */

#include "public/feature-macros.h"
#include <sys/syscall.h>
#include <unistd.h>

#if !defined(SYS_gettid)
#error No SYS_gettid
#endif

#include "public/otter-trace/trace-location.h"
#include "trace-location-impl.h"
#include "trace-state.h"
#include "trace-static-constants.h"
#include "trace-timestamp.h"
#include "trace-unique-refs.h"
#include "public/debug.h"
#include <assert.h>
#include <inttypes.h>
#include <otf2/otf2.h>
#include <pthread.h>
#include <stdlib.h>

typedef struct trace_location_def_t {
  trace_state_t *state;
  uint64_t timestamp_datum;
  unique_id_t id;
  int tid;
  otter_thread_t thread_type;
  uint64_t events;
  OTF2_LocationRef ref;
  OTF2_LocationType type;
  OTF2_LocationGroupRef location_group;
  OTF2_AttributeList *attributes;
  OTF2_EvtWriter *evt_writer;
  OTF2_DefWriter *def_writer;
} trace_location_def_t;

uint64_t trace_location_get_timestamp(trace_location_def_t *loc) {
  return get_timestamp() - (loc != NULL ? loc->timestamp_datum : 0);
}

trace_location_def_t *trace_location_create(trace_state_t *state,
                                            otter_thread_t thread_type) {
  assert(state != NULL);
  unique_id_t id = get_unique_thread_id(state);
  trace_location_def_t *loc = trace_new_location_definition(
      state, id, thread_type, OTF2_LOCATION_TYPE_CPU_THREAD,
      DEFAULT_LOCATION_GRP);
  LOG_INFO("create location %" PRIu64 ", gettid=%d", id, loc->tid);
  return loc;
}

trace_location_def_t *
trace_new_location_definition(trace_state_t *state, unique_id_t id,
                              otter_thread_t thread_type,
                              OTF2_LocationType loc_type,
                              OTF2_LocationGroupRef loc_grp) {
  assert(state != NULL);
  trace_location_def_t *new = malloc(sizeof(*new));

  *new = (trace_location_def_t){.state = state,
                                .timestamp_datum = state->ref_generators.timestamp_datum,
                                .id = id,
                                .tid = (int)syscall(SYS_gettid),
                                .thread_type = thread_type,
                                .events = 0,
                                .ref = get_unique_loc_ref(state),
                                .type = loc_type,
                                .location_group = loc_grp,
                                .attributes = OTF2_AttributeList_New(),
                                .evt_writer = NULL,
                                .def_writer = NULL};

  new->evt_writer = OTF2_Archive_GetEvtWriter(state->archive.instance, new->ref);
  new->def_writer = OTF2_Archive_GetDefWriter(state->archive.instance, new->ref);

  /* Thread location definition is written at thread-end (once all events
     counted) */

  LOG_DEBUG("[t=%lu] location created", id);

  return new;
}

void trace_destroy_location(trace_location_def_t *loc) {
  if (loc == NULL)
    return;
  trace_write_location_definition(loc);
  OTF2_AttributeList_Delete(loc->attributes);
  LOG_DEBUG("[t=%lu] destroying location", loc->id);
  free(loc);
  return;
}

void trace_write_location_definition(trace_location_def_t *loc) {
  if (loc == NULL) {
    LOG_ERROR("null pointer");
    return;
  }

  trace_state_t *st = loc->state;
  assert(st != NULL);
  char location_name[default_name_buf_sz + 1] = {0};
  OTF2_StringRef location_name_ref = get_unique_str_ref(st);
  snprintf(location_name, default_name_buf_sz, "Thread %lu", loc->id);

  LOG_DEBUG("[t=%lu] locking global def writer", loc->id);
  pthread_mutex_lock(&st->global_def_writer.lock);

  OTF2_GlobalDefWriter_WriteString(st->global_def_writer.instance,
                                   location_name_ref, location_name);

  LOG_DEBUG("[t=%lu] writing location definition", loc->id);
  OTF2_GlobalDefWriter_WriteLocation(st->global_def_writer.instance, loc->ref,
                                     location_name_ref, loc->type, loc->events,
                                     loc->location_group);

  LOG_DEBUG("[t=%lu] unlocking global def writer", loc->id);
  pthread_mutex_unlock(&st->global_def_writer.lock);
  return;
}

unique_id_t trace_location_get_id(trace_location_def_t *loc) { return loc->id; }

int trace_location_get_tid(trace_location_def_t *loc) {
  return loc != NULL ? loc->tid : -1;
}

void trace_location_get_otf2(trace_location_def_t *loc,
                             OTF2_AttributeList **attributes,
                             OTF2_EvtWriter **evt_writer,
                             OTF2_DefWriter **def_writer) {
  if (attributes)
    *attributes = loc->attributes;
  if (evt_writer)
    *evt_writer = loc->evt_writer;
  if (def_writer)
    *def_writer = loc->def_writer;
  return;
}
