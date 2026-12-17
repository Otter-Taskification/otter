/**
 * @file trace-region.h
 * @brief Internal interface for recording Region Definitions in a trace archive. This
 * function is internal as an OTF2 trace requires strict ordering of definitions, so
 * otter-trace controls the order of finalisation on behalf of callers.
 */

#if !defined(OTTER_TRACE_REGION_PRIVATE_H)
#define OTTER_TRACE_REGION_PRIVATE_H

#include "public/otter-trace/trace-region.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Write a Region Definition record to the active trace archive.
 *
 * @param state Active trace_state_t instance.
 * @param def Scalar Region Definition metadata to record.
 * @return true if the Region Definition was written successfully, false on
 * invalid input or OTF2 write failure.
 */
bool trace_write_region_definition(trace_state_t *state,
                                   const trace_region_def_t *def);

#ifdef __cplusplus
}
#endif

#endif // OTTER_TRACE_REGION_PRIVATE_H
