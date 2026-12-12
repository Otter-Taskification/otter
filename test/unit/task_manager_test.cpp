#include <gtest/gtest.h>

#include <atomic>
#include <cstdint>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "task-manager.h"

struct otter_task_context {
    uint64_t id;
};

class TaskManagerTest : public ::testing::Test {
protected:
    task_manager_t *mgr = nullptr;
    otter_task_context task1{101};
    otter_task_context task2{102};
    otter_task_context task3{103};

    void SetUp() override { mgr = task_manager_create(); }

    void TearDown() override {
        if (mgr != nullptr) {
            task_manager_destroy(mgr);
            mgr = nullptr;
        }
    }
};

TEST_F(TaskManagerTest, CreateAndDestroyLifecycle) {
    ASSERT_NE(mgr, nullptr);

    // Destroying NULL is a safe no-op
    task_manager_destroy(nullptr);

    // Destroy empty manager
    task_manager_destroy(mgr);
    mgr = nullptr;

    // Destroy populated manager (non-owning: stack-allocated tasks remain valid)
    mgr = task_manager_create();
    ASSERT_NE(mgr, nullptr);
    task_manager_push(mgr, "label_a", &task1);
    task_manager_push(mgr, "label_b", &task2);
    task_manager_destroy(mgr);
    mgr = nullptr;

    EXPECT_EQ(task1.id, 101u);
    EXPECT_EQ(task2.id, 102u);
}

TEST_F(TaskManagerTest, NullArgumentsAreSafeNoOps) {
    task_manager_push(nullptr, "label", &task1);
    task_manager_push(mgr, nullptr, &task1);
    task_manager_push(mgr, "label", nullptr);

    EXPECT_EQ(task_manager_pop(nullptr, "label"), nullptr);
    EXPECT_EQ(task_manager_pop(mgr, nullptr), nullptr);
    EXPECT_EQ(task_manager_pop(mgr, "label"), nullptr);

    EXPECT_EQ(task_manager_borrow(nullptr, "label"), nullptr);
    EXPECT_EQ(task_manager_borrow(mgr, nullptr), nullptr);
    EXPECT_EQ(task_manager_borrow(mgr, "label"), nullptr);

    EXPECT_EQ(task_manager_pool_size(nullptr, "label"), 0u);
    EXPECT_EQ(task_manager_pool_size(mgr, nullptr), 0u);
    EXPECT_EQ(task_manager_pool_size(mgr, "label"), 0u);
}

TEST_F(TaskManagerTest, PushPopAndMultiPoolIsolation) {
    EXPECT_EQ(task_manager_pop(mgr, "absent"), nullptr);
    EXPECT_EQ(task_manager_pool_size(mgr, "absent"), 0u);

    // Label is copied by value: mutating caller buffer after push does not corrupt key
    std::string dynamic_label = "pool_a";
    task_manager_push(mgr, dynamic_label.c_str(), &task1);
    dynamic_label = "mutated";

    task_manager_push(mgr, "pool_a", &task2);
    task_manager_push(mgr, "pool_b", &task3);

    EXPECT_EQ(task_manager_pool_size(mgr, "pool_a"), 2u);
    EXPECT_EQ(task_manager_pool_size(mgr, "pool_b"), 1u);

    // Pop all tasks from pool_a without assuming ordering
    std::set<otter_task_context *> expected_a{&task1, &task2};
    otter_task_context *p1 = task_manager_pop(mgr, "pool_a");
    otter_task_context *p2 = task_manager_pop(mgr, "pool_a");
    EXPECT_NE(p1, nullptr);
    EXPECT_NE(p2, nullptr);
    EXPECT_EQ((std::set<otter_task_context *>{p1, p2}), expected_a);

    // pool_a is now drained; pool_b is untouched
    EXPECT_EQ(task_manager_pool_size(mgr, "pool_a"), 0u);
    EXPECT_EQ(task_manager_pop(mgr, "pool_a"), nullptr);
    EXPECT_EQ(task_manager_pool_size(mgr, "pool_b"), 1u);
    EXPECT_EQ(task_manager_pop(mgr, "pool_b"), &task3);
    EXPECT_EQ(task_manager_pool_size(mgr, "pool_b"), 0u);

    // Re-pushing to an emptied pool works
    task_manager_push(mgr, "pool_a", &task1);
    EXPECT_EQ(task_manager_pool_size(mgr, "pool_a"), 1u);
    EXPECT_EQ(task_manager_pop(mgr, "pool_a"), &task1);
}

