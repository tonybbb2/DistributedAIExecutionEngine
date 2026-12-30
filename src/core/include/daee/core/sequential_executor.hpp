#pragma once

#include "daee/core/handler_registry.hpp"
#include "daee/core/workflow_graph.hpp"

#include <expected>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace daee {

struct TaskSucceeded {
    std::string output;
    friend bool operator==(const TaskSucceeded&, const TaskSucceeded&) = default;
};

// The handler ran and reported a failure or threw an exception.
struct TaskFailed {
    std::string message;
    friend bool operator==(const TaskFailed&, const TaskFailed&) = default;
};

// The handler was never called, because a task it depends on, directly or
// through others, did not succeed.
struct TaskSkipped {
    friend bool operator==(const TaskSkipped&, const TaskSkipped&) = default;
};

using TaskOutcome = std::variant<TaskSkipped, TaskSucceeded, TaskFailed>;

struct WorkflowResult {
    // One outcome per task, indexed by TaskIndex.
    std::vector<TaskOutcome> outcomes;

    // True only if every task succeeded.
    [[nodiscard]] bool succeeded() const noexcept;
};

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
