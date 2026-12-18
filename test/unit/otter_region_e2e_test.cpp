#include "otter_region_e2e_tests.h"

using namespace otter_test;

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
OTTER_ELF_REGION_DEF(&g_tag_alpha);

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
OTTER_ELF_REGION_DEF(&g_tag_beta);

TEST(OtterRegionE2ETest, StaticRegionDefsPopulateOnInitialiseAndResetOnFinalise) {
    EXPECT_EQ(OTTER_REGION_ID_UNDEFINED, UINT32_MAX);

    EXPECT_EQ(g_region_alpha.id, OTTER_REGION_ID_UNDEFINED);
    EXPECT_EQ(g_region_beta.id, OTTER_REGION_ID_UNDEFINED);

    TempTraceSession session("region_lifecycle");

    otterTraceInitialise(__FILE__, __func__, __LINE__);

    EXPECT_EQ(g_region_alpha.end_line, 48u);
    EXPECT_EQ(g_region_beta.end_line, 142u);
    expect_monotonic_pair_from_zero(g_region_alpha.id, g_region_beta.id);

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
    expect_monotonic_pair_from_zero(alpha_id, beta_id);
    otterTraceFinalise(__FILE__, __func__, __LINE__);

    GlobalDefsRecord defs = read_global_defs(session.anchor_path());
    ASSERT_EQ(defs.regions.size(), 2u);

    const Otf2RegionRecord *alpha_rec = find_region_by_id(defs, alpha_id);
    const Otf2RegionRecord *beta_rec = find_region_by_id(defs, beta_id);
    ASSERT_NE(alpha_rec, nullptr);
    ASSERT_NE(beta_rec, nullptr);

    verify_region_record(defs, *alpha_rec, alpha_id, "compute_alpha", "src/compute_alpha.c", 12u, 48u);
    verify_region_record(defs, *beta_rec, beta_id, "compute_beta", "src/compute_beta.c", 105u, 142u);
}

TEST(OtterRegionE2ETest, ConsecutiveSessionsReassignIdsFromZeroWithoutBleed) {
    auto run_and_verify_session = [](const char *session_name) {
        EXPECT_EQ(g_region_alpha.id, OTTER_REGION_ID_UNDEFINED);
        EXPECT_EQ(g_region_beta.id, OTTER_REGION_ID_UNDEFINED);

        TempTraceSession session(session_name);

        otterTraceInitialise(__FILE__, __func__, __LINE__);
        uint32_t alpha_id = g_region_alpha.id;
        uint32_t beta_id = g_region_beta.id;
        expect_monotonic_pair_from_zero(alpha_id, beta_id);
        EXPECT_EQ(g_region_alpha.end_line, 48u);
        EXPECT_EQ(g_region_beta.end_line, 142u);
        otterTraceFinalise(__FILE__, __func__, __LINE__);

        EXPECT_EQ(g_region_alpha.id, OTTER_REGION_ID_UNDEFINED);
        EXPECT_EQ(g_region_beta.id, OTTER_REGION_ID_UNDEFINED);

        GlobalDefsRecord defs = read_global_defs(session.anchor_path());
        ASSERT_EQ(defs.regions.size(), 2u);

        const Otf2RegionRecord *alpha_rec = find_region_by_id(defs, alpha_id);
        const Otf2RegionRecord *beta_rec = find_region_by_id(defs, beta_id);
        ASSERT_NE(alpha_rec, nullptr);
        ASSERT_NE(beta_rec, nullptr);

        verify_region_record(defs, *alpha_rec, alpha_id, "compute_alpha", "src/compute_alpha.c", 12u, 48u);
        verify_region_record(defs, *beta_rec, beta_id, "compute_beta", "src/compute_beta.c", 105u, 142u);
    };

    run_and_verify_session("region_session_1");
    run_and_verify_session("region_session_2");
}

