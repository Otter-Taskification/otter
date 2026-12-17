/**
 * @file trace-initialise.h
 * @author Adam Tuft
 * @brief The public interface to initialise and finalise tracing
 * @version 0.1
 * @date 2023-03-31
 *
 * @copyright Copyright (c) 2023
 *
 */

#if !defined(OTTER_TRACE_INIT_H)
#define OTTER_TRACE_INIT_H

#include "public/otter-common.h"
#include "public/otter-trace/trace-state.h"
#include "public/otter-trace/trace-region.h"
#include <stdbool.h>
#include <unistd.h>

/**
 * @brief Initialise otter-trace according to the given options. Returns allocated
 * trace state instance.
 */
trace_state_t *trace_initialise(otter_opt_t *opt);

/**
 * @brief Write all string regions to the trace.
 */
void trace_write_string_refs(trace_state_t *state);

/**
 * @brief Finalise the provided otter-trace state and free it.
 */
bool trace_finalise(trace_state_t *state, const trace_region_def_t region_defs[], size_t num_regions);

#endif // OTTER_TRACE_INIT_H
