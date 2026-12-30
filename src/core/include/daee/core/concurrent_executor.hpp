#pragma once

#include "daee/core/handler_registry.hpp"
#include "daee/core/thread_pool.hpp"
#include "daee/core/workflow_graph.hpp"
#include "daee/core/workflow_result.hpp"

#include <expected>
#include <string_view>

namespace daee {

// Runs the workflow on the pool and blocks until it has finished. A task starts
// as soon as all of its dependencies have succeeded and a thread is free, so
// independent tasks may run at the same time.
//
// The failure policy and the result are the same as for execute_sequentially().
//
// Several threads may call this at once, even with the same arguments. Do not
// call it from work running on the same pool: the caller would occupy a thread
// that its own tasks may need, and could wait forever.
[[nodiscard]] std::expected<WorkflowResult, MissingHandler> execute_concurrently(
    const WorkflowGraph& workflow, const HandlerRegistry& handlers, std::string_view input,
    ThreadPool& pool);

}  // namespace daee
