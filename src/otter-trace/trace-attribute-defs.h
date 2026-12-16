/*
    This file stores definitions for attribute names and labels that are
    included into trace.c using macros that are defined as-needed. This makes
    it easy to add/change attributes without needing to repeat & update code
    in multiple places. It works in this way:

    trace.c:
        >>>>>>
        typedef enum {
        #define INCLUDE_ATTRIBUTE(Type, Name, Desc)\   <- define macro here
            attr_##Name,
        #define INCLUDE_LABEL(...)                     <- define macro here
        #include "otf2-attribute-defs.h"               <- macro invoked here
        #undef INCLUDE_ATTRIBUTE
        #undef INCLUDE_LABEL                           <- macros undefined
            n_attr_defined
        } attr_name_enum_t;
        <<<<<<

        This gives an enum type defined dynamically at compile-time by the
        contents of this header

 */

#if !defined(INCLUDE_LABEL)
#define INCLUDE_LABEL(...) // noop
#endif

#if !defined(INCLUDE_ATTRIBUTE)
#define INCLUDE_ATTRIBUTE(...) // noop
#endif

INCLUDE_LABEL(label, string_not_defined)

/* Unique ID attributes */
INCLUDE_ATTRIBUTE(OTF2_TYPE_UINT64, unique_id,
                  "unique ID of a task, parallel region or thread")
INCLUDE_ATTRIBUTE(OTF2_TYPE_UINT64, encountering_task_id,
                  "unique ID of the task that encountered this region")

/* Attributes relating to sync regions (taskwait) */
INCLUDE_ATTRIBUTE(OTF2_TYPE_UINT8, sync_descendant_tasks,
                  "whether this region synchronises descendant tasks")
INCLUDE_ATTRIBUTE(OTF2_TYPE_INT32, sync_mode,
                  "the mode of the task synchronisation which applies")

/* Attributes defined for all events */
INCLUDE_ATTRIBUTE(OTF2_TYPE_STRING, event_type,
                  "type of event as defined by Otter")
INCLUDE_LABEL(event_type, sync_begin)
INCLUDE_LABEL(event_type, sync_end)
INCLUDE_LABEL(event_type, task_create)
INCLUDE_LABEL(event_type, task_enter)
INCLUDE_LABEL(event_type, task_leave)

/* Result of call to sched_getcpu() */
INCLUDE_ATTRIBUTE(OTF2_TYPE_INT32, cpu,
                  "cpu on which the encountering thread is running")

/* Result of call to gettid() */
INCLUDE_ATTRIBUTE(OTF2_TYPE_INT32, tid, "the thread which encountered the event")

/* Region begin or end event? */
INCLUDE_ATTRIBUTE(OTF2_TYPE_STRING, endpoint,
                  "is this a region-enter or region-leave event")
INCLUDE_LABEL(endpoint, enter)
INCLUDE_LABEL(endpoint, leave)
INCLUDE_LABEL(endpoint, discrete)

/* region type */
INCLUDE_ATTRIBUTE(OTF2_TYPE_STRING, region_type, "region type")
INCLUDE_LABEL(region_type, taskwait)

/* event source locations */
INCLUDE_ATTRIBUTE(OTF2_TYPE_INT32, source_line,
                  "the line where this event happened")
INCLUDE_ATTRIBUTE(OTF2_TYPE_STRING, source_file,
                  "the file in which this event happened")
INCLUDE_ATTRIBUTE(OTF2_TYPE_STRING, source_func,
                  "the function in which this event happened")

/* task initialisation locations */
INCLUDE_ATTRIBUTE(OTF2_TYPE_INT32, task_init_line,
                  "the line where the task was initialised")
INCLUDE_ATTRIBUTE(OTF2_TYPE_STRING, task_init_file,
                  "the file in which the task was initialised")
INCLUDE_ATTRIBUTE(OTF2_TYPE_STRING, task_init_func,
                  "the function in which the task was initialised")

/* task label */
INCLUDE_ATTRIBUTE(OTF2_TYPE_STRING, task_label,
                  "the user-supplied label for a task")

/* generic return address */
INCLUDE_ATTRIBUTE(OTF2_TYPE_UINT64, caller_return_address,
                  "return address of the stack frame which triggered an event")

/* task flavour */
INCLUDE_ATTRIBUTE(OTF2_TYPE_INT32, task_flavour, "the flavour of a task")

#undef INCLUDE_LABEL
#undef INCLUDE_ATTRIBUTE
