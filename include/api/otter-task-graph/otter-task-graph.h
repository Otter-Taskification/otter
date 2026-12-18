/**
 * @file otter-task-graph.h
 * @author Adam Tuft (adam.s.tuft@durham.ac.uk)
 * @brief Interface to Otter task graph event source API for recording task
 * graph via annotations.
 * @note C consumers require at least C99.
 * @version 0.2.0
 * @date 2022-10-03
 *
 * @copyright Copyright (c) 2022, Adam Tuft. All rights reserved.
 */

#if !defined(OTTER_TASK_GRAPH_H)
#define OTTER_TASK_GRAPH_H

#if !defined(__has_attribute)
#warning "Could not check compiler support for __attribute__((retain)), Otter may not work correctly"
#else
#if !__has_attribute(retain)
#error "This compiler does not seem to support __attribute__((retain)) which is required by Otter"
#endif
#endif

#if !defined(__cplusplus) && (!defined(__STDC_VERSION__) || __STDC_VERSION__ < 199901L)
#error "Otter requires at least C99"
#endif

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#if !defined(OTTER_USE_PRIVATE_HEADER)
#warning                                                                                                               \
    "It is not recommended to include this file directly. Please use otter/otter-task-graph-user.h, or pass -DOTTER_USE_PRIVATE_HEADER to ignore this warning"
#endif

// @cond DOXYGEN_IGNORE

#define OTTER_IMPL_CONCAT_(a, b) a ## b
#define OTTER_IMPL_CONCAT(a, b) OTTER_IMPL_CONCAT_(a, b)
#define OTTER_IMPL_STR_(x) #x
#define OTTER_IMPL_STR(x) OTTER_IMPL_STR_(x)
#define OTTER_SOURCE_LOCATION() __FILE__, __func__, __LINE__
#define OTTER_REGION_ID_UNDEFINED UINT32_MAX

// The name of the custom ELF section where pointers to static region def are stored
#define OTTER_ELF_REGION_DEF_SEC otter_region_def_tags

// Hardcoded `retain` is intentional: CMake enforces __attribute__((retain)) / SHF_GNU_RETAIN support when building Otter
// and the pre-processor check above enforces this for consumers.
#define OTTER_ELF_REGION_DEF(tok)                                                                                      \
    static const otter_region_tag_t *const OTTER_IMPL_CONCAT(otter_p_rgn_tag_, __LINE__)                               \
        __attribute__((section(OTTER_IMPL_STR(OTTER_ELF_REGION_DEF_SEC)), used, retain, aligned(sizeof(void *))))      \
        = tok

typedef struct otter_region_def_t otter_region_def_t;

typedef struct {
    otter_region_def_t *rgn;
    uint32_t end_line;
} otter_region_tag_t;

// @endcond

/**
 * @brief Represents an annotated region of code associated with a task.
 */
struct otter_region_def_t {
    const char *file;
    const char *func;
    uint32_t start_line;
    uint32_t end_line;
    uint32_t id;
};

/**
 * @brief Forward declaration of the otter_task_context struct.
 *
 */
typedef struct otter_task_context otter_task_context;

/**
 * @brief Indicates whether a task synchronisation construct should apply a
 * synchronisation constraint to immediate child tasks or all descendant tasks.
 *
 * A value of "yield" indicates that the task may be suspended to allow other tasks to be scheduled,
 * but that no synchronisation constraint applies to this task i.e. it could be immediately resumed.
 *
 * @see otterSuspendActiveTask
 * @see otterResumeSuspendedTask
 *
 */
typedef enum otter_task_sync_t { otter_sync_children, otter_sync_descendants, otter_sync_yield } otter_task_sync_t;

/**
 * @brief Used to indicate whether a task should be added to a given task pool.
 *
 * @see otterTaskInitialise
 *
 */
