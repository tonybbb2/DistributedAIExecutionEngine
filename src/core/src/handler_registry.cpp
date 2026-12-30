#include "daee/core/handler_registry.hpp"

#include <utility>

namespace daee {

std::expected<void, RegistrationError> HandlerRegistry::add(HandlerId name, TaskHandler handler) {
    // Calling an empty std::function throws, so reject it here, where the
    // mistake was made, rather than when a task runs.
    if (!handler) {
        return std::unexpected(RegistrationError::empty_handler);
    }
    if (!handlers_.try_emplace(std::move(name), std::move(handler)).second) {
        return std::unexpected(RegistrationError::duplicate_name);
    }
    return {};
}

const TaskHandler* HandlerRegistry::find(const HandlerId& name) const noexcept {
    const auto found = handlers_.find(name);
    return found == handlers_.end() ? nullptr : &found->second;
}

std::expected<void, MissingHandler> HandlerRegistry::check(const WorkflowGraph& workflow) const {
    for (TaskIndex index = 0; index < workflow.size(); ++index) {
        const auto& task = workflow.task(index);
        if (find(task.handler) == nullptr) {
            return std::unexpected(MissingHandler{task.id, task.handler});
        }
    }
    return {};
}

}  // namespace daee
