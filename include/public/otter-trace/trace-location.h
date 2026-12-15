/**
 * @file trace-location.h
 * @author Adam Tuft
 * @brief Public OTF2-free interface for trace_location_def_t, representing a
 * trace-level event stream and OS thread metadata within a trace archive.
 */

#pragma once

#if !defined(OTTER_TRACE_LOCATION_H)
#define OTTER_TRACE_LOCATION_H

#include "public/otter-common.h"
#include "public/otter-trace/trace-state.h"
#include "public/otter-trace/trace-types.h"
#include <stddef.h>

// Represents a location definition of an OTF2 trace
typedef struct trace_location_def_t trace_location_def_t;
typedef struct trace_region_def_t trace_region_def_t;

/* Create a new CPU-thread Trace Location with an automatically allocated unique ID */
trace_location_def_t *trace_location_create(trace_state_t *state,
                                            otter_thread_t thread_type);

trace_state_t *trace_location_get_state(trace_location_def_t *loc);
uint64_t trace_location_get_timestamp(trace_location_def_t *loc);
void trace_destroy_location(trace_location_def_t *loc);
void trace_write_location_definition(trace_location_def_t *loc);
bool trace_location_get_region_def(trace_location_def_t *loc,
                                   trace_region_def_t **rgn);
bool trace_location_store_region_def(trace_location_def_t *loc,
                                     trace_region_def_t *rgn);
size_t trace_location_get_num_region_def(trace_location_def_t *loc);
unique_id_t trace_location_get_id(trace_location_def_t *loc);
int trace_location_get_tid(trace_location_def_t *loc);
otter_thread_t trace_location_get_thread_type(trace_location_def_t *loc);
void trace_location_inc_event_count(trace_location_def_t *loc);
void trace_location_enter_region_def_scope(trace_location_def_t *loc);
void trace_location_leave_region_def_scope(trace_location_def_t *loc,
                                           trace_region_def_t *rgn);
void trace_location_enter_region(trace_location_def_t *loc,
                                 trace_region_def_t *rgn);
void trace_location_leave_region(trace_location_def_t *loc,
                                 trace_region_def_t **rgn);
void trace_location_get_active_regions_from_task(trace_location_def_t *loc,
                                                 trace_region_def_t *task);
void trace_location_store_active_regions_in_task(trace_location_def_t *loc,
                                                 trace_region_def_t *task);

#endif // OTTER_TRACE_LOCATION_H
