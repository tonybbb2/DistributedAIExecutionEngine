#include "daee/core/workflow_graph.hpp"

#include <algorithm>
#include <unordered_map>

namespace daee {
namespace {

// Finds one cycle after Kahn's algorithm has stopped early. remaining[i] is the
// number of dependencies of task i that could not be ordered; at least one task
// must have a non-zero value.
std::vector<TaskIndex> find_cycle(const std::vector<std::vector<TaskIndex>>& dependents,
                                  const std::vector<std::size_t>& remaining) {
    // Every unordered task is waiting for at least one other unordered task.
    // Remember one such blocker for each.
    std::vector<TaskIndex> blocker(dependents.size());
    for (TaskIndex index = 0; index < dependents.size(); ++index) {
        if (remaining[index] > 0) {
            for (const TaskIndex dependent : dependents[index]) {
                blocker[dependent] = index;
            }
        }
    }

    // An unordered task may only be stuck behind a cycle rather than on it.
    // Following blockers never ends, and there are finitely many tasks, so the
    // first one seen twice must be on a cycle.
    TaskIndex current = 0;
    while (remaining[current] == 0) {
        ++current;
    }
    std::vector<bool> visited(dependents.size());
    while (!visited[current]) {
        visited[current] = true;
        current = blocker[current];
    }

    std::vector<TaskIndex> cycle;
    TaskIndex member = current;
    do {
        cycle.push_back(member);
        member = blocker[member];
    } while (member != current);

    // Blockers lead backward, so reverse them into execution direction. Start
    // from the task defined first to keep the error message predictable.
    std::ranges::reverse(cycle);
    std::ranges::rotate(cycle, std::ranges::min_element(cycle));
    return cycle;
}

}  // namespace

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

    // Pass 3: order the tasks with Kahn's algorithm. `order` is also the FIFO
    // queue: entries from `next` onward are ready but not yet processed.
    std::vector<std::size_t> remaining;
    remaining.reserve(tasks.size());
    std::vector<TaskIndex> order;
    order.reserve(tasks.size());
    for (TaskIndex index = 0; index < tasks.size(); ++index) {
        remaining.push_back(tasks[index].dependencies.size());
        if (remaining[index] == 0) {
            order.push_back(index);
        }
    }
    for (std::size_t next = 0; next < order.size(); ++next) {
        for (const TaskIndex dependent : dependents[order[next]]) {
            if (--remaining[dependent] == 0) {
                order.push_back(dependent);
            }
        }
    }

    // Tasks on a cycle, or behind one, never reach zero remaining dependencies.
    if (order.size() != tasks.size()) {
        DependencyCycle error;
        for (const TaskIndex index : find_cycle(dependents, remaining)) {
            error.tasks.push_back(tasks[index].id);
        }
        return std::unexpected(std::move(error));
    }

    return WorkflowGraph(std::move(definition), std::move(dependents), std::move(order));
}

}  // namespace daee
