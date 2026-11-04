#include <gtest/gtest.h>
#include <set>
#include <string>
#include <vector>

#include "public/otter-trace/trace-task-context-interface.h"
#include "public/otter-trace/trace-task-manager.h"

// Concrete dummy struct definition for unit testing
struct otter_task_context {
  unique_id_t id;
};

class TraceTaskManagerTest : public ::testing::Test {
protected:
  trace_task_manager_t *mgr = nullptr;
  otter_task_context task1{101};
  otter_task_context task2{102};
  otter_task_context task3{103};

  void SetUp() override { mgr = trace_task_manager_alloc(); }

  void TearDown() override {
    if (mgr != nullptr) {
      trace_task_manager_free(mgr);
      mgr = nullptr;
    }
  }
};

// Test 1: Lifecycle - allocation and deletion of empty and populated managers
TEST_F(TraceTaskManagerTest, AllocAndFreeLifecycle) {
  ASSERT_NE(mgr, nullptr);

  // Freeing an empty manager
  trace_task_manager_free(mgr);
  mgr = nullptr;

  // Allocate a new manager and add tasks to ensure free handles populated managers
  mgr = trace_task_manager_alloc();
  ASSERT_NE(mgr, nullptr);
  trace_task_manager_add_task(mgr, "label_a", &task1);
  trace_task_manager_add_task(mgr, "label_b", &task2);
  trace_task_manager_free(mgr);
  mgr = nullptr;
}

// Test 2: Add and Pop Task Collections
// Verifies tasks added under a label are popped from that pool, unknown keys return NULL,
// null task insertion is ignored, and collection drains to NULL without enforcing ordering.
TEST_F(TraceTaskManagerTest, AddAndPopTaskCollection) {
  // Pop on absent key returns NULL
  EXPECT_EQ(trace_task_manager_pop_task(mgr, "absent_key"), nullptr);

  // Adding NULL task context is safely ignored
  trace_task_manager_add_task(mgr, "label_1", nullptr);
  EXPECT_EQ(trace_task_manager_pop_task(mgr, "label_1"), nullptr);

  // Add multiple tasks under same label
  trace_task_manager_add_task(mgr, "label_1", &task1);
  trace_task_manager_add_task(mgr, "label_1", &task2);

  // Pop and verify both tasks are retrieved from the collection
  std::set<otter_task_context *> expected{&task1, &task2};
  otter_task_context *popped1 = trace_task_manager_pop_task(mgr, "label_1");
  otter_task_context *popped2 = trace_task_manager_pop_task(mgr, "label_1");

  EXPECT_NE(popped1, nullptr);
  EXPECT_NE(popped2, nullptr);
  std::set<otter_task_context *> actual{popped1, popped2};
  EXPECT_EQ(actual, expected);

  // Pool is now empty, next pop should return NULL
  EXPECT_EQ(trace_task_manager_pop_task(mgr, "label_1"), nullptr);
}

// Test 3: Pool Inspection, Borrowing, and Insertion Counting
TEST_F(TraceTaskManagerTest, PoolInspectionBorrowAndCounting) {
  EXPECT_EQ(trace_task_manager_pool_size(mgr, "label_x"), 0u);
  EXPECT_EQ(trace_task_manager_borrow_task(mgr, "label_x"), nullptr);

  trace_task_manager_add_task(mgr, "label_x", &task1);
  trace_task_manager_add_task(mgr, "label_x", &task2);
  trace_task_manager_add_task(mgr, "label_y", &task3);

  // Check pool sizes
  EXPECT_EQ(trace_task_manager_pool_size(mgr, "label_x"), 2u);
  EXPECT_EQ(trace_task_manager_pool_size(mgr, "label_y"), 1u);

  // Borrow returns a task without decrementing pool size
  otter_task_context *borrowed = trace_task_manager_borrow_task(mgr, "label_x");
  EXPECT_TRUE(borrowed == &task1 || borrowed == &task2);
  EXPECT_EQ(trace_task_manager_pool_size(mgr, "label_x"), 2u);

  // Count insertions callback
  struct CountRecord {
    std::string key;
    int count;
  };
  std::vector<CountRecord> records;

  auto callback = [](const char *key, int count, void *data) {
    auto *recs = static_cast<std::vector<CountRecord> *>(data);
    recs->push_back({key != nullptr ? std::string(key) : std::string(), count});
  };

  trace_task_manager_count_insertions(mgr, callback, &records);

  // Both keys should be reported with their insert counts
  bool found_x = false;
  bool found_y = false;
  for (const auto &rec : records) {
    if (rec.key == "label_x") {
      EXPECT_EQ(rec.count, 2);
      found_x = true;
    } else if (rec.key == "label_y") {
      EXPECT_EQ(rec.count, 1);
      found_y = true;
    }
  }
  EXPECT_TRUE(found_x);
  EXPECT_TRUE(found_y);
}
