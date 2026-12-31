#pragma once

#include "daee/core/workflow_graph.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace daee {

// Decides which ready task starts first when there is not room for all of them.
enum class SchedulingPolicy : std::uint8_t {
    // In the order the tasks became ready.
    fifo,
    // The task with the most work behind it, as given by longest_chains(). Equal
    // tasks start in the order they became ready. This often finishes a workflow
    // sooner, but it is a heuristic and does not always find the best order.
    longest_chain_first,
};

// For each task, the number of tasks in the longest dependency chain that starts
// with it. A task that nothing depends on has 1. Indexed by TaskIndex.
//
// Every task counts the same, because durations are not known in advance.
// Time and space are O(V + E) and O(V).
[[nodiscard]] std::vector<std::size_t> longest_chains(const WorkflowGraph& workflow);

}  // namespace daee
