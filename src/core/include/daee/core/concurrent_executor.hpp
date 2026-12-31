#pragma once

#include "daee/core/handler_registry.hpp"
#include "daee/core/scheduling.hpp"
#include "daee/core/thread_pool.hpp"
#include "daee/core/workflow_graph.hpp"
#include "daee/core/workflow_result.hpp"

#include <cstddef>
#include <expected>
#include <limits>
#include <string_view>

namespace daee {

inline constexpr std::size_t no_task_limit = std::numeric_limits<std::size_t>::max();

struct ExecutionOptions {
    // How many of the run's tasks the pool holds at once, queued or running.
    // Other ready tasks wait inside the run without using a thread. Must not be
    // zero, because no task could ever start.
    std::size_t max_active_tasks = no_task_limit;

    // Which waiting task starts first. It has little effect if neither the run
    // nor the pool's queue has a limit, because ready tasks then go straight to
    // the pool, which is always FIFO.
    SchedulingPolicy policy = SchedulingPolicy::fifo;
};

// Runs the workflow on the pool and blocks until it has finished. If the pool's
// queue is full, tasks wait inside the run until there is space. A task starts
// as soon as all of its dependencies have succeeded and a thread is free, so
// independent tasks may run at the same time.
//
// The failure policy and the result are the same as for execute_sequentially().
//
// The options apply to this run only. Throws std::invalid_argument if they allow
// no active tasks.
//
// Several threads may call this at once, even with the same arguments. Do not
// call it from work running on the same pool: the caller would occupy a thread
// that its own tasks may need, and could wait forever.
[[nodiscard]] std::expected<WorkflowResult, MissingHandler> execute_concurrently(
    const WorkflowGraph& workflow, const HandlerRegistry& handlers, std::string_view input,
    ThreadPool& pool, const ExecutionOptions& options = {});

}  // namespace daee
