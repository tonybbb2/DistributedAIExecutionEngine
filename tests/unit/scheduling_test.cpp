#include "daee/core/scheduling.hpp"

#include "workflow_helpers.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <vector>

namespace {

using daee::longest_chains;
using daee::test::task;
using daee::test::workflow;

using Chains = std::vector<std::size_t>;

TEST(LongestChainsTest, CountsTheTaskItself) {
    EXPECT_EQ(longest_chains(workflow({task("only", "any")})), (Chains{1}));
}

TEST(LongestChainsTest, CountsDownAlongAChain) {
    // Defined out of order, so the result cannot depend on definition order.
    const auto graph =
        workflow({task("c", "any", {"b"}), task("a", "any"), task("b", "any", {"a"})});

    EXPECT_EQ(longest_chains(graph), (Chains{1, 3, 2}));
}

TEST(LongestChainsTest, FollowsTheLongerBranch) {
    // start -> short -> end, and start -> long1 -> long2 -> end
    const auto graph = workflow({task("start", "any"), task("short", "any", {"start"}),
                                 task("long1", "any", {"start"}), task("long2", "any", {"long1"}),
                                 task("end", "any", {"short", "long2"})});

    EXPECT_EQ(longest_chains(graph), (Chains{4, 2, 3, 2, 1}));
}

TEST(LongestChainsTest, MeasuresLengthAndNotNumberOfDependents) {
    // "wide" has three dependents, but "deep" has the longer chain.
    const auto graph = workflow({task("wide", "any"), task("w1", "any", {"wide"}),
                                 task("w2", "any", {"wide"}), task("w3", "any", {"wide"}),
                                 task("deep", "any"), task("d1", "any", {"deep"}),
                                 task("d2", "any", {"d1"})});

    EXPECT_EQ(longest_chains(graph), (Chains{2, 1, 1, 1, 3, 2, 1}));
}

}  // namespace
