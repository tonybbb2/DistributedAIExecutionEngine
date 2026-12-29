#pragma once

#include "daee/core/identifier.hpp"
#include "daee/core/workflow_definition.hpp"

#include <cstddef>
#include <expected>
#include <span>
#include <utility>
#include <variant>
#include <vector>

namespace daee {

// Reasons a WorkflowDefinition cannot become a WorkflowGraph. Each type carries
// only the details that apply to that problem.
struct EmptyWorkflow {
    friend bool operator==(const EmptyWorkflow&, const EmptyWorkflow&) = default;
};
struct DuplicateTask {
    TaskId task;
    friend bool operator==(const DuplicateTask&, const DuplicateTask&) = default;
};
struct SelfDependency {
    TaskId task;
    friend bool operator==(const SelfDependency&, const SelfDependency&) = default;
};
struct MissingDependency {
    TaskId task;
    TaskId dependency;
    friend bool operator==(const MissingDependency&, const MissingDependency&) = default;
};
struct DuplicateDependency {
    TaskId task;
    TaskId dependency;
    friend bool operator==(const DuplicateDependency&, const DuplicateDependency&) = default;
};
// Two or more tasks that wait for each other. Each task must finish before the
// next one listed, and the last before the first, so none can ever start.
struct DependencyCycle {
    std::vector<TaskId> tasks;
    friend bool operator==(const DependencyCycle&, const DependencyCycle&) = default;
};

using GraphError = std::variant<EmptyWorkflow, DuplicateTask, SelfDependency, MissingDependency,
                                DuplicateDependency, DependencyCycle>;

// A task's position in the workflow definition. Valid only for the graph it
// came from.
using TaskIndex = std::size_t;

// A workflow whose tasks and dependencies have been resolved into a directed
// acyclic graph (DAG). An edge runs from a task to each task that depends on it.
//
// Invariant: there is at least one task, task IDs are unique, and every
// dependency refers to a different task in the same graph and is listed once.
// There are no cycles, so every task can eventually run.
//
// The graph never changes after build(). Accessors throw std::out_of_range for
// an invalid index, because that is a bug in the caller rather than bad input.
class WorkflowGraph {
public:
    // Returns the first problem found. Average time and space are O(V + E) for
    // V tasks and E dependencies.
    [[nodiscard]] static std::expected<WorkflowGraph, GraphError> build(
        WorkflowDefinition definition);

    [[nodiscard]] const WorkflowId& id() const noexcept { return definition_.id; }
    [[nodiscard]] std::size_t size() const noexcept { return definition_.tasks.size(); }
    [[nodiscard]] const TaskDefinition& task(TaskIndex index) const {
        return definition_.tasks.at(index);
    }

    // The tasks waiting for this one, in definition order (adjacency list).
    [[nodiscard]] std::span<const TaskIndex> dependents(TaskIndex index) const {
        return dependents_.at(index);
    }

    // How many tasks this one waits for (in-degree). Zero means it can start
    // immediately.
    [[nodiscard]] std::size_t dependency_count(TaskIndex index) const {
        return task(index).dependencies.size();
    }

    // Every task exactly once, each after all of its dependencies. This is one
    // valid order, not the only one: neighbours in it may be independent and
    // able to run at the same time. The same definition always gives the same
    // order.
    [[nodiscard]] std::span<const TaskIndex> topological_order() const noexcept {
        return topological_order_;
    }

private:
    WorkflowGraph(WorkflowDefinition definition,
                  std::vector<std::vector<TaskIndex>> dependents,
                  std::vector<TaskIndex> topological_order) noexcept
        : definition_(std::move(definition)),
          dependents_(std::move(dependents)),
          topological_order_(std::move(topological_order)) {}

    WorkflowDefinition definition_;
    std::vector<std::vector<TaskIndex>> dependents_;
    std::vector<TaskIndex> topological_order_;
};

}  // namespace daee
