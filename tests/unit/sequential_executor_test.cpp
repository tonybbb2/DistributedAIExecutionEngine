#include "daee/core/sequential_executor.hpp"

#include <gtest/gtest.h>

#include <initializer_list>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

using daee::execute_sequentially;
using daee::HandlerId;
using daee::HandlerRegistry;
using daee::TaskContext;
using daee::TaskDefinition;
using daee::TaskFailed;
using daee::TaskFailure;
using daee::TaskHandler;
using daee::TaskId;
using daee::TaskOutcome;
using daee::TaskResult;
using daee::TaskSkipped;
using daee::TaskSucceeded;
using daee::WorkflowGraph;
using daee::WorkflowId;

using Outcomes = std::vector<TaskOutcome>;

TaskId id(const std::string& text) { return TaskId::create(text).value(); }

TaskDefinition task(const std::string& name, const std::string& handler,
                    std::initializer_list<const char*> dependencies = {}) {
    TaskDefinition result{
        .id = id(name), .handler = HandlerId::create(handler).value(), .dependencies = {}};
    for (const char* dependency : dependencies) {
        result.dependencies.push_back(id(dependency));
    }
    return result;
}

WorkflowGraph workflow(std::vector<TaskDefinition> tasks) {
    return WorkflowGraph::build(
               {.id = WorkflowId::create("workflow").value(), .tasks = std::move(tasks)})
        .value();
}

void add(HandlerRegistry& registry, const std::string& name, TaskHandler handler) {
    ASSERT_TRUE(registry.add(HandlerId::create(name).value(), std::move(handler)));
}

TEST(SequentialExecutorTest, RunsInvestigationWorkflow) {
    HandlerRegistry handlers;
    add(handlers, "fetch", [](const TaskContext& c) -> TaskResult {
        return "records(" + c.workflow_input + ")";
    });
    add(handlers, "detect", [](const TaskContext& c) -> TaskResult {
        return "duplicate in " + c.dependency_outputs.at(id("retrieval"));
    });
    add(handlers, "search", [](const TaskContext& c) -> TaskResult {
        return "policy for " + c.dependency_outputs.at(id("retrieval"));
    });
    add(handlers, "investigate", [](const TaskContext& c) -> TaskResult {
        return c.dependency_outputs.at(id("anomaly")) + " + " +
               c.dependency_outputs.at(id("knowledge"));
    });
    add(handlers, "verify", [](const TaskContext& c) -> TaskResult {
        return "checked: " + c.dependency_outputs.at(id("investigation"));
    });
    const auto graph = workflow({task("retrieval", "fetch"),
                                 task("anomaly", "detect", {"retrieval"}),
                                 task("knowledge", "search", {"retrieval"}),
                                 task("investigation", "investigate", {"anomaly", "knowledge"}),
                                 task("verification", "verify", {"investigation"})});

    const auto result = execute_sequentially(graph, handlers, "TX-42");

    ASSERT_TRUE(result.has_value());
    EXPECT_TRUE(result->succeeded());
    ASSERT_EQ(result->outcomes.size(), 5u);
    EXPECT_EQ(result->outcomes[4],
              TaskOutcome(TaskSucceeded{
                  "checked: duplicate in records(TX-42) + policy for records(TX-42)"}));
}

TEST(SequentialExecutorTest, RunsEachTaskOnceAfterItsDependencies) {
    std::vector<std::string> calls;
    HandlerRegistry handlers;
    add(handlers, "record", [&calls](const TaskContext& c) -> TaskResult {
        calls.push_back(c.task_id.value());
        return "";
    });
    const auto graph = workflow({task("end", "record", {"start", "middle"}),
                                 task("middle", "record", {"start"}), task("start", "record")});

    ASSERT_TRUE(execute_sequentially(graph, handlers, "").has_value());

    EXPECT_EQ(calls, (std::vector<std::string>{"start", "middle", "end"}));
}

