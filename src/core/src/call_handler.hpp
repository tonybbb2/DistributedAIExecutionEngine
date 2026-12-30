#pragma once

// Private to daee_core: shared by the executors, not part of the public API.

#include "daee/core/task_handler.hpp"

namespace daee {

// Handlers are application code, so an exception is contained here and becomes
// a failure of that one task.
[[nodiscard]] TaskResult call_handler(const TaskHandler& handler, const TaskContext& context);

}  // namespace daee
