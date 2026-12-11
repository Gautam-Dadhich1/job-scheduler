#include <gtest/gtest.h>

#include "task.hpp"

TEST(Backoff, DoublesAndCaps) {
    EXPECT_EQ(backoff_seconds(1), 1);
    EXPECT_EQ(backoff_seconds(2), 2);
    EXPECT_EQ(backoff_seconds(4), 8);
    EXPECT_EQ(backoff_seconds(100), 300);
}

TEST(Task, SucceedsAndFails) {
    EXPECT_NO_THROW(run_task("noop"));
    EXPECT_NO_THROW(run_task("sleep:1"));
    EXPECT_THROW(run_task("fail"), std::runtime_error);
    EXPECT_THROW(run_task("bogus"), std::runtime_error);
}
