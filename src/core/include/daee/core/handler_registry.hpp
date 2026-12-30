#pragma once

#include "daee/core/identifier.hpp"
#include "daee/core/task_handler.hpp"
#include "daee/core/workflow_graph.hpp"

#include <cstdint>
#include <expected>
#include <unordered_map>

namespace daee {

enum class RegistrationError : std::uint8_t {
    duplicate_name,
    empty_handler,
};

// A task that names a handler the registry does not have.
struct MissingHandler {
    TaskId task;
    HandlerId handler;
    friend bool operator==(const MissingHandler&, const MissingHandler&) = default;
};

// Maps handler names to code. Only handlers added by the application can run;
// a workflow refers to them by name and cannot supply code of its own.
//
// Invariant: every registered handler can be called.
//
// Thread safety: add all handlers before sharing the registry. After that, any
// number of threads may use the const member functions.
class HandlerRegistry {
public:
    // On error the registry is unchanged; an existing handler is never replaced.
    [[nodiscard]] std::expected<void, RegistrationError> add(HandlerId name, TaskHandler handler);

    // Returns nullptr if the name is unknown. The pointer stays valid for as
    // long as the registry exists and is not moved or assigned to, even if more
    // handlers are added.
    [[nodiscard]] const TaskHandler* find(const HandlerId& name) const noexcept;

    // Checks that every task in the workflow has a handler, so that a wrong name
    // is found before any task runs. Returns the first problem in definition
    // order.
    [[nodiscard]] std::expected<void, MissingHandler> check(const WorkflowGraph& workflow) const;

private:
    std::unordered_map<HandlerId, TaskHandler> handlers_;
};

}  // namespace daee
