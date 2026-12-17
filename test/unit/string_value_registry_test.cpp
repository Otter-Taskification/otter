#include "public/types/string_value_registry.hpp"
#include <gtest/gtest.h>
#include <iostream>
#include <string>
#include <vector>

static uint32_t registry_label;
static int inserted;
static int deleted;
static bool called_with_nullptr;

labeller_context_fn mock_labeller;
labeller_context_fn mock_context_labeller;
string_registry_callback mock_deleter;
string_registry_callback mock_deleter_cstr_increments_int_ptr;
string_registry_callback mock_deleter_cstr_checks_called_with_nullptr;

namespace {
class TestStringRegistry : public testing::Test {
public:
  using key_type = std::string;
  using label_type = uint32_t;

protected:
  string_registry *r;
  string_registry *s;

  void SetUp() override {
    labeller_context_fn *labeller = &mock_labeller;
    r = string_registry_make(labeller, nullptr);
    s = nullptr;
    registry_label = 1;
    inserted = 0;
    deleted = 0;
    called_with_nullptr = false;
  }

  void SafeDelete(string_registry *&reg, string_registry_callback *callback,
                  void *data) {
    if (reg) {
      if (callback) {
        string_registry_apply(reg, callback, data);
      }
      string_registry_delete(reg);
      reg = nullptr;
    }
  }

  void TearDown() override {
    SafeDelete(r, nullptr, nullptr);
    SafeDelete(s, nullptr, nullptr);
    registry_label = 1;
    inserted = 0;
    deleted = 0;
    called_with_nullptr = false;
  }
};

} // namespace

uint32_t mock_labeller(void *context) {
  (void)context;
  inserted++;
  return registry_label++;
}

uint32_t mock_context_labeller(void *context) {
  auto *next_label = static_cast<uint32_t *>(context);
  inserted++;
  return (*next_label)++;
}

void mock_deleter(const char *key, uint32_t value, void *data) {
  (void)key;
  (void)value;
  (void)data;
  deleted++;
}

void mock_deleter_cstr_increments_int_ptr(const char *key, uint32_t label,
                                          void *data) {
  (void)label;
  auto value = static_cast<int *>(data);
  std::cerr << "mock_deleter_cstr(" << key << ")" << std::endl;
  deleted++;
  (*value)++;
}

void mock_deleter_cstr_checks_called_with_nullptr(const char *key,
                                                  uint32_t label, void *data) {
  (void)key;
  (void)label;
  if (data == nullptr) {
    called_with_nullptr = true;
  }
}

using TestStringRegistryDeath = TestStringRegistry;

/*** TESTS ***/

TEST_F(TestStringRegistry, IsNonNull) { ASSERT_NE(r, nullptr); }

TEST_F(TestStringRegistry, ForwardsContextToLabeller) {
  uint32_t next_label = 100;
  s = string_registry_make(mock_context_labeller, &next_label);
  ASSERT_EQ(string_registry_insert(s, "alpha"), 100u);
  ASSERT_EQ(string_registry_insert(s, "beta"), 101u);
  ASSERT_EQ(string_registry_insert(s, "alpha"), 100u);
  ASSERT_EQ(next_label, 102u);
}

TEST_F(TestStringRegistry, KeyIsLabelled) {
  const char *key = "foo";
  TestStringRegistry::label_type label = string_registry_insert(r, key);
  ASSERT_EQ(label, 1u);
}

TEST_F(TestStringRegistry, SameKeySameLabel) {
  const char *key = "foo";
  TestStringRegistry::label_type label1 = string_registry_insert(r, key);
  TestStringRegistry::label_type label2 = string_registry_insert(r, key);
  ASSERT_EQ(label1, label2);
}

TEST_F(TestStringRegistry, DiffKeyDiffLabel) {
  const char *key1 = "foo";
  const char *key2 = "bar";
  TestStringRegistry::label_type label1 = string_registry_insert(r, key1);
  TestStringRegistry::label_type label2 = string_registry_insert(r, key2);
  ASSERT_EQ(label1 + 1, label2);
}

TEST_F(TestStringRegistry, InsertedEqDeleted) {
  const char *keys[] = {"foo", "bar", "baz"};
  for (auto &key : keys) {
    string_registry_insert(r, key);
  }
  ASSERT_EQ(inserted, 3);
  TestStringRegistry::SafeDelete(r, mock_deleter, nullptr);
  ASSERT_EQ(deleted, 3);
}

TEST_F(TestStringRegistry, DeleterCalledWithNullData) {
  string_registry_insert(r, "foo");
  TestStringRegistry::SafeDelete(
      r, mock_deleter_cstr_checks_called_with_nullptr, nullptr);
  ASSERT_TRUE(called_with_nullptr);
}

TEST_F(TestStringRegistry, DeleterCalledWithData) {
  int count = 0;
  const char *keys[] = {"foo", "bar", "baz"};
  for (auto &key : keys) {
    string_registry_insert(r, key);
  }
  TestStringRegistry::SafeDelete(r, mock_deleter_cstr_increments_int_ptr,
                                 (void *)&count);
  ASSERT_EQ(count, 3);
}

TEST_F(TestStringRegistry, ArgOutlivesScope) {
  auto collect_values = [](const char *str, uint32_t label, void *data) -> void {
    (void)label;
    auto *seen = static_cast<std::vector<std::string> *>(data);
    seen->emplace_back(str);
  };
  {
    std::string s1 = "foo";
    std::string s2 = "bar";
    std::string s3 = "baz";
    string_registry_insert(r, s1.c_str());
    string_registry_insert(r, s2.c_str());
    string_registry_insert(r, s3.c_str());
  }
  std::vector<std::string> seen;
  TestStringRegistry::SafeDelete(r, collect_values, &seen);
  ASSERT_EQ(inserted, 3);
  ASSERT_EQ(seen.size(), 3u);
}

#if !defined(NDEBUG)
TEST_F(TestStringRegistryDeath, DeathOnNullLabeller) {
  ASSERT_DEATH({ s = string_registry_make(nullptr, nullptr); }, ".*");
}
#endif
