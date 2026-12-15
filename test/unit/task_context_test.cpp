#include <gtest/gtest.h>

#include "public/otter-common.h"
#include "task-context.h"

namespace {

TEST(TaskContextTest, CreateInitialisesIdAndLabel) {
    otter_task_context *root = task_context_create(0, OTTER_STRING_UNDEFINED);
    ASSERT_NE(root, nullptr);
    EXPECT_EQ(task_context_get_id(root), 0u);
    EXPECT_EQ(task_context_get_label(root), OTTER_STRING_UNDEFINED);
    task_context_destroy(root);

    otter_task_context *child = task_context_create(42, 7);
    ASSERT_NE(child, nullptr);
    EXPECT_EQ(task_context_get_id(child), 42u);
    EXPECT_EQ(task_context_get_label(child), 7u);
    task_context_destroy(child);
}

TEST(TaskContextTest, SetLabelUpdatesStoredLabel) {
    otter_task_context *task = task_context_create(1, OTTER_STRING_UNDEFINED);
    ASSERT_NE(task, nullptr);
    EXPECT_EQ(task_context_get_label(task), OTTER_STRING_UNDEFINED);

    task_context_set_label(task, 123);
    EXPECT_EQ(task_context_get_label(task), 123u);
    EXPECT_EQ(task_context_get_id(task), 1u);

    task_context_set_label(task, 456);
    EXPECT_EQ(task_context_get_label(task), 456u);

    task_context_destroy(task);
}

TEST(TaskContextTest, NullArgumentsFollowSafeSentinelContracts) {
    task_context_destroy(nullptr);
    task_context_set_label(nullptr, 99);

    unique_id_t null_id = task_context_get_id(nullptr);
    EXPECT_EQ(null_id, OTTER_TASK_ID_UNDEFINED);
    EXPECT_NE(null_id, 0u);

    EXPECT_EQ(task_context_get_label(nullptr), OTTER_STRING_UNDEFINED);
}

} // namespace
