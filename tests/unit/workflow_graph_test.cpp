#include "daee/core/workflow_graph.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <expected>
#include <initializer_list>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {

using daee::GraphError;
using daee::HandlerId;
using daee::TaskDefinition;
using daee::TaskId;
using daee::TaskIndex;
using daee::WorkflowDefinition;
using daee::WorkflowGraph;
using daee::WorkflowId;

TaskId id(const char* text) { return TaskId::create(text).value(); }

TaskDefinition task(const char* name, std::initializer_list<const char*> dependencies = {}) {
    TaskDefinition result{
        .id = id(name), .handler = HandlerId::create("test").value(), .dependencies = {}};
    for (const char* dependency : dependencies) {
        result.dependencies.push_back(id(dependency));
    }
    return result;
}

auto build(std::vector<TaskDefinition> tasks) {
    return WorkflowGraph::build(WorkflowDefinition{
        .id = WorkflowId::create("workflow").value(), .tasks = std::move(tasks)});
}

// Checks the whole structure: one list of dependents and one count per task.
void expect_graph(const std::expected<WorkflowGraph, GraphError>& graph,
                  const std::vector<std::vector<TaskIndex>>& dependents,
                  const std::vector<std::size_t>& dependency_counts) {
    ASSERT_TRUE(graph.has_value());
    ASSERT_EQ(graph->size(), dependents.size());
    for (TaskIndex index = 0; index < graph->size(); ++index) {
        SCOPED_TRACE(graph->task(index).id.value());
        const auto actual = graph->dependents(index);
        EXPECT_EQ(std::vector<TaskIndex>(actual.begin(), actual.end()), dependents[index]);
        EXPECT_EQ(graph->dependency_count(index), dependency_counts[index]);
    }
}

void expect_error(const std::expected<WorkflowGraph, GraphError>& graph,
                  const GraphError& expected) {
    ASSERT_FALSE(graph.has_value());
    EXPECT_EQ(graph.error(), expected);
}

TEST(WorkflowGraphTest, BuildsSingleTask) {
    const auto graph = build({task("only")});
    expect_graph(graph, {{}}, {0});
    EXPECT_EQ(graph->id(), WorkflowId::create("workflow").value());
    EXPECT_EQ(graph->task(0).id, id("only"));
}

TEST(WorkflowGraphTest, BuildsChain) {
    expect_graph(build({task("a"), task("b", {"a"}), task("c", {"b"})}), {{1}, {2}, {}}, {0, 1, 1});
}

TEST(WorkflowGraphTest, BuildsDiamond) {
    expect_graph(build({task("retrieval"), task("anomaly", {"retrieval"}),
                        task("knowledge", {"retrieval"}),
                        task("investigation", {"anomaly", "knowledge"})}),
                 {{1, 2}, {3}, {3}, {}}, {0, 1, 1, 2});
}

TEST(WorkflowGraphTest, BuildsDisconnectedComponents) {
    expect_graph(build({task("a"), task("b", {"a"}), task("x"), task("y", {"x"}), task("alone")}),
                 {{1}, {}, {3}, {}, {}}, {0, 1, 0, 1, 0});
}

TEST(WorkflowGraphTest, AcceptsTasksListedBeforeTheirDependencies) {
    expect_graph(build({task("last", {"first"}), task("first")}), {{}, {0}}, {1, 0});
}

TEST(WorkflowGraphTest, RejectsEmptyWorkflow) {
    expect_error(build({}), daee::EmptyWorkflow{});
}

TEST(WorkflowGraphTest, RejectsDuplicateTask) {
    expect_error(build({task("a"), task("b"), task("a")}), daee::DuplicateTask{id("a")});
}

TEST(WorkflowGraphTest, RejectsMissingDependency) {
    expect_error(build({task("a"), task("b", {"a", "ghost"})}),
                 daee::MissingDependency{id("b"), id("ghost")});
}

TEST(WorkflowGraphTest, RejectsSelfDependency) {
    expect_error(build({task("a", {"a"})}), daee::SelfDependency{id("a")});
}

TEST(WorkflowGraphTest, RejectsDuplicateDependency) {
    // The repeats are not next to each other, so comparing only neighbouring
    // entries in the dependency list would miss this.
    expect_error(build({task("a"), task("b"), task("c", {"a", "b", "a"})}),
                 daee::DuplicateDependency{id("c"), id("a")});
}

TEST(WorkflowGraphTest, ThrowsForInvalidIndex) {
    const auto graph = build({task("only")});
    ASSERT_TRUE(graph.has_value());
    EXPECT_THROW((void)graph->task(1), std::out_of_range);
    EXPECT_THROW((void)graph->dependents(1), std::out_of_range);
    EXPECT_THROW((void)graph->dependency_count(1), std::out_of_range);
}

}  // namespace