typedef enum otter_add_to_pool_t { otter_no_add_to_pool = 0, otter_add_to_pool = 1 } otter_add_to_pool_t;

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialise Otter overall
 *
 * This has to be the very first Otter function you invoke. It must be called
 * strictly in a serial environment i.e. with 1 thread.
 *
 *
 * ## Usage
 *
 * - This routine must precede all other otter* routines.
 * - The counterpart `otterTraceFinalise()` must be called immediately prior to
 *   program termination in order to safely close the trace.
 * - This routine implicitly starts event tracing, which can be deactivated with
 *   `otterTraceStop()`.
 *
 *
 * ## Semantics
 *
 * Does the following ONLY:
 *  - Sets up a trace and initialises Otter's internals ready to begin tracing.
 *
 */
void otterTraceInitialise(const char *file, const char *func, int line);

/**
 * @brief The counterpart to `otterTraceInitialise()`. Finalise Otter and safely
 * close the trace.
 *
 * @see `otterTraceInitialise()`
 */
void otterTraceFinalise(const char *file, const char *func, int line);

/**
 * @brief Toggle tracing on.
 *
 * The tracing is automatically started by `otterTraceInitialise()` but you can
 * stop it any time with `otterTraceStop()` and then resume it via this
 * function.
 *
 * @warning toggling tracing on/off at different levels of the call tree may
 * result in an ill-formed trace. Otter does NOT check that you have started/
 * stopped tracing at a sensible point.
 *
 * @see `otterTraceStop()`
 * @see `otterTraceInitialise()`
 */
void otterTraceStart(void);

/**
 * @brief Toggle tracing off.
 *
 * To re-activate the tracing, you have to call `otterTraceStart()`.
 *
 * @warning toggling tracing on/off at different levels of the call tree may
 * result in an ill-formed trace. Otter does NOT check that you have started/
 * stopped tracing at a sensible point.
 *
 * @see `otterTraceStart()`
 * @see `otterTraceInitialise()`
 */
void otterTraceStop(void);

/******
 * Defining Tasks
 ******/

/**
 * @brief Initialise a task handle with the given flavour as a child of parent.
 * If `push_task` is true, the task will be stored internally under a label
 * given by format and any subsequent arguments.
 *
 * @warning if a task is falsely created as an orphan when there is infact a
 * parent (a false orphan), it will not be possible to separate the duration of
 * the orphan from that of the true parent task i.e. the execution time of the
 * true parent will silently include the execution time of the false orphan.
 *
 * @note Does not record any events in the trace.
 *
 * @param parent_task: The handle of the parent of the new task.
 * @param flavour: The user-defined flavour of the new task.
 * @param push_task: Whether to associate the task with the given label.
 * @param file: The file where the task was initialised.
 * @param func: The function where the task was initialised.
 * @param line: The line where the task was initialised.
 * @param format: the format of the label, using subsequent arguments.
 *
 */
otter_task_context *otterTaskInitialise(otter_task_context *parent_task, int flavour, otter_add_to_pool_t add_to_pool,
                                        bool record_task_create_event, const char *file, const char *func, int line,
                                        const char *format, ...);

/******
 * Annotating Task Create, Start & End
 ******/

/**
 * @brief Record a discrete task-create event. This records that the given task
 * handle would be available for a runtime to schedule.
 *
 * ## Usage
 *
 * - This event requires an initialised task handle, so it must follow a call to
 *   `otterTaskInitialise()`.
 * - Must precede the task's `otterTaskStart()` event.
 *
 * @param task The handle to the created task.
 * @param parent_task The parent of the created task.
 * @param file: The file where the task was created.
 * @param func: The function where the task was created.
 * @param line: The line where the task was created.
 *
 * @see `otterTaskInitialise()`
 */
void otterTaskCreate(otter_task_context *task, otter_task_context *parent_task, const char *file, const char *func,
                     int line);

