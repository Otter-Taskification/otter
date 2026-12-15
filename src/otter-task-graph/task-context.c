/**
 * @file task-context.c
 * @brief Implementation of the private Task Context module in otter-task-graph.
 */

#include "task-context.h"

#include "public/debug.h"
#include <inttypes.h>
#include <stdlib.h>

struct otter_task_context {
    unique_id_t id;
    otter_string_ref_t label;
};

otter_task_context *task_context_create(unique_id_t id, otter_string_ref_t label) {
    otter_task_context *task = malloc(sizeof(*task));
    if (task == NULL) {
        LOG_ERROR("failed to allocate task context");
        return NULL;
    }
    task->id = id;
    task->label = label;
    LOG_DEBUG("created task context %p: %" PRIu64, (void *)task, task->id);
    return task;
}

void task_context_destroy(otter_task_context *task) {
    if (task == NULL) {
        return;
    }
    LOG_DEBUG("destroy task context %p: %" PRIu64, (void *)task, task->id);
    free(task);
}

unique_id_t task_context_get_id(const otter_task_context *task) {
    return task == NULL ? OTTER_TASK_ID_UNDEFINED : task->id;
}

otter_string_ref_t task_context_get_label(const otter_task_context *task) {
    return task == NULL ? OTTER_STRING_UNDEFINED : task->label;
}

void task_context_set_label(otter_task_context *task, otter_string_ref_t label) {
    if (task != NULL) {
        task->label = label;
    }
}
