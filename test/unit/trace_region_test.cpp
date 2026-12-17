#include <gtest/gtest.h>
#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unistd.h>
#include <otf2/otf2.h>

#include "otf2_region_test_helpers.hpp"

extern "C" {
#include "public/otter-common.h"
#include "public/otter-trace/strings.h"
#include "public/otter-trace/trace-initialise.h"
#include "public/otter-trace/trace-region.h"
#include "src/otter-trace/trace-region.h"
}

namespace {

using otter_test::GlobalDefsRecord;
using otter_test::Otf2RegionRecord;
using otter_test::read_global_defs;

struct TraceSession {
    char temp_dir[128];
    char archive_name[64];
    char anchor_path[256];
    trace_state_t *state;

    TraceSession() : state(nullptr) {
        temp_dir[0] = '\0';
        strncpy(archive_name, "region_test", sizeof(archive_name) - 1);
        archive_name[sizeof(archive_name) - 1] = '\0';
        anchor_path[0] = '\0';
    }

    ~TraceSession() {
        if (state != nullptr) {
            trace_finalise(state, nullptr, 0);
            state = nullptr;
        }
        if (temp_dir[0] != '\0') {
            char rm_cmd[256];
            snprintf(rm_cmd, sizeof(rm_cmd), "rm -rf %s", temp_dir);
            int ret = system(rm_cmd);
            (void)ret;
        }
    }

    void Start(const char *name = "region_test") {
        strncpy(temp_dir, "/tmp/otter_region_test_XXXXXX", sizeof(temp_dir) - 1);
        temp_dir[sizeof(temp_dir) - 1] = '\0';
        ASSERT_NE(mkdtemp(temp_dir), nullptr);

        strncpy(archive_name, name, sizeof(archive_name) - 1);
        archive_name[sizeof(archive_name) - 1] = '\0';

        char host[HOST_NAME_MAX + 1] = {0};
        gethostname(host, HOST_NAME_MAX);

        otter_opt_t opt = {
            host,
            archive_name,
            temp_dir,
            nullptr,
            false,
            otter_event_model_task_graph
        };

        state = trace_initialise(&opt);
        ASSERT_NE(state, nullptr);
        ASSERT_NE(opt.archive_name, nullptr);
        snprintf(anchor_path, sizeof(anchor_path), "%s/%s/%s.otf2",
                 temp_dir, opt.archive_name, opt.archive_name);
    }

    void Finalise() {
        ASSERT_NE(state, nullptr);
        ASSERT_TRUE(trace_finalise(state, nullptr, 0));
        state = nullptr;
    }
};

} // namespace

TEST(TraceRegionTest, GetStringRefMapsNullAndEmptyStringToUndefinedWithoutDuplicates) {
    TraceSession session;
    session.Start("string_ref_empty");

    EXPECT_EQ(OTTER_STRING_UNDEFINED, 0u);
    EXPECT_EQ(get_string_ref(session.state, ""), OTTER_STRING_UNDEFINED);
    EXPECT_EQ(get_string_ref(session.state, nullptr), OTTER_STRING_UNDEFINED);

    otter_string_ref_t label_ref = get_string_ref(session.state, "valid_label");
    EXPECT_NE(label_ref, OTTER_STRING_UNDEFINED);

    session.Finalise();

    GlobalDefsRecord defs = read_global_defs(session.anchor_path);
    ASSERT_NE(defs.strings.find(OTTER_STRING_UNDEFINED), defs.strings.end());
    EXPECT_EQ(defs.strings[OTTER_STRING_UNDEFINED], "");

    int empty_string_count = 0;
    for (const auto &entry : defs.string_entries) {
        if (entry.second.empty()) {
            empty_string_count++;
        }
    }
    EXPECT_EQ(empty_string_count, 1);

    ASSERT_NE(defs.strings.find(label_ref), defs.strings.end());
    EXPECT_EQ(defs.strings[label_ref], "valid_label");
}

TEST(TraceRegionTest, AllocatesMonotonicRegionRefsStartingAtZeroAndResetsAcrossSessions) {
    EXPECT_EQ(OTTER_REGION_UNDEFINED, UINT32_MAX);
    EXPECT_EQ(OTTER_STRING_UNDEFINED, 0u);

    TraceSession session1;
    session1.Start("region_refs_session1");
    otter_region_ref_t r1_0 = trace_get_unique_region_ref(session1.state);
    otter_region_ref_t r1_1 = trace_get_unique_region_ref(session1.state);
    otter_region_ref_t r1_2 = trace_get_unique_region_ref(session1.state);
    EXPECT_EQ(r1_0, 0u);
    EXPECT_EQ(r1_1, 1u);
    EXPECT_EQ(r1_2, 2u);
    session1.Finalise();

    TraceSession session2;
    session2.Start("region_refs_session2");
    otter_region_ref_t r2_0 = trace_get_unique_region_ref(session2.state);
    otter_region_ref_t r2_1 = trace_get_unique_region_ref(session2.state);
    EXPECT_EQ(r2_0, 0u);
    EXPECT_EQ(r2_1, 1u);
    session2.Finalise();
}

