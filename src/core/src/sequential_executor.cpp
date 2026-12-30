#include "daee/core/sequential_executor.hpp"

#include "call_handler.hpp"

#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace daee {

std::expected<WorkflowResult, MissingHandler> execute_sequentially(const WorkflowGraph& workflow,
                                                                   const HandlerRegistry& handlers,
                                                                   std::string_view input) {
    if (const auto checked = handlers.check(workflow); !checked) {
        return std::unexpected(checked.error());
    }

    // Every task starts as skipped and keeps that outcome unless it runs.
    WorkflowResult result{.outcomes = std::vector<TaskOutcome>(workflow.size())};

    // received[i] holds the outputs delivered to task i so far. Only successful
    // tasks deliver, so a task may run exactly when it has one per dependency.
    std::vector<std::unordered_map<TaskId, std::string>> received(workflow.size());

    for (const TaskIndex index : workflow.topological_order()) {
        if (received[index].size() != workflow.dependency_count(index)) {
            continue;
        }

        const auto& task = workflow.task(index);
        const TaskContext context{.task_id = task.id,
                                  .workflow_input = std::string(input),
                                  .dependency_outputs = std::move(received[index])};
        // check() has already confirmed that the handler exists.
        auto outcome = call_handler(*handlers.find(task.handler), context);
        if (!outcome) {
            result.outcomes[index] = TaskFailed{std::move(outcome.error().message)};
            continue;
        }

        for (const TaskIndex dependent : workflow.dependents(index)) {
            received[dependent].emplace(task.id, *outcome);
        }
        result.outcomes[index] = TaskSucceeded{std::move(*outcome)};
    }
    return result;
}

}  // namespace daee