/**
 * @brief Record the start of a region which represents previously initialised
 * task.
 *
 * Indicate that the code enclosed by a matching `otterTaskEnd()` represents a
 * task which could be scheduled. Note that this does not mean that the enclosed
 * code is actually a task, rather that it could/should be a task after
 * parallelisation.
 *
 * If a task handle is already stored by a thread encountering this call, the returned value is the
 * handle of the encountering task which is considered suspended awaiting its children. The use-case
 * for this is annotating a region of code which is not actually realised as a task by a runtime,
 * meaning the task-start call occurs immediately following the tast-create call.
 *
 * @note
 *
 * If the encountering thread stores no task handle, the return value is NULL.
 *
 * - Must be matched by a `otterTaskEnd()` call enclosing a region which could/
 *   should be a task.
 *
 * - No synchronisation constraints are recorded by default. To indicate that
 *   a task should be synchronised, see `otterSynchroniseTasks()`.
 *
 * ## Semantics
 *
 * Records a `task-switch` event at the current source location which indicates
 * a switch from the encountering task to the new task.
 *
 * @param task The handle to the task representing the annotated region of code.
 * @param file: The file where the task was started.
 * @param func: The function where the task was started.
 * @param line: The line where the task was started.
 *
 * @returns The handle of the task which was suspended to start the new task, or NULL if no such task.
 */
otter_task_context *otterTaskStart(otter_task_context *task, const char *file, const char *func, int line);

/**
 * @brief Counterpart to `otterTaskStart()`, indicating the end of the code
 * representing the given task.
 *
 * Note that the `resumed` argument should generally be the handle returned from `otterTaskStart`. This
 * will be stored as the thread's active task after recording the end of the completed task.
 *
 * @param completed The task completed by this call.
 * @param resumed The task resumed following this call.
 * @param file: The file where the task was ended.
 * @param func: The function where the task was ended.
 * @param line: The line where the task was ended.
 *
 * @see `otterTaskStart()`
 */
void otterTaskEnd(otter_task_context *completed, otter_task_context *resumed, const char *file, const char *func,
                  int line);

/******
 * Registering & Retrieving Tasks
 ******/

/**
 * @brief Associate the given task with the label. The task can later be
 * retrieved by `otterTaskGetLabel`.
 *
 * @param task The task to associate with the label
 * @param format The format of the label, used to format subsequent arguments.
 *
 */
void otterTaskPushLabel(otter_task_context *task, const char *format, ...);

/**
 * @brief Pop the task which was previously registered with the given label.
 * Returns NULL if no such task exists. Further attempts to get or pop the task
 * for this label will return NULL until/unless another task is registered
 * with this label.
 *
 * @param format The format of the label, used to format subsequent arguments.
 *
 */
otter_task_context *otterTaskPopLabel(const char *format, ...);

/**
 * @brief Borrow a task which was previously registered with the given label.
 * Returns NULL if no such task exists. Note that the caller does not own the
 * borrowed task handle.
 *
 * @param format a format string controlling the formatting of a label using the
 * subsequent arguments.
 */
otter_task_context *otterTaskBorrowLabel(const char *format, ...);

size_t otterTaskGetPoolSize(const char *format);

/******
 * Annotating Task Synchronisation Constraints
 ******/

/**
 * @brief Suspend the encountering thread's active task at a synchronisation
 * point (or yield).
 *
 * Inspects the thread's active task, clears it, and records a task-sync enter
 * event for that task (falling back to the current phase task or implicit root
 * task when no task is active).
 *
 * @param mode Indicates whether this barrier synchronises immediate children of
 * the encountering task (`otter_sync_children`), all descendants
 * (`otter_sync_descendants`), or yields without a synchronisation constraint
 * (`otter_sync_yield`).
 * @param file The file where the task encountered the synchronisation point.
 * @param func The function where the task encountered the synchronisation
 * point.
 * @param line The line where the task encountered the synchronisation point.
 *
 * @returns The handle of the suspended task, or NULL if no task was active.
 */
