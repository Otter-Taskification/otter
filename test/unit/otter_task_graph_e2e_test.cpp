#include <gtest/gtest.h>

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <sys/syscall.h>
#include <thread>
#include <unistd.h>
#include <vector>

#include <otf2/otf2.h>

#define OTTER_USE_PRIVATE_HEADER
#include "api/otter-task-graph/otter-task-graph.h"
#undef OTTER_USE_PRIVATE_HEADER

extern "C" {
#include "public/otter-environment-variables.h"
#include "public/otter-trace/trace-types.h"
#include "src/otter-trace/trace-attributes.h"
}

namespace {

enum class RecordedEventKind {
    TaskCreate,
    TaskSwitch,
    SyncEnter,
    SyncLeave,
};

struct RecordedEvent {
    RecordedEventKind kind;
    OTF2_LocationRef location = 0;
    OTF2_TimeStamp time = 0;
    uint64_t encountering_task_id = 0;
    uint64_t unique_id = 0;
    bool has_unique_id = false;
    std::string task_label;
    std::string event_type;
    std::string endpoint;
    std::string region_type;
    int32_t sync_mode = -1;
    uint8_t sync_descendant_tasks = 0;
    bool has_sync_mode = false;
    int32_t tid = -1;
    int32_t cpu = -1;
    std::string source_file;
    std::string source_func;
    int32_t source_line = 0;
};

struct TraceArchiveSnapshot {
    std::vector<OTF2_LocationRef> locations;
    std::map<OTF2_StringRef, std::string> strings;
    std::vector<RecordedEvent> events;
};

OTF2_CallbackCode on_global_def_location(void *userData,
                                         OTF2_LocationRef self,
                                         OTF2_StringRef /*name*/,
                                         OTF2_LocationType /*locationType*/,
                                         uint64_t /*numberOfEvents*/,
                                         OTF2_LocationGroupRef /*locationGroup*/) {
    auto *snap = static_cast<TraceArchiveSnapshot *>(userData);
    snap->locations.push_back(self);
    return OTF2_CALLBACK_SUCCESS;
}

OTF2_CallbackCode on_global_def_string(void *userData,
                                       OTF2_StringRef self,
                                       const char *str) {
    auto *snap = static_cast<TraceArchiveSnapshot *>(userData);
    snap->strings[self] = str;
    return OTF2_CALLBACK_SUCCESS;
}

void populate_common_attrs(const TraceArchiveSnapshot &snap,
                           OTF2_AttributeList *attrs,
                           RecordedEvent &ev) {
    if (attrs == nullptr) {
        return;
    }

    OTF2_Type type = OTF2_TYPE_NONE;
    OTF2_AttributeValue val{};

    if (OTF2_AttributeList_GetAttributeByID(attrs, attr_encountering_task_id, &type, &val) == OTF2_SUCCESS) {
        EXPECT_EQ(type, OTF2_TYPE_UINT64);
        ev.encountering_task_id = val.uint64;
    }
    if (OTF2_AttributeList_GetAttributeByID(attrs, attr_unique_id, &type, &val) == OTF2_SUCCESS) {
        EXPECT_EQ(type, OTF2_TYPE_UINT64);
        ev.unique_id = val.uint64;
        ev.has_unique_id = true;
    }
    if (OTF2_AttributeList_GetAttributeByID(attrs, attr_task_label, &type, &val) == OTF2_SUCCESS) {
        EXPECT_EQ(type, OTF2_TYPE_STRING);
        auto it = snap.strings.find(val.stringRef);
        if (it != snap.strings.end()) {
            ev.task_label = it->second;
        }
    }
    if (OTF2_AttributeList_GetAttributeByID(attrs, attr_event_type, &type, &val) == OTF2_SUCCESS) {
        EXPECT_EQ(type, OTF2_TYPE_STRING);
        auto it = snap.strings.find(val.stringRef);
        if (it != snap.strings.end()) {
            ev.event_type = it->second;
        }
    }
    if (OTF2_AttributeList_GetAttributeByID(attrs, attr_endpoint, &type, &val) == OTF2_SUCCESS) {
        EXPECT_EQ(type, OTF2_TYPE_STRING);
        auto it = snap.strings.find(val.stringRef);
        if (it != snap.strings.end()) {
            ev.endpoint = it->second;
        }
    }
    if (OTF2_AttributeList_GetAttributeByID(attrs, attr_region_type, &type, &val) == OTF2_SUCCESS) {
        EXPECT_EQ(type, OTF2_TYPE_STRING);
        auto it = snap.strings.find(val.stringRef);
        if (it != snap.strings.end()) {
            ev.region_type = it->second;
        }
    }
    if (OTF2_AttributeList_GetAttributeByID(attrs, attr_sync_mode, &type, &val) == OTF2_SUCCESS) {
        EXPECT_EQ(type, OTF2_TYPE_INT32);
        ev.sync_mode = val.int32;
        ev.has_sync_mode = true;
    }
    if (OTF2_AttributeList_GetAttributeByID(attrs, attr_sync_descendant_tasks, &type, &val) == OTF2_SUCCESS) {
        EXPECT_EQ(type, OTF2_TYPE_UINT8);
        ev.sync_descendant_tasks = val.uint8;
    }
    if (OTF2_AttributeList_GetAttributeByID(attrs, attr_tid, &type, &val) == OTF2_SUCCESS) {
        EXPECT_EQ(type, OTF2_TYPE_INT32);
        ev.tid = val.int32;
    }
    if (OTF2_AttributeList_GetAttributeByID(attrs, attr_cpu, &type, &val) == OTF2_SUCCESS) {
        EXPECT_EQ(type, OTF2_TYPE_INT32);
        ev.cpu = val.int32;
    }
    if (OTF2_AttributeList_GetAttributeByID(attrs, attr_source_file, &type, &val) == OTF2_SUCCESS) {
        EXPECT_EQ(type, OTF2_TYPE_STRING);
        auto it = snap.strings.find(val.stringRef);
        if (it != snap.strings.end()) {
            ev.source_file = it->second;
        }
    }
    if (OTF2_AttributeList_GetAttributeByID(attrs, attr_source_func, &type, &val) == OTF2_SUCCESS) {
        EXPECT_EQ(type, OTF2_TYPE_STRING);
        auto it = snap.strings.find(val.stringRef);
        if (it != snap.strings.end()) {
            ev.source_func = it->second;
        }
    }
    if (OTF2_AttributeList_GetAttributeByID(attrs, attr_source_line, &type, &val) == OTF2_SUCCESS) {
        EXPECT_EQ(type, OTF2_TYPE_INT32);
        ev.source_line = val.int32;
    }
}

OTF2_CallbackCode on_task_create(OTF2_LocationRef locationID,
                                 OTF2_TimeStamp time,
                                 void *userData,
                                 OTF2_AttributeList *attributeList,
                                 OTF2_CommRef /*threadTeam*/,
                                 uint32_t /*creatingThread*/,
                                 uint32_t /*generationNumber*/) {
    auto *snap = static_cast<TraceArchiveSnapshot *>(userData);
    RecordedEvent ev;
    ev.kind = RecordedEventKind::TaskCreate;
    ev.location = locationID;
    ev.time = time;
    populate_common_attrs(*snap, attributeList, ev);
    snap->events.push_back(std::move(ev));
    return OTF2_CALLBACK_SUCCESS;
}

OTF2_CallbackCode on_task_switch(OTF2_LocationRef locationID,
                                 OTF2_TimeStamp time,
                                 void *userData,
                                 OTF2_AttributeList *attributeList,
                                 OTF2_CommRef /*threadTeam*/,
                                 uint32_t /*creatingThread*/,
                                 uint32_t /*generationNumber*/) {
    auto *snap = static_cast<TraceArchiveSnapshot *>(userData);
    RecordedEvent ev;
    ev.kind = RecordedEventKind::TaskSwitch;
    ev.location = locationID;
    ev.time = time;
    populate_common_attrs(*snap, attributeList, ev);
    snap->events.push_back(std::move(ev));
    return OTF2_CALLBACK_SUCCESS;
}

OTF2_CallbackCode on_enter(OTF2_LocationRef locationID,
                           OTF2_TimeStamp time,
                           void *userData,
                           OTF2_AttributeList *attributeList,
                           OTF2_RegionRef /*regionRef*/) {
    auto *snap = static_cast<TraceArchiveSnapshot *>(userData);
    RecordedEvent ev;
    ev.kind = RecordedEventKind::SyncEnter;
    ev.location = locationID;
    ev.time = time;
    populate_common_attrs(*snap, attributeList, ev);
    snap->events.push_back(std::move(ev));
    return OTF2_CALLBACK_SUCCESS;
}

OTF2_CallbackCode on_leave(OTF2_LocationRef locationID,
                           OTF2_TimeStamp time,
                           void *userData,
                           OTF2_AttributeList *attributeList,
                           OTF2_RegionRef /*regionRef*/) {
    auto *snap = static_cast<TraceArchiveSnapshot *>(userData);
    RecordedEvent ev;
    ev.kind = RecordedEventKind::SyncLeave;
    ev.location = locationID;
    ev.time = time;
    populate_common_attrs(*snap, attributeList, ev);
    snap->events.push_back(std::move(ev));
    return OTF2_CALLBACK_SUCCESS;
}

TraceArchiveSnapshot ReadTraceArchive(const std::string &anchor_path) {
    TraceArchiveSnapshot snap;
    OTF2_Reader *reader = OTF2_Reader_Open(anchor_path.c_str());
    EXPECT_NE(reader, nullptr) << "Failed to open anchor: " << anchor_path;
    if (reader == nullptr) {
        return snap;
    }

    OTF2_Reader_SetSerialCollectiveCallbacks(reader);

    OTF2_GlobalDefReader *gdr = OTF2_Reader_GetGlobalDefReader(reader);
    EXPECT_NE(gdr, nullptr);

    OTF2_GlobalDefReaderCallbacks *gdr_cbs = OTF2_GlobalDefReaderCallbacks_New();
    OTF2_GlobalDefReaderCallbacks_SetLocationCallback(gdr_cbs, &on_global_def_location);
    OTF2_GlobalDefReaderCallbacks_SetStringCallback(gdr_cbs, &on_global_def_string);
    OTF2_Reader_RegisterGlobalDefCallbacks(reader, gdr, gdr_cbs, &snap);
    OTF2_GlobalDefReaderCallbacks_Delete(gdr_cbs);

    uint64_t defs_read = 0;
    OTF2_Reader_ReadAllGlobalDefinitions(reader, gdr, &defs_read);

    for (auto loc_ref : snap.locations) {
        OTF2_Reader_SelectLocation(reader, loc_ref);
    }

    bool open_def_ok = (OTF2_Reader_OpenDefFiles(reader) == OTF2_SUCCESS);
    EXPECT_EQ(OTF2_Reader_OpenEvtFiles(reader), OTF2_SUCCESS);

    for (auto loc_ref : snap.locations) {
        if (open_def_ok) {
            OTF2_DefReader *dr = OTF2_Reader_GetDefReader(reader, loc_ref);
            if (dr != nullptr) {
                uint64_t local_defs = 0;
                OTF2_Reader_ReadAllLocalDefinitions(reader, dr, &local_defs);
                OTF2_Reader_CloseDefReader(reader, dr);
            }
        }
        (void)OTF2_Reader_GetEvtReader(reader, loc_ref);
    }

    if (open_def_ok) {
        OTF2_Reader_CloseDefFiles(reader);
    }

    OTF2_GlobalEvtReader *ger = OTF2_Reader_GetGlobalEvtReader(reader);
    EXPECT_NE(ger, nullptr);

    OTF2_GlobalEvtReaderCallbacks *evt_cbs = OTF2_GlobalEvtReaderCallbacks_New();
    OTF2_GlobalEvtReaderCallbacks_SetThreadTaskCreateCallback(evt_cbs, &on_task_create);
    OTF2_GlobalEvtReaderCallbacks_SetThreadTaskSwitchCallback(evt_cbs, &on_task_switch);
    OTF2_GlobalEvtReaderCallbacks_SetEnterCallback(evt_cbs, &on_enter);
    OTF2_GlobalEvtReaderCallbacks_SetLeaveCallback(evt_cbs, &on_leave);
    OTF2_Reader_RegisterGlobalEvtCallbacks(reader, ger, evt_cbs, &snap);
    OTF2_GlobalEvtReaderCallbacks_Delete(evt_cbs);

    uint64_t events_read = 0;
    OTF2_Reader_ReadAllGlobalEvents(reader, ger, &events_read);

    OTF2_Reader_CloseGlobalEvtReader(reader, ger);
    OTF2_Reader_CloseEvtFiles(reader);
    OTF2_Reader_Close(reader);

    return snap;
}

class TempTraceSession {
public:
    explicit TempTraceSession(const char *name) : trace_name_(name) {
        char tmpl[] = "/tmp/otter_e2e_XXXXXX";
        char *dir = mkdtemp(tmpl);
        EXPECT_NE(dir, nullptr);
        if (dir != nullptr) {
            temp_dir_ = dir;
        }
        setenv(ENV_VAR_TRACE_PATH, temp_dir_.c_str(), 1);
        setenv(ENV_VAR_TRACE_OUTPUT, trace_name_.c_str(), 1);
        unsetenv(ENV_VAR_APPEND_HOST);

        char archive_folder[256] = {0};
        snprintf(archive_folder, sizeof(archive_folder), "%s.%u", trace_name_.c_str(), getpid());
        anchor_path_ = temp_dir_ + "/" + archive_folder + "/" + archive_folder + ".otf2";
    }

