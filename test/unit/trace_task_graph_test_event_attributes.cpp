#include <gtest/gtest.h>
#include <cstdlib>
#include <cstring>
#include <unistd.h>
#include <sys/syscall.h>
#include <climits>
#include <vector>
#include <map>
#include <string>
#include <functional>
#include <otf2/otf2.h>

extern "C" {
#include "public/otter-common.h"
#include "public/otter-trace/trace-location.h"
#include "public/otter-trace/trace-task-graph.h"
#include "public/otter-trace/trace-initialise.h"
#include "public/otter-trace/strings.h"
#include "public/otter-trace/source-location.h"
#include "src/otter-trace/trace-attributes.h"
}

namespace {

struct AttributeEntry {
    bool present = false;
    OTF2_Type type = OTF2_TYPE_NONE;
    OTF2_AttributeValue value{};
};

struct EventAttributesRecord {
    bool event_received = false;
    OTF2_LocationRef location = 0;
    OTF2_TimeStamp time = 0;
    std::map<OTF2_AttributeRef, AttributeEntry> attributes;
};

struct GlobalDefsRecord {
    std::vector<OTF2_LocationRef> locations;
    std::map<OTF2_StringRef, std::string> strings;
};

OTF2_CallbackCode on_global_def_location(void *userData,
                                         OTF2_LocationRef self,
                                         OTF2_StringRef /*name*/,
                                         OTF2_LocationType /*locationType*/,
                                         uint64_t /*numberOfEvents*/,
                                         OTF2_LocationGroupRef /*locationGroup*/) {
    auto *defs = static_cast<GlobalDefsRecord *>(userData);
    defs->locations.push_back(self);
    return OTF2_CALLBACK_SUCCESS;
}

OTF2_CallbackCode on_global_def_string(void *userData,
                                       OTF2_StringRef self,
                                       const char *string) {
    auto *defs = static_cast<GlobalDefsRecord *>(userData);
    defs->strings[self] = string;
    return OTF2_CALLBACK_SUCCESS;
}

OTF2_CallbackCode on_thread_task_create(OTF2_LocationRef locationID,
                                        OTF2_TimeStamp time,
                                        void *userData,
                                        OTF2_AttributeList *attributeList,
                                        OTF2_CommRef /*threadTeam*/,
                                        uint32_t /*creatingThread*/,
                                        uint32_t /*generationNumber*/) {
    auto *rec = static_cast<EventAttributesRecord *>(userData);
    rec->event_received = true;
    rec->location = locationID;
    rec->time = time;

    if (attributeList != nullptr) {
        #define EVENT_TYPE_task_create
        #define EVENT_REQUIRES_ATTR(attr_name, expected_type) \
            do { \
                AttributeEntry entry; \
                entry.type = OTF2_TYPE_NONE; \
                OTF2_ErrorCode err = OTF2_AttributeList_GetAttributeByID( \
                    attributeList, attr_##attr_name, &entry.type, &entry.value); \
                if (err == OTF2_SUCCESS) { \
                    entry.present = true; \
                } \
                rec->attributes[attr_##attr_name] = entry; \
            } while (0);

        #include "src/otter-trace/trace-event-required-attribute-defs.h"
        #undef EVENT_REQUIRES_ATTR
        #undef EVENT_TYPE_task_create
    }

    return OTF2_CALLBACK_SUCCESS;
}

OTF2_CallbackCode on_thread_task_begin_and_end(OTF2_LocationRef locationID,
                                        OTF2_TimeStamp time,
                                        void *userData,
                                        OTF2_AttributeList *attributeList,
                                        OTF2_CommRef /*threadTeam*/,
                                        uint32_t /*creatingThread*/,
                                        uint32_t /*generationNumber*/) {
    auto *rec = static_cast<EventAttributesRecord *>(userData);
    rec->event_received = true;
    rec->location = locationID;
    rec->time = time;

    if (attributeList != nullptr) {
        #define EVENT_REQUIRES_ATTR(attr_name, expected_type) \
            do { \
                AttributeEntry entry; \
                entry.type = OTF2_TYPE_NONE; \
                OTF2_ErrorCode err = OTF2_AttributeList_GetAttributeByID( \
                    attributeList, attr_##attr_name, &entry.type, &entry.value); \
                if (err == OTF2_SUCCESS) { \
                    entry.present = true; \
                } \
                rec->attributes[attr_##attr_name] = entry; \
            } while (0);

        #include "src/otter-trace/trace-event-required-attribute-defs.h"
        #undef EVENT_REQUIRES_ATTR
    }

    return OTF2_CALLBACK_SUCCESS;
}

OTF2_CallbackCode on_thread_synchronise_tasks(OTF2_LocationRef locationID,
                                        OTF2_TimeStamp time,
                                        void *userData,
                                        OTF2_AttributeList *attributeList,
                                        OTF2_RegionRef /*regionRef*/) {
    auto *rec = static_cast<EventAttributesRecord *>(userData);
    rec->event_received = true;
    rec->location = locationID;
    rec->time = time;

    if (attributeList != nullptr) {
        #define EVENT_TYPE_synchronise_tasks
        #define EVENT_REQUIRES_ATTR(attr_name, expected_type) \
            do { \
                AttributeEntry entry; \
                entry.type = OTF2_TYPE_NONE; \
                OTF2_ErrorCode err = OTF2_AttributeList_GetAttributeByID( \
                    attributeList, attr_##attr_name, &entry.type, &entry.value); \
                if (err == OTF2_SUCCESS) { \
                    entry.present = true; \
                } \
                rec->attributes[attr_##attr_name] = entry; \
            } while (0);

        #include "src/otter-trace/trace-event-required-attribute-defs.h"
        #undef EVENT_REQUIRES_ATTR
        #undef EVENT_TYPE_synchronise_tasks
    }

    return OTF2_CALLBACK_SUCCESS;
}

} // namespace

class TraceTaskGraphEventAttributesTest : public ::testing::Test {
protected:
    char temp_dir[128] = {0};
    char archive_name[64] = "test_archive";
    char anchor_path[256] = {0};
    trace_state_t *trace_state = nullptr;

    void SetUp() override {
        strncpy(temp_dir, "/tmp/otter_unit_test_XXXXXX", sizeof(temp_dir) - 1);
        ASSERT_NE(mkdtemp(temp_dir), nullptr);

        char host[HOST_NAME_MAX + 1] = {0};
        gethostname(host, HOST_NAME_MAX);

        otter_opt_t opt = {
            .hostname = host,
            .tracename = archive_name,
            .tracepath = temp_dir,
            .archive_name = nullptr,
            .append_hostname = false,
            .event_model = otter_event_model_task_graph
        };

        trace_state = trace_initialise(&opt);
        ASSERT_NE(trace_state, nullptr);

        snprintf(anchor_path, sizeof(anchor_path), "%s/%s/%s.otf2", temp_dir, opt.archive_name, opt.archive_name);
    }

    void TearDown() override {
        if (trace_state != nullptr) {
            trace_finalise(trace_state);
            trace_state = nullptr;
        }
        // Clean up temporary files and directory
        if (temp_dir[0] != '\0') {
            char rm_cmd[256];
            snprintf(rm_cmd, sizeof(rm_cmd), "rm -rf %s", temp_dir);
            int ret = system(rm_cmd);
            (void)ret;
        }
    }

    using EventWriterFn = std::function<void(trace_location_def_t *location, trace_state_t *state)>;
    using RegisterCallbacksFn = std::function<void(OTF2_GlobalEvtReaderCallbacks *callbacks)>;

    void RunEventAttributeTest(EventWriterFn write_event,
                               RegisterCallbacksFn register_callbacks,
                               EventAttributesRecord &record,
                               std::map<OTF2_StringRef, std::string> *out_strings = nullptr) {
        // 1. Create dummy location via OTF2-free factory
        trace_location_def_t *location = trace_location_create(trace_state, otter_thread_initial);
        ASSERT_NE(location, nullptr);
        EXPECT_EQ(trace_location_get_tid(location), static_cast<int>(syscall(SYS_gettid)));

        // 2. Call writer callback to record the event
        write_event(location, trace_state);

        // 3. Destroy location (writes definition to global def writer)
        trace_destroy_location(location);

        // 4. Finalise Otter trace archive so files are flushed and written to disk
        bool final_ok = trace_finalise(trace_state);
        trace_state = nullptr;
        ASSERT_TRUE(final_ok);

        // 5. Read the event back from the OTF2 archive
        OTF2_Reader *reader = OTF2_Reader_Open(anchor_path);
        ASSERT_NE(reader, nullptr);

        OTF2_Reader_SetSerialCollectiveCallbacks(reader);

        GlobalDefsRecord defs;
        OTF2_GlobalDefReader *global_def_reader = OTF2_Reader_GetGlobalDefReader(reader);
        ASSERT_NE(global_def_reader, nullptr);

        OTF2_GlobalDefReaderCallbacks *global_def_callbacks = OTF2_GlobalDefReaderCallbacks_New();
        OTF2_GlobalDefReaderCallbacks_SetLocationCallback(global_def_callbacks, &on_global_def_location);
        OTF2_GlobalDefReaderCallbacks_SetStringCallback(global_def_callbacks, &on_global_def_string);
        OTF2_Reader_RegisterGlobalDefCallbacks(reader, global_def_reader, global_def_callbacks, &defs);
        OTF2_GlobalDefReaderCallbacks_Delete(global_def_callbacks);

        uint64_t definitions_read = 0;
        OTF2_Reader_ReadAllGlobalDefinitions(reader, global_def_reader, &definitions_read);

        if (out_strings != nullptr) {
            *out_strings = defs.strings;
        }

        for (auto loc_ref : defs.locations) {
            OTF2_Reader_SelectLocation(reader, loc_ref);
        }

        bool open_def_ok = (OTF2_Reader_OpenDefFiles(reader) == OTF2_SUCCESS);
        ASSERT_EQ(OTF2_Reader_OpenEvtFiles(reader), OTF2_SUCCESS);

        for (auto loc_ref : defs.locations) {
            if (open_def_ok) {
                OTF2_DefReader *def_reader = OTF2_Reader_GetDefReader(reader, loc_ref);
                if (def_reader) {
                    uint64_t def_reads = 0;
                    OTF2_Reader_ReadAllLocalDefinitions(reader, def_reader, &def_reads);
                    OTF2_Reader_CloseDefReader(reader, def_reader);
                }
            }
            OTF2_EvtReader *evt_reader = OTF2_Reader_GetEvtReader(reader, loc_ref);
            (void)evt_reader;
        }

        if (open_def_ok) {
            OTF2_Reader_CloseDefFiles(reader);
        }

        OTF2_GlobalEvtReader *global_evt_reader = OTF2_Reader_GetGlobalEvtReader(reader);
        ASSERT_NE(global_evt_reader, nullptr);

        OTF2_GlobalEvtReaderCallbacks *evt_callbacks = OTF2_GlobalEvtReaderCallbacks_New();
        register_callbacks(evt_callbacks);
        OTF2_Reader_RegisterGlobalEvtCallbacks(reader, global_evt_reader, evt_callbacks, &record);
        OTF2_GlobalEvtReaderCallbacks_Delete(evt_callbacks);

        uint64_t events_read = 0;
        OTF2_Reader_ReadAllGlobalEvents(reader, global_evt_reader, &events_read);

        OTF2_Reader_CloseGlobalEvtReader(reader, global_evt_reader);
        OTF2_Reader_CloseEvtFiles(reader);
        OTF2_Reader_Close(reader);

        ASSERT_TRUE(record.event_received);
        // Verify timestamp is datum-relative (small, near 0) rather than raw monotonic time (billions of nanoseconds)
        EXPECT_LT(record.time, 1000000000ULL);
        // Verify OS tid captured on Trace Location is recorded in attr_tid
        ASSERT_TRUE(record.attributes[attr_tid].present);
        EXPECT_EQ(record.attributes[attr_tid].value.int32, static_cast<int>(syscall(SYS_gettid)));
    }
};

TEST_F(TraceTaskGraphEventAttributesTest, TaskCreateEventContainsRequiredAttributes) {
    auto write_event = [](trace_location_def_t *location, trace_state_t *state) {
        unique_id_t encountering_task_id = 42;
        unique_id_t new_task_id = 1001;
        otter_string_ref_t task_label = get_string_ref(state, "sample_task");
        otter_src_ref_t create_ref = get_source_location_ref(state, (otter_src_location_t){
            .file = "sample.c",
            .func = "sample_func",
            .line = 50
        });
        trace_graph_event_task_create(location, encountering_task_id, new_task_id, task_label, create_ref);
    };

    auto register_callbacks = [](OTF2_GlobalEvtReaderCallbacks *cbs) {
        OTF2_GlobalEvtReaderCallbacks_SetThreadTaskCreateCallback(cbs, &on_thread_task_create);
    };

    EventAttributesRecord record;
    RunEventAttributeTest(write_event, register_callbacks, record);

    #define EVENT_TYPE_task_create
    #define EVENT_REQUIRES_ATTR(attr_name, expected_type) \
        do { \
            auto it = record.attributes.find(attr_##attr_name); \
            ASSERT_TRUE(it != record.attributes.end()) << "Attribute not queried: " #attr_name; \
            EXPECT_TRUE(it->second.present) << "Missing required attribute: " #attr_name; \
            EXPECT_EQ(it->second.type, expected_type) << "Mismatched type for attribute: " #attr_name; \
        } while (0);
    #include "src/otter-trace/trace-event-required-attribute-defs.h"
    #undef EVENT_REQUIRES_ATTR
    #undef EVENT_TYPE_task_create
}

TEST_F(TraceTaskGraphEventAttributesTest, TaskBeginEventContainsRequiredAttributes) {
    auto write_event = [](trace_location_def_t *location, trace_state_t *state) {
        unique_id_t encountering_task_id = 42;
        otter_src_ref_t start_ref = get_source_location_ref(state, (otter_src_location_t){
            .file = "sample.c",
            .func = "sample_func",
            .line = 60
        });
        trace_graph_event_task_begin(location, encountering_task_id, start_ref);
    };

    auto register_callbacks = [](OTF2_GlobalEvtReaderCallbacks *cbs) {
        OTF2_GlobalEvtReaderCallbacks_SetThreadTaskSwitchCallback(cbs, &on_thread_task_begin_and_end);
    };

    EventAttributesRecord record;
    RunEventAttributeTest(write_event, register_callbacks, record);

    #define EVENT_REQUIRES_ATTR(attr_name, expected_type) \
        do { \
            auto it = record.attributes.find(attr_##attr_name); \
            ASSERT_TRUE(it != record.attributes.end()) << "Attribute not queried: " #attr_name; \
            EXPECT_TRUE(it->second.present) << "Missing required attribute: " #attr_name; \
            EXPECT_EQ(it->second.type, expected_type) << "Mismatched type for attribute: " #attr_name; \
        } while (0);
    #include "src/otter-trace/trace-event-required-attribute-defs.h"
    #undef EVENT_REQUIRES_ATTR
}

TEST_F(TraceTaskGraphEventAttributesTest, TaskEndEventContainsRequiredAttributes) {
    auto write_event = [](trace_location_def_t *location, trace_state_t *state) {
        unique_id_t encountering_task_id = 42;
        otter_src_ref_t end_ref = get_source_location_ref(state, (otter_src_location_t){
            .file = "sample.c",
            .func = "sample_func",
            .line = 70
        });
        trace_graph_event_task_end(location, encountering_task_id, end_ref);
    };

    auto register_callbacks = [](OTF2_GlobalEvtReaderCallbacks *cbs) {
        OTF2_GlobalEvtReaderCallbacks_SetThreadTaskSwitchCallback(cbs, &on_thread_task_begin_and_end);
    };

    EventAttributesRecord record;
    RunEventAttributeTest(write_event, register_callbacks, record);

    #define EVENT_REQUIRES_ATTR(attr_name, expected_type) \
        do { \
            auto it = record.attributes.find(attr_##attr_name); \
            ASSERT_TRUE(it != record.attributes.end()) << "Attribute not queried: " #attr_name; \
            EXPECT_TRUE(it->second.present) << "Missing required attribute: " #attr_name; \
            EXPECT_EQ(it->second.type, expected_type) << "Mismatched type for attribute: " #attr_name; \
        } while (0);
    #include "src/otter-trace/trace-event-required-attribute-defs.h"
    #undef EVENT_REQUIRES_ATTR
}

TEST_F(TraceTaskGraphEventAttributesTest, TaskSynchroniseTasksEventContainsRequiredAttributes) {
    auto write_event = [](trace_location_def_t *location, trace_state_t *state) {
        unique_id_t encountering_task_id = 42;
        trace_sync_region_attr_t sync_attr = {
            .type = otter_sync_region_taskwait,
            .sync_descendant_tasks = true,
            .encountering_task_id = encountering_task_id,
            .mode = trace_sync_children
        };
        otter_src_ref_t sync_ref = get_source_location_ref(state, (otter_src_location_t){
            .file = "sample.c",
            .func = "sample_func",
            .line = 80
        });
        trace_graph_synchronise_tasks(location, encountering_task_id, sync_attr, trace_endpoint_enter, sync_ref);
    };

    auto register_callbacks = [](OTF2_GlobalEvtReaderCallbacks *cbs) {
        OTF2_GlobalEvtReaderCallbacks_SetEnterCallback(cbs, &on_thread_synchronise_tasks);
    };

    EventAttributesRecord record;
    std::map<OTF2_StringRef, std::string> strings;
    RunEventAttributeTest(write_event, register_callbacks, record, &strings);

    #define EVENT_TYPE_synchronise_tasks
    #define EVENT_REQUIRES_ATTR(attr_name, expected_type) \
        do { \
            auto it = record.attributes.find(attr_##attr_name); \
            ASSERT_TRUE(it != record.attributes.end()) << "Attribute not queried: " #attr_name; \
            EXPECT_TRUE(it->second.present) << "Missing required attribute: " #attr_name; \
            EXPECT_EQ(it->second.type, expected_type) << "Mismatched type for attribute: " #attr_name; \
        } while (0);
    #include "src/otter-trace/trace-event-required-attribute-defs.h"
    #undef EVENT_REQUIRES_ATTR
    #undef EVENT_TYPE_synchronise_tasks

    EXPECT_EQ(record.attributes[attr_sync_mode].value.int32, static_cast<int32_t>(trace_sync_children));
    EXPECT_EQ(strings[record.attributes[attr_endpoint].value.stringRef], "enter");
}

TEST_F(TraceTaskGraphEventAttributesTest, TaskCreateTranslatesUndefinedTaskIdToOtf2UndefinedUint64) {
    auto write_event = [](trace_location_def_t *location, trace_state_t *state) {
        otter_string_ref_t task_label = get_string_ref(state, "root_task");
        otter_src_ref_t create_ref = get_source_location_ref(state, (otter_src_location_t){
            .file = "sample.c",
            .func = "sample_func",
            .line = 10
        });
        trace_graph_event_task_create(location, OTTER_TASK_ID_UNDEFINED, 0, task_label, create_ref);
    };

    auto register_callbacks = [](OTF2_GlobalEvtReaderCallbacks *cbs) {
        OTF2_GlobalEvtReaderCallbacks_SetThreadTaskCreateCallback(cbs, &on_thread_task_create);
    };

    EventAttributesRecord record;
    RunEventAttributeTest(write_event, register_callbacks, record);

    ASSERT_TRUE(record.attributes[attr_encountering_task_id].present);
    EXPECT_EQ(record.attributes[attr_encountering_task_id].value.uint64, OTF2_UNDEFINED_UINT64);
    ASSERT_TRUE(record.attributes[attr_unique_id].present);
    EXPECT_EQ(record.attributes[attr_unique_id].value.uint64, 0ULL);
}

TEST_F(TraceTaskGraphEventAttributesTest, TaskSynchroniseYieldAndLeaveEndpointRecorded) {
    auto write_event = [](trace_location_def_t *location, trace_state_t *state) {
        unique_id_t encountering_task_id = 7;
        trace_sync_region_attr_t sync_attr = {
            .type = otter_sync_region_taskwait,
            .sync_descendant_tasks = false,
            .encountering_task_id = encountering_task_id,
            .mode = trace_sync_yield
        };
        otter_src_ref_t sync_ref = get_source_location_ref(state, (otter_src_location_t){
            .file = "sample.c",
            .func = "sample_func",
            .line = 85
        });
        trace_graph_synchronise_tasks(location, encountering_task_id, sync_attr, trace_endpoint_leave, sync_ref);
    };

    auto register_callbacks = [](OTF2_GlobalEvtReaderCallbacks *cbs) {
        OTF2_GlobalEvtReaderCallbacks_SetLeaveCallback(cbs, &on_thread_synchronise_tasks);
    };

    EventAttributesRecord record;
    std::map<OTF2_StringRef, std::string> strings;
    RunEventAttributeTest(write_event, register_callbacks, record, &strings);

    EXPECT_EQ(record.attributes[attr_sync_mode].value.int32, static_cast<int32_t>(trace_sync_yield));
    EXPECT_EQ(record.attributes[attr_sync_descendant_tasks].value.uint8, 0u);
    EXPECT_EQ(strings[record.attributes[attr_endpoint].value.stringRef], "leave");
    EXPECT_EQ(strings[record.attributes[attr_event_type].value.stringRef], "sync_end");
}

TEST_F(TraceTaskGraphEventAttributesTest, ConsecutiveTraceSessionsAreIsolatedWithoutIdBleed) {
    auto read_location_refs = [](const char *anchor) {
        std::vector<OTF2_LocationRef> refs;
        OTF2_Reader *reader = OTF2_Reader_Open(anchor);
        EXPECT_NE(reader, nullptr);
        if (!reader) return refs;
        OTF2_Reader_SetSerialCollectiveCallbacks(reader);
        GlobalDefsRecord defs;
        OTF2_GlobalDefReader *gdr = OTF2_Reader_GetGlobalDefReader(reader);
        OTF2_GlobalDefReaderCallbacks *cbs = OTF2_GlobalDefReaderCallbacks_New();
        OTF2_GlobalDefReaderCallbacks_SetLocationCallback(cbs, &on_global_def_location);
        OTF2_Reader_RegisterGlobalDefCallbacks(reader, gdr, cbs, &defs);
        OTF2_GlobalDefReaderCallbacks_Delete(cbs);
        uint64_t defs_read = 0;
        OTF2_Reader_ReadAllGlobalDefinitions(reader, gdr, &defs_read);
        OTF2_Reader_Close(reader);
        return defs.locations;
    };

    // Session 1: Initialise a trace, allocate multiple strings and locations
    char dir1[] = "/tmp/otter_session1_XXXXXX";
    ASSERT_NE(mkdtemp(dir1), nullptr);

    otter_opt_t opt1 = {
        .hostname = (char *)"host",
        .tracename = (char *)"session1",
        .tracepath = dir1,
        .archive_name = nullptr,
        .append_hostname = false,
        .event_model = otter_event_model_task_graph
    };

    trace_state_t *state1 = trace_initialise(&opt1);
    ASSERT_NE(state1, nullptr);
    char anchor1[256] = {0};
    snprintf(anchor1, sizeof(anchor1), "%s/%s/%s.otf2", dir1, opt1.archive_name, opt1.archive_name);

    otter_string_ref_t s1_first = get_string_ref(state1, "probe_a");
    otter_string_ref_t s1_second = get_string_ref(state1, "probe_b");
    EXPECT_NE(s1_first, s1_second);

    trace_location_def_t *loc1a = trace_location_create(state1, otter_thread_initial);
    trace_location_def_t *loc1b = trace_location_create(state1, otter_thread_worker);
    ASSERT_NE(loc1a, nullptr);
    ASSERT_NE(loc1b, nullptr);
    EXPECT_EQ(trace_location_get_id(loc1a), 0u);
    EXPECT_EQ(trace_location_get_id(loc1b), 1u);
    trace_destroy_location(loc1a);
    trace_destroy_location(loc1b);

    ASSERT_TRUE(trace_finalise(state1));

    auto locs1 = read_location_refs(anchor1);
    ASSERT_EQ(locs1.size(), 2u);
    EXPECT_EQ(locs1[0], 0u);
    EXPECT_EQ(locs1[1], 1u);

    // Session 2: Consecutive trace session in same process starts string and location refs fresh
    char dir2[] = "/tmp/otter_session2_XXXXXX";
    ASSERT_NE(mkdtemp(dir2), nullptr);

    otter_opt_t opt2 = {
        .hostname = (char *)"host",
        .tracename = (char *)"session2",
        .tracepath = dir2,
        .archive_name = nullptr,
        .append_hostname = false,
        .event_model = otter_event_model_task_graph
    };

    trace_state_t *state2 = trace_initialise(&opt2);
    ASSERT_NE(state2, nullptr);
    char anchor2[256] = {0};
    snprintf(anchor2, sizeof(anchor2), "%s/%s/%s.otf2", dir2, opt2.archive_name, opt2.archive_name);

    otter_string_ref_t s2_first = get_string_ref(state2, "probe_a");
    EXPECT_EQ(s2_first, s1_first);

    trace_location_def_t *loc2a = trace_location_create(state2, otter_thread_initial);
    ASSERT_NE(loc2a, nullptr);
    EXPECT_EQ(trace_location_get_id(loc2a), 0u);
    trace_destroy_location(loc2a);

    ASSERT_TRUE(trace_finalise(state2));

    auto locs2 = read_location_refs(anchor2);
    ASSERT_EQ(locs2.size(), 1u);
    EXPECT_EQ(locs2[0], 0u);

    char rm_cmd[256];
    snprintf(rm_cmd, sizeof(rm_cmd), "rm -rf %s %s", dir1, dir2);
    int ret = system(rm_cmd);
    (void)ret;
}
