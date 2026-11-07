#if !defined(EVENT_REQUIRES_ATTR)
#define EVENT_REQUIRES_ATTR(...) // noop
#endif

// All events require these attributes
EVENT_REQUIRES_ATTR(encountering_task_id, OTF2_TYPE_UINT64)
EVENT_REQUIRES_ATTR(source_file, OTF2_TYPE_STRING)
EVENT_REQUIRES_ATTR(source_func, OTF2_TYPE_STRING)
EVENT_REQUIRES_ATTR(source_line, OTF2_TYPE_INT32)
EVENT_REQUIRES_ATTR(cpu, OTF2_TYPE_INT32)
EVENT_REQUIRES_ATTR(tid, OTF2_TYPE_INT32)
EVENT_REQUIRES_ATTR(endpoint, OTF2_TYPE_STRING)
EVENT_REQUIRES_ATTR(event_type, OTF2_TYPE_STRING)

// The following events also requite these attributes:

#if defined(EVENT_TYPE_task_create)
    EVENT_REQUIRES_ATTR(unique_id, OTF2_TYPE_UINT64)
    EVENT_REQUIRES_ATTR(task_label, OTF2_TYPE_STRING)
#endif

#if defined(EVENT_TYPE_synchronise_tasks)
    EVENT_REQUIRES_ATTR(region_type, OTF2_TYPE_STRING)
    EVENT_REQUIRES_ATTR(sync_descendant_tasks, OTF2_TYPE_UINT8)
    EVENT_REQUIRES_ATTR(sync_mode, OTF2_TYPE_INT32)
#endif

