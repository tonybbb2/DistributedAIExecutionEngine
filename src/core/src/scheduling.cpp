#include "daee/core/scheduling.hpp"

#include <algorithm>
#include <ranges>

namespace daee {

// Khan's algorithm for finding the longest path in a DAG. This is used to determine the critical path of a workflow, which is the longest sequence of dependent tasks that must be completed before the workflow can finish.
std::vector<std::size_t> longest_chains(const WorkflowGraph& workflow) {
    std::vector<std::size_t> chains(workflow.size(), 1);
    // Backwards, so that every dependent is final before it is used.
    for (const TaskIndex index : workflow.topological_order() | std::views::reverse) {
        for (const TaskIndex dependent : workflow.dependents(index)) {
            chains[index] = std::max(chains[index], chains[dependent] + 1);
        }
    }
    return chains;
}

}  // namespace daee
