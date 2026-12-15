/**
 * @file trace-location-impl.h
 * @brief Private OTF2-typed Trace Location helpers internal to otter-trace.
 */

#if !defined(OTTER_TRACE_LOCATION_IMPL_H)
#define OTTER_TRACE_LOCATION_IMPL_H

#include "public/otter-trace/trace-location.h"
#include <otf2/OTF2_AttributeList.h>
#include <otf2/OTF2_DefWriter.h>
#include <otf2/OTF2_Definitions.h>
#include <otf2/OTF2_EvtWriter.h>

trace_location_def_t *
trace_new_location_definition(trace_state_t *state, unique_id_t id,
                              otter_thread_t thread_type,
                              OTF2_LocationType loc_type,
                              OTF2_LocationGroupRef loc_grp);

void trace_location_get_otf2(trace_location_def_t *loc,
                             OTF2_AttributeList **attributes,
                             OTF2_EvtWriter **evt_writer,
                             OTF2_DefWriter **def_writer);

#endif // OTTER_TRACE_LOCATION_IMPL_H
