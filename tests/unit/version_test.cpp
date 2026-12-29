#include "daee/core/version.hpp"

#include <gtest/gtest.h>

namespace {

TEST(VersionTest, MatchesProjectVersion) {
    EXPECT_EQ(daee::version(), "0.1.0");
}

}  // namespace
