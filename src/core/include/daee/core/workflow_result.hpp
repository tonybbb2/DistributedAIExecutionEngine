#pragma once

#include <string>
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

}  // namespace daee
