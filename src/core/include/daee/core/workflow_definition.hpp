#pragma once

#include "daee/core/identifier.hpp"

#include <vector>

namespace daee {

// One step of a workflow: which handler runs it, and which tasks must succeed
// first. This is a blueprint. It has no status or output, because the same
// definition can be executed many times.
struct TaskDefinition {
    TaskId id;
    HandlerId handler;
    std::vector<TaskId> dependencies;

    friend bool operator==(const TaskDefinition&, const TaskDefinition&) = default;
};

// A workflow as the developer described it. Each identifier is valid, but the
// tasks have NOT been checked as a graph: there may be duplicate IDs, missing
// dependencies or cycles.
struct WorkflowDefinition {
    WorkflowId id;
    std::vector<TaskDefinition> tasks;

    friend bool operator==(const WorkflowDefinition&, const WorkflowDefinition&) = default;
};

}  // namespace daee