TEST(TraceRegionTest, WriteRegionDefinitionRejectsInvalidInputs) {
    TraceSession session;
    session.Start("region_invalid_inputs");

    trace_region_def_t valid_def = {
        0u,
        OTTER_STRING_UNDEFINED,
        OTTER_STRING_UNDEFINED,
        OTTER_STRING_UNDEFINED,
        OTTER_STRING_UNDEFINED,
        10u,
        20u
    };
    EXPECT_FALSE(trace_write_region_definition(nullptr, &valid_def));
    EXPECT_FALSE(trace_write_region_definition(session.state, nullptr));

    trace_region_def_t undefined_ref_def = {
        OTTER_REGION_UNDEFINED,
        OTTER_STRING_UNDEFINED,
        OTTER_STRING_UNDEFINED,
        OTTER_STRING_UNDEFINED,
        OTTER_STRING_UNDEFINED,
        10u,
        20u
    };
    EXPECT_FALSE(trace_write_region_definition(session.state, &undefined_ref_def));

    session.Finalise();

    GlobalDefsRecord defs = read_global_defs(session.anchor_path);
    EXPECT_TRUE(defs.regions.empty());
}

TEST(TraceRegionTest, WriteRegionDefinitionRecordsAllFieldsInOtf2Archive) {
    TraceSession session;
    session.Start("region_write_readback");

    otter_region_ref_t ref0 = trace_get_unique_region_ref(session.state);
    otter_string_ref_t name0 = get_string_ref(session.state, "compute_kernel");
    otter_string_ref_t canonical0 = get_string_ref(session.state, "compute_kernel_canonical");
    otter_string_ref_t desc0 = get_string_ref(session.state, "application code");
    otter_string_ref_t file0 = get_string_ref(session.state, "/src/kernel.c");

    trace_region_def_t def0 = {
        ref0,
        name0,
        canonical0,
        desc0,
        file0,
        42u,
        88u
    };
    EXPECT_TRUE(trace_write_region_definition(session.state, &def0));

    otter_region_ref_t ref1 = trace_get_unique_region_ref(session.state);
    otter_string_ref_t name1 = get_string_ref(session.state, "helper_fn");
    otter_string_ref_t desc1 = get_string_ref(session.state, nullptr);
    otter_string_ref_t file1 = get_string_ref(session.state, "");

    trace_region_def_t def1 = {
        ref1,
        name1,
        name1,
        desc1,
        file1,
        10u,
        25u
    };
    EXPECT_TRUE(trace_write_region_definition(session.state, &def1));

    session.Finalise();

    GlobalDefsRecord defs = read_global_defs(session.anchor_path);
    ASSERT_EQ(defs.regions.size(), 2u);

    const Otf2RegionRecord &r0 = defs.regions[0];
    EXPECT_EQ(r0.self, 0u);
    EXPECT_EQ(r0.name, name0);
    EXPECT_EQ(r0.canonical_name, canonical0);
    EXPECT_EQ(r0.description, desc0);
    EXPECT_EQ(r0.role, OTF2_REGION_ROLE_CODE);
    EXPECT_EQ(r0.paradigm, OTF2_PARADIGM_USER);
    EXPECT_EQ(r0.flags, OTF2_REGION_FLAG_NONE);
    EXPECT_EQ(r0.source_file, file0);
    EXPECT_EQ(r0.begin_line, 42u);
    EXPECT_EQ(r0.end_line, 88u);

    ASSERT_NE(defs.strings.find(r0.name), defs.strings.end());
    ASSERT_NE(defs.strings.find(r0.canonical_name), defs.strings.end());
    ASSERT_NE(defs.strings.find(r0.description), defs.strings.end());
    ASSERT_NE(defs.strings.find(r0.source_file), defs.strings.end());
    EXPECT_EQ(defs.strings[r0.name], "compute_kernel");
    EXPECT_EQ(defs.strings[r0.canonical_name], "compute_kernel_canonical");
    EXPECT_EQ(defs.strings[r0.description], "application code");
    EXPECT_EQ(defs.strings[r0.source_file], "/src/kernel.c");

    const Otf2RegionRecord &r1 = defs.regions[1];
    EXPECT_EQ(r1.self, 1u);
    EXPECT_EQ(r1.name, name1);
    EXPECT_EQ(r1.canonical_name, name1);
    EXPECT_EQ(r1.description, OTTER_STRING_UNDEFINED);
    EXPECT_EQ(r1.role, OTF2_REGION_ROLE_CODE);
    EXPECT_EQ(r1.paradigm, OTF2_PARADIGM_USER);
    EXPECT_EQ(r1.flags, OTF2_REGION_FLAG_NONE);
    EXPECT_EQ(r1.source_file, OTTER_STRING_UNDEFINED);
    EXPECT_EQ(r1.begin_line, 10u);
    EXPECT_EQ(r1.end_line, 25u);

    ASSERT_NE(defs.strings.find(r1.name), defs.strings.end());
    ASSERT_NE(defs.strings.find(r1.description), defs.strings.end());
    ASSERT_NE(defs.strings.find(r1.source_file), defs.strings.end());
    EXPECT_EQ(defs.strings[r1.name], "helper_fn");
    EXPECT_EQ(defs.strings[r1.description], "");
    EXPECT_EQ(defs.strings[r1.source_file], "");
}

#if !defined(NDEBUG)
TEST(TraceRegionDeathTest, GetUniqueRegionRefAssertsNonNullState) {
    EXPECT_DEATH({ trace_get_unique_region_ref(nullptr); }, ".*");
}
#endif
