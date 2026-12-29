#pragma once

#include <string_view>

namespace daee {

// Returns the engine version as "major.minor.patch". The returned view refers
// to static storage, so it stays valid for the lifetime of the program.
[[nodiscard]] std::string_view version() noexcept;

}  // namespace daee
