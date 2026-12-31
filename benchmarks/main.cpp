// Measures the local engine with simulated work. No AI provider is called.
// Use a Release build and an otherwise idle machine.

#include "daee/core/concurrent_executor.hpp"
#include "daee/core/sequential_executor.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <format>
#include <functional>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
// Must come after windows.h.
#include <timeapi.h>
#endif

namespace {

// By default, Windows rounds sleeps up to a tick of about 15.6 ms. The simulated
// work would then take a different time in each configuration, and the speedups
// would be wrong. This asks for ticks of 1 ms while the object exists.
class PreciseSleep {
public:
    PreciseSleep() {
#ifdef _WIN32
        if (timeBeginPeriod(1) != TIMERR_NOERROR) {
            throw std::runtime_error("cannot set the timer precision");
        }
#endif
    }
    ~PreciseSleep() {
#ifdef _WIN32
        timeEndPeriod(1);
#endif
    }
    PreciseSleep(const PreciseSleep&) = delete;
    PreciseSleep& operator=(const PreciseSleep&) = delete;
};

using daee::ExecutionOptions;
using daee::HandlerId;
using daee::HandlerRegistry;
using daee::SchedulingPolicy;
using daee::TaskContext;
using daee::TaskDefinition;
using daee::TaskId;
using daee::TaskResult;
using daee::ThreadPool;
using daee::WorkflowGraph;
using daee::WorkflowId;

using Milliseconds = std::chrono::duration<double, std::milli>;

constexpr int rounds = 7;

struct Case {
    std::string name;
    std::function<void()> run;
};

struct Timing {
    double median;
    double fastest;
    double slowest;
};

// Runs every case once per round, instead of one case many times in a row, so
// that a temporary slowdown of the machine does not affect only one case. The
// first round warms up caches and is not counted.
std::vector<Timing> measure(const std::vector<Case>& cases) {
    std::vector<std::vector<double>> samples(cases.size());
    for (int round = 0; round <= rounds; ++round) {
        for (std::size_t i = 0; i < cases.size(); ++i) {
            const auto start = std::chrono::steady_clock::now();
            cases[i].run();
            const Milliseconds elapsed = std::chrono::steady_clock::now() - start;
            if (round > 0) {
                samples[i].push_back(elapsed.count());
            }
        }
    }

    std::vector<Timing> timings;
    for (auto& values : samples) {
        std::ranges::sort(values);
        timings.push_back({.median = values[values.size() / 2],
                           .fastest = values.front(),
                           .slowest = values.back()});
    }
    return timings;
}

// Speedup compares each case with the first one.
void report(const std::string& title, const std::vector<Case>& cases) {
    const auto timings = measure(cases);
    std::cout << std::format("\n### {}\n\n", title)
              << "| Configuration | Median (ms) | Range (ms) | Speedup |\n"
              << "|---|---|---|---|\n";
    for (std::size_t i = 0; i < cases.size(); ++i) {
        const auto& t = timings[i];
        std::cout << std::format("| {} | {:.1f} | {:.1f} to {:.1f} | {:.2f}x |\n",
                                 cases[i].name, t.median, t.fastest, t.slowest,
                                 timings.front().median / t.median);
    }
    std::cout.flush();
}

TaskDefinition task(const std::string& name, const std::string& handler,
                    const std::vector<std::string>& dependencies = {}) {
    TaskDefinition result{.id = TaskId::create(name).value(),
                          .handler = HandlerId::create(handler).value(),
                          .dependencies = {}};
    for (const auto& dependency : dependencies) {
        result.dependencies.push_back(TaskId::create(dependency).value());
    }
    return result;
}

WorkflowGraph build(std::vector<TaskDefinition> tasks) {
    return WorkflowGraph::build(
               {.id = WorkflowId::create("benchmark").value(), .tasks = std::move(tasks)})
        .value();
}

std::vector<TaskDefinition> independent_tasks(const std::string& handler, int count) {
    std::vector<TaskDefinition> tasks;
    for (int i = 0; i < count; ++i) {
        tasks.push_back(task("t" + std::to_string(i), handler));
    }
    return tasks;
}

HandlerRegistry create_handlers() {
    HandlerRegistry handlers;
    const auto add = [&handlers](const std::string& name, daee::TaskHandler handler) {
        if (!handlers.add(HandlerId::create(name).value(), std::move(handler))) {
            throw std::logic_error("handler registered twice");
        }
    };
    // Stands in for a call to another service. The system may sleep longer than
    // requested.
    add("wait", [](const TaskContext&) -> TaskResult {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        return "";
    });
    // Keeps one core busy. The result is returned so that the compiler cannot
    // remove the loop.
    add("compute", [](const TaskContext&) -> TaskResult {
        std::uint64_t value = 88172645463325252U;
        for (int i = 0; i < 2'000'000; ++i) {
            value ^= value << 13;
            value ^= value >> 7;
            value ^= value << 17;
        }
        return std::to_string(value);
    });
    add("nothing", [](const TaskContext&) -> TaskResult { return ""; });
    return handlers;
}

template <typename Result>
void require_success(const Result& result) {
    if (!result || !result->succeeded()) {
        throw std::runtime_error("a benchmark workflow failed");
    }
}

Case sequential(const WorkflowGraph& graph, const HandlerRegistry& handlers) {
    return {.name = "Sequential", .run = [&graph, &handlers] {
                require_success(daee::execute_sequentially(graph, handlers, ""));
            }};
}

Case concurrent(std::string name, const WorkflowGraph& graph, const HandlerRegistry& handlers,
                ThreadPool& pool, ExecutionOptions options = {}) {
    return {.name = std::move(name), .run = [&graph, &handlers, &pool, options] {
                require_success(daee::execute_concurrently(graph, handlers, "", pool, options));
            }};
}

// Starting the threads is not part of the measurement.
void compare_thread_counts(const std::string& title, const std::vector<TaskDefinition>& tasks,
                           const HandlerRegistry& handlers,
                           const std::vector<std::size_t>& thread_counts) {
    const auto graph = build(tasks);
    std::vector<std::unique_ptr<ThreadPool>> pools;
    std::vector<Case> cases = {sequential(graph, handlers)};
    for (const std::size_t threads : thread_counts) {
        pools.push_back(std::make_unique<ThreadPool>(threads));
        cases.push_back(
            concurrent(std::format("{} thread{}", threads, threads == 1 ? "" : "s"), graph, handlers, *pools.back()));
    }
    report(title, cases);
}

void compare_policies(const HandlerRegistry& handlers) {
    // Twenty single tasks, then a chain of ten.
    auto tasks = independent_tasks("wait", 20);
    tasks.push_back(task("c0", "wait"));
    for (int i = 1; i < 10; ++i) {
        tasks.push_back(task("c" + std::to_string(i), "wait", {"c" + std::to_string(i - 1)}));
    }
    const auto graph = build(std::move(tasks));
    ThreadPool pool(4);
    report("Scheduling policy: 20 single tasks and a chain of 10, at most 4 active",
           {concurrent("FIFO", graph, handlers, pool, {.max_active_tasks = 4}),
            concurrent("Longest chain first", graph, handlers, pool,
                       {.max_active_tasks = 4, .policy = SchedulingPolicy::longest_chain_first})});
}

void measure_overhead(const HandlerRegistry& handlers) {
    const auto graph = build(independent_tasks("nothing", 10'000));
    ThreadPool one(1);
    ThreadPool four(4);
    ThreadPool twelve(12);
    ThreadPool four_bounded(4, 64);
    report("Engine overhead: 10,000 independent tasks that do nothing",
           {sequential(graph, handlers), concurrent("1 thread", graph, handlers, one),
            concurrent("4 threads", graph, handlers, four),
            concurrent("12 threads", graph, handlers, twelve),
            concurrent("4 threads, queue of 64", graph, handlers, four_bounded)});
}

}  // namespace

int main() {
    try {
#ifndef NDEBUG
        std::cout << "WARNING: not an optimized build. Do not use these numbers.\n";
#endif
        std::cout << std::format("Hardware threads: {}. Median of {} rounds after one warm-up.\n",
                                 std::thread::hardware_concurrency(), rounds);
        const PreciseSleep precise_sleep;
        const auto handlers = create_handlers();

        compare_thread_counts("Waiting: 48 independent tasks that sleep 20 ms",
                              independent_tasks("wait", 48), handlers, {1, 2, 4, 8, 16, 48});
        compare_thread_counts("Computing: 96 independent CPU-bound tasks",
                              independent_tasks("compute", 96), handlers, {1, 2, 4, 6, 8, 12, 24});
        compare_thread_counts("Dependencies: investigation workflow, each task sleeps 20 ms",
                              {task("retrieval", "wait"), task("anomaly", "wait", {"retrieval"}),
                               task("knowledge", "wait", {"retrieval"}),
                               task("investigation", "wait", {"anomaly", "knowledge"}),
                               task("verification", "wait", {"investigation"})},
                              handlers, {1, 2, 8});
        compare_policies(handlers);
        measure_overhead(handlers);
    } catch (const std::exception& error) {
        std::cerr << "error: " << error.what() << '\n';
        return 1;
    }
}
