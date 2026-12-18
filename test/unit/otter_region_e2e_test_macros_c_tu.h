#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    const char *file;
    const char *func;
    uint32_t start_line;
    uint32_t end_line;
} c_expected_region_t;

void c_annotated_region(c_expected_region_t *out);
void c_annotated_task(c_expected_region_t *out);

#ifdef __cplusplus
}
#endif
