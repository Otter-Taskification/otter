#include <gtest/gtest.h>
#include <cstdlib>
#include <cstring>
#include <unistd.h>
#include <climits>
#include <vector>
#include <map>
#include <otf2/otf2.h>

extern "C" {
#include "public/otter-common.h"
#include "public/otter-trace/trace-location.h"
#include "public/otter-trace/trace-task-graph.h"
#include "public/otter-trace/trace-initialise.h"
#include "public/otter-trace/strings.h"
#include "public/otter-trace/source-location.h"
#include "src/otter-trace/trace-attributes.h"
#include "src/otter-trace/trace-static-constants.h"
}

// Global timestamp datum used by trace-archive, reset between tests
extern "C" uint64_t trace_archive_timestamp_datum;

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

OTF2_CallbackCode on_global_def_location(void *userData,
                                         OTF2_LocationRef self,
                                         OTF2_StringRef /*name*/,
                                         OTF2_LocationType /*locationType*/,
                                         uint64_t /*numberOfEvents*/,
                                         OTF2_LocationGroupRef /*locationGroup*/) {
    auto *locations = static_cast<std::vector<OTF2_LocationRef> *>(userData);
    locations->push_back(self);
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
        #define EVENT_TYPE EVENT_TYPE_task_create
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
        #undef EVENT_TYPE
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
        #define EVENT_TYPE EVENT_TYPE_synchronise_tasks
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
        #undef EVENT_TYPE
    }

    return OTF2_CALLBACK_SUCCESS;
}

} // namespace

class TraceTaskGraphEventAttributesTest : public ::testing::Test {
protected:
    char temp_dir[128] = {0};
    char archive_name[64] = "test_archive";
    char anchor_path[256] = {0};

    void SetUp() override {
        // Reset timestamp datum before each test to allow re-initialising Otter's archive
        trace_archive_timestamp_datum = 0;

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

        bool ok = trace_initialise(&opt);
        ASSERT_TRUE(ok);

        snprintf(anchor_path, sizeof(anchor_path), "%s/%s/%s.otf2", temp_dir, opt.archive_name, opt.archive_name);
    }

    void TearDown() override {
        // Clean up temporary files and directory
        if (temp_dir[0] != '\0') {
            char rm_cmd[256];
            snprintf(rm_cmd, sizeof(rm_cmd), "rm -rf %s", temp_dir);
            int ret = system(rm_cmd);
            (void)ret;
        }
        trace_archive_timestamp_datum = 0;
    }
};

