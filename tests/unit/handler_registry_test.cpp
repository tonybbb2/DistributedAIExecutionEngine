#include "daee/core/handler_registry.hpp"

#include <gtest/gtest.h>

#include <string>
#include <utility>
#include <vector>

namespace {

using daee::HandlerId;
using daee::HandlerRegistry;
using daee::RegistrationError;
using daee::TaskContext;
using daee::TaskDefinition;
using daee::TaskFailure;
using daee::TaskHandler;
using daee::TaskId;
using daee::TaskResult;
using daee::WorkflowGraph;
using daee::WorkflowId;

TaskId task_id(const std::string& text) { return TaskId::create(text).value(); }
HandlerId name(const std::string& text) { return HandlerId::create(text).value(); }

TaskContext context() {
    return {.task_id = task_id("task"), .workflow_input = "TX-42", .dependency_outputs = {}};
}

// A fake handler that always returns the same text.
TaskHandler returns(std::string output) {
    return [output = std::move(output)](const TaskContext&) -> TaskResult { return output; };
}

WorkflowGraph workflow(std::vector<TaskDefinition> tasks) {
    return WorkflowGraph::build(
               {.id = WorkflowId::create("workflow").value(), .tasks = std::move(tasks)})
        .value();
}

TEST(HandlerRegistryTest, PassesContextToHandler) {
    HandlerRegistry registry;
    ASSERT_TRUE(registry.add(name("describe"), [](const TaskContext& task) -> TaskResult {
        return task.task_id.value() + "|" + task.workflow_input + "|" +
               task.dependency_outputs.at(task_id("retrieval"));
    }));

    const TaskHandler* handler = registry.find(name("describe"));
    ASSERT_NE(handler, nullptr);
    const auto result = (*handler)({.task_id = task_id("anomaly"),
                                    .workflow_input = "TX-42",
                                    .dependency_outputs = {{task_id("retrieval"), "3 records"}}});
    EXPECT_EQ(result, "anomaly|TX-42|3 records");
}

TEST(HandlerRegistryTest, ReturnsFailureReportedByHandler) {
    HandlerRegistry registry;
    ASSERT_TRUE(registry.add(name("fail"), [](const TaskContext&) -> TaskResult {
        return std::unexpected(TaskFailure{"transaction not found"});
    }));

    const TaskHandler* handler = registry.find(name("fail"));
    ASSERT_NE(handler, nullptr);
    const auto result = (*handler)(context());
    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error(), TaskFailure{"transaction not found"});
}

TEST(HandlerRegistryTest, FindsHandlerByName) {
    HandlerRegistry registry;
    ASSERT_TRUE(registry.add(name("first"), returns("1")));
    ASSERT_TRUE(registry.add(name("second"), returns("2")));

    ASSERT_NE(registry.find(name("first")), nullptr);
    ASSERT_NE(registry.find(name("second")), nullptr);
    EXPECT_EQ((*registry.find(name("first")))(context()), "1");
    EXPECT_EQ((*registry.find(name("second")))(context()), "2");
    EXPECT_EQ(registry.find(name("unknown")), nullptr);
}

TEST(HandlerRegistryTest, RejectsDuplicateNameAndKeepsOriginal) {
    HandlerRegistry registry;
    ASSERT_TRUE(registry.add(name("handler"), returns("original")));

    const auto second = registry.add(name("handler"), returns("replacement"));

    ASSERT_FALSE(second.has_value());
    EXPECT_EQ(second.error(), RegistrationError::duplicate_name);
    EXPECT_EQ((*registry.find(name("handler")))(context()), "original");
}

TEST(HandlerRegistryTest, RejectsEmptyHandlerWithoutUsingTheName) {
    HandlerRegistry registry;

    const auto empty = registry.add(name("handler"), TaskHandler{});

    ASSERT_FALSE(empty.has_value());
    EXPECT_EQ(empty.error(), RegistrationError::empty_handler);
    EXPECT_EQ(registry.find(name("handler")), nullptr);
    EXPECT_TRUE(registry.add(name("handler"), returns("valid")));
}

TEST(HandlerRegistryTest, KeepsPointersValidAsItGrows) {
    HandlerRegistry registry;
    ASSERT_TRUE(registry.add(name("first"), returns("1")));
    const TaskHandler* before = registry.find(name("first"));

    // Enough additions to force the hash map to reorganize itself.
    for (int i = 0; i < 1'000; ++i) {
        ASSERT_TRUE(registry.add(name("extra-" + std::to_string(i)), returns("x")));
    }

    EXPECT_EQ(registry.find(name("first")), before);
}

TEST(HandlerRegistryTest, AcceptsWorkflowWhoseTasksShareAHandler) {
    HandlerRegistry registry;
    ASSERT_TRUE(registry.add(name("shared"), returns("ok")));

    EXPECT_TRUE(registry.check(workflow({{task_id("a"), name("shared"), {}},
                                         {task_id("b"), name("shared"), {task_id("a")}}})));
}

TEST(HandlerRegistryTest, ReportsFirstTaskWithoutAHandler) {
    HandlerRegistry registry;
    ASSERT_TRUE(registry.add(name("known"), returns("ok")));

    const auto result = registry.check(workflow({{task_id("a"), name("known"), {}},
                                                 {task_id("b"), name("knwon"), {}},
                                                 {task_id("c"), name("other"), {}}}));

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error(), (daee::MissingHandler{task_id("b"), name("knwon")}));
}

}  // namespace
