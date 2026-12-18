/**
 * @file otter-task-graph.c
 * @author Adam Tuft (adam.s.tuft@durham.ac.uk)
 * @brief Implementation of Otter task graph event source API for recording task
 * graph via annotations
 * @version 0.2.0
 * @date 2022-10-03
 *
 * @copyright Copyright (c) 2022, Adam Tuft. All rights reserved.
 *
 */

#define OTTER_USE_PHASES 1

#include "public/feature-macros.h"
#include <assert.h>
#include <inttypes.h>
#include <limits.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>

#include "public/config.h"
#include "public/threads.h"

#include "api/otter-task-graph/otter-task-graph.h"
#include "public/debug.h"
#include "public/otter-environment-variables.h"
#include "public/otter-trace/source-location.h"
#include "public/otter-trace/strings.h"
#include "public/otter-trace/trace-initialise.h"
#include "public/otter-trace/trace-location.h"
#include "public/otter-trace/trace-region.h"
#include "public/otter-trace/trace-task-graph.h"
#include "public/otter-version.h"
#include "public/types/queue.h"
#include "task-context.h"
#include "task-manager.h"

#define LABEL_BUFFER_MAX_CHARS 256

#define DECLARE_ELF_SECTION_IMPL(type, sec) \
    extern type *const __start_##sec[] __attribute__((weak, visibility("hidden"))); \
    extern type *const __stop_##sec[]  __attribute__((weak, visibility("hidden")))
