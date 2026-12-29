#include "daee/core/workflow_graph.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <expected>
#include <initializer_list>
#include <stdexcept>
#include <string>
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

// Checks the definition of a topological order rather than one exact answer,
// because a graph can have several.
void expect_valid_order(const WorkflowGraph& graph) {
    const auto order = graph.topological_order();
    ASSERT_EQ(order.size(), graph.size());

    constexpr auto unplaced = static_cast<std::size_t>(-1);
    std::vector<std::size_t> position(graph.size(), unplaced);
    for (std::size_t place = 0; place < order.size(); ++place) {
        ASSERT_LT(order[place], graph.size());
        ASSERT_EQ(position[order[place]], unplaced) << "task appears twice";
        position[order[place]] = place;
    }
    for (TaskIndex index = 0; index < graph.size(); ++index) {
        for (const TaskIndex dependent : graph.dependents(index)) {
            ASSERT_LT(position[index], position[dependent]);
        }
    }
}

std::vector<TaskIndex> order_of(const std::expected<WorkflowGraph, GraphError>& graph) {
    const auto order = graph.value().topological_order();
    return {order.begin(), order.end()};
}

// Checks the whole structure: one list of dependents and one count per task,
// and that the order respects them.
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
    expect_valid_order(*graph);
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

TEST(WorkflowGraphTest, OrdersReadyTasksByDefinition) {
    // Both orders are valid for a diamond. Ours follows the definition.
    EXPECT_EQ(order_of(build({task("start"), task("left", {"start"}), task("right", {"start"}),
                              task("end", {"left", "right"})})),
              (std::vector<TaskIndex>{0, 1, 2, 3}));
    EXPECT_EQ(order_of(build({task("end", {"left", "right"}), task("right", {"start"}),
                              task("left", {"start"}), task("start")})),
              (std::vector<TaskIndex>{3, 1, 2, 0}));
}

TEST(WorkflowGraphTest, WaitsForDependenciesAtDifferentDepths) {
    // "end" needs both "start" and "middle". Releasing it after its first
    // dependency would put it before "middle".
    EXPECT_EQ(order_of(build({task("start"), task("end", {"start", "middle"}),
                              task("middle", {"start"})})),
              (std::vector<TaskIndex>{0, 2, 1}));
}

TEST(WorkflowGraphTest, OrdersVeryLongChain) {
    // A recursive algorithm could overflow the call stack here.
    constexpr std::size_t length = 50'000;
    std::vector<TaskDefinition> tasks;
    tasks.reserve(length);
    tasks.push_back(task("t0"));
    for (std::size_t i = 1; i < length; ++i) {
        const auto previous = "t" + std::to_string(i - 1);
        tasks.push_back(task(("t" + std::to_string(i)).c_str(), {previous.c_str()}));
    }
    const auto graph = build(std::move(tasks));
    ASSERT_TRUE(graph.has_value());
    expect_valid_order(*graph);
}

TEST(WorkflowGraphTest, RejectsTwoTaskCycle) {
    expect_error(build({task("a", {"b"}), task("b", {"a"})}),
                 daee::DependencyCycle{{id("a"), id("b")}});
}

TEST(WorkflowGraphTest, ReportsCycleInExecutionDirection) {
    // a runs before c, c before b, and b before a.
    expect_error(build({task("a", {"b"}), task("b", {"c"}), task("c", {"a"})}),
                 daee::DependencyCycle{{id("a"), id("c"), id("b")}});
}

TEST(WorkflowGraphTest, ReportsOnlyTasksOnTheCycle) {
    // "blocked" is listed first and can never run, but it is not the cause.
    // "start" and "separate" are fine.
    expect_error(build({task("blocked", {"y"}), task("start"), task("x", {"start", "y"}),
                        task("y", {"x"}), task("separate")}),
                 daee::DependencyCycle{{id("x"), id("y")}});
}

TEST(WorkflowGraphTest, ThrowsForInvalidIndex) {
    const auto graph = build({task("only")});
    ASSERT_TRUE(graph.has_value());
    EXPECT_THROW((void)graph->task(1), std::out_of_range);
    EXPECT_THROW((void)graph->dependents(1), std::out_of_range);
    EXPECT_THROW((void)graph->dependency_count(1), std::out_of_range);
}

}  // namespace
