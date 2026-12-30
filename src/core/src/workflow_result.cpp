#include "daee/core/workflow_result.hpp"

#include <algorithm>

namespace daee {

bool WorkflowResult::succeeded() const noexcept {
    return std::ranges::all_of(outcomes, [](const TaskOutcome& outcome) {
        return std::holds_alternative<TaskSucceeded>(outcome);
    });
}

}  // namespace daee