TEST_F(TraceTaskGraphEventAttributesTest, TaskCreateEventContainsRequiredAttributes) {
    // 1. Create dummy location (representing the thread doing the writing)
    trace_location_def_t *location = trace_new_location_definition(
        1, otter_thread_initial, OTF2_LOCATION_TYPE_CPU_THREAD, DEFAULT_LOCATION_GRP);
    ASSERT_NE(location, nullptr);

    // 2. Call trace_graph_event_task_create with sensible values
    unique_id_t encountering_task_id = 42;
    unique_id_t new_task_id = 1001;
    otter_string_ref_t task_label = get_string_ref("sample_task");
    otter_src_ref_t create_ref = get_source_location_ref((otter_src_location_t){
        .file = "sample.c",
        .func = "sample_func",
        .line = 50
    });
    int tid = 0;

    trace_graph_event_task_create(location, encountering_task_id, new_task_id, task_label, create_ref, tid);

    // Destroy location (writes definition to global def writer)
    trace_destroy_location(location);

    // 3. Finalise Otter trace archive so files are flushed and written to disk
    bool final_ok = trace_finalise();
    ASSERT_TRUE(final_ok);

    // 4. Read the event back from the OTF2 archive
    OTF2_Reader *reader = OTF2_Reader_Open(anchor_path);
    ASSERT_NE(reader, nullptr);

    OTF2_Reader_SetSerialCollectiveCallbacks(reader);

    std::vector<OTF2_LocationRef> locations;
    OTF2_GlobalDefReader *global_def_reader = OTF2_Reader_GetGlobalDefReader(reader);
    ASSERT_NE(global_def_reader, nullptr);

    OTF2_GlobalDefReaderCallbacks *global_def_callbacks = OTF2_GlobalDefReaderCallbacks_New();
    OTF2_GlobalDefReaderCallbacks_SetLocationCallback(global_def_callbacks, &on_global_def_location);
    OTF2_Reader_RegisterGlobalDefCallbacks(reader, global_def_reader, global_def_callbacks, &locations);
    OTF2_GlobalDefReaderCallbacks_Delete(global_def_callbacks);

    uint64_t definitions_read = 0;
    OTF2_Reader_ReadAllGlobalDefinitions(reader, global_def_reader, &definitions_read);

    for (auto loc_ref : locations) {
        OTF2_Reader_SelectLocation(reader, loc_ref);
    }

    bool open_def_ok = (OTF2_Reader_OpenDefFiles(reader) == OTF2_SUCCESS);
    ASSERT_EQ(OTF2_Reader_OpenEvtFiles(reader), OTF2_SUCCESS);

    for (auto loc_ref : locations) {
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

    EventAttributesRecord record;
    OTF2_GlobalEvtReaderCallbacks *evt_callbacks = OTF2_GlobalEvtReaderCallbacks_New();
    OTF2_GlobalEvtReaderCallbacks_SetThreadTaskCreateCallback(evt_callbacks, &on_thread_task_create);
    OTF2_Reader_RegisterGlobalEvtCallbacks(reader, global_evt_reader, evt_callbacks, &record);
    OTF2_GlobalEvtReaderCallbacks_Delete(evt_callbacks);

    uint64_t events_read = 0;
    OTF2_Reader_ReadAllGlobalEvents(reader, global_evt_reader, &events_read);

    OTF2_Reader_CloseGlobalEvtReader(reader, global_evt_reader);
    OTF2_Reader_CloseEvtFiles(reader);
    OTF2_Reader_Close(reader);

    ASSERT_TRUE(record.event_received);

    // 5. Expand EVENT_REQUIRES_ATTR to assert that attribute list contained each required attribute with correct type
    #define EVENT_TYPE EVENT_TYPE_task_create
    #define EVENT_REQUIRES_ATTR(attr_name, expected_type) \
        do { \
            auto it = record.attributes.find(attr_##attr_name); \
            ASSERT_TRUE(it != record.attributes.end()) << "Attribute not queried: " #attr_name; \
            EXPECT_TRUE(it->second.present) << "Missing required attribute: " #attr_name; \
            EXPECT_EQ(it->second.type, expected_type) << "Mismatched type for attribute: " #attr_name; \
        } while (0);
    #include "src/otter-trace/trace-event-required-attribute-defs.h"
    #undef EVENT_REQUIRES_ATTR
    #undef EVENT_TYPE
}

TEST_F(TraceTaskGraphEventAttributesTest, TaskBeginEventContainsRequiredAttributes) {
    // 1. Create dummy location
    trace_location_def_t *location = trace_new_location_definition(
        1, otter_thread_initial, OTF2_LOCATION_TYPE_CPU_THREAD, DEFAULT_LOCATION_GRP);
    ASSERT_NE(location, nullptr);

    // 2. Call trace_graph_event_task_begin
    unique_id_t encountering_task_id = 42;
    otter_src_ref_t start_ref = get_source_location_ref((otter_src_location_t){
        .file = "sample.c",
        .func = "sample_func",
        .line = 60
    });
    int tid = 0;

    trace_graph_event_task_begin(location, encountering_task_id, start_ref, tid);

    // Destroy location (writes definition to global def writer)
    trace_destroy_location(location);

    // 3. Finalise Otter trace archive
    bool final_ok = trace_finalise();
    ASSERT_TRUE(final_ok);

    // 4. Read the event back from the OTF2 archive
    OTF2_Reader *reader = OTF2_Reader_Open(anchor_path);
    ASSERT_NE(reader, nullptr);

    OTF2_Reader_SetSerialCollectiveCallbacks(reader);

    std::vector<OTF2_LocationRef> locations;
    OTF2_GlobalDefReader *global_def_reader = OTF2_Reader_GetGlobalDefReader(reader);
    ASSERT_NE(global_def_reader, nullptr);

    OTF2_GlobalDefReaderCallbacks *global_def_callbacks = OTF2_GlobalDefReaderCallbacks_New();
    OTF2_GlobalDefReaderCallbacks_SetLocationCallback(global_def_callbacks, &on_global_def_location);
    OTF2_Reader_RegisterGlobalDefCallbacks(reader, global_def_reader, global_def_callbacks, &locations);
    OTF2_GlobalDefReaderCallbacks_Delete(global_def_callbacks);

    uint64_t definitions_read = 0;
    OTF2_Reader_ReadAllGlobalDefinitions(reader, global_def_reader, &definitions_read);

    for (auto loc_ref : locations) {
        OTF2_Reader_SelectLocation(reader, loc_ref);
    }

    bool open_def_ok = (OTF2_Reader_OpenDefFiles(reader) == OTF2_SUCCESS);
    ASSERT_EQ(OTF2_Reader_OpenEvtFiles(reader), OTF2_SUCCESS);

    for (auto loc_ref : locations) {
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

    EventAttributesRecord record;
    OTF2_GlobalEvtReaderCallbacks *evt_callbacks = OTF2_GlobalEvtReaderCallbacks_New();
    OTF2_GlobalEvtReaderCallbacks_SetThreadTaskSwitchCallback(evt_callbacks, &on_thread_task_begin_and_end);
    OTF2_Reader_RegisterGlobalEvtCallbacks(reader, global_evt_reader, evt_callbacks, &record);
    OTF2_GlobalEvtReaderCallbacks_Delete(evt_callbacks);

    uint64_t events_read = 0;
    OTF2_Reader_ReadAllGlobalEvents(reader, global_evt_reader, &events_read);

    OTF2_Reader_CloseGlobalEvtReader(reader, global_evt_reader);
    OTF2_Reader_CloseEvtFiles(reader);
    OTF2_Reader_Close(reader);

    ASSERT_TRUE(record.event_received);

    // 5. Expand EVENT_REQUIRES_ATTR to assert that attribute list contained each required attribute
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
    // 1. Create dummy location
    trace_location_def_t *location = trace_new_location_definition(
        1, otter_thread_initial, OTF2_LOCATION_TYPE_CPU_THREAD, DEFAULT_LOCATION_GRP);
    ASSERT_NE(location, nullptr);

    // 2. Call trace_graph_event_task_end
    unique_id_t encountering_task_id = 42;
    otter_src_ref_t end_ref = get_source_location_ref((otter_src_location_t){
        .file = "sample.c",
        .func = "sample_func",
        .line = 70
    });
    int tid = 0;

    trace_graph_event_task_end(location, encountering_task_id, end_ref, tid);

    // Destroy location (writes definition to global def writer)
    trace_destroy_location(location);

    // 3. Finalise Otter trace archive
    bool final_ok = trace_finalise();
    ASSERT_TRUE(final_ok);

    // 4. Read the event back from the OTF2 archive
    OTF2_Reader *reader = OTF2_Reader_Open(anchor_path);
    ASSERT_NE(reader, nullptr);

    OTF2_Reader_SetSerialCollectiveCallbacks(reader);

    std::vector<OTF2_LocationRef> locations;
    OTF2_GlobalDefReader *global_def_reader = OTF2_Reader_GetGlobalDefReader(reader);
    ASSERT_NE(global_def_reader, nullptr);

    OTF2_GlobalDefReaderCallbacks *global_def_callbacks = OTF2_GlobalDefReaderCallbacks_New();
    OTF2_GlobalDefReaderCallbacks_SetLocationCallback(global_def_callbacks, &on_global_def_location);
    OTF2_Reader_RegisterGlobalDefCallbacks(reader, global_def_reader, global_def_callbacks, &locations);
    OTF2_GlobalDefReaderCallbacks_Delete(global_def_callbacks);

    uint64_t definitions_read = 0;
    OTF2_Reader_ReadAllGlobalDefinitions(reader, global_def_reader, &definitions_read);

    for (auto loc_ref : locations) {
        OTF2_Reader_SelectLocation(reader, loc_ref);
    }

    bool open_def_ok = (OTF2_Reader_OpenDefFiles(reader) == OTF2_SUCCESS);
    ASSERT_EQ(OTF2_Reader_OpenEvtFiles(reader), OTF2_SUCCESS);

    for (auto loc_ref : locations) {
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

    EventAttributesRecord record;
    OTF2_GlobalEvtReaderCallbacks *evt_callbacks = OTF2_GlobalEvtReaderCallbacks_New();
    OTF2_GlobalEvtReaderCallbacks_SetThreadTaskSwitchCallback(evt_callbacks, &on_thread_task_begin_and_end);
    OTF2_Reader_RegisterGlobalEvtCallbacks(reader, global_evt_reader, evt_callbacks, &record);
    OTF2_GlobalEvtReaderCallbacks_Delete(evt_callbacks);

    uint64_t events_read = 0;
    OTF2_Reader_ReadAllGlobalEvents(reader, global_evt_reader, &events_read);

    OTF2_Reader_CloseGlobalEvtReader(reader, global_evt_reader);
    OTF2_Reader_CloseEvtFiles(reader);
    OTF2_Reader_Close(reader);

    ASSERT_TRUE(record.event_received);

    // 5. Expand EVENT_REQUIRES_ATTR to assert that attribute list contained each required attribute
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
    // 1. Create dummy location
    trace_location_def_t *location = trace_new_location_definition(
        1, otter_thread_initial, OTF2_LOCATION_TYPE_CPU_THREAD, DEFAULT_LOCATION_GRP);
    ASSERT_NE(location, nullptr);

    // 2. Call trace_graph_synchronise_tasks with enter endpoint
    unique_id_t encountering_task_id = 42;
    trace_sync_region_attr_t sync_attr = {
        .type = otter_sync_region_taskwait,
        .sync_descendant_tasks = true,
        .encountering_task_id = encountering_task_id,
        .mode = otter_sync_children
    };
    otter_src_ref_t sync_ref = get_source_location_ref((otter_src_location_t){
        .file = "sample.c",
        .func = "sample_func",
        .line = 80
    });
    int tid = 0;

    trace_graph_synchronise_tasks(location, encountering_task_id, sync_attr, otter_endpoint_enter, sync_ref, tid);

    // Destroy location (writes definition to global def writer)
    trace_destroy_location(location);

    // 3. Finalise Otter trace archive
    bool final_ok = trace_finalise();
    ASSERT_TRUE(final_ok);

    // 4. Read the event back from the OTF2 archive
    OTF2_Reader *reader = OTF2_Reader_Open(anchor_path);
    ASSERT_NE(reader, nullptr);

    OTF2_Reader_SetSerialCollectiveCallbacks(reader);

    std::vector<OTF2_LocationRef> locations;
    OTF2_GlobalDefReader *global_def_reader = OTF2_Reader_GetGlobalDefReader(reader);
    ASSERT_NE(global_def_reader, nullptr);

    OTF2_GlobalDefReaderCallbacks *global_def_callbacks = OTF2_GlobalDefReaderCallbacks_New();
    OTF2_GlobalDefReaderCallbacks_SetLocationCallback(global_def_callbacks, &on_global_def_location);
    OTF2_Reader_RegisterGlobalDefCallbacks(reader, global_def_reader, global_def_callbacks, &locations);
    OTF2_GlobalDefReaderCallbacks_Delete(global_def_callbacks);

    uint64_t definitions_read = 0;
    OTF2_Reader_ReadAllGlobalDefinitions(reader, global_def_reader, &definitions_read);

    for (auto loc_ref : locations) {
        OTF2_Reader_SelectLocation(reader, loc_ref);
    }

    bool open_def_ok = (OTF2_Reader_OpenDefFiles(reader) == OTF2_SUCCESS);
    ASSERT_EQ(OTF2_Reader_OpenEvtFiles(reader), OTF2_SUCCESS);

    for (auto loc_ref : locations) {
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

    EventAttributesRecord record;
    OTF2_GlobalEvtReaderCallbacks *evt_callbacks = OTF2_GlobalEvtReaderCallbacks_New();
    OTF2_GlobalEvtReaderCallbacks_SetEnterCallback(evt_callbacks, &on_thread_synchronise_tasks);
    OTF2_Reader_RegisterGlobalEvtCallbacks(reader, global_evt_reader, evt_callbacks, &record);
    OTF2_GlobalEvtReaderCallbacks_Delete(evt_callbacks);

    uint64_t events_read = 0;
    OTF2_Reader_ReadAllGlobalEvents(reader, global_evt_reader, &events_read);

    OTF2_Reader_CloseGlobalEvtReader(reader, global_evt_reader);
    OTF2_Reader_CloseEvtFiles(reader);
    OTF2_Reader_Close(reader);

    ASSERT_TRUE(record.event_received);

    // 5. Expand EVENT_REQUIRES_ATTR to assert that attribute list contained each required attribute with correct type
    #define EVENT_TYPE EVENT_TYPE_synchronise_tasks
    #define EVENT_REQUIRES_ATTR(attr_name, expected_type) \
        do { \
            auto it = record.attributes.find(attr_##attr_name); \
            ASSERT_TRUE(it != record.attributes.end()) << "Attribute not queried: " #attr_name; \
            EXPECT_TRUE(it->second.present) << "Missing required attribute: " #attr_name; \
            EXPECT_EQ(it->second.type, expected_type) << "Mismatched type for attribute: " #attr_name; \
        } while (0);
    #include "src/otter-trace/trace-event-required-attribute-defs.h"
    #undef EVENT_REQUIRES_ATTR
    #undef EVENT_TYPE
}
