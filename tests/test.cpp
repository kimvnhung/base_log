#include <gtest/gtest.h>

#include <base_log.h>
#include <mutex>
#include <vector>

TEST(TestLog, StructuredDispatch) {
    std::mutex mutex;
    std::vector<LogRecord> records;
    const auto sinkId = log_add_sink([&](const LogRecord &record) {
        std::lock_guard lock(mutex);
        records.push_back(record);
    });

    log_set_source("test");
    TRACE("");
    DEBUG("debug");
    INFO("info");
    WARN("warning");
    ERROR("error");
    CRITICAL("critical");
    log_remove_sink(sinkId);

    ASSERT_EQ(records.size(), 6u);
    EXPECT_EQ(records[0].level, "trace");
    EXPECT_EQ(records[1].level, "debug");
    EXPECT_EQ(records[2].level, "info");
    EXPECT_EQ(records[3].level, "warning");
    EXPECT_EQ(records[4].level, "error");
    EXPECT_EQ(records[5].level, "critical");
    EXPECT_EQ(records[0].source, "test");
    EXPECT_TRUE(records[0].message.empty());
    for (std::size_t i = 1; i < records.size(); ++i)
        EXPECT_GT(records[i].sequence, records[i - 1].sequence);
}

TEST(TestLog, SinkRemovalIsScoped) {
    int first = 0;
    int second = 0;
    const auto firstId = log_add_sink([&](const LogRecord &) { ++first; });
    const auto secondId = log_add_sink([&](const LogRecord &) { ++second; });
    INFO("scoped sink");
    log_remove_sink(firstId);
    INFO("remaining sink");
    log_remove_sink(secondId);
    EXPECT_EQ(first, 1);
    EXPECT_EQ(second, 2);
}

TEST(TestLog, BasicAssertion) {
    // Test log message
    TRACE("This is a trace message");
    DEBUG("This is a debug message");
    INFO("This is an info message");
    WARN("This is a warning message");
    ERROR("This is an error message");
    CRITICAL("This is a critical message");

    // Test formatted log message
    TRACEF("Formatted trace message: {}", 42);
    DEBUGF("Formatted debug message: {}", 3.14);
    INFOF("Formatted info message: {}", "Hello, World!");
    WARNF("Formatted warning message: {}", "Warning!");
    ERRORF("Formatted error message: {}", "Error!");
    CRITICALF("Formatted critical message: {}", "Critical error!");

    // Test log with different tags
    TRACEF("This is a trace message with tag {} {}", "TAG1",11);
    DEBUGF("This is a debug message with tag {} {}", "TAG2",22);
    INFOF("This is an info message with tag {} {}", "TAG3",33);
    WARNF("This is a warning message with tag {} {}", "TAG4",44);
    ERRORF("This is an error message with tag {} {}", "TAG5",55);
    CRITICALF("This is a critical message with tag {} {}", "TAG6",66);
}
