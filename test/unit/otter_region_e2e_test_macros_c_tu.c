#include "otter_region_e2e_test_macros_c_tu.h"

#include "api/otter-task-graph/otter-task-graph-user.h"

void c_annotated_region(c_expected_region_t *out) {
    out->file = __FILE__;
    out->func = __func__;
    out->start_line = (uint32_t)(__LINE__ + 1);
    OTTER_REGION_START();
    out->end_line = (uint32_t)(__LINE__ + 1);
    OTTER_REGION_END();
}

void c_annotated_task(c_expected_region_t *out) {
    OTTER_DEFINE_TASK(task, otterGetActiveTask(), otter_no_add_to_pool, "c_macro_task");
    out->file = __FILE__;
    out->func = __func__;
    out->start_line = (uint32_t)(__LINE__ + 1);
    OTTER_TASK_START(task);
    out->end_line = (uint32_t)(__LINE__ + 1);
    OTTER_TASK_END();
}
