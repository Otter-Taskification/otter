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

// Represents a location definition of an OTF2 trace
typedef struct trace_location_def_t trace_location_def_t;

/* Create a new CPU-thread Trace Location with an automatically allocated unique ID */
trace_location_def_t *trace_location_create(trace_state_t *state,
                                            otter_thread_t thread_type);

uint64_t trace_location_get_timestamp(trace_location_def_t *loc);
void trace_destroy_location(trace_location_def_t *loc);
void trace_write_location_definition(trace_location_def_t *loc);
unique_id_t trace_location_get_id(trace_location_def_t *loc);
int trace_location_get_tid(trace_location_def_t *loc);

#endif // OTTER_TRACE_LOCATION_H