TEST_F(TaskManagerTest, BorrowDoesNotRemoveTask) {
    EXPECT_EQ(task_manager_borrow(mgr, "pool_x"), nullptr);

    task_manager_push(mgr, "pool_x", &task1);
    task_manager_push(mgr, "pool_x", &task2);

    otter_task_context *borrowed = task_manager_borrow(mgr, "pool_x");
    EXPECT_TRUE(borrowed == &task1 || borrowed == &task2);
    EXPECT_EQ(task_manager_pool_size(mgr, "pool_x"), 2u);

    std::set<otter_task_context *> popped{
        task_manager_pop(mgr, "pool_x"),
        task_manager_pop(mgr, "pool_x"),
    };
    EXPECT_EQ(popped, (std::set<otter_task_context *>{&task1, &task2}));
    EXPECT_EQ(task_manager_borrow(mgr, "pool_x"), nullptr);
}

TEST_F(TaskManagerTest, ConcurrentPushPopBorrowAndPoolSize) {
    constexpr int kNumProducers = 4;
    constexpr int kNumConsumers = 4;
    constexpr int kTasksPerProducer = 250;
    constexpr int kTotalTasks = kNumProducers * kTasksPerProducer;
    const std::vector<std::string> labels = {"shared_0", "shared_1", "shared_2"};

    std::vector<otter_task_context> tasks(kTotalTasks);
    for (int i = 0; i < kTotalTasks; ++i) {
        tasks[i].id = static_cast<uint64_t>(i + 1);
    }

    std::atomic<int> producers_done{0};
    std::mutex popped_mutex;
    std::vector<otter_task_context *> popped_tasks;
    popped_tasks.reserve(kTotalTasks);

    std::vector<std::thread> producers;
    for (int p = 0; p < kNumProducers; ++p) {
        producers.emplace_back([&, p]() {
            const int start = p * kTasksPerProducer;
            const int end = start + kTasksPerProducer;
            for (int i = start; i < end; ++i) {
                const std::string &label = labels[i % labels.size()];
                task_manager_push(mgr, label.c_str(), &tasks[i]);
            }
            producers_done.fetch_add(1, std::memory_order_release);
        });
    }

    std::vector<std::thread> consumers;
    for (int c = 0; c < kNumConsumers; ++c) {
        consumers.emplace_back([&, c]() {
            int iter = 0;
            while (true) {
                const std::string &label = labels[(c + iter) % labels.size()];
                ++iter;

                // Interleave borrow and pool_size reads under contention
                if (iter % 5 == 0) {
                    (void)task_manager_borrow(mgr, label.c_str());
                    (void)task_manager_pool_size(mgr, label.c_str());
                }

                otter_task_context *task = task_manager_pop(mgr, label.c_str());
                if (task != nullptr) {
                    std::lock_guard<std::mutex> guard(popped_mutex);
                    popped_tasks.push_back(task);
                    continue;
                }

                if (producers_done.load(std::memory_order_acquire) == kNumProducers) {
                    // Check whether all pools are drained before exiting
                    bool any_remaining = false;
                    for (const auto &lbl : labels) {
                        if (task_manager_pool_size(mgr, lbl.c_str()) > 0) {
                            any_remaining = true;
                            break;
                        }
                    }
                    if (!any_remaining) {
                        break;
                    }
                }
            }
        });
    }

    for (auto &t : producers) {
        t.join();
    }
    for (auto &t : consumers) {
        t.join();
    }

    // Every pushed task must be popped exactly once
    EXPECT_EQ(popped_tasks.size(), static_cast<size_t>(kTotalTasks));
    std::set<otter_task_context *> unique_popped(popped_tasks.begin(), popped_tasks.end());
    EXPECT_EQ(unique_popped.size(), static_cast<size_t>(kTotalTasks));

    for (const auto &lbl : labels) {
        EXPECT_EQ(task_manager_pool_size(mgr, lbl.c_str()), 0u);
        EXPECT_EQ(task_manager_pop(mgr, lbl.c_str()), nullptr);
    }
}
