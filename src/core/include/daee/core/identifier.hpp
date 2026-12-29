#pragma once

#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <string>
#include <string_view>
#include <utility>

namespace daee {

enum class IdentifierError : std::uint8_t {
    empty,
    too_long,
    invalid_character,
};

inline constexpr std::size_t max_identifier_length = 128;

// Identifiers contain 1 to max_identifier_length ASCII letters, digits, '-' or
// '_'. They will appear in URLs, log lines and Redis keys, so characters with a
// special meaning there (such as '/', ':' and spaces) are rejected.
[[nodiscard]] std::expected<void, IdentifierError> validate_identifier(
    std::string_view text) noexcept;

// A validated name. Tag is never used at run time: it only makes, for example,
// TaskId and HandlerId different types, so one cannot be passed as the other.
//
// Invariant: an Identifier obtained from create() holds valid text. As with
// most standard types, one that has been moved from should only be destroyed or
// assigned to.
template <typename Tag>
class Identifier {
public:
    [[nodiscard]] static std::expected<Identifier, IdentifierError> create(std::string text) {
        if (const auto valid = validate_identifier(text); !valid) {
            return std::unexpected(valid.error());
        }
        return Identifier(std::move(text));
    }

    [[nodiscard]] const std::string& value() const noexcept { return value_; }

    friend bool operator==(const Identifier&, const Identifier&) = default;

private:
    explicit Identifier(std::string text) noexcept : value_(std::move(text)) {}

    std::string value_;
};

using WorkflowId = Identifier<struct WorkflowIdTag>;
using TaskId = Identifier<struct TaskIdTag>;
using HandlerId = Identifier<struct HandlerIdTag>;

}  // namespace daee

// Lets identifiers be keys in std::unordered_map and std::unordered_set.
template <typename Tag>
struct std::hash<daee::Identifier<Tag>> {
    [[nodiscard]] std::size_t operator()(const daee::Identifier<Tag>& id) const noexcept {
        return std::hash<std::string>{}(id.value());
    }
};
