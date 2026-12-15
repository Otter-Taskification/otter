/**
 * @file task-context.h
 * @brief Private interface for the Task Context module in otter-task-graph.
 */

#ifndef OTTER_TASK_GRAPH_TASK_CONTEXT_H
#define OTTER_TASK_GRAPH_TASK_CONTEXT_H

#include "public/otter-common.h"

#ifdef __cplusplus
extern "C" {
#endif

#if !defined(OTTER_TASK_GRAPH_H)
typedef struct otter_task_context otter_task_context;
#endif

/**
 * @brief Allocate and initialise a Task Context with the given ID and label.
 */
otter_task_context *task_context_create(unique_id_t id, otter_string_ref_t label);

/**
 * @brief Destroy a Task Context. NULL is a safe no-op.
 */
void task_context_destroy(otter_task_context *task);

/**
 * @brief Get a Task Context's unique ID, or OTTER_TASK_ID_UNDEFINED if NULL.
 */
unique_id_t task_context_get_id(const otter_task_context *task);

/**
 * @brief Get a Task Context's label string reference, or OTTER_STRING_UNDEFINED if NULL.
 */
otter_string_ref_t task_context_get_label(const otter_task_context *task);

/**
 * @brief Set a Task Context's label string reference. NULL is a safe no-op.
 */
void task_context_set_label(otter_task_context *task, otter_string_ref_t label);

#ifdef __cplusplus
}
#endif

#endif // OTTER_TASK_GRAPH_TASK_CONTEXT_H
