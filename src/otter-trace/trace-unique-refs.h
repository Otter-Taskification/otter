#if !defined(OTTER_TRACE_UNIQUE_REFS_H)
#define OTTER_TRACE_UNIQUE_REFS_H

#include "public/otter-common.h"
#include <otf2/OTF2_GeneralDefinitions.h>

// Implement unique references for various OTF2 constructs
// Internal to otter-trace only

typedef struct trace_state_t trace_state_t;

OTF2_RegionRef get_unique_rgn_ref(trace_state_t *state);
OTF2_StringRef get_unique_str_ref(trace_state_t *state);
OTF2_LocationRef get_unique_loc_ref(trace_state_t *state);
unique_id_t get_unique_thread_id(trace_state_t *state);
unique_id_t get_unique_task_id(trace_state_t *state);
OTF2_StringRef get_unique_str_ref_void(void *state);

#endif // OTTER_TRACE_UNIQUE_REFS_H
