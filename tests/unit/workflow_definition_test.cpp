#include "daee/core/workflow_definition.hpp"

#include <gtest/gtest.h>

#include <vector>

namespace {

using daee::HandlerId;
using daee::TaskId;
using daee::WorkflowDefinition;
using daee::WorkflowId;

// value() throws if the text is invalid, which GoogleTest reports as a failure.
TaskId task(const char* text) { return TaskId::create(text).value(); }
HandlerId handler(const char* text) { return HandlerId::create(text).value(); }

WorkflowDefinition investigation_workflow() {
    return {
        .id = WorkflowId::create("transaction-investigation").value(),
        .tasks =
            {
                {.id = task("retrieval"), .handler = handler("fetch_data"), .dependencies = {}},
                {.id = task("anomaly"),
                 .handler = handler("detect_anomaly"),
                 .dependencies = {task("retrieval")}},
                {.id = task("knowledge"),
                 .handler = handler("find_policy"),
                 .dependencies = {task("retrieval")}},
                {.id = task("investigation"),
                 .handler = handler("investigate"),
                 .dependencies = {task("anomaly"), task("knowledge")}},
                {.id = task("verification"),
                 .handler = handler("verify"),
                 .dependencies = {task("investigation")}},
            },
    };
}

TEST(WorkflowDefinitionTest, DescribesTheInvestigationWorkflow) {
    const auto workflow = investigation_workflow();

    ASSERT_EQ(workflow.tasks.size(), 5u);
    EXPECT_TRUE(workflow.tasks[0].dependencies.empty());
    EXPECT_EQ(workflow.tasks[3].handler, handler("investigate"));
    EXPECT_EQ(workflow.tasks[3].dependencies,
              (std::vector<TaskId>{task("anomaly"), task("knowledge")}));
}

TEST(WorkflowDefinitionTest, CopiesAreIndependent) {
    const auto original = investigation_workflow();
    auto copy = original;
    ASSERT_EQ(copy, original);

    copy.tasks[1].dependencies.clear();

    EXPECT_NE(copy, original);
    EXPECT_EQ(original, investigation_workflow());
}

}  // namespace
