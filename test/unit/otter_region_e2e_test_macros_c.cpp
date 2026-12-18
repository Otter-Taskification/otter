#include "otter_region_e2e_test_macros_c_tu.h"
#include "otter_region_e2e_tests.h"

using namespace otter_test;

namespace {

const Otf2RegionRecord *find_region_by_name(const GlobalDefsRecord &defs, const char *name) {
    for (const auto &rec : defs.regions) {
        auto it = defs.strings.find(rec.name);
        if (it != defs.strings.end() && it->second == name) {
            return &rec;
        }
    }
    return nullptr;
}

void run_and_verify_c_macro_session(const char *session_name) {
    TempTraceSession session(session_name);

    c_expected_region_t region_expected = {};
    c_expected_region_t task_expected = {};

    otterTraceInitialise(__FILE__, __func__, __LINE__);
    EXPECT_EQ(otterRegionCount(), 2u);
    c_annotated_region(&region_expected);
    c_annotated_task(&task_expected);
    otterTraceFinalise(__FILE__, __func__, __LINE__);

    GlobalDefsRecord defs = read_global_defs(session.anchor_path());
    ASSERT_EQ(defs.regions.size(), 2u);

    const Otf2RegionRecord *rec_region = find_region_by_name(defs, region_expected.func);
    const Otf2RegionRecord *rec_task = find_region_by_name(defs, task_expected.func);
    ASSERT_NE(rec_region, nullptr);
    ASSERT_NE(rec_task, nullptr);

    expect_monotonic_pair_from_zero(rec_region->self, rec_task->self);

    verify_region_record(defs, *rec_region, rec_region->self, region_expected.func,
                         region_expected.file, region_expected.start_line,
                         region_expected.end_line);
    verify_region_record(defs, *rec_task, rec_task->self, task_expected.func,
                         task_expected.file, task_expected.start_line,
                         task_expected.end_line);
}

} // namespace

TEST(OtterRegionE2ETestMacrosC, RegionAndTaskMacrosRecordValidOtf2DefinitionsAcrossSessions) {
    run_and_verify_c_macro_session("c_macros_session_1");
    run_and_verify_c_macro_session("c_macros_session_2");
}