#define DECLARE_ELF_SECTION(t, s) DECLARE_ELF_SECTION_IMPL(t, s)
#define SECTION_START_IMPL(sec) __start_##sec
#define SECTION_START(sec) SECTION_START_IMPL(sec)
#define SECTION_STOP_IMPL(sec) __stop_##sec
#define SECTION_STOP(sec) SECTION_STOP_IMPL(sec)
#define SECTION_COUNT_UNCHECKED_IMPL(sec) \
    (size_t)(((uintptr_t)__stop_##sec - (uintptr_t)__start_##sec) / sizeof(__start_##sec[0]))
#define SECTION_COUNT_UNCHECKED(sec) SECTION_COUNT_UNCHECKED_IMPL(sec)

DECLARE_ELF_SECTION(const otter_region_tag_t, OTTER_ELF_REGION_DEF_SEC);

typedef const otter_region_tag_t *const_region_tag_ptr_t ;

typedef struct otter_thread_context_t {
    trace_location_def_t *location;
    otter_task_context *active_task;
    bool is_master_thread;
} otter_thread_context_t;

struct thread_context_queue {
    otter_queue_t *instance;
    pthread_mutex_t lock;
};

static const struct {
    const const_region_tag_ptr_t *start;
    const const_region_tag_ptr_t *stop;
} g_elf_region_defs = {
    .start = SECTION_START(OTTER_ELF_REGION_DEF_SEC),
    .stop  = SECTION_STOP(OTTER_ELF_REGION_DEF_SEC),
};

struct otter_task_graph_state {
    trace_state_t *trace_state;
    otter_opt_t opt;
    otter_task_context *root_task;
    otter_task_context *phase_task;
    task_manager_t *task_manager;
    struct thread_context_queue thread_queue;
    _Atomic unique_id_t next_task_id;
};

static struct otter_task_graph_state g_otter_state = {
    .trace_state = NULL,
    .opt = {.hostname = NULL, .tracename = NULL, .tracepath = NULL, .archive_name = NULL, .append_hostname = false},
    .root_task = NULL,
    .phase_task = NULL,
    .task_manager = NULL,
    .thread_queue = {.instance = NULL, .lock = PTHREAD_MUTEX_INITIALIZER},
    .next_task_id = 0,
};

static unique_id_t allocate_task_id(void) {
    return atomic_fetch_add_explicit(&g_otter_state.next_task_id, 1, memory_order_relaxed);
}

// Monotonic session generation to invalidate cached thread-local contexts across consecutive sessions
static _Atomic uint64_t g_session_generation = 0;

// per-thread state
static thread_local otter_thread_context_t *thread_context = NULL;
static thread_local uint64_t thread_context_generation = 0;

static otter_thread_context_t *thread_context_create(trace_state_t *state, otter_thread_t type) {
    otter_thread_context_t *ctx = malloc(sizeof(*ctx));
    if (ctx == NULL) {
        LOG_ERROR("failed to allocate thread context");
        return NULL;
    }
    *ctx = (otter_thread_context_t){
        .location = trace_location_create(state, type),
        .active_task = NULL,
        .is_master_thread = false,
    };
    return ctx;
}

static void thread_context_destroy(otter_thread_context_t *ctx) {
    if (ctx == NULL) {
        return;
    }
    trace_destroy_location(ctx->location);
    free(ctx);
}

static inline otter_thread_context_t *get_thread_context(void) {
    uint64_t current_gen = atomic_load_explicit(&g_session_generation, memory_order_acquire);
    if (thread_context == NULL || thread_context_generation != current_gen) {
        thread_context = thread_context_create(g_otter_state.trace_state, otter_thread_worker);
        thread_context_generation = current_gen;
        LOG_DEBUG("allocate thread context for location %" PRIu64,
                  trace_location_get_id(thread_context->location));
        // add to shared queue for later clean-up

        pthread_mutex_lock(&g_otter_state.thread_queue.lock);
        if (g_otter_state.thread_queue.instance == NULL) {
            g_otter_state.thread_queue.instance = queue_create();
        }
        queue_push(g_otter_state.thread_queue.instance, (data_item_t){.ptr = thread_context});
        pthread_mutex_unlock(&g_otter_state.thread_queue.lock);
    }
    return thread_context;
}

static void format_task_label_va(char *label_buffer, size_t buffer_size, const char *format, va_list args) {
    int chars_required = vsnprintf(label_buffer, buffer_size, format, args);
    if (chars_required >= (int)buffer_size) {
        LOG_WARN("label truncated (%zu/%d chars written): %s", buffer_size, chars_required, label_buffer);
    }
}

static void otter_register_task_label_va_list(otter_task_context *task, bool add_to_task_manager, const char *format,
                                              va_list args) {
    char label_buffer[LABEL_BUFFER_MAX_CHARS] = {0};
    format_task_label_va(label_buffer, sizeof(label_buffer), format, args);
    if (add_to_task_manager) {
        LOG_DEBUG("register task with label: %s", label_buffer);
        task_manager_push(g_otter_state.task_manager, label_buffer, task);
    }
    otter_string_ref_t task_label_ref = get_string_ref(g_otter_state.trace_state, label_buffer);
    task_context_set_label(task, task_label_ref);
}

// Return validated static ELF region tag bounds and count; defaults to NULL/0 if invalid.
static size_t get_valid_elf_region_bounds(const const_region_tag_ptr_t **out_start,
                                          const const_region_tag_ptr_t **out_stop) {
    const const_region_tag_ptr_t *start = g_elf_region_defs.start;
    const const_region_tag_ptr_t *stop = g_elf_region_defs.stop;
    if (start == NULL || stop == NULL || (uintptr_t)start > (uintptr_t)stop) {
        if (start != NULL && stop != NULL && (uintptr_t)start > (uintptr_t)stop) {
            LOG_ERROR("Invalid ELF region section bounds: start > stop (start=%p, stop=%p)",
                      (const void *)start, (const void *)stop);
        }
        if (out_start != NULL) *out_start = NULL;
        if (out_stop != NULL) *out_stop = NULL;
        return 0u;
    }
    if (out_start != NULL) *out_start = start;
    if (out_stop != NULL) *out_stop = stop;
    return SECTION_COUNT_UNCHECKED(OTTER_ELF_REGION_DEF_SEC);
}

#if DEBUG_LEVEL >= 2
static void log_region_def(const otter_region_def_t *rgn, size_t index, void *data) {
    LOG_INFO("region id %" PRIu32 ": %s(%" PRIu32 ":%" PRIu32 ") in '%s'",
        rgn->id, rgn->file, rgn->start_line, rgn->end_line, rgn->func);
}
#endif

void otterTraceInitialise(const char *file, const char *func, int line) {
    // Initialise archive

    static char host[HOST_NAME_MAX + 1] = {0};
    gethostname(host, HOST_NAME_MAX);

    g_otter_state.opt.hostname = host;
    g_otter_state.opt.tracename = getenv(ENV_VAR_TRACE_OUTPUT);
    g_otter_state.opt.tracepath = getenv(ENV_VAR_TRACE_PATH);
    g_otter_state.opt.append_hostname = getenv(ENV_VAR_APPEND_HOST) == NULL ? false : true;
    g_otter_state.opt.event_model = otter_event_model_task_graph;

    /* Apply defaults if variables not provided */
    if (g_otter_state.opt.tracename == NULL)
        g_otter_state.opt.tracename = DEFAULT_OTF2_TRACE_OUTPUT;
    if (g_otter_state.opt.tracepath == NULL)
        g_otter_state.opt.tracepath = DEFAULT_OTF2_TRACE_PATH;

    LOG("Otter environment variables:");
    LOG("%-30s %s", "host", g_otter_state.opt.hostname);
    LOG("%-30s %s", ENV_VAR_TRACE_PATH, g_otter_state.opt.tracepath);
    LOG("%-30s %s", ENV_VAR_TRACE_OUTPUT, g_otter_state.opt.tracename);
    LOG("%-30s %s", ENV_VAR_APPEND_HOST, g_otter_state.opt.append_hostname ? "Yes" : "No");

    atomic_fetch_add_explicit(&g_session_generation, 1, memory_order_release);
    g_otter_state.trace_state = trace_initialise(&g_otter_state.opt);
    g_otter_state.task_manager = task_manager_create();

    // Initialise the region definitions stored in our custom ELF section
    const const_region_tag_ptr_t *region_start = NULL;
    const const_region_tag_ptr_t *region_stop = NULL;
    size_t region_count = get_valid_elf_region_bounds(&region_start, &region_stop);
    LOG_DEBUG("Static region definitions in ELF section: %s", OTTER_IMPL_STR(OTTER_ELF_REGION_DEF_SEC));
    LOG_DEBUG("ELF section extent: start = %p", (const void *)region_start);
    LOG_DEBUG("                     stop = %p", (const void *)region_stop);
    LOG_DEBUG("                    count = %zu", region_count);
    LOG("Otter found %zu static ELF region definitions", region_count);
    for (const const_region_tag_ptr_t *it = region_start; it < region_stop; ++it) {
        const otter_region_tag_t *tag = *it;
        otter_region_def_t *rgn = tag->rgn;
        rgn->end_line = tag->end_line;
        rgn->id = trace_get_unique_region_ref(g_otter_state.trace_state);
        LOG_DEBUG("initialised region definition %" PRIu32, rgn->id);
    }

#if DEBUG_LEVEL >= 2
    LOG_INFO("Otter found static region definitions:");
    otterForEachRegion(log_region_def, NULL);
#endif

    // Write the definition of a dummy location
    // trace_write_location_definition(...)? or simply via
    // OTF2_GlobalDefWriter_WriteLocation(...)

    // Define the implicit root task
    // TODO: want to be able to set additional task attributes here e.g. task type
    otter_task_context *task =
        otterTaskInitialise(NULL, 0, otter_no_add_to_pool /* root task not available through a pool */,
                            false, /* want to record task-create explicitly for the root task so that
                                      it can be registered during post-processing */
                            file, func, line, "OTTER ROOT TASK (%s:%d)", func, line);

    // record task-create for root task so that it can still be registered during
    // post-processing. Must record the parent task ID as OTF2_UNDEFINED_UINT64
    otterTaskCreate(task, NULL, file, func, line);
    otterTaskStart(task, file, func, line);

    // Only store the root task once we're done here so we don't accdentally write
    // an event where it is its own parent
    g_otter_state.root_task = task;

    // The thread which initialised Otter is considered the main thread
    otter_thread_context_t *main_ctx = get_thread_context();
    main_ctx->is_master_thread = true;

    LOG_INFO_SRC(file, line, "main thread (%" PRIu64 ") started root task: %" PRIxPTR,
                 trace_location_get_id(main_ctx->location), (uintptr_t)g_otter_state.root_task);
    // don't actually track the root task as the active task
    otterSetActiveTask(NULL);

    return;
}

size_t otterRegionCount(void) {
    return get_valid_elf_region_bounds(NULL, NULL);
}

void otterForEachRegion(void (*cb)(const otter_region_def_t *, size_t, void *), void *user_data) {
    if (cb == NULL) return;
    const const_region_tag_ptr_t *start = NULL;
    const const_region_tag_ptr_t *stop = NULL;
    if (get_valid_elf_region_bounds(&start, &stop) == 0u) {
        return;
    }
    size_t index = 0;
    for (const const_region_tag_ptr_t *it = start; it < stop; ++it) {
        cb((*it)->rgn, index++, user_data);
    }
}

static void populate_trace_region_def(const otter_region_def_t *rgn, size_t index, void *data) {
    trace_region_def_t *defs = data;
    if (defs == NULL) return;
    otter_string_ref_t name_ref = get_string_ref(g_otter_state.trace_state, rgn->func);
    otter_string_ref_t desc_ref = get_string_ref(g_otter_state.trace_state, "application code");
    otter_string_ref_t file_ref = get_string_ref(g_otter_state.trace_state, rgn->file);
    defs[index] = (trace_region_def_t) {
        .ref = rgn->id,
        .name = name_ref,
        .canonical_name = name_ref,
        .description = desc_ref,
        .source_file = file_ref,
        .start_line = rgn->start_line,
        .end_line = rgn->end_line,
    };
}

void otterTraceFinalise(const char *file, const char *func, int line) {
    // Finalise arhchive
    LOG_DEBUG("=== finalising archive ===");

    char trace_folder[PATH_MAX] = {0};
    realpath(g_otter_state.opt.tracepath, &trace_folder[0]);
    fprintf(stderr, "%s%s/%s\n", "OTTER_TRACE_FOLDER:", trace_folder, g_otter_state.opt.archive_name);

    if (g_otter_state.phase_task != NULL) {
        otterPhaseEnd(file, func, line);
    }

    // TODO: add implicit synchronisation for root_task here.

    otterTaskEnd(g_otter_state.root_task, NULL, file, func, line);

    task_manager_destroy(g_otter_state.task_manager);

    // destroy any accumulated thread contexts
    void *t_ctx = NULL;
    while (queue_pop(g_otter_state.thread_queue.instance, (data_item_t *)&t_ctx)) {
        LOG_DEBUG("destroy thread context %p", t_ctx);
        thread_context_destroy(t_ctx);
    }
    queue_destroy(g_otter_state.thread_queue.instance, false, NULL);
    thread_context = NULL;
    thread_context_generation = 0;

    const const_region_tag_ptr_t *region_start = NULL;
    const const_region_tag_ptr_t *region_stop = NULL;
    size_t num_regions = get_valid_elf_region_bounds(&region_start, &region_stop);
    trace_region_def_t *region_defs = (num_regions>0) ? calloc(num_regions, sizeof(trace_region_def_t)) : NULL;
    assert(num_regions == 0 || region_defs != NULL);

    // Must register all strings separately as the string definitions need to be written to the trace
    // before the region definitions which refer to them.
    otterForEachRegion(populate_trace_region_def, region_defs);

    // Clear identifiers stored in static value
    for (size_t i = 0; i < num_regions; ++i) {
        region_start[i]->rgn->id = OTTER_REGION_ID_UNDEFINED;
    }

    trace_finalise(g_otter_state.trace_state, region_defs, num_regions);
    free(region_defs);

    pthread_mutex_destroy(&g_otter_state.thread_queue.lock);
    g_otter_state.trace_state = NULL;
    memset(&g_otter_state.opt, 0, sizeof(g_otter_state.opt));
    g_otter_state.root_task = NULL;
    g_otter_state.phase_task = NULL;
    g_otter_state.task_manager = NULL;
    g_otter_state.thread_queue.instance = NULL;
    atomic_init(&g_otter_state.next_task_id, 0);
    pthread_mutex_init(&g_otter_state.thread_queue.lock, NULL);
    return;
}

otter_task_context *otterTaskInitialise(otter_task_context *parent, int flavour, otter_add_to_pool_t add_to_pool,
                                        bool record_task_create_event, const char *file, const char *func, int line,
                                        const char *format, ...) {
    (void)flavour;
    LOG_DEBUG("%s:%d in %s", file, line, func);

    // ignore whatever was passed in, unless it was explicitly NULL
    if (parent != NULL) {
        parent = get_thread_context()->active_task; // can be NULL if the thread not currently executing a task
    }

    // If no parent given, set the current phase (or root) task as the parent.
    // Only the implicit root task may have a NULL parent.
    if (parent == NULL) {
        if (g_otter_state.phase_task != NULL) {
            parent = g_otter_state.phase_task;
        } else if (g_otter_state.root_task != NULL) {
            parent = g_otter_state.root_task;
        } else {
            parent = NULL;
        }
    }

    char label_buffer[LABEL_BUFFER_MAX_CHARS] = {0};
    va_list args;
    va_start(args, format);
    format_task_label_va(label_buffer, sizeof(label_buffer), format, args);
    va_end(args);

    otter_string_ref_t task_label_ref = get_string_ref(g_otter_state.trace_state, label_buffer);
    otter_task_context *task = task_context_create(allocate_task_id(), task_label_ref);

    LOG_INFO_SRC(file, line, "task-create: parent=%" PRIxPTR " child=%" PRIxPTR, (uintptr_t)parent, (uintptr_t)task);

    if (add_to_pool == otter_add_to_pool) {
        LOG_DEBUG("register task with label: %s", label_buffer);
        task_manager_push(g_otter_state.task_manager, label_buffer, task);
    }

    if (record_task_create_event) {
        otterTaskCreate(task, parent, file, func, line);
    }

    return task;
}

void otterTaskCreate(otter_task_context *task, otter_task_context *parent, const char *file, const char *func,
                     int line) {
    if (task == NULL) {
        LOG_ERROR("ERROR: tried to create null task at %s:%d in %s)", file, line, func);
        return;
    }

    // If no parent given, set the current phase (or root) task as the parent.
    // Only the implicit root task may have a NULL parent.
    if (parent == NULL) {
        if (g_otter_state.phase_task != NULL) {
            parent = g_otter_state.phase_task;
        } else if (g_otter_state.root_task != NULL) {
            parent = g_otter_state.root_task;
        } else {
            parent = NULL;
        }
    }

    otter_src_ref_t create_ref =
        get_source_location_ref(g_otter_state.trace_state, (otter_src_location_t){.file = file, .func = func, .line = line});

    unique_id_t parent_id = task_context_get_id(parent);
    unique_id_t child_id = task_context_get_id(task);
    otter_string_ref_t label_ref = task_context_get_label(task);

    LOG_DEBUG("[%lu] create task (child of %lu)", child_id, parent_id);

    trace_graph_event_task_create(get_thread_context()->location, parent_id, child_id, label_ref, create_ref);
    return;
}

otter_task_context *otterTaskStart(otter_task_context *task, const char *file, const char *func, int line) {
    if (task == NULL) {
        LOG_ERROR("IGNORED (tried to start null task at %s:%d in %s)", file, line, func);
        return NULL;
    }

    /**
     * @brief On task-start (OTTER_TASK_START(task)) we either:
     *  - started a new task from no task
     *  - were told to suspend a current task and start a new one
     *
     * So:
     *  - `task` will become the active task for this thread.
     *  - if we were previously executing a differen task which was suspended, it is up to the annotations at
     *      that task-suspend point to store the handle of the suspended task.
     *  - if the active task is not NULL, we assume we start a task which is included in the body of
     *      its parent i.e. we have annotated some region that could be (but isn't actually) a task.
     *      In this case, consider the active task as being suspended awaiting children, store the
     *      supplied task as the active task, and return the suspended task.
     */

    otter_task_context *encountering_task = get_thread_context()->active_task;
    if (encountering_task) {
        LOG_INFO_SRC(file, line, "task-suspend (included child): task=%" PRIxPTR, (uintptr_t)encountering_task);
        otterSuspendActiveTask(otter_sync_yield, file, func, line);
    }
    assert(get_thread_context()->active_task == NULL);
    if (task != g_otter_state.phase_task) {
        otterSetActiveTask(task);
    }

    unique_id_t task_id = task_context_get_id(task);
    LOG_DEBUG("[%lu] begin task", task_id);
    otter_src_ref_t start_ref =
        get_source_location_ref(g_otter_state.trace_state, (otter_src_location_t){.file = file, .func = func, .line = line});
    trace_graph_event_task_begin(get_thread_context()->location, task_id, start_ref);

    LOG_INFO_SRC(file, line, "task-start: task=%" PRIxPTR, (uintptr_t)task);

    return encountering_task;
}

void otterTaskEnd(otter_task_context *completed, otter_task_context *resumed, const char *file, const char *func,
                  int line) {

    /**
     * @brief `completed` is the task completed in this call. `resumed` is the task to be resumed
     * after this call (should usually be the handle returned by otterTaskStart) and stored as the
     * thread's active task.
     *
     */

    if (completed == g_otter_state.root_task) {
        assert(get_thread_context()->is_master_thread);
        assert(get_thread_context()->active_task == NULL);
    } else if (completed == g_otter_state.phase_task) {
        assert(get_thread_context()->is_master_thread);
        assert(get_thread_context()->active_task == NULL);
    } else {
        assert(completed != NULL);
        assert(get_thread_context()->active_task == completed);
    }

    unique_id_t completed_id = task_context_get_id(completed);
    LOG_DEBUG("[%lu] end task", completed_id);
    LOG_INFO_SRC(file, line, "task-end: task=%" PRIxPTR, (uintptr_t)completed);

    otter_src_ref_t end_ref = get_source_location_ref(g_otter_state.trace_state, (otter_src_location_t){.file = file, .func = func, .line = line});
    trace_graph_event_task_end(get_thread_context()->location, completed_id, end_ref);
    task_context_destroy(completed);

    otterSetActiveTask(NULL);
    if (resumed) {
        LOG_INFO_SRC(file, line, "task-resume (included child): task=%" PRIxPTR, (uintptr_t)resumed);
        otterResumeSuspendedTask(resumed, otter_sync_yield, file, func, line);
    }
    otterSetActiveTask(resumed);
}

void otterTaskPushLabel(otter_task_context *task, const char *format, ...) {
    va_list args;
    va_start(args, format);
    otter_register_task_label_va_list(task, true, format, args);
    va_end(args);
    return;
}

otter_task_context *otterTaskPopLabel(const char *format, ...) {
    char label_buffer[LABEL_BUFFER_MAX_CHARS] = {0};
    va_list args;
    va_start(args, format);
    format_task_label_va(label_buffer, sizeof(label_buffer), format, args);
    va_end(args);
    LOG_DEBUG("pop task with label: %s", label_buffer);
    return task_manager_pop(g_otter_state.task_manager, label_buffer);
}

otter_task_context *otterTaskBorrowLabel(const char *format, ...) {
    char label_buffer[LABEL_BUFFER_MAX_CHARS] = {0};
    va_list args;
    va_start(args, format);
    format_task_label_va(label_buffer, sizeof(label_buffer), format, args);
    va_end(args);
    LOG_DEBUG("borrow task with label: %s", label_buffer);
    return task_manager_borrow(g_otter_state.task_manager, label_buffer);
}

size_t otterTaskGetPoolSize(const char *format) {
    return task_manager_pool_size(g_otter_state.task_manager, format);
}

static trace_task_sync_t to_trace_sync_mode(otter_task_sync_t mode) {
    switch (mode) {
    case otter_sync_children:
        return trace_sync_children;
    case otter_sync_descendants:
        return trace_sync_descendants;
    case otter_sync_yield:
        return trace_sync_yield;
    }
    assert(false && "invalid otter_task_sync_t value");
    return trace_sync_children;
}

static void i_otterSynchroniseTasksRecordEvent(otter_task_context *task, otter_task_sync_t mode,
                                               trace_endpoint_t endpoint, const char *file, const char *func,
                                               int line) {
    assert(task != NULL);
    otter_src_location_t src = {.file = file, .func = func, .line = line};
    otter_src_ref_t src_ref = get_source_location_ref(g_otter_state.trace_state, src);
    trace_graph_synchronise_tasks(get_thread_context()->location, task_context_get_id(task), to_trace_sync_mode(mode), endpoint,
                                  src_ref);
}

otter_task_context *otterSuspendActiveTask(otter_task_sync_t mode, const char *file, const char *func, int line) {

    // get the thread's active task (might be NULL)
    otter_task_context *suspended = get_thread_context()->active_task;

    //! the phase/root tasks should never be the active task of a thread
    if (g_otter_state.phase_task != NULL) {
        assert(suspended != g_otter_state.phase_task);
    }
    assert(suspended != g_otter_state.root_task);

    // set active task to NULL (i.e. switch to implicit task)
    otterSetActiveTask(NULL);

    // fall back to phase_task then root_task
    if (suspended != NULL) {
        i_otterSynchroniseTasksRecordEvent(suspended, mode, trace_endpoint_enter, file, func, line);
    } else {
        i_otterSynchroniseTasksRecordEvent(
            (g_otter_state.phase_task ? g_otter_state.phase_task : g_otter_state.root_task), mode, trace_endpoint_enter,
            file, func, line);
    }
    return suspended;
}

otter_task_context *otterResumeSuspendedTask(otter_task_context *task, otter_task_sync_t mode, const char *file,
                                             const char *func, int line) {
    // thread's active task must be NULL when switching back to a task
    assert(get_thread_context()->active_task == NULL);
    // fall back to phase or root task
    otter_task_context *resumed = task ? task : (g_otter_state.phase_task ? g_otter_state.phase_task : g_otter_state.root_task);
    i_otterSynchroniseTasksRecordEvent(resumed, mode, trace_endpoint_leave, file, func, line);
    // resume the given task, unless it is the phase task or the root task
    if ((resumed == g_otter_state.phase_task) || (resumed == g_otter_state.root_task)) {
        resumed = NULL;
    } else {
        otterSetActiveTask(resumed);
    }
    return resumed;
}

void otterTraceStart(void) { LOG_DEBUG("not currently implemented - ignored"); }

void otterTraceStop(void) { LOG_DEBUG("not currently implemented - ignored"); }

void otterPhaseBegin(const char *name, const char *file, const char *func, int line) {
#if OTTER_USE_PHASES
    assert(name != NULL);
    assert(g_otter_state.phase_task == NULL);
    assert(g_otter_state.root_task != NULL);
    assert(get_thread_context()->is_master_thread);
    assert(get_thread_context()->active_task == NULL);

    g_otter_state.phase_task = otterTaskInitialise(g_otter_state.root_task, 0, otter_no_add_to_pool, true, file, func, line,
                                     "OTTER PHASE: \"%s\" (%s:%d)", name, func, line);
    unique_id_t phase_id = task_context_get_id(g_otter_state.phase_task);
    LOG_DEBUG("<phase-begin %lu> OTTER PHASE: \"%s\" (%s:%d in %s)", phase_id, name, file, line, func);
    otterTaskStart(g_otter_state.phase_task, file, func, line);

    // don't actually track the phase as the active task
    otterSetActiveTask(NULL);
    assert(get_thread_context()->active_task == NULL);

#else
    LOG_WARN("phases are disabled - ignoring (name=%s)", name);
#endif
    return;
}

void otterPhaseEnd(const char *file, const char *func, int line) {
#if OTTER_USE_PHASES
    assert(g_otter_state.phase_task != NULL);
    assert(get_thread_context()->is_master_thread);
    assert(get_thread_context()->active_task == NULL);

    unique_id_t phase_id = task_context_get_id(g_otter_state.phase_task);
    LOG_DEBUG("<phase-end %lu> (%s:%d in %s)", phase_id, file, line, func);
    otterTaskEnd(g_otter_state.phase_task, NULL, file, func, line);
    g_otter_state.phase_task = NULL;

    // All phases are implicitly synchronised to indicate that they must happen sequentially
    // so record a synchronisation point in the root task
    otterSuspendActiveTask(otter_sync_children, file, func, line);
    otterResumeSuspendedTask(NULL, otter_sync_children, file, func, line);

    assert(get_thread_context()->active_task == NULL);

#else
    LOG_WARN("phases are disabled - ignoring.");
#endif
    return;
}

void otterPhaseSwitch(const char *name, const char *file, const char *func, int line) {
#if OTTER_USE_PHASES
    if (g_otter_state.phase_task != NULL) {
        otterPhaseEnd(file, func, line);
    }
    otterPhaseBegin(name, file, func, line);
#else
    LOG_WARN("phases are disabled - ignoring (name=%s)", name);
#endif
    return;
}

otter_task_context *otterGetActiveTask(void) { return get_thread_context()->active_task; }

void otterSetActiveTask(otter_task_context *task) {
    otter_thread_context_t *ctx = get_thread_context();
    LOG_INFO("set active task: tid=%d, task=%p", trace_location_get_tid(ctx->location), (void *)task);
    if (task != NULL) {
        assert(task != g_otter_state.phase_task);
        assert(task != g_otter_state.root_task);
    }
    ctx->active_task = task;
}

/*
Fortran wrappers for variadic functions

These functions are not declared in any C header, but are only declared in the
Fortran code which requires them, since Fortran doesn't support variadic
functions.
*/

otter_task_context *otterTaskInitialise_f(otter_task_context *parent, int flavour, otter_add_to_pool_t add_to_pool,
                                          bool record_task_create_event, const char *file, const char *func, int line,
                                          const char *format) {
    return otterTaskInitialise(parent, flavour, add_to_pool, record_task_create_event, file, func, line, format);
}

void otterTaskPushLabel_f(otter_task_context *task, const char *format) { otterTaskPushLabel(task, format); }

otter_task_context *otterTaskPopLabel_f(const char *format) { return otterTaskPopLabel(format); }

otter_task_context *otterTaskBorrowLabel_f(const char *format) { return otterTaskBorrowLabel(format); }
