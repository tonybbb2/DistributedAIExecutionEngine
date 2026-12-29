#include "daee/core/version.hpp"

namespace daee {

std::string_view version() noexcept {
    // DAEE_VERSION is supplied by CMake from project(VERSION ...), so the
    // version number is written in only one place.
    return DAEE_VERSION;
}

}  // namespace daee
