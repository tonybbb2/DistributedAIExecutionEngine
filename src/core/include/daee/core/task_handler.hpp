#pragma once

#include "daee/core/identifier.hpp"

#include <expected>
#include <functional>
#include <string>
#include <unordered_map>

namespace daee {

// Everything a handler receives for one execution of one task. It owns its
// data, so nothing is shared with other tasks or other workflow runs.
struct TaskContext {
    TaskId task_id;
    std::string workflow_input;
    std::unordered_map<TaskId, std::string> dependency_outputs;
};

// A failure the handler expected and reported, such as "transaction not found".
struct TaskFailure {
    std::string message;
    friend bool operator==(const TaskFailure&, const TaskFailure&) = default;
};

// Outputs are text because they will later be stored in a database and sent
// between processes.
using TaskResult = std::expected<std::string, TaskFailure>;

// The code that performs a task. The same handler may serve many tasks, and
// will be called from several threads at once when execution becomes concurrent,
// so any state it captures must be safe to share.
using TaskHandler = std::function<TaskResult(const TaskContext&)>;

}  // namespace daee
