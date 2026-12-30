#include "call_handler.hpp"

#include <exception>
#include <string>

namespace daee {

TaskResult call_handler(const TaskHandler& handler, const TaskContext& context) {
    try {
        return handler(context);
    } catch (const std::exception& error) {
        return std::unexpected(TaskFailure{std::string("unhandled exception: ") + error.what()});
    } catch (...) {
        return std::unexpected(TaskFailure{"unhandled exception of unknown type"});
    }
}

}  // namespace daee
