#pragma once

#include <gtest/gtest.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <unistd.h>

#include <otf2/otf2.h>

#include "api/otter-task-graph/otter-task-graph-user.h"
#include "otf2_region_test_helpers.hpp"

extern "C" {
#include "public/otter-environment-variables.h"
}

namespace otter_test {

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

inline void verify_region_record(const GlobalDefsRecord &defs,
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

inline const Otf2RegionRecord *find_region_by_id(const GlobalDefsRecord &defs,
                                                 uint32_t expected_self) {
    for (const auto &rec : defs.regions) {
        if (rec.self == expected_self) {
            return &rec;
        }
    }
    return nullptr;
}

inline void expect_monotonic_pair_from_zero(uint32_t id_a, uint32_t id_b) {
    EXPECT_NE(id_a, id_b);
    EXPECT_LT(id_a, 2u);
    EXPECT_LT(id_b, 2u);
}

} // namespace otter_test

