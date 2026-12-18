#include "otter_region_e2e_tests.h"

using namespace otter_test;

TEST(OtterRegionE2ETestMacrosRegionStartEnd, RegionMacrosWriteDefinitionsInTraceFile) {
    TempTraceSession session("region_macros_in_trace_file");
    {
        OTTER_REGION_START();
        OTTER_REGION_END();
    }
    otterTraceInitialise(__FILE__, __func__, __LINE__);
    EXPECT_EQ(otterRegionCount(), 1u);
    otterTraceFinalise(__FILE__, __func__, __LINE__);
    GlobalDefsRecord defs = read_global_defs(session.anchor_path());
    ASSERT_EQ(defs.regions.size(), 1u);
}

