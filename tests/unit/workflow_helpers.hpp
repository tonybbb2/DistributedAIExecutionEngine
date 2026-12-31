#pragma once

// Short ways to build workflows and registries, shared by several test files.

#include "daee/core/handler_registry.hpp"
#include "daee/core/workflow_graph.hpp"

#include <gtest/gtest.h>

#include <string>
#include <utility>
#include <vector>

namespace daee::test {

inline TaskId id(const std::string& text) { return TaskId::create(text).value(); }

inline TaskDefinition task(const std::string& name, const std::string& handler,
                           const std::vector<std::string>& dependencies = {}) {
    TaskDefinition result{
        .id = id(name), .handler = HandlerId::create(handler).value(), .dependencies = {}};
    for (const auto& dependency : dependencies) {
        result.dependencies.push_back(id(dependency));
    }
    return result;
}

inline WorkflowGraph workflow(std::vector<TaskDefinition> tasks) {
    return WorkflowGraph::build(
               {.id = WorkflowId::create("workflow").value(), .tasks = std::move(tasks)})
        .value();
}

inline void add(HandlerRegistry& registry, const std::string& name, TaskHandler handler) {
    ASSERT_TRUE(registry.add(HandlerId::create(name).value(), std::move(handler)));
}

}  // namespace daee::test
