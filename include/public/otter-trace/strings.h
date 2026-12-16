#include "public/otter-common.h"
#include "public/otter-trace/trace-state.h"

/**
 * @brief Register a string with otter-trace and return its reference handle.
 * Identical strings will have the same reference. Returns
 * OTTER_STRING_UNDEFINED (0, OTF2's empty string) for NULL or "".
 *
 * @param state The active trace_state_t instance.
 * @param string The null-terminated string to register.
 * @return otter_string_ref_t The reference for this string.
 */
otter_string_ref_t get_string_ref(trace_state_t *state, const char *string);