TEST(SequentialExecutorTest, ProvidesOnlyDirectDependencies) {
    HandlerRegistry handlers;
    add(handlers, "count", [](const TaskContext& c) -> TaskResult {
        return std::to_string(c.dependency_outputs.size());
    });
    const auto graph =
        workflow({task("a", "count"), task("b", "count", {"a"}), task("c", "count", {"b"})});

    const auto result = execute_sequentially(graph, handlers, "");

    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->outcomes,
              (Outcomes{TaskSucceeded{"0"}, TaskSucceeded{"1"}, TaskSucceeded{"1"}}));
}

TEST(SequentialExecutorTest, SkipsTasksBehindAFailureAndRunsTheRest) {
    std::vector<std::string> calls;
    HandlerRegistry handlers;
    add(handlers, "ok", [&calls](const TaskContext& c) -> TaskResult {
        calls.push_back(c.task_id.value());
        return "done";
    });
    add(handlers, "fail", [](const TaskContext&) -> TaskResult {
        return std::unexpected(TaskFailure{"not found"});
    });
    // "joined" has one successful and one skipped dependency.
    const auto graph = workflow({task("bad", "fail"), task("child", "ok", {"bad"}),
                                 task("grandchild", "ok", {"child"}), task("other", "ok"),
                                 task("joined", "ok", {"other", "grandchild"})});

    const auto result = execute_sequentially(graph, handlers, "");

    ASSERT_TRUE(result.has_value());
    EXPECT_FALSE(result->succeeded());
    EXPECT_EQ(result->outcomes, (Outcomes{TaskFailed{"not found"}, TaskSkipped{}, TaskSkipped{},
                                          TaskSucceeded{"done"}, TaskSkipped{}}));
    EXPECT_EQ(calls, (std::vector<std::string>{"other"}));
}

TEST(SequentialExecutorTest, TurnsExceptionsIntoTaskFailures) {
    HandlerRegistry handlers;
    add(handlers, "throw", [](const TaskContext&) -> TaskResult {
        throw std::runtime_error("connection lost");
    });
    add(handlers, "throw-int", [](const TaskContext&) -> TaskResult { throw 42; });
    add(handlers, "ok", [](const TaskContext&) -> TaskResult { return "done"; });
    const auto graph =
        workflow({task("a", "throw"), task("b", "throw-int"), task("c", "ok")});

    const auto result = execute_sequentially(graph, handlers, "");

    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->outcomes,
              (Outcomes{TaskFailed{"unhandled exception: connection lost"},
                        TaskFailed{"unhandled exception of unknown type"}, TaskSucceeded{"done"}}));
}

TEST(SequentialExecutorTest, RunsNothingWhenAHandlerIsMissing) {
    int calls = 0;
    HandlerRegistry handlers;
    add(handlers, "ok", [&calls](const TaskContext&) -> TaskResult {
        ++calls;
        return "";
    });
    const auto graph = workflow({task("first", "ok"), task("last", "typo", {"first"})});

    const auto result = execute_sequentially(graph, handlers, "");

    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error(),
              (daee::MissingHandler{id("last"), HandlerId::create("typo").value()}));
    EXPECT_EQ(calls, 0);
}

TEST(SequentialExecutorTest, KeepsRunsIndependent) {
    HandlerRegistry handlers;
    add(handlers, "echo", [](const TaskContext& c) -> TaskResult {
        if (c.workflow_input == "bad") {
            return std::unexpected(TaskFailure{"rejected"});
        }
        return c.workflow_input;
    });
    const auto graph = workflow({task("a", "echo"), task("b", "echo", {"a"})});

    const auto first = execute_sequentially(graph, handlers, "TX-1");
    const auto failed = execute_sequentially(graph, handlers, "bad");
    const auto second = execute_sequentially(graph, handlers, "TX-2");

    ASSERT_TRUE(first && failed && second);
    EXPECT_EQ(first->outcomes, (Outcomes{TaskSucceeded{"TX-1"}, TaskSucceeded{"TX-1"}}));
    EXPECT_EQ(failed->outcomes, (Outcomes{TaskFailed{"rejected"}, TaskSkipped{}}));
    EXPECT_EQ(second->outcomes, (Outcomes{TaskSucceeded{"TX-2"}, TaskSucceeded{"TX-2"}}));
}

}  // namespace
