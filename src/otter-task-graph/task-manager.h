/**
 * @file task-manager.h
 * @brief Private interface for the self-synchronizing Task Manager module.
 *
 * Maps task label strings to named Task Pools (collections of logically
 * equivalent otter_task_context pointers).
 */

#ifndef OTTER_TASK_GRAPH_TASK_MANAGER_H
#define OTTER_TASK_GRAPH_TASK_MANAGER_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#if !defined(OTTER_TASK_GRAPH_H)
typedef struct otter_task_context otter_task_context;
#endif

typedef struct task_manager_t task_manager_t;

task_manager_t *task_manager_create(void);
void task_manager_destroy(task_manager_t *mgr);
void task_manager_push(task_manager_t *mgr, const char *label, otter_task_context *task);
otter_task_context *task_manager_pop(task_manager_t *mgr, const char *label);
otter_task_context *task_manager_borrow(task_manager_t *mgr, const char *label);
size_t task_manager_pool_size(task_manager_t *mgr, const char *label);

#ifdef __cplusplus
}
#endif

#endif // OTTER_TASK_GRAPH_TASK_MANAGER_H
