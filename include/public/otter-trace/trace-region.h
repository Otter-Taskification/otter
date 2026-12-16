/**
 * @file trace-region.h
 * @brief Public OTF2-free interface for allocating unique Region Definition
 * references and recording Region Definitions in a trace archive.
 */

#if !defined(OTTER_TRACE_REGION_H)
#define OTTER_TRACE_REGION_H

#include "public/otter-common.h"
#include "public/otter-trace/trace-state.h"
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Scalar value struct describing a Region Definition to write to a
 * trace archive.
 */
typedef struct trace_region_def_t {
  otter_region_ref_t ref;
  otter_string_ref_t name;
  otter_string_ref_t canonical_name;
  otter_string_ref_t description;
  otter_string_ref_t source_file;
  uint32_t start_line;
  uint32_t end_line;
} trace_region_def_t;

/**
 * @brief Allocate a unique per-session Region Definition reference starting
 * at 0.
 *
 * @param state Active trace_state_t instance (must be non-NULL).
 * @return otter_region_ref_t Unique region reference for the active session.
 */
otter_region_ref_t trace_get_unique_region_ref(trace_state_t *state);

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

#endif // OTTER_TRACE_REGION_H
