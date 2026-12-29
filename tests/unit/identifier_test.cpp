#include "daee/core/identifier.hpp"

#include <gtest/gtest.h>

#include <string>
#include <type_traits>

namespace {

using daee::HandlerId;
using daee::IdentifierError;
using daee::TaskId;

// Checked by the compiler: if one of these is false, this file does not build.
static_assert(!std::is_constructible_v<TaskId, HandlerId>, "IDs of different kinds must not mix");
static_assert(!std::is_constructible_v<TaskId, std::string>, "create() must be the only way in");
static_assert(!std::is_default_constructible_v<TaskId>, "an empty TaskId must not exist");

TEST(IdentifierTest, KeepsValidText) {
    for (const std::string text : {"a", "retrieval", "Fetch_Data-2", "0"}) {
        SCOPED_TRACE(text);
        const auto id = TaskId::create(text);
        ASSERT_TRUE(id.has_value());
        EXPECT_EQ(id->value(), text);
    }
}

TEST(IdentifierTest, RejectsEmptyText) {
    const auto id = TaskId::create("");
    ASSERT_FALSE(id.has_value());
    EXPECT_EQ(id.error(), IdentifierError::empty);
}

TEST(IdentifierTest, EnforcesMaximumLength) {
    EXPECT_TRUE(TaskId::create(std::string(daee::max_identifier_length, 'a')).has_value());

    const auto too_long = TaskId::create(std::string(daee::max_identifier_length + 1, 'a'));
    ASSERT_FALSE(too_long.has_value());
    EXPECT_EQ(too_long.error(), IdentifierError::too_long);
}

TEST(IdentifierTest, RejectsInvalidCharacters) {
    const std::string embedded_null("a\0b", 3);
    const std::string non_ascii("caf\xC3\xA9");
    for (const std::string& text :
         {std::string(" "), std::string("two words"), std::string("a/b"), std::string("a:b"),
          std::string("line\n"), embedded_null, non_ascii}) {
        SCOPED_TRACE(text);
        const auto id = TaskId::create(text);
        ASSERT_FALSE(id.has_value());
        EXPECT_EQ(id.error(), IdentifierError::invalid_character);
    }
}

TEST(IdentifierTest, ComparesByValue) {
    EXPECT_EQ(TaskId::create("anomaly").value(), TaskId::create("anomaly").value());
    EXPECT_NE(TaskId::create("anomaly").value(), TaskId::create("Anomaly").value());
}

}  // namespace
