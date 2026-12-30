#pragma once

#include "daee/core/handler_registry.hpp"
#include "daee/core/workflow_graph.hpp"
#include "daee/core/workflow_result.hpp"

#include <expected>
#include <string_view>

namespace daee {

// Runs every task on the calling thread, one at a time, in topological order.
//
// Failure policy: when a task fails, everything that depends on it is skipped
// and unrelated tasks still run. Failures appear in the result. The error value
// means that a handler is missing and nothing was run.
//
// Each call keeps its own state, so runs of the same workflow are independent.
[[nodiscard]] std::expected<WorkflowResult, MissingHandler> execute_sequentially(
    const WorkflowGraph& workflow, const HandlerRegistry& handlers, std::string_view input);

}  // namespace daee