otter_task_context *otterSuspendActiveTask(otter_task_sync_t mode, const char *file, const char *func, int line);

/**
 * @brief Resume a previously suspended task after a synchronisation point (or
 * yield).
 *
 * Records a task-sync leave event for `task` (falling back to the current phase
 * task or implicit root task when `task` is NULL) and restores `task` as the
 * thread's active task unless it is the phase or root task.
 *
 * @param task The handle of the suspended task to resume, or NULL.
 * @param mode The synchronisation mode matching the corresponding
 * `otterSuspendActiveTask()` call.
 * @param file The file where the task resumed.
 * @param func The function where the task resumed.
 * @param line The line where the task resumed.
 *
 * @returns The handle of the resumed task, or NULL if the phase/root task was
 * resumed.
 */
otter_task_context *otterResumeSuspendedTask(otter_task_context *task, otter_task_sync_t mode, const char *file,
                                             const char *func, int line);

/******
 * Managing Phases
 ******/

/**
 * @brief Start a new algorithmic phase.
 *
 * By default, all trace events fall into the same implicit global phase.
 * However, some codes run through particular phases and will want to study
 * these phases independently. With the present routine you mark the start of
 * such a phase. Each phase has to be given a unique name.
 *
 *
 * ## Usage
 *
 * - Must be matched by a corresponding `otterPhaseEnd()` or
 * `otterPhaseSwitch()`.
 *
 *
 * ## Semantics
 *
 * Creates a meta-region to nest all other regions encountered within it.
 *
 *
 * @param name A unique identifier for this phase.
 * @param file: The file where the phase started.
 * @param func: The function where the phase started.
 * @param line: The line where the phase started.
 *
 * @see `otterPhaseEnd()`
 * @see `otterPhaseSwitch()`
 *
 */
void otterPhaseBegin(const char *name, const char *file, const char *func, int line);

/**
 * @brief End the present algorithmic phase.
 *
 * Indicates the end of the present algorithmic phase and return to the
 * default global phase.
 *
 * @param file: The file where the phase ended.
 * @param func: The function where the phase ended.
 * @param line: The line where the phase ended.
 *
 * @see `otterPhaseBegin()`
 * @see `otterPhaseSwitch()`
 *
 */
void otterPhaseEnd(const char *file, const char *func, int line);

/**
 * @brief End the present algorithmic phase and immediately switch to another.
 *
 * Indicates the end of the present algorithmic phase and the immediate start
 * of another.
 *
 * Equivalent to:
 *
 *     otterPhaseEnd();
 *     otterPhaseBegin(...);
 *
 * @param name The name of the next phase to begin.
 * @param file: The file where the phase switch happened.
 * @param func: The function where the phase switch happened.
 * @param line: The line where the phase switch happened.
 *
 * @see `otterPhaseBegin()`
 * @see `otterPhaseEnd()`
 *
 */
void otterPhaseSwitch(const char *name, const char *file, const char *func, int line);

/******
 * Managing The Active Task
 ******/

/**
 * @brief Get the active task for the encountering thread.
 *
 * @return otter_task_context*
 */
otter_task_context *otterGetActiveTask(void);

/**
 * @brief Set the active task for the encountering thread.
 *
 * @return otter_task_context*
 */
void otterSetActiveTask(otter_task_context *task);

/**
 * @brief Return the number of static region definitions registered with Otter.
 *
 * @return size_t Number of registered region definitions.
 */
size_t otterRegionCount(void);

/**
 * @brief Invoke a callback for each registered region definition.
 *
 * @param cb Callback receiving each region definition, its index, and user_data.
 * @param user_data Opaque user pointer forwarded to cb.
 */
void otterForEachRegion(void (*cb)(const otter_region_def_t *, size_t, void *), void *user_data);

#ifdef __cplusplus
}
#endif

#endif // OTTER_TASK_GRAPH_H
