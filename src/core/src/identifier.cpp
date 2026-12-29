#include "daee/core/identifier.hpp"

#include <algorithm>

namespace daee {
namespace {

// Written out rather than using std::isalnum, whose result depends on the
// current locale and which is undefined for negative char values.
constexpr bool is_allowed(char c) noexcept {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
           c == '-' || c == '_';
}

}  // namespace

std::expected<void, IdentifierError> validate_identifier(std::string_view text) noexcept {
    if (text.empty()) {
        return std::unexpected(IdentifierError::empty);
    }
    if (text.size() > max_identifier_length) {
        return std::unexpected(IdentifierError::too_long);
    }
    if (!std::ranges::all_of(text, is_allowed)) {
        return std::unexpected(IdentifierError::invalid_character);
    }
    return {};
}

}  // namespace daee
