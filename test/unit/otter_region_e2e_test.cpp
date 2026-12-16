#include <gtest/gtest.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <unistd.h>
#include <vector>

#include <otf2/otf2.h>

#include "api/otter-task-graph/otter-task-graph-user.h"

extern "C" {
#include "public/otter-environment-variables.h"
}

namespace {

// Static Region Definitions registered via the single custom ELF section
// otter_region_def_tags using C++11-valid aggregate initialisers.
static otter_region_def_t g_region_alpha = {
    "src/compute_alpha.c",
    "compute_alpha",
    12u,
    0u,
    OTTER_REGION_ID_UNDEFINED
};
static const otter_region_tag_t g_tag_alpha = {
    &g_region_alpha,
    48u
};
static const otter_region_tag_t *const g_tag_ptr_alpha
    OTTER_SECTION_ATTR("otter_region_def_tags", const otter_region_tag_t *) = &g_tag_alpha;

static otter_region_def_t g_region_beta = {
    "src/compute_beta.c",
    "compute_beta",
    105u,
    0u,
    OTTER_REGION_ID_UNDEFINED
};
static const otter_region_tag_t g_tag_beta = {
    &g_region_beta,
    142u
};
static const otter_region_tag_t *const g_tag_ptr_beta
    OTTER_SECTION_ATTR("otter_region_def_tags", const otter_region_tag_t *) = &g_tag_beta;

class TempTraceSession {
public:
    explicit TempTraceSession(const char *name) : trace_name_(name) {
        char tmpl[] = "/tmp/otter_region_e2e_XXXXXX";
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

struct Otf2RegionRecord {
    OTF2_RegionRef self;
    OTF2_StringRef name;
    OTF2_StringRef canonical_name;
    OTF2_StringRef description;
    OTF2_RegionRole role;
    OTF2_Paradigm paradigm;
    OTF2_RegionFlag flags;
    OTF2_StringRef source_file;
    uint32_t begin_line;
    uint32_t end_line;
};

struct GlobalDefsRecord {
    std::map<OTF2_StringRef, std::string> strings;
    std::vector<Otf2RegionRecord> regions;
};

OTF2_CallbackCode on_global_def_string(void *userData,
                                       OTF2_StringRef self,
                                       const char *str) {
    auto *defs = static_cast<GlobalDefsRecord *>(userData);
    defs->strings[self] = str;
    return OTF2_CALLBACK_SUCCESS;
}

OTF2_CallbackCode on_global_def_region(void *userData,
                                       OTF2_RegionRef self,
                                       OTF2_StringRef name,
                                       OTF2_StringRef canonicalName,
                                       OTF2_StringRef description,
                                       OTF2_RegionRole regionRole,
                                       OTF2_Paradigm paradigm,
                                       OTF2_RegionFlag regionFlags,
                                       OTF2_StringRef sourceFile,
                                       uint32_t beginLineNumber,
                                       uint32_t endLineNumber) {
    auto *defs = static_cast<GlobalDefsRecord *>(userData);
    Otf2RegionRecord rec = {
        self,
        name,
        canonicalName,
        description,
        regionRole,
        paradigm,
        regionFlags,
        sourceFile,
        beginLineNumber,
        endLineNumber
    };
    defs->regions.push_back(rec);
    return OTF2_CALLBACK_SUCCESS;
}

GlobalDefsRecord read_global_defs(const std::string &anchor_path) {
    GlobalDefsRecord defs;
    OTF2_Reader *reader = OTF2_Reader_Open(anchor_path.c_str());
    EXPECT_NE(reader, nullptr) << "Failed to open anchor: " << anchor_path;
    if (reader == nullptr) {
        return defs;
    }

    OTF2_Reader_SetSerialCollectiveCallbacks(reader);
    OTF2_GlobalDefReader *gdr = OTF2_Reader_GetGlobalDefReader(reader);
    OTF2_GlobalDefReaderCallbacks *cbs = OTF2_GlobalDefReaderCallbacks_New();
    OTF2_GlobalDefReaderCallbacks_SetStringCallback(cbs, &on_global_def_string);
    OTF2_GlobalDefReaderCallbacks_SetRegionCallback(cbs, &on_global_def_region);
    OTF2_Reader_RegisterGlobalDefCallbacks(reader, gdr, cbs, &defs);
    OTF2_GlobalDefReaderCallbacks_Delete(cbs);

    uint64_t defs_read = 0;
    EXPECT_EQ(OTF2_Reader_ReadAllGlobalDefinitions(reader, gdr, &defs_read), OTF2_SUCCESS);
    EXPECT_EQ(OTF2_Reader_Close(reader), OTF2_SUCCESS);
    return defs;
}

void verify_region_record(const GlobalDefsRecord &defs,
                          const Otf2RegionRecord &rec,
                          uint32_t expected_self,
                          const char *expected_func,
                          const char *expected_file,
                          uint32_t expected_start_line,
                          uint32_t expected_end_line) {
    EXPECT_EQ(rec.self, expected_self);
    EXPECT_EQ(rec.canonical_name, rec.name);
    EXPECT_EQ(rec.role, OTF2_REGION_ROLE_CODE);
    EXPECT_EQ(rec.paradigm, OTF2_PARADIGM_USER);
    EXPECT_EQ(rec.flags, OTF2_REGION_FLAG_NONE);
    EXPECT_EQ(rec.begin_line, expected_start_line);
    EXPECT_EQ(rec.end_line, expected_end_line);

    ASSERT_NE(defs.strings.find(rec.name), defs.strings.end());
    ASSERT_NE(defs.strings.find(rec.canonical_name), defs.strings.end());
    ASSERT_NE(defs.strings.find(rec.description), defs.strings.end());
    ASSERT_NE(defs.strings.find(rec.source_file), defs.strings.end());

    EXPECT_EQ(defs.strings.at(rec.name), expected_func);
    EXPECT_EQ(defs.strings.at(rec.canonical_name), expected_func);
    EXPECT_EQ(defs.strings.at(rec.description), "application code");
    EXPECT_EQ(defs.strings.at(rec.source_file), expected_file);
}

TEST(OtterRegionE2ETest, StaticRegionDefsPopulateOnInitialiseAndResetOnFinalise) {
    EXPECT_EQ(OTTER_REGION_ID_UNDEFINED, UINT32_MAX);

    EXPECT_EQ(g_region_alpha.id, OTTER_REGION_ID_UNDEFINED);
    EXPECT_EQ(g_region_beta.id, OTTER_REGION_ID_UNDEFINED);

    TempTraceSession session("region_lifecycle");

    otterTraceInitialise(__FILE__, __func__, __LINE__);

    EXPECT_EQ(g_region_alpha.end_line, 48u);
    EXPECT_EQ(g_region_beta.end_line, 142u);
    EXPECT_EQ(g_region_alpha.id, 0u);
    EXPECT_EQ(g_region_beta.id, 1u);

    otterTraceFinalise(__FILE__, __func__, __LINE__);

    EXPECT_EQ(g_region_alpha.id, OTTER_REGION_ID_UNDEFINED);
    EXPECT_EQ(g_region_beta.id, OTTER_REGION_ID_UNDEFINED);

    EXPECT_STREQ(g_region_alpha.file, "src/compute_alpha.c");
    EXPECT_STREQ(g_region_alpha.func, "compute_alpha");
    EXPECT_EQ(g_region_alpha.start_line, 12u);

    EXPECT_STREQ(g_region_beta.file, "src/compute_beta.c");
    EXPECT_STREQ(g_region_beta.func, "compute_beta");
    EXPECT_EQ(g_region_beta.start_line, 105u);
}

TEST(OtterRegionE2ETest, FinaliseWritesAllOtf2RegionGlobalDefinitionFields) {
    TempTraceSession session("region_otf2_readback");

    otterTraceInitialise(__FILE__, __func__, __LINE__);
    uint32_t alpha_id = g_region_alpha.id;
    uint32_t beta_id = g_region_beta.id;
    otterTraceFinalise(__FILE__, __func__, __LINE__);

    GlobalDefsRecord defs = read_global_defs(session.anchor_path());
    ASSERT_EQ(defs.regions.size(), 2u);

    verify_region_record(defs, defs.regions[0], alpha_id, "compute_alpha", "src/compute_alpha.c", 12u, 48u);
    verify_region_record(defs, defs.regions[1], beta_id, "compute_beta", "src/compute_beta.c", 105u, 142u);
}

TEST(OtterRegionE2ETest, ConsecutiveSessionsReassignIdsFromZeroWithoutBleed) {
    auto run_and_verify_session = [](const char *session_name) {
        EXPECT_EQ(g_region_alpha.id, OTTER_REGION_ID_UNDEFINED);
        EXPECT_EQ(g_region_beta.id, OTTER_REGION_ID_UNDEFINED);

        TempTraceSession session(session_name);

        otterTraceInitialise(__FILE__, __func__, __LINE__);
        EXPECT_EQ(g_region_alpha.id, 0u);
        EXPECT_EQ(g_region_beta.id, 1u);
        EXPECT_EQ(g_region_alpha.end_line, 48u);
        EXPECT_EQ(g_region_beta.end_line, 142u);
        otterTraceFinalise(__FILE__, __func__, __LINE__);

        EXPECT_EQ(g_region_alpha.id, OTTER_REGION_ID_UNDEFINED);
        EXPECT_EQ(g_region_beta.id, OTTER_REGION_ID_UNDEFINED);

        GlobalDefsRecord defs = read_global_defs(session.anchor_path());
        ASSERT_EQ(defs.regions.size(), 2u);
        verify_region_record(defs, defs.regions[0], 0u, "compute_alpha", "src/compute_alpha.c", 12u, 48u);
        verify_region_record(defs, defs.regions[1], 1u, "compute_beta", "src/compute_beta.c", 105u, 142u);
    };

    run_and_verify_session("region_session_1");
    run_and_verify_session("region_session_2");
}

} // namespace
