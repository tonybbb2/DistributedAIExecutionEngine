#include "daee/core/concurrent_executor.hpp"
#include "daee/core/sequential_executor.hpp"

#include "workflow_helpers.hpp"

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
using daee::SchedulingPolicy;
using daee::TaskContext;
using daee::TaskDefinition;
using daee::TaskFailed;
using daee::TaskFailure;
using daee::TaskOutcome;
using daee::TaskResult;
using daee::TaskSkipped;
using daee::TaskSucceeded;
using daee::ThreadPool;
using daee::WorkflowGraph;
using daee::test::add;
using daee::test::id;
using daee::test::task;
using daee::test::workflow;

using Outcomes = std::vector<TaskOutcome>;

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
    ThreadPool pool(3, 2);    // small enough that the runs compete for space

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

    const auto result = execute_concurrently(graph, handlers, "", pool, {.max_active_tasks = limit});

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

    ASSERT_TRUE(
        execute_concurrently(graph, handlers, "", pool, {.max_active_tasks = 1}).has_value());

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
        const auto result = execute_concurrently(greedy, handlers, "", pool, {.max_active_tasks = 1});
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

    EXPECT_THROW(static_cast<void>(execute_concurrently(graph, handlers, "", pool,
                                                        {.max_active_tasks = 0})),
                 std::invalid_argument);
}

TEST(ConcurrentExecutorTest, WideWorkflowFitsThroughATinyQueue) {
    HandlerRegistry handlers;
    add(handlers, "ok", [](const TaskContext&) -> TaskResult { return "x"; });
    add(handlers, "count", [](const TaskContext& c) -> TaskResult {
        return std::to_string(c.dependency_outputs.size());
    });
    // Two roots finish close together, and each makes 100 tasks ready.
    std::vector<TaskDefinition> tasks = {task("left", "ok"), task("right", "ok")};
    std::vector<std::string> middle;
    for (int i = 0; i < 200; ++i) {
        middle.push_back("t" + std::to_string(i));
        tasks.push_back(task(middle.back(), "ok", {i % 2 == 0 ? "left" : "right"}));
    }
    tasks.push_back(task("end", "count", middle));
    const auto graph = workflow(std::move(tasks));
    ThreadPool pool(2, 1);

    const auto result = execute_concurrently(graph, handlers, "", pool);

    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->outcomes.back(), TaskOutcome(TaskSucceeded{"200"}));
}

// Three independent tasks, then a chain of three: a -> b -> c.
WorkflowGraph singles_and_chain(const std::string& handler) {
    return workflow({task("s1", handler), task("s2", handler), task("s3", handler),
                     task("a", handler), task("b", handler, {"a"}), task("c", handler, {"b"})});
}

TEST(ConcurrentExecutorTest, PolicyDecidesWhichReadyTaskStartsFirst) {
    std::vector<std::string> calls;    // not locked: the limit is one
    HandlerRegistry handlers;
    add(handlers, "record", [&](const TaskContext& c) -> TaskResult {
        calls.push_back(c.task_id.value());
        return "";
    });
    const auto graph = singles_and_chain("record");
    ThreadPool pool(2);
    const auto order = [&](SchedulingPolicy policy) {
        calls.clear();
        EXPECT_TRUE(execute_concurrently(graph, handlers, "", pool,
                                         {.max_active_tasks = 1, .policy = policy}));
        return calls;
    };

    EXPECT_EQ(order(SchedulingPolicy::fifo),
              (std::vector<std::string>{"s1", "s2", "s3", "a", "b", "c"}));
    // "c" ties with the single tasks and became ready after them.
    EXPECT_EQ(order(SchedulingPolicy::longest_chain_first),
              (std::vector<std::string>{"a", "b", "s1", "s2", "s3", "c"}));
}

TEST(ConcurrentExecutorTest, LongestChainFirstKeepsBothPlacesBusy) {
    std::barrier both_busy(2);
    HandlerRegistry handlers;
    // Every task needs a partner running at the same time, so six tasks can
    // finish only as three full pairs. FIFO leaves "b" and "c" without one.
    add(handlers, "pair", [&](const TaskContext&) -> TaskResult {
        both_busy.arrive_and_wait();
        return "";
    });
    const auto graph = singles_and_chain("pair");
    ThreadPool pool(2);

    const auto result = execute_concurrently(
        graph, handlers, "", pool,
        {.max_active_tasks = 2, .policy = SchedulingPolicy::longest_chain_first});

    ASSERT_TRUE(result.has_value());
    EXPECT_TRUE(result->succeeded());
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
    ThreadPool tiny_queue_pool(4, 1);
    std::mt19937 random(2026);    // fixed seed, so a failure can be repeated

    const std::vector<std::size_t> limits = {1, 2, 3, daee::no_task_limit};

    for (std::size_t round = 0; round < 400; ++round) {
        const daee::ExecutionOptions options{
            .max_active_tasks = limits[round % limits.size()],
            .policy = round % 8 < 4 ? SchedulingPolicy::fifo
                                    : SchedulingPolicy::longest_chain_first};
        const auto graph = random_workflow(random);
        const auto expected = execute_sequentially(graph, handlers, "");
        const auto expected_calls = calls.exchange(0);
        const auto actual = execute_concurrently(
            graph, handlers, "", round % 16 < 8 ? pool : tiny_queue_pool, options);
        const auto actual_calls = calls.exchange(0);

        ASSERT_TRUE(expected && actual);
        ASSERT_EQ(actual->outcomes, expected->outcomes) << "round " << round;
        ASSERT_EQ(actual_calls, expected_calls) << "round " << round;
    }
}

}  // namespace