    ~TempTraceSession() {
        if (!temp_dir_.empty()) {
            std::string cmd = "rm -rf " + temp_dir_;
            int ret = system(cmd.c_str());
            (void)ret;
        }
    }

    const std::string &anchor_path() const { return anchor_path_; }

private:
    std::string trace_name_;
    std::string temp_dir_;
    std::string anchor_path_;
};

int current_tid() { return static_cast<int>(syscall(SYS_gettid)); }

TEST(OtterTaskGraphE2ETest, SingleThreadedLifecycleAndSyncModes) {
    TempTraceSession session("e2e_single");
    int main_tid = current_tid();

    otterTraceInitialise(__FILE__, __func__, __LINE__);
    EXPECT_EQ(otterGetActiveTask(), nullptr);

    // Create child task in pool and retrieve via borrow/pop
    otter_task_context *child =
        otterTaskInitialise(nullptr, 0, otter_add_to_pool, true, __FILE__, __func__, __LINE__, "child_%d", 1);
    ASSERT_NE(child, nullptr);
    EXPECT_EQ(otterTaskGetPoolSize("child_1"), 1u);
    EXPECT_EQ(otterTaskBorrowLabel("child_1"), child);
    EXPECT_EQ(otterTaskPopLabel("child_1"), child);
    EXPECT_EQ(otterTaskGetPoolSize("child_1"), 0u);

    // Start child task
    otter_task_context *prev = otterTaskStart(child, __FILE__, __func__, __LINE__);
    EXPECT_EQ(prev, nullptr);
    EXPECT_EQ(otterGetActiveTask(), child);

    // Start an included nested task while child is active (triggers yield suspend/resume)
    otter_task_context *nested =
        otterTaskInitialise(child, 0, otter_no_add_to_pool, true, __FILE__, __func__, __LINE__, "nested_%d", 1);
    ASSERT_NE(nested, nullptr);
    otter_task_context *suspended_parent = otterTaskStart(nested, __FILE__, __func__, __LINE__);
    EXPECT_EQ(suspended_parent, child);
    EXPECT_EQ(otterGetActiveTask(), nested);

    otterTaskEnd(nested, suspended_parent, __FILE__, __func__, __LINE__);
    EXPECT_EQ(otterGetActiveTask(), child);

    // Suspend & resume with children and descendants sync modes
    otter_task_context *s1 = otterSuspendActiveTask(otter_sync_children, __FILE__, __func__, __LINE__);
    EXPECT_EQ(s1, child);
    EXPECT_EQ(otterGetActiveTask(), nullptr);
    otter_task_context *r1 = otterResumeSuspendedTask(s1, otter_sync_children, __FILE__, __func__, __LINE__);
    EXPECT_EQ(r1, child);
    EXPECT_EQ(otterGetActiveTask(), child);

    otter_task_context *s2 = otterSuspendActiveTask(otter_sync_descendants, __FILE__, __func__, __LINE__);
    EXPECT_EQ(s2, child);
    EXPECT_EQ(otterGetActiveTask(), nullptr);
    otter_task_context *r2 = otterResumeSuspendedTask(s2, otter_sync_descendants, __FILE__, __func__, __LINE__);
    EXPECT_EQ(r2, child);
    EXPECT_EQ(otterGetActiveTask(), child);

    otterTaskEnd(child, nullptr, __FILE__, __func__, __LINE__);
    EXPECT_EQ(otterGetActiveTask(), nullptr);

    otterTraceFinalise(__FILE__, __func__, __LINE__);

    TraceArchiveSnapshot snap = ReadTraceArchive(session.anchor_path());
    ASSERT_EQ(snap.locations.size(), 1u);

    // Verify all events recorded the main thread's OS tid
    ASSERT_FALSE(snap.events.empty());
    for (const auto &ev : snap.events) {
        EXPECT_EQ(ev.tid, main_tid);
    }

    // Collect task-create events and verify monotonic IDs & parent links
    std::vector<RecordedEvent> creates;
    std::vector<RecordedEvent> syncs;
    for (const auto &ev : snap.events) {
        if (ev.kind == RecordedEventKind::TaskCreate) {
            creates.push_back(ev);
        } else if (ev.kind == RecordedEventKind::SyncEnter || ev.kind == RecordedEventKind::SyncLeave) {
            syncs.push_back(ev);
        }
    }

    ASSERT_EQ(creates.size(), 3u);
    // Root task: id=0, parent=OTF2_UNDEFINED_UINT64
    EXPECT_EQ(creates[0].unique_id, 0u);
    EXPECT_EQ(creates[0].encountering_task_id, OTF2_UNDEFINED_UINT64);
    EXPECT_NE(creates[0].task_label.find("OTTER ROOT TASK"), std::string::npos);

    // Child task: id=1, parent=0 (root)
    EXPECT_EQ(creates[1].unique_id, 1u);
    EXPECT_EQ(creates[1].encountering_task_id, 0u);
    EXPECT_EQ(creates[1].task_label, "child_1");

    // Nested task: id=2, parent=1 (child)
    EXPECT_EQ(creates[2].unique_id, 2u);
    EXPECT_EQ(creates[2].encountering_task_id, 1u);
    EXPECT_EQ(creates[2].task_label, "nested_1");

    // Verify 6 sync events: yield (enter/leave), children (enter/leave), descendants (enter/leave)
    ASSERT_EQ(syncs.size(), 6u);

    EXPECT_EQ(syncs[0].kind, RecordedEventKind::SyncEnter);
    EXPECT_EQ(syncs[0].encountering_task_id, 1u);
    EXPECT_EQ(syncs[0].sync_mode, static_cast<int32_t>(trace_sync_yield));
    EXPECT_EQ(syncs[0].sync_descendant_tasks, 0u);
    EXPECT_EQ(syncs[0].endpoint, "enter");
    EXPECT_EQ(syncs[0].event_type, "sync_begin");

    EXPECT_EQ(syncs[1].kind, RecordedEventKind::SyncLeave);
    EXPECT_EQ(syncs[1].encountering_task_id, 1u);
    EXPECT_EQ(syncs[1].sync_mode, static_cast<int32_t>(trace_sync_yield));
    EXPECT_EQ(syncs[1].sync_descendant_tasks, 0u);
    EXPECT_EQ(syncs[1].endpoint, "leave");
    EXPECT_EQ(syncs[1].event_type, "sync_end");

    EXPECT_EQ(syncs[2].kind, RecordedEventKind::SyncEnter);
    EXPECT_EQ(syncs[2].encountering_task_id, 1u);
    EXPECT_EQ(syncs[2].sync_mode, static_cast<int32_t>(trace_sync_children));
    EXPECT_EQ(syncs[2].sync_descendant_tasks, 0u);
    EXPECT_EQ(syncs[2].endpoint, "enter");

    EXPECT_EQ(syncs[3].kind, RecordedEventKind::SyncLeave);
    EXPECT_EQ(syncs[3].encountering_task_id, 1u);
    EXPECT_EQ(syncs[3].sync_mode, static_cast<int32_t>(trace_sync_children));
    EXPECT_EQ(syncs[3].sync_descendant_tasks, 0u);
    EXPECT_EQ(syncs[3].endpoint, "leave");

    EXPECT_EQ(syncs[4].kind, RecordedEventKind::SyncEnter);
    EXPECT_EQ(syncs[4].encountering_task_id, 1u);
    EXPECT_EQ(syncs[4].sync_mode, static_cast<int32_t>(trace_sync_descendants));
    EXPECT_EQ(syncs[4].sync_descendant_tasks, 1u);
    EXPECT_EQ(syncs[4].endpoint, "enter");

    EXPECT_EQ(syncs[5].kind, RecordedEventKind::SyncLeave);
    EXPECT_EQ(syncs[5].encountering_task_id, 1u);
    EXPECT_EQ(syncs[5].sync_mode, static_cast<int32_t>(trace_sync_descendants));
    EXPECT_EQ(syncs[5].sync_descendant_tasks, 1u);
    EXPECT_EQ(syncs[5].endpoint, "leave");
}

TEST(OtterTaskGraphE2ETest, PhasesParentTasksAndRecordImplicitSync) {
    TempTraceSession session("e2e_phases");

    otterTraceInitialise(__FILE__, __func__, __LINE__);

    otterPhaseBegin("setup", __FILE__, __func__, __LINE__);
    otter_task_context *t1 =
        otterTaskInitialise(nullptr, 0, otter_no_add_to_pool, true, __FILE__, __func__, __LINE__, "setup_work");
    otterTaskStart(t1, __FILE__, __func__, __LINE__);
    otterTaskEnd(t1, nullptr, __FILE__, __func__, __LINE__);

    otterPhaseSwitch("compute", __FILE__, __func__, __LINE__);
    otter_task_context *t2 =
        otterTaskInitialise(nullptr, 0, otter_no_add_to_pool, true, __FILE__, __func__, __LINE__, "compute_work");
    otterTaskStart(t2, __FILE__, __func__, __LINE__);
    otterTaskEnd(t2, nullptr, __FILE__, __func__, __LINE__);

    otterPhaseEnd(__FILE__, __func__, __LINE__);
    otterTraceFinalise(__FILE__, __func__, __LINE__);

    TraceArchiveSnapshot snap = ReadTraceArchive(session.anchor_path());
    std::vector<RecordedEvent> creates;
    std::vector<RecordedEvent> syncs;
    for (const auto &ev : snap.events) {
        if (ev.kind == RecordedEventKind::TaskCreate) {
            creates.push_back(ev);
        } else if (ev.kind == RecordedEventKind::SyncEnter || ev.kind == RecordedEventKind::SyncLeave) {
            syncs.push_back(ev);
        }
    }

    ASSERT_EQ(creates.size(), 5u);
    // 0: root (parent = OTF2_UNDEFINED_UINT64)
    EXPECT_EQ(creates[0].unique_id, 0u);
    EXPECT_EQ(creates[0].encountering_task_id, OTF2_UNDEFINED_UINT64);
    // 1: setup phase (parent = 0)
    EXPECT_EQ(creates[1].unique_id, 1u);
    EXPECT_EQ(creates[1].encountering_task_id, 0u);
    EXPECT_NE(creates[1].task_label.find("setup"), std::string::npos);
    // 2: setup_work (parent = 1)
    EXPECT_EQ(creates[2].unique_id, 2u);
    EXPECT_EQ(creates[2].encountering_task_id, 1u);
    EXPECT_EQ(creates[2].task_label, "setup_work");
    // 3: compute phase (parent = 0)
    EXPECT_EQ(creates[3].unique_id, 3u);
    EXPECT_EQ(creates[3].encountering_task_id, 0u);
    EXPECT_NE(creates[3].task_label.find("compute"), std::string::npos);
    // 4: compute_work (parent = 3)
    EXPECT_EQ(creates[4].unique_id, 4u);
    EXPECT_EQ(creates[4].encountering_task_id, 3u);
    EXPECT_EQ(creates[4].task_label, "compute_work");

    // Two phase endings -> 4 implicit sync events on root task 0
    ASSERT_EQ(syncs.size(), 4u);
    for (const auto &ev : syncs) {
        EXPECT_EQ(ev.encountering_task_id, 0u);
        EXPECT_EQ(ev.sync_mode, static_cast<int32_t>(trace_sync_children));
    }
}

TEST(OtterTaskGraphE2ETest, MultiThreadedWorkersCreateLocationsAndRecordOsTids) {
    TempTraceSession session("e2e_multithread");
    constexpr int kWorkers = 4;
    int main_tid = current_tid();

    otterTraceInitialise(__FILE__, __func__, __LINE__);

    for (int i = 0; i < kWorkers; ++i) {
        otterTaskInitialise(nullptr, 0, otter_add_to_pool, true, __FILE__, __func__, __LINE__, "worker_task_%d", i);
    }

    std::vector<int> worker_tids(kWorkers, -1);
    std::vector<std::thread> threads;
    threads.reserve(kWorkers);

    for (int i = 0; i < kWorkers; ++i) {
        threads.emplace_back([i, &worker_tids]() {
            worker_tids[i] = current_tid();
            otter_task_context *task = otterTaskPopLabel("worker_task_%d", i);
            ASSERT_NE(task, nullptr);

            otterTaskStart(task, __FILE__, __func__, __LINE__);
            EXPECT_EQ(otterGetActiveTask(), task);

            // Create and run a child task on this worker thread
            otter_task_context *sub = otterTaskInitialise(
                otterGetActiveTask(), 0, otter_no_add_to_pool, true, __FILE__, __func__, __LINE__, "sub_%d", i);
            otter_task_context *suspended = otterTaskStart(sub, __FILE__, __func__, __LINE__);
            EXPECT_EQ(suspended, task);
            otterTaskEnd(sub, suspended, __FILE__, __func__, __LINE__);
            EXPECT_EQ(otterGetActiveTask(), task);

            otter_task_context *s = otterSuspendActiveTask(otter_sync_children, __FILE__, __func__, __LINE__);
            EXPECT_EQ(s, task);
            otter_task_context *r = otterResumeSuspendedTask(s, otter_sync_children, __FILE__, __func__, __LINE__);
            EXPECT_EQ(r, task);

            otterTaskEnd(task, nullptr, __FILE__, __func__, __LINE__);
            EXPECT_EQ(otterGetActiveTask(), nullptr);
        });
    }

    for (auto &t : threads) {
        t.join();
    }

    otterTraceFinalise(__FILE__, __func__, __LINE__);

    TraceArchiveSnapshot snap = ReadTraceArchive(session.anchor_path());

    // 1 main thread + kWorkers lazily initialised worker Thread Contexts
    ASSERT_EQ(snap.locations.size(), static_cast<size_t>(1 + kWorkers));

    std::set<int> expected_tids(worker_tids.begin(), worker_tids.end());
    expected_tids.insert(main_tid);
    EXPECT_EQ(expected_tids.size(), static_cast<size_t>(1 + kWorkers));

    std::set<int> observed_tids;
    std::set<uint64_t> created_task_ids;
    uint64_t root_parent = 0;
    bool saw_root = false;

    for (const auto &ev : snap.events) {
        observed_tids.insert(ev.tid);
        if (ev.kind == RecordedEventKind::TaskCreate) {
            created_task_ids.insert(ev.unique_id);
            if (ev.unique_id == 0u) {
                saw_root = true;
                root_parent = ev.encountering_task_id;
            }
        }
    }

    EXPECT_EQ(observed_tids, expected_tids);
    ASSERT_TRUE(saw_root);
    EXPECT_EQ(root_parent, OTF2_UNDEFINED_UINT64);

    // Total tasks: 1 root + kWorkers worker_tasks + kWorkers sub_tasks
    const size_t expected_total_tasks = static_cast<size_t>(1 + 2 * kWorkers);
    ASSERT_EQ(created_task_ids.size(), expected_total_tasks);
    for (uint64_t id = 0; id < expected_total_tasks; ++id) {
        EXPECT_EQ(created_task_ids.count(id), 1u) << "Missing task ID " << id;
    }
}

TEST(OtterTaskGraphE2ETest, ConsecutiveSessionsResetTaskIdsAndThreadContext) {
    // Also exercise a persistent worker thread reused across two consecutive sessions
    std::mutex mu;
    std::condition_variable cv;
    int requested_round = 0;
    int completed_round = 0;
    bool stop_worker = false;
    int worker_tid = -1;

    std::thread persistent_worker([&]() {
        worker_tid = current_tid();
        int last_round = 0;
        while (true) {
            std::unique_lock<std::mutex> lk(mu);
            cv.wait(lk, [&]() { return stop_worker || requested_round > last_round; });
            if (stop_worker) {
                break;
            }
            last_round = requested_round;
            lk.unlock();

            otter_task_context *t = otterTaskPopLabel("reused_worker_task");
            ASSERT_NE(t, nullptr);
            otterTaskStart(t, __FILE__, __func__, __LINE__);
            otterTaskEnd(t, nullptr, __FILE__, __func__, __LINE__);

            lk.lock();
            completed_round = last_round;
            cv.notify_one();
        }
    });

    auto run_session = [&](const char *name, int round) -> TraceArchiveSnapshot {
        TempTraceSession session(name);
        otterTraceInitialise(__FILE__, __func__, __LINE__);

        otter_task_context *main_task = otterTaskInitialise(
            nullptr, 0, otter_no_add_to_pool, true, __FILE__, __func__, __LINE__, "main_task");
        otterTaskStart(main_task, __FILE__, __func__, __LINE__);
        otterTaskEnd(main_task, nullptr, __FILE__, __func__, __LINE__);

        otterTaskInitialise(nullptr, 0, otter_add_to_pool, true, __FILE__, __func__, __LINE__, "reused_worker_task");

        {
            std::lock_guard<std::mutex> lk(mu);
            requested_round = round;
        }
        cv.notify_one();
        {
            std::unique_lock<std::mutex> lk(mu);
            cv.wait(lk, [&]() { return completed_round >= round; });
        }

        otterTraceFinalise(__FILE__, __func__, __LINE__);
        return ReadTraceArchive(session.anchor_path());
    };

    TraceArchiveSnapshot snap1 = run_session("e2e_session_1", 1);
    TraceArchiveSnapshot snap2 = run_session("e2e_session_2", 2);

    {
        std::lock_guard<std::mutex> lk(mu);
        stop_worker = true;
    }
    cv.notify_one();
    persistent_worker.join();

    int main_tid = current_tid();
    auto verify_session = [&](const TraceArchiveSnapshot &snap) {
        ASSERT_EQ(snap.locations.size(), 2u);
        std::vector<RecordedEvent> creates;
        std::set<int> tids;
        for (const auto &ev : snap.events) {
            tids.insert(ev.tid);
            if (ev.kind == RecordedEventKind::TaskCreate) {
                creates.push_back(ev);
            }
        }
        EXPECT_EQ(tids, (std::set<int>{main_tid, worker_tid}));
        ASSERT_EQ(creates.size(), 3u);
        EXPECT_EQ(creates[0].unique_id, 0u);
        EXPECT_EQ(creates[0].encountering_task_id, OTF2_UNDEFINED_UINT64);
        EXPECT_EQ(creates[1].unique_id, 1u);
        EXPECT_EQ(creates[1].encountering_task_id, 0u);
        EXPECT_EQ(creates[1].task_label, "main_task");
        EXPECT_EQ(creates[2].unique_id, 2u);
        EXPECT_EQ(creates[2].encountering_task_id, 0u);
        EXPECT_EQ(creates[2].task_label, "reused_worker_task");
    };

    verify_session(snap1);
    verify_session(snap2);
}

} // namespace
