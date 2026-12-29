#include "daee/core/workflow_graph.hpp"

#include <unordered_map>

namespace daee {

std::expected<WorkflowGraph, GraphError> WorkflowGraph::build(WorkflowDefinition definition) {
    const auto& tasks = definition.tasks;
    if (tasks.empty()) {
        return std::unexpected(EmptyWorkflow{});
    }

    // Pass 1: index every task before resolving any dependency, because a task
    // may be listed before the tasks it depends on.
    std::unordered_map<TaskId, TaskIndex> index_of;
    index_of.reserve(tasks.size());
    for (TaskIndex index = 0; index < tasks.size(); ++index) {
        const auto [position, inserted] = index_of.try_emplace(tasks[index].id, index);
        if (!inserted) {
            return std::unexpected(DuplicateTask{tasks[index].id});
        }
    }

    // Pass 2: turn each "task depends on X" into an edge from X to the task.
    std::vector<std::vector<TaskIndex>> dependents(tasks.size());
    for (TaskIndex index = 0; index < tasks.size(); ++index) {
        const auto& task = tasks[index];
        for (const auto& dependency : task.dependencies) {
            const auto found = index_of.find(dependency);
            if (found == index_of.end()) {
                return std::unexpected(MissingDependency{task.id, dependency});
            }
            if (found->second == index) {
                return std::unexpected(SelfDependency{task.id});
            }
            // Tasks are visited in order, so if this dependency was already
            // listed for this task, the task is the last entry added.
            auto& waiting = dependents[found->second];
            if (!waiting.empty() && waiting.back() == index) {
                return std::unexpected(DuplicateDependency{task.id, dependency});
            }
            waiting.push_back(index);
        }
    }

    return WorkflowGraph(std::move(definition), std::move(dependents));
}

}  // namespace daee
