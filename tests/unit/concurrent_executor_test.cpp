#include "daee/core/concurrent_executor.hpp"
#include "daee/core/sequential_executor.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <barrier>
#include <cstddef>
#include <functional>
#include <latch>
#include <map>
#include <random>
#include <semaphore>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <variant>
#include <vector>

namespace {

using daee::execute_concurrently;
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
using daee::ThreadPool;
using daee::WorkflowGraph;
using daee::WorkflowId;

using Outcomes = std::vector<TaskOutcome>;

TaskId id(const std::string& text) { return TaskId::create(text).value(); }

TaskDefinition task(const std::string& name, const std::string& handler,
                    const std::vector<std::string>& dependencies = {}) {
    TaskDefinition result{
        .id = id(name), .handler = HandlerId::create(handler).value(), .dependencies = {}};
    for (const auto& dependency : dependencies) {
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

TEST(ConcurrentExecutorTest, RunsIndependentTasksAtTheSameTime) {
    std::barrier both_running(2);
    HandlerRegistry handlers;
    add(handlers, "ok", [](const TaskContext&) -> TaskResult { return "ok"; });
    // Returns only if both tasks are running together.
    add(handlers, "meet", [&](const TaskContext& c) -> TaskResult {
        both_running.arrive_and_wait();
        return c.task_id.value();
    });
    add(handlers, "join", [](const TaskContext& c) -> TaskResult {
        return c.dependency_outputs.at(id("anomaly")) + "+" +
               c.dependency_outputs.at(id("knowledge"));
    });
    const auto graph = workflow({task("retrieval", "ok"), task("anomaly", "meet", {"retrieval"}),
                                 task("knowledge", "meet", {"retrieval"}),
                                 task("investigation", "join", {"anomaly", "knowledge"})});
    ThreadPool pool(2);

    const auto result = execute_concurrently(graph, handlers, "", pool);

    ASSERT_TRUE(result.has_value());
    EXPECT_TRUE(result->succeeded());
    EXPECT_EQ(result->outcomes[3], TaskOutcome(TaskSucceeded{"anomaly+knowledge"}));
}

TEST(ConcurrentExecutorTest, ReadyTaskDoesNotWaitForUnrelatedTasks) {
    std::latch second_step_ran(1);
    HandlerRegistry handlers;
    // "slow" has no dependencies, yet finishes only after "second" has run. If
    // the engine ran the graph level by level, this would never end.
    add(handlers, "slow", [&](const TaskContext&) -> TaskResult {
        second_step_ran.wait();
        return "";
    });
    add(handlers, "first", [](const TaskContext&) -> TaskResult { return ""; });
    add(handlers, "second", [&](const TaskContext&) -> TaskResult {
        second_step_ran.count_down();
        return "";
    });
    const auto graph =
        workflow({task("a", "slow"), task("b", "first"), task("c", "second", {"b"})});
    ThreadPool pool(2);

    const auto result = execute_concurrently(graph, handlers, "", pool);

    ASSERT_TRUE(result.has_value());
    EXPECT_TRUE(result->succeeded());
}

TEST(ConcurrentExecutorTest, SkipsTasksBehindAFailureAndRunsTheRest) {
    HandlerRegistry handlers;
    add(handlers, "ok", [](const TaskContext&) -> TaskResult { return "done"; });
    add(handlers, "fail", [](const TaskContext&) -> TaskResult {
        return std::unexpected(TaskFailure{"not found"});
    });
    add(handlers, "throw", [](const TaskContext&) -> TaskResult {
        throw std::runtime_error("connection lost");
    });
    const auto graph = workflow({task("bad", "fail"), task("child", "ok", {"bad"}),
                                 task("grandchild", "ok", {"child"}), task("other", "ok"),
                                 task("joined", "ok", {"other", "grandchild"}),
                                 task("broken", "throw")});
    ThreadPool pool(4);

    const auto result = execute_concurrently(graph, handlers, "", pool);

    ASSERT_TRUE(result.has_value());
    EXPECT_FALSE(result->succeeded());
    EXPECT_EQ(result->outcomes,
              (Outcomes{TaskFailed{"not found"}, TaskSkipped{}, TaskSkipped{},
                        TaskSucceeded{"done"}, TaskSkipped{},
                        TaskFailed{"unhandled exception: connection lost"}}));
}

TEST(ConcurrentExecutorTest, RunsNothingWhenAHandlerIsMissing) {
    std::atomic<int> calls = 0;
    HandlerRegistry handlers;
    add(handlers, "ok", [&](const TaskContext&) -> TaskResult {
        calls.fetch_add(1);
        return "";
    });
    const auto graph = workflow({task("first", "ok"), task("last", "typo", {"first"})});
    {
        ThreadPool pool(2);
        const auto result = execute_concurrently(graph, handlers, "", pool);
        ASSERT_FALSE(result.has_value());
        EXPECT_EQ(result.error(),
                  (daee::MissingHandler{id("last"), HandlerId::create("typo").value()}));
    }
    EXPECT_EQ(calls.load(), 0);
}

TEST(ConcurrentExecutorTest, RunsOnOnePoolDoNotMix) {
    HandlerRegistry handlers;
    add(handlers, "input", [](const TaskContext& c) -> TaskResult { return c.workflow_input; });
    add(handlers, "join", [](const TaskContext& c) -> TaskResult {
        return c.dependency_outputs.at(id("a")) + c.dependency_outputs.at(id("b"));
    });
    const auto graph =
        workflow({task("a", "input"), task("b", "input"), task("c", "join", {"a", "b"})});
    ThreadPool pool(3);

    std::vector<std::jthread> callers;
    for (int caller = 0; caller < 4; ++caller) {
        callers.emplace_back([&, input = std::to_string(caller)] {
            for (int i = 0; i < 100; ++i) {
                const auto result = execute_concurrently(graph, handlers, input, pool);
                ASSERT_TRUE(result.has_value());
                EXPECT_EQ(result->outcomes[2], TaskOutcome(TaskSucceeded{input + input}));
            }
        });
    }
}

TEST(ConcurrentExecutorTest, ReachesTheLimitButNeverExceedsIt) {
    constexpr int limit = 3;
    std::barrier limit_reached(limit);
    std::atomic<int> running = 0;
    std::atomic<int> most_running = 0;
    HandlerRegistry handlers;
    // Passes the barrier only when three tasks are running together.
    add(handlers, "meet", [&](const TaskContext&) -> TaskResult {
        const int now = running.fetch_add(1) + 1;
        int most = most_running.load();
        while (now > most && !most_running.compare_exchange_weak(most, now)) {
        }
        limit_reached.arrive_and_wait();
        running.fetch_sub(1);
        return "";
    });
    std::vector<TaskDefinition> tasks;
    for (int i = 0; i < 10 * limit; ++i) {
        tasks.push_back(task("t" + std::to_string(i), "meet"));
    }
    const auto graph = workflow(std::move(tasks));
    ThreadPool pool(8);

    const auto result = execute_concurrently(graph, handlers, "", pool, limit);

    ASSERT_TRUE(result.has_value());
    EXPECT_TRUE(result->succeeded());
    EXPECT_EQ(most_running.load(), limit);
}

TEST(ConcurrentExecutorTest, LimitOfOneRunsTasksInTopologicalOrder) {
    // Not locked: with a limit of one, the engine never runs two at once.
    std::vector<std::string> calls;
    HandlerRegistry handlers;
    add(handlers, "record", [&](const TaskContext& c) -> TaskResult {
        calls.push_back(c.task_id.value());
        return "";
    });
    const auto graph = workflow({task("end", "record", {"left", "right"}), task("start", "record"),
                                 task("left", "record", {"start"}),
                                 task("right", "record", {"start"}), task("other", "record")});
    ThreadPool pool(4);

    ASSERT_TRUE(execute_concurrently(graph, handlers, "", pool, 1).has_value());

    EXPECT_EQ(calls, (std::vector<std::string>{"start", "other", "left", "right", "end"}));
}

TEST(ConcurrentExecutorTest, LimitedRunLeavesThreadsForOtherRuns) {
    std::latch other_run_finished(1);
    std::counting_semaphore<2> blocked(0);
    HandlerRegistry handlers;
    add(handlers, "block", [&](const TaskContext&) -> TaskResult {
        blocked.release();
        other_run_finished.wait();
        return "";
    });
    add(handlers, "ok", [](const TaskContext&) -> TaskResult { return ""; });
    const auto greedy = workflow({task("a", "block"), task("b", "block")});
    const auto small = workflow({task("c", "ok")});
    ThreadPool pool(2);

    const std::jthread caller([&] {
        const auto result = execute_concurrently(greedy, handlers, "", pool, 1);
        EXPECT_TRUE(result && result->succeeded());
    });
    blocked.acquire();
    // Without the limit, "a" and "b" would hold both threads and this run could
    // never finish.
    const auto result = execute_concurrently(small, handlers, "", pool);
    other_run_finished.count_down();

    ASSERT_TRUE(result.has_value());
    EXPECT_TRUE(result->succeeded());
}

TEST(ConcurrentExecutorTest, RejectsALimitOfZero) {
    const HandlerRegistry handlers;
    const auto graph = workflow({task("a", "any")});
    ThreadPool pool(1);

    EXPECT_THROW(static_cast<void>(execute_concurrently(graph, handlers, "", pool, 0)),
                 std::invalid_argument);
}

// Task i may depend only on earlier tasks, so there is never a cycle.
WorkflowGraph random_workflow(std::mt19937& random) {
    const std::size_t size = 1 + random() % 30;
    std::vector<TaskDefinition> tasks;
    for (std::size_t i = 0; i < size; ++i) {
        std::vector<std::string> dependencies;
        for (std::size_t j = 0; j < i; ++j) {
            if (random() % 6 == 0) {
                dependencies.push_back("t" + std::to_string(j));
            }
        }
        tasks.push_back(
            task("t" + std::to_string(i), random() % 10 == 0 ? "fail" : "digest", dependencies));
    }
    return workflow(std::move(tasks));
}

TEST(ConcurrentExecutorTest, MatchesSequentialResultsOnRandomWorkflows) {
    std::atomic<std::size_t> calls = 0;
    HandlerRegistry handlers;
    // The output depends on the task and on every input, so a missing or wrong
    // input changes it.
    add(handlers, "digest", [&](const TaskContext& c) -> TaskResult {
        calls.fetch_add(1);
        std::string text = c.task_id.value();
        std::map<std::string, std::string> sorted;
        for (const auto& [dependency, output] : c.dependency_outputs) {
            sorted.emplace(dependency.value(), output);
        }
        for (const auto& [name, output] : sorted) {
            text += "," + name + "=" + output;
        }
        return std::to_string(std::hash<std::string>{}(text));
    });
    add(handlers, "fail", [&](const TaskContext& c) -> TaskResult {
        calls.fetch_add(1);
        return std::unexpected(TaskFailure{c.task_id.value()});
    });
    ThreadPool pool(4);
    std::mt19937 random(2026);    // fixed seed, so a failure can be repeated

    const std::vector<std::size_t> limits = {1, 2, 3, daee::no_task_limit};

    for (std::size_t round = 0; round < 400; ++round) {
        const auto limit = limits[round % limits.size()];
        const auto graph = random_workflow(random);
        const auto expected = execute_sequentially(graph, handlers, "");
        const auto expected_calls = calls.exchange(0);
        const auto actual = execute_concurrently(graph, handlers, "", pool, limit);
        const auto actual_calls = calls.exchange(0);

        ASSERT_TRUE(expected && actual);
        ASSERT_EQ(actual->outcomes, expected->outcomes) << "round " << round;
        ASSERT_EQ(actual_calls, expected_calls) << "round " << round;
    }
}

}  // namespace
