#ifndef OTTER_TEST_OTF2_REGION_TEST_HELPERS_HPP
#define OTTER_TEST_OTF2_REGION_TEST_HELPERS_HPP

#include <gtest/gtest.h>

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include <otf2/otf2.h>

namespace otter_test {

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
    std::vector<std::pair<OTF2_StringRef, std::string>> string_entries;
    std::vector<Otf2RegionRecord> regions;
};

inline OTF2_CallbackCode on_global_def_string(void *userData,
                                              OTF2_StringRef self,
                                              const char *string) {
    auto *defs = static_cast<GlobalDefsRecord *>(userData);
    defs->strings[self] = string;
    defs->string_entries.push_back(std::make_pair(self, std::string(string)));
    return OTF2_CALLBACK_SUCCESS;
}

inline OTF2_CallbackCode on_global_def_region(void *userData,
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

inline GlobalDefsRecord read_global_defs(const char *anchor_path) {
    GlobalDefsRecord defs;
    OTF2_Reader *reader = OTF2_Reader_Open(anchor_path);
    EXPECT_NE(reader, nullptr) << "Failed to open anchor: "
                               << (anchor_path != nullptr ? anchor_path : "(null)");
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

inline GlobalDefsRecord read_global_defs(const std::string &anchor_path) {
    return read_global_defs(anchor_path.c_str());
}

} // namespace otter_test

#endif // OTTER_TEST_OTF2_REGION_TEST_HELPERS_HPP
