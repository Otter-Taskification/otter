/**
 * @file trace-types.h
 * @author Adam Tuft
 * @brief Defines various public enums for use by consumers of otter-trace.
 *
 * The types defined here are derived from those in the `omp-tools.h` header in
 * the LLVM OpenMP implementation. The license for that work is avaiable here:
 *
 * //===----------------------------------------------------------------------===//
 * //
 * // Part of the LLVM Project, under the Apache License v2.0 with LLVM
 * Exceptions.
 * // See https://llvm.org/LICENSE.txt for license information.
 * // SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 * //
 * //===----------------------------------------------------------------------===//
 *
 * @version 0.1
 * @date 2023-03-28
 *
 * @copyright Copyright (c) 2023
 *
 */

#if !defined(OTTER_TRACE_TYPES_H)
#define OTTER_TRACE_TYPES_H

typedef enum {
  otter_thread_initial = 1,
  otter_thread_worker = 2
} otter_thread_t;

typedef enum {
  otter_sync_region_taskwait = 5
} otter_sync_region_t;

/**
 * @brief Defines whether a task synchronisation construct should apply a
 * synchronisation constraint to immediate child tasks or all descendant tasks,
 * or yield without a synchronisation constraint.
 *
 * Where they are exposed to the user, a module should wrap this in its own enum
 * type so as not to expose the internal interface between otter modules.
 *
 */
typedef enum {
  trace_sync_children = 0,
  trace_sync_descendants = 1,
  trace_sync_yield = 2
} trace_task_sync_t;

/**
 * @brief Indicates the endpoint of an event i.e. whether it represents entry to
 * or exit from some region of code, or a discrete event.
 *
 */
typedef enum {
  trace_endpoint_enter = 0,
  trace_endpoint_leave = 1,
  trace_endpoint_discrete = 2
} trace_endpoint_t;

#endif // OTTER_TRACE_TYPES_H
